/**
 * @file lv_port_indev_templ.c
 *
 */

/*Copy this file as "lv_port_indev.c" and set this value to "1" to enable content*/
#if 1

/*********************
 *      INCLUDES
 *********************/
#include "lv_port_indev_template.h"
#include "../../lvgl.h"
#include "main.h"
#include "gpio.h"
#include "touch.h"
#include "custom.h"

/*********************
 *      DEFINES
 *********************/
#define ENCODER_READ_PERIOD_MS   5U
#define ENCODER_STEP_THRESHOLD   2
#define ENCODER_LONG_PRESS_TIME_MS 1000U

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void touchpad_init(void);
static void touchpad_read(lv_indev_drv_t *indev_drv, lv_indev_data_t *data);
static bool touchpad_is_pressed(void);
static void touchpad_get_xy(lv_coord_t *x, lv_coord_t *y);

static void encoder_init(void);
static void encoder_read(lv_indev_drv_t *indev_drv, lv_indev_data_t *data);
static uint8_t encoder_read_phase(void);
static void encoder_poll_internal(void);
static lv_indev_state_t encoder_read_button(void);

/**********************
 *  STATIC VARIABLES
 **********************/
lv_indev_t *indev_touchpad;
static lv_indev_t *indev_encoder;
static lv_group_t *encoder_group;
static bool touchpad_ready = false;
static uint8_t encoder_prev_phase;
static int8_t encoder_accumulator;
static int16_t encoder_pending_diff;
static lv_indev_state_t encoder_button_state = LV_INDEV_STATE_REL;
static uint8_t encoder_button_stable_count;

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_port_indev_init(void)
{
    static lv_indev_drv_t touchpad_drv;
    static lv_indev_drv_t encoder_drv;

    touchpad_init();
    encoder_init();

    lv_indev_drv_init(&touchpad_drv);
    touchpad_drv.type = LV_INDEV_TYPE_POINTER;
    touchpad_drv.read_cb = touchpad_read;
    indev_touchpad = lv_indev_drv_register(&touchpad_drv);

    lv_indev_drv_init(&encoder_drv);
    encoder_drv.type = LV_INDEV_TYPE_ENCODER;
    encoder_drv.read_cb = encoder_read;
    encoder_drv.long_press_time = ENCODER_LONG_PRESS_TIME_MS;
    indev_encoder = lv_indev_drv_register(&encoder_drv);
    if ((indev_encoder != NULL) && (indev_encoder->driver != NULL) &&
        (indev_encoder->driver->read_timer != NULL)) {
        lv_timer_set_period(indev_encoder->driver->read_timer, ENCODER_READ_PERIOD_MS);
    }

    encoder_group = lv_group_create();
    lv_group_set_wrap(encoder_group, true);
    lv_indev_set_group(indev_encoder, encoder_group);
}

lv_group_t *lv_port_encoder_group(void)
{
    return encoder_group;
}

void lv_port_encoder_poll(void)
{
    encoder_poll_internal();
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void touchpad_init(void)
{
    touchpad_ready = (FT5206_Init() == 0U);
}

static void touchpad_read(lv_indev_drv_t *indev_drv, lv_indev_data_t *data)
{
    static lv_coord_t last_x = 0;
    static lv_coord_t last_y = 0;

    (void)indev_drv;

    if (touchpad_is_pressed()) {
        touchpad_get_xy(&last_x, &last_y);
        data->state = LV_INDEV_STATE_PR;
    } else {
        data->state = LV_INDEV_STATE_REL;
    }

    data->point.x = last_x;
    data->point.y = last_y;
}

static bool touchpad_is_pressed(void)
{
    if (!touchpad_ready) {
        return false;
    }

    if (FT5206_Scan(0U) == 0U) {
        return false;
    }

    return (tp_dev.sta & TP_PRES_DOWN) != 0U;
}

static void touchpad_get_xy(lv_coord_t *x, lv_coord_t *y)
{
    *x = tp_dev.x[0];
    *y = tp_dev.y[0];
}

static void encoder_init(void)
{
    encoder_prev_phase = encoder_read_phase();
    encoder_accumulator = 0;
    encoder_pending_diff = 0;
    encoder_button_state = LV_INDEV_STATE_REL;
    encoder_button_stable_count = 0U;
}

static void encoder_read(lv_indev_drv_t *indev_drv, lv_indev_data_t *data)
{
    (void)indev_drv;

    data->enc_diff = encoder_pending_diff;
    encoder_pending_diff = 0;
    data->state = encoder_read_button();
}

static uint8_t encoder_read_phase(void)
{
    uint8_t a = (HAL_GPIO_ReadPin(ENCODER_A_GPIO_Port, ENCODER_A_Pin) == GPIO_PIN_SET) ? 1U : 0U;
    uint8_t b = (HAL_GPIO_ReadPin(ENCODER_B_GPIO_Port, ENCODER_B_Pin) == GPIO_PIN_SET) ? 1U : 0U;

    return (uint8_t)((a << 1) | b);
}

static void encoder_poll_internal(void)
{
    static const int8_t transition_table[16] = {
        0,  1, -1, 0,
       -1,  0,  0, 1,
        1,  0,  0,-1,
        0, -1,  1, 0
    };
    uint8_t current_phase = encoder_read_phase();
    uint8_t transition = (uint8_t)((encoder_prev_phase << 2) | current_phase);
    int8_t delta = transition_table[transition];

    if (current_phase == encoder_prev_phase) {
        return;
    }

    if (delta != 0) {
        if (((encoder_accumulator > 0) && (delta < 0)) ||
            ((encoder_accumulator < 0) && (delta > 0))) {
            encoder_accumulator = 0;
        }

        encoder_accumulator = (int8_t)(encoder_accumulator + delta);
        if (encoder_accumulator >= ENCODER_STEP_THRESHOLD) {
            if (!custom_home_encoder_turn(1)) {
                encoder_pending_diff++;
            }
            if (custom_should_play_encoder_feedback()) {
                UI_Buzzer_Play(8U);
            }
            encoder_accumulator = 0;
        } else if (encoder_accumulator <= -ENCODER_STEP_THRESHOLD) {
            if (!custom_home_encoder_turn(-1)) {
                encoder_pending_diff--;
            }
            if (custom_should_play_encoder_feedback()) {
                UI_Buzzer_Play(8U);
            }
            encoder_accumulator = 0;
        }
    } else {
        encoder_accumulator = 0;
    }

    encoder_prev_phase = current_phase;
}

static lv_indev_state_t encoder_read_button(void)
{
    lv_indev_state_t raw_state =
        (HAL_GPIO_ReadPin(ENCODER_KEY_GPIO_Port, ENCODER_KEY_Pin) == GPIO_PIN_RESET)
            ? LV_INDEV_STATE_PR
            : LV_INDEV_STATE_REL;

    if (raw_state == encoder_button_state) {
        encoder_button_stable_count = 0U;
        return encoder_button_state;
    }

    if (encoder_button_stable_count < 2U) {
        encoder_button_stable_count++;
        return encoder_button_state;
    }

    encoder_button_stable_count = 0U;
    encoder_button_state = raw_state;
    return encoder_button_state;
}

#else /*Enable this file at the top*/

/*This dummy typedef exists purely to silence -Wpedantic.*/
typedef int keep_pedantic_happy;
#endif
