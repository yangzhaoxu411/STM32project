/*
* Copyright 2026 NXP
* NXP Proprietary. This software is owned or controlled by NXP and may only be used strictly in
* accordance with the applicable license terms. By expressly accepting such terms or by downloading, installing,
* activating and/or otherwise using the software, you are agreeing that you have read, and that you agree to
* comply with and are bound by, such license terms.  If you do not agree to be bound by the applicable license
* terms, then you may not retain, install, activate or otherwise use the software.
*/

#include "custom.h"

#include <stdio.h>
#include <string.h>

#include "city_catalog_data.h"
#include "gpio.h"
#include "lv_port_indev_template.h"
#include "ui_runtime_data.h"

#define UI_ENCODER_FOCUS_COLOR 0x73C7FF
#define UI_NAV_STACK_CAPACITY 8U
#define UI_WIFI_EMPTY_TEXT "Empty"
#define UI_CITY_ENTRY_BUTTON_COUNT_MAX 40U
#define UI_HOME_VOLTAGE_BUTTON_1_MASK 0x01U
#define UI_HOME_VOLTAGE_BUTTON_2_MASK 0x02U
#define UI_HOME_VOLTAGE_BUTTON_3_MASK 0x04U
#define UI_HOME_VOLTAGE_BUTTON_4_MASK 0x08U
#define UI_AI_GLOW_SCREEN_W 800
#define UI_AI_GLOW_SCREEN_H 480
#define UI_AI_GLOW_EDGE_COUNT 4U
#define UI_AI_GLOW_LAYER_COUNT 3U
#define UI_AI_GLOW_CORNER_COUNT 4U
#define UI_AI_GLOW_TIMER_MS 16U
#define UI_AI_GLOW_VISIBLE_MS 4200U
#define UI_AI_GLOW_FADE_MS 900U
#define UI_AI_GLOW_TOP 0U
#define UI_AI_GLOW_BOTTOM 1U
#define UI_AI_GLOW_LEFT 2U
#define UI_AI_GLOW_RIGHT 3U

typedef enum
{
    UI_SUPPLY_MODE_CV = 0U,
    UI_SUPPLY_MODE_CC
} ui_supply_mode_t;

typedef enum
{
    UI_LOAD_MODE_CC = 0U,
    UI_LOAD_MODE_CP,
    UI_LOAD_MODE_CR
} ui_load_mode_t;

typedef struct
{
    float voltage_v;
    float current_a;
    bool output_enabled;
    ui_supply_mode_t mode;
} ui_supply_state_t;

typedef struct
{
    float current_a;
    float power_w;
    float resistance_ohm;
    bool output_enabled;
    ui_load_mode_t mode;
} ui_load_state_t;

typedef struct
{
    uint32_t duration_sec;
    uint32_t remaining_sec;
    bool running;
} ui_pomodoro_state_t;

typedef enum
{
    UI_WIFI_SLOT_NONE = 0U,
    UI_WIFI_SLOT_AVAILABLE,
    UI_WIFI_SLOT_SAVED
} ui_wifi_slot_source_t;

typedef struct
{
    bool valid;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint32_t base_tick_ms;
} ui_clock_state_t;

static lv_ui *g_active_ui;
static lv_obj_t *g_nav_stack[UI_NAV_STACK_CAPACITY];
static uint8_t g_nav_depth;
static lv_obj_t *g_wifi_selected_slot;
static ui_wifi_slot_source_t g_wifi_selected_source;
static lv_timer_t *g_pomodoro_timer;
static lv_obj_t *g_menu_last_focus;
static lv_obj_t *g_city_index_buttons[UI_CITY_GROUP_COUNT];
static lv_obj_t *g_city_entry_buttons[UI_CITY_ENTRY_BUTTON_COUNT_MAX];
static uint8_t g_city_entry_count;
static uint8_t g_last_city_list_group = 0xFFU;
static uint8_t g_last_supply_focus_mode = 0xFFU;
static uint8_t g_last_load_focus_mode = 0xFFU;
static char g_wifi_selected_ssid[UI_RUNTIME_WIFI_SLOT_MAX];
static UiRuntimeSnapshot g_screen_sync_state;
static ui_clock_state_t g_clock_state;
static uint32_t g_last_sync_sequence;
static uint32_t g_last_clock_render_second;
static uint8_t g_home_button_mask;
static uint8_t g_home_voltage_button_mask;
static uint8_t g_home_active_control;
static lv_obj_t *g_ai_glow_parent;
static lv_obj_t *g_ai_glow_layers[UI_AI_GLOW_LAYER_COUNT][UI_AI_GLOW_EDGE_COUNT];
static lv_obj_t *g_ai_glow_corners[UI_AI_GLOW_CORNER_COUNT];
static lv_timer_t *g_ai_glow_timer;
static uint16_t g_ai_glow_phase;
static uint32_t g_ai_glow_elapsed_ms;
static bool g_ai_glow_active;

static ui_supply_state_t g_supply = {12.00f, 1.50f, false, UI_SUPPLY_MODE_CV};
static ui_load_state_t g_load = {1.20f, 15.00f, 10.00f, false, UI_LOAD_MODE_CC};
static float g_load_voltage_v = 12.50f;
static ui_pomodoro_state_t g_pomodoro = {1500U, 1500U, false};
static uint16_t g_current_city_index = 0U;
static uint8_t g_city_group_index = 0U;

static void ui_refresh_home(lv_ui *ui);
static void ui_refresh_supply(lv_ui *ui);
static void ui_refresh_load(lv_ui *ui);
static void ui_refresh_wifi(lv_ui *ui);
static void ui_refresh_pomodoro(lv_ui *ui);
static void ui_refresh_settings(lv_ui *ui);
static void ui_refresh_city(lv_ui *ui);
static bool ui_obj_has_state(lv_obj_t *obj, lv_state_t state);
static bool ui_label_text_equals(lv_obj_t *label, const char *text);
static void ui_label_set_text_if_changed(lv_obj_t *label, const char *text);
static void ui_set_enabled_recursive(lv_obj_t *obj, bool enabled);
static void ui_refresh_encoder_targets_if_active(lv_ui *ui, lv_obj_t *screen);
static void ui_home_ai_glow_init(lv_ui *ui);
static lv_obj_t *ui_home_ai_glow_create_bar(lv_obj_t *parent,
                                            lv_coord_t x,
                                            lv_coord_t y,
                                            lv_coord_t w,
                                            lv_coord_t h,
                                            lv_coord_t radius,
                                            lv_grad_dir_t grad_dir);
static void ui_home_ai_glow_set_hidden(bool hidden);
static void ui_home_ai_glow_move_foreground(void);
static lv_color_t ui_home_ai_glow_color(uint16_t hue);
static lv_opa_t ui_home_ai_glow_faded_opa(uint16_t opacity);
static void ui_home_ai_glow_style_bar(lv_obj_t *obj, lv_color_t color_start, lv_color_t color_end, lv_opa_t opacity);
static void ui_home_ai_glow_apply(void);
static void ui_home_ai_glow_stop(void);
static void ui_home_ai_glow_timer_cb(lv_timer_t *timer);
static bool ui_supply_focus_is_valid(lv_ui *ui, lv_obj_t *obj);
static bool ui_load_focus_is_valid(lv_ui *ui, lv_obj_t *obj);
static const char *ui_city_name(uint16_t city_index);
static uint8_t ui_city_group_for_index(uint16_t city_index);
static uint16_t ui_find_city_index_by_name(const char *city_name, bool *found);
static bool ui_remote_text_available(const char *text);
static const char *ui_remote_text_or_default(const char *text, const char *fallback);
static const char *ui_display_city_name(void);
static void ui_city_play_click_feedback(void);
static lv_obj_t *ui_city_create_entry_button(lv_obj_t *parent, const char *text, bool checked);
static lv_obj_t *ui_city_create_index_button(lv_obj_t *parent, char initial, bool checked);
static void ui_city_entry_event_handler(lv_event_t *e);
static void ui_city_index_event_handler(lv_event_t *e);
static void ui_city_back_event_handler(lv_event_t *e);
static void ui_city_rebuild_list(lv_ui *ui);
static void ui_city_refresh_index_buttons(lv_ui *ui);
static void ui_copy_clock_from_sync(const UiRuntimeSnapshot *state);
static int32_t ui_scale_round(float value, int32_t scale);
static float ui_clamp_float(float value, float min_value, float max_value);
static uint8_t ui_days_in_month(uint16_t year, uint8_t month);
static void ui_advance_datetime(uint16_t *year,
                                uint8_t *month,
                                uint8_t *day,
                                uint8_t *hour,
                                uint8_t *minute,
                                uint8_t *second,
                                uint32_t elapsed_seconds);
static uint8_t ui_read_display_datetime(uint16_t *year,
                                        uint8_t *month,
                                        uint8_t *day,
                                        uint8_t *hour,
                                        uint8_t *minute,
                                        uint8_t *second);
static uint16_t ui_to_centi(float value);
static uint16_t ui_to_deci(float value);
static void ui_push_supply_state(void);
static void ui_push_load_state(void);
static const char *ui_supply_mode_short_name(void);
static const char *ui_load_mode_short_name(void);
static void ui_sync_load_derived_from_voltage(void);
static void ui_sync_load_after_current_change(void);
static void ui_sync_load_after_power_change(void);
static void ui_sync_load_after_resistance_change(void);
static float ui_display_supply_voltage(void);
static float ui_display_supply_current(void);
static float ui_display_supply_power(void);
static float ui_display_load_voltage(void);
static float ui_display_load_current(void);
static float ui_display_load_power(void);
static float ui_display_load_resistance(void);
static void ui_refresh_home_metric_disabled(lv_obj_t *panel, bool disabled, lv_color_t accent);
static void ui_refresh_home_output_button(lv_obj_t *button, bool enabled);
static void ui_refresh_home_control_states(lv_ui *ui);
static void ui_refresh_wifi_slot_label(lv_obj_t *button, const char *text);
static bool ui_wifi_slot_info(lv_ui *ui, lv_obj_t *slot_button, ui_wifi_slot_source_t *source, const char **ssid);
static void ui_apply_remote_sync(lv_ui *ui, const UiRuntimeSnapshot *state);

static void ui_load_screen_fast(lv_obj_t *screen, bool forward)
{
    (void)forward;

    if (screen == NULL) {
        return;
    }

    lv_scr_load(screen);
}

static void prepare_encoder_target(lv_obj_t *obj)
{
    if (obj == NULL) {
        return;
    }

    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_set_style_border_width(obj, 2, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(obj, lv_color_hex(UI_ENCODER_FOCUS_COLOR), LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(obj, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_shadow_width(obj, 22, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_shadow_color(obj, lv_color_hex(UI_ENCODER_FOCUS_COLOR), LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_shadow_opa(obj, LV_OPA_20, LV_PART_MAIN | LV_STATE_FOCUSED);
}

static void add_encoder_target(lv_group_t *group, lv_obj_t *obj)
{
    if ((group == NULL) || (obj == NULL)) {
        return;
    }

    prepare_encoder_target(obj);
    lv_group_add_obj(group, obj);
}

static lv_obj_t *ui_home_ai_glow_create_bar(lv_obj_t *parent,
                                            lv_coord_t x,
                                            lv_coord_t y,
                                            lv_coord_t w,
                                            lv_coord_t h,
                                            lv_coord_t radius,
                                            lv_grad_dir_t grad_dir)
{
    lv_obj_t *bar = lv_obj_create(parent);

    if (bar == NULL) {
        return NULL;
    }

    lv_obj_set_size(bar, w, h);
    lv_obj_set_pos(bar, x, y);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(bar, radius, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(bar, grad_dir, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(bar, 42, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(bar, 232, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);

    return bar;
}

static void ui_home_ai_glow_init(lv_ui *ui)
{
    static const lv_coord_t layer_offset[UI_AI_GLOW_LAYER_COUNT] = {0, 4, 11};
    static const lv_coord_t layer_size[UI_AI_GLOW_LAYER_COUNT] = {4, 7, 12};
    static const lv_coord_t corner_size[UI_AI_GLOW_CORNER_COUNT] = {30, 30, 30, 30};

    if ((ui == NULL) || (ui->screen == NULL)) {
        return;
    }

    if (g_ai_glow_parent != ui->screen) {
        memset(g_ai_glow_layers, 0, sizeof(g_ai_glow_layers));
        memset(g_ai_glow_corners, 0, sizeof(g_ai_glow_corners));
        g_ai_glow_parent = ui->screen;
    }

    if (g_ai_glow_layers[0U][UI_AI_GLOW_TOP] == NULL) {
        uint8_t i;

        for (i = 0U; i < UI_AI_GLOW_LAYER_COUNT; i++) {
            lv_coord_t offset = layer_offset[i];
            lv_coord_t size = layer_size[i];

            g_ai_glow_layers[i][UI_AI_GLOW_TOP] =
                ui_home_ai_glow_create_bar(ui->screen, offset, offset,
                                           UI_AI_GLOW_SCREEN_W - (offset * 2), size,
                                           0, LV_GRAD_DIR_HOR);
            g_ai_glow_layers[i][UI_AI_GLOW_BOTTOM] =
                ui_home_ai_glow_create_bar(ui->screen, offset,
                                           UI_AI_GLOW_SCREEN_H - offset - size,
                                           UI_AI_GLOW_SCREEN_W - (offset * 2), size,
                                           0, LV_GRAD_DIR_HOR);
            g_ai_glow_layers[i][UI_AI_GLOW_LEFT] =
                ui_home_ai_glow_create_bar(ui->screen, offset, offset,
                                           size, UI_AI_GLOW_SCREEN_H - (offset * 2),
                                           0, LV_GRAD_DIR_VER);
            g_ai_glow_layers[i][UI_AI_GLOW_RIGHT] =
                ui_home_ai_glow_create_bar(ui->screen,
                                           UI_AI_GLOW_SCREEN_W - offset - size, offset,
                                           size, UI_AI_GLOW_SCREEN_H - (offset * 2),
                                           0, LV_GRAD_DIR_VER);
        }

        g_ai_glow_corners[0] =
            ui_home_ai_glow_create_bar(ui->screen, 0, 0,
                                       corner_size[0], corner_size[0],
                                       corner_size[0] / 2, LV_GRAD_DIR_HOR);
        g_ai_glow_corners[1] =
            ui_home_ai_glow_create_bar(ui->screen,
                                       UI_AI_GLOW_SCREEN_W - corner_size[1], 0,
                                       corner_size[1], corner_size[1],
                                       corner_size[1] / 2, LV_GRAD_DIR_HOR);
        g_ai_glow_corners[2] =
            ui_home_ai_glow_create_bar(ui->screen, 0,
                                       UI_AI_GLOW_SCREEN_H - corner_size[2],
                                       corner_size[2], corner_size[2],
                                       corner_size[2] / 2, LV_GRAD_DIR_HOR);
        g_ai_glow_corners[3] =
            ui_home_ai_glow_create_bar(ui->screen,
                                       UI_AI_GLOW_SCREEN_W - corner_size[3],
                                       UI_AI_GLOW_SCREEN_H - corner_size[3],
                                       corner_size[3], corner_size[3],
                                       corner_size[3] / 2, LV_GRAD_DIR_HOR);
    }

    if (g_ai_glow_timer == NULL) {
        g_ai_glow_timer = lv_timer_create(ui_home_ai_glow_timer_cb, UI_AI_GLOW_TIMER_MS, NULL);
    }

    if (g_ai_glow_timer != NULL) {
        lv_timer_set_period(g_ai_glow_timer, UI_AI_GLOW_TIMER_MS);
        lv_timer_pause(g_ai_glow_timer);
    }

    ui_home_ai_glow_set_hidden(true);
}

static void ui_home_ai_glow_set_hidden(bool hidden)
{
    uint8_t i;
    uint8_t j;

    for (i = 0U; i < UI_AI_GLOW_LAYER_COUNT; i++) {
        for (j = 0U; j < UI_AI_GLOW_EDGE_COUNT; j++) {
            if (g_ai_glow_layers[i][j] != NULL) {
                if (hidden) {
                    lv_obj_add_flag(g_ai_glow_layers[i][j], LV_OBJ_FLAG_HIDDEN);
                } else {
                    lv_obj_clear_flag(g_ai_glow_layers[i][j], LV_OBJ_FLAG_HIDDEN);
                }
            }
        }
    }

    for (i = 0U; i < UI_AI_GLOW_CORNER_COUNT; i++) {
        if (g_ai_glow_corners[i] != NULL) {
            if (hidden) {
                lv_obj_add_flag(g_ai_glow_corners[i], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_clear_flag(g_ai_glow_corners[i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void ui_home_ai_glow_move_foreground(void)
{
    uint8_t i;
    uint8_t j;

    for (i = 0U; i < UI_AI_GLOW_LAYER_COUNT; i++) {
        for (j = 0U; j < UI_AI_GLOW_EDGE_COUNT; j++) {
            if (g_ai_glow_layers[i][j] != NULL) {
                lv_obj_move_to_index(g_ai_glow_layers[i][j], -1);
            }
        }
    }

    for (i = 0U; i < UI_AI_GLOW_CORNER_COUNT; i++) {
        if (g_ai_glow_corners[i] != NULL) {
            lv_obj_move_to_index(g_ai_glow_corners[i], -1);
        }
    }
}

static lv_color_t ui_home_ai_glow_color(uint16_t hue)
{
    return lv_color_hsv_to_rgb((uint16_t)(hue % 360U), 72U, 100U);
}

static lv_opa_t ui_home_ai_glow_faded_opa(uint16_t opacity)
{
    uint16_t fade_start = (uint16_t)(UI_AI_GLOW_VISIBLE_MS - UI_AI_GLOW_FADE_MS);

    if (opacity > 255U) {
        opacity = 255U;
    }

    if (g_ai_glow_elapsed_ms > fade_start) {
        uint32_t remaining = (g_ai_glow_elapsed_ms >= UI_AI_GLOW_VISIBLE_MS)
                                 ? 0U
                                 : (UI_AI_GLOW_VISIBLE_MS - g_ai_glow_elapsed_ms);
        opacity = (uint16_t)((opacity * remaining) / UI_AI_GLOW_FADE_MS);
    }

    return (lv_opa_t)opacity;
}

static void ui_home_ai_glow_style_bar(lv_obj_t *obj, lv_color_t color_start, lv_color_t color_end, lv_opa_t opacity)
{
    if (obj == NULL) {
        return;
    }

    lv_obj_set_style_bg_color(obj, color_start, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(obj, color_end, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, opacity, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void ui_home_ai_glow_apply(void)
{
    static const uint16_t edge_hue[UI_AI_GLOW_EDGE_COUNT] = {188U, 205U, 176U, 222U};
    static const uint8_t layer_opa[UI_AI_GLOW_LAYER_COUNT] = {210U, 92U, 34U};
    uint16_t pulse_phase = (uint16_t)(g_ai_glow_phase % 160U);
    uint16_t pulse = (pulse_phase <= 80U) ? pulse_phase : (uint16_t)(160U - pulse_phase);
    uint8_t i;
    uint8_t j;

    for (i = 0U; i < UI_AI_GLOW_LAYER_COUNT; i++) {
        uint16_t opa = (uint16_t)(layer_opa[i] + ((pulse * (UI_AI_GLOW_LAYER_COUNT - i)) / 7U));

        for (j = 0U; j < UI_AI_GLOW_EDGE_COUNT; j++) {
            lv_color_t color_a = ui_home_ai_glow_color((uint16_t)(g_ai_glow_phase + edge_hue[j] + (i * 8U)));
            lv_color_t color_b = ui_home_ai_glow_color((uint16_t)(g_ai_glow_phase + edge_hue[j] + 36U + (i * 10U)));

            if (i == 0U) {
                color_a = lv_color_mix(lv_color_white(), color_a, LV_OPA_30);
            } else if (i == 2U) {
                color_a = lv_color_mix(lv_color_white(), color_a, LV_OPA_10);
                color_b = lv_color_mix(lv_color_black(), color_b, LV_OPA_20);
            }

            ui_home_ai_glow_style_bar(g_ai_glow_layers[i][j],
                                      color_a,
                                      color_b,
                                      ui_home_ai_glow_faded_opa(opa));
        }
    }

    for (i = 0U; i < UI_AI_GLOW_CORNER_COUNT; i++) {
        lv_color_t color_a = ui_home_ai_glow_color((uint16_t)(g_ai_glow_phase + edge_hue[i] + 10U));
        lv_color_t color_b = ui_home_ai_glow_color((uint16_t)(g_ai_glow_phase + edge_hue[i] + 42U));
        uint16_t opa = (uint16_t)(92U + (pulse / 2U));

        ui_home_ai_glow_style_bar(g_ai_glow_corners[i],
                                  color_a,
                                  color_b,
                                  ui_home_ai_glow_faded_opa(opa));
    }
}

static void ui_home_ai_glow_stop(void)
{
    g_ai_glow_active = false;
    g_ai_glow_elapsed_ms = 0U;
    ui_home_ai_glow_set_hidden(true);

    if (g_ai_glow_timer != NULL) {
        lv_timer_pause(g_ai_glow_timer);
    }
}

static void ui_home_ai_glow_timer_cb(lv_timer_t *timer)
{
    (void)timer;

    if (!g_ai_glow_active) {
        return;
    }

    g_ai_glow_elapsed_ms += UI_AI_GLOW_TIMER_MS;
    g_ai_glow_phase = (uint16_t)((g_ai_glow_phase + 6U) % 360U);

    if (g_ai_glow_elapsed_ms >= UI_AI_GLOW_VISIBLE_MS) {
        ui_home_ai_glow_stop();
        return;
    }

    ui_home_ai_glow_apply();
}

static bool ui_supply_focus_is_valid(lv_ui *ui, lv_obj_t *obj)
{
    if ((ui == NULL) || (obj == NULL)) {
        return false;
    }

    if ((obj == ui->screen_supply_mode_cv) ||
        (obj == ui->screen_supply_mode_cc) ||
        (obj == ui->screen_supply_btn_start) ||
        (obj == ui->screen_supply_btn_stop)) {
        return true;
    }

    if ((g_supply.mode == UI_SUPPLY_MODE_CV) &&
        ((obj == ui->screen_supply_btn_v_minus) || (obj == ui->screen_supply_btn_v_plus))) {
        return true;
    }

    if ((g_supply.mode == UI_SUPPLY_MODE_CC) &&
        ((obj == ui->screen_supply_btn_i_minus) || (obj == ui->screen_supply_btn_i_plus))) {
        return true;
    }

    return false;
}

static bool ui_load_focus_is_valid(lv_ui *ui, lv_obj_t *obj)
{
    if ((ui == NULL) || (obj == NULL)) {
        return false;
    }

    if ((obj == ui->screen_load_mode_cc) ||
        (obj == ui->screen_load_mode_cp) ||
        (obj == ui->screen_load_mode_cr) ||
        (obj == ui->screen_load_btn_start) ||
        (obj == ui->screen_load_btn_stop)) {
        return true;
    }

    if ((obj == ui->screen_load_btn_i_minus) || (obj == ui->screen_load_btn_i_plus)) {
        return true;
    }

    if ((g_load.mode == UI_LOAD_MODE_CP) &&
        ((obj == ui->screen_load_btn_p_minus) || (obj == ui->screen_load_btn_p_plus))) {
        return true;
    }

    if ((g_load.mode == UI_LOAD_MODE_CR) &&
        ((obj == ui->screen_load_btn_r_minus) || (obj == ui->screen_load_btn_r_plus))) {
        return true;
    }

    return false;
}

static bool ui_obj_has_state(lv_obj_t *obj, lv_state_t state)
{
    return (obj != NULL) && ((lv_obj_get_state(obj) & state) != 0U);
}

static bool ui_label_text_equals(lv_obj_t *label, const char *text)
{
    const char *current_text;
    const char *target_text = (text != NULL) ? text : "";

    if (label == NULL) {
        return false;
    }

    current_text = lv_label_get_text(label);
    if (current_text == NULL) {
        current_text = "";
    }

    return strcmp(current_text, target_text) == 0;
}

static void ui_label_set_text_if_changed(lv_obj_t *label, const char *text)
{
    const char *target_text = (text != NULL) ? text : "";

    if ((label == NULL) || ui_label_text_equals(label, target_text)) {
        return;
    }

    lv_label_set_text(label, target_text);
}

static void ui_set_enabled_recursive(lv_obj_t *obj, bool enabled)
{
    uint32_t child_count;
    uint32_t i;

    if (obj == NULL) {
        return;
    }

    if (enabled) {
        if (ui_obj_has_state(obj, LV_STATE_DISABLED)) {
            lv_obj_clear_state(obj, LV_STATE_DISABLED);
        }
    } else if (!ui_obj_has_state(obj, LV_STATE_DISABLED)) {
        lv_obj_add_state(obj, LV_STATE_DISABLED);
    }

    child_count = lv_obj_get_child_cnt(obj);
    for (i = 0U; i < child_count; i++) {
        ui_set_enabled_recursive(lv_obj_get_child(obj, i), enabled);
    }
}

static void ui_refresh_encoder_targets_if_active(lv_ui *ui, lv_obj_t *screen)
{
    if ((ui != NULL) && (screen != NULL) && (lv_scr_act() == screen)) {
        custom_on_screen_loaded(ui, screen);
    }
}

static void ui_push_current_screen(lv_obj_t *screen)
{
    if (screen == NULL) {
        return;
    }

    if ((g_nav_depth > 0U) && (g_nav_stack[g_nav_depth - 1U] == screen)) {
        return;
    }

    if (g_nav_depth < UI_NAV_STACK_CAPACITY) {
        g_nav_stack[g_nav_depth] = screen;
        g_nav_depth++;
    }
}

static lv_obj_t *ui_pop_previous_screen(void)
{
    if (g_nav_depth == 0U) {
        return NULL;
    }

    g_nav_depth--;
    return g_nav_stack[g_nav_depth];
}

static void ui_open_screen(lv_ui *ui, lv_obj_t *screen)
{
    lv_obj_t *current_screen;
    lv_group_t *group;

    if (ui == NULL) {
        ui = g_active_ui;
    }

    if ((ui == NULL) || (screen == NULL)) {
        return;
    }

    current_screen = lv_scr_act();
    if (current_screen == screen) {
        return;
    }

    if (current_screen == ui->screen_menu) {
        group = lv_port_encoder_group();
        if (group != NULL) {
            g_menu_last_focus = lv_group_get_focused(group);
        }
    }

    ui_push_current_screen(current_screen);
    ui_load_screen_fast(screen, true);
    custom_on_screen_loaded(ui, screen);
}

static void ui_set_checked(lv_obj_t *obj, bool checked)
{
    if ((obj == NULL) || (ui_obj_has_state(obj, LV_STATE_CHECKED) == checked)) {
        return;
    }

    if (checked) {
        lv_obj_add_state(obj, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_state(obj, LV_STATE_CHECKED);
    }
}

static lv_obj_t *ui_get_button_label(lv_obj_t *button)
{
    if (button == NULL) {
        return NULL;
    }

    return lv_obj_get_child(button, 0);
}

static const char *ui_city_name(uint16_t city_index)
{
    if (city_index >= UI_CITY_CATALOG_COUNT) {
        city_index = 0U;
    }

    return g_ui_city_catalog[city_index].name;
}

static uint8_t ui_city_group_for_index(uint16_t city_index)
{
    uint8_t i;

    for (i = 0U; i < UI_CITY_GROUP_COUNT; i++) {
        uint16_t start = g_ui_city_groups[i].start;
        uint16_t end = (uint16_t)(start + g_ui_city_groups[i].count);

        if ((city_index >= start) && (city_index < end)) {
            return i;
        }
    }

    return 0U;
}

static uint16_t ui_find_city_index_by_name(const char *city_name, bool *found)
{
    uint16_t i;

    if (found != NULL) {
        *found = false;
    }

    if ((city_name == NULL) || (city_name[0] == '\0')) {
        return g_current_city_index;
    }

    for (i = 0U; i < UI_CITY_CATALOG_COUNT; i++) {
        if (strcmp(g_ui_city_catalog[i].name, city_name) == 0) {
            if (found != NULL) {
                *found = true;
            }
            return i;
        }
    }

    return g_current_city_index;
}

static bool ui_remote_text_available(const char *text)
{
    if ((text == NULL) || (text[0] == '\0')) {
        return false;
    }

    if ((strcmp(text, "--") == 0) ||
        (strcmp(text, "missing") == 0) ||
        (strcmp(text, "Missing") == 0) ||
        (strcmp(text, "N/A") == 0)) {
        return false;
    }

    return true;
}

static const char *ui_remote_text_or_default(const char *text, const char *fallback)
{
    if (ui_remote_text_available(text)) {
        return text;
    }

    return fallback;
}

static const char *ui_display_city_name(void)
{
    if ((g_screen_sync_state.ready != 0U) &&
        ui_remote_text_available(g_screen_sync_state.city)) {
        return g_screen_sync_state.city;
    }

    return ui_city_name(g_current_city_index);
}

static void ui_copy_clock_from_sync(const UiRuntimeSnapshot *state)
{
    if ((state == NULL) || (state->weather_valid == 0U)) {
        return;
    }

    g_clock_state.valid = true;
    g_clock_state.year = state->year;
    g_clock_state.month = state->month;
    g_clock_state.day = state->day;
    g_clock_state.hour = state->hour;
    g_clock_state.minute = state->minute;
    g_clock_state.second = state->second;
    g_clock_state.base_tick_ms = HAL_GetTick();
}

static uint8_t ui_days_in_month(uint16_t year, uint8_t month)
{
    static const uint8_t days[] = {31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U};
    uint8_t result;
    bool leap_year;

    if ((month == 0U) || (month > 12U)) {
        return 31U;
    }

    result = days[month - 1U];
    leap_year = ((year % 4U) == 0U) && (((year % 100U) != 0U) || ((year % 400U) == 0U));
    if ((month == 2U) && leap_year) {
        result = 29U;
    }

    return result;
}

static void ui_advance_datetime(uint16_t *year,
                                uint8_t *month,
                                uint8_t *day,
                                uint8_t *hour,
                                uint8_t *minute,
                                uint8_t *second,
                                uint32_t elapsed_seconds)
{
    while (elapsed_seconds > 0U) {
        (*second)++;
        if (*second < 60U) {
            elapsed_seconds--;
            continue;
        }

        *second = 0U;
        (*minute)++;
        if (*minute < 60U) {
            elapsed_seconds--;
            continue;
        }

        *minute = 0U;
        (*hour)++;
        if (*hour < 24U) {
            elapsed_seconds--;
            continue;
        }

        *hour = 0U;
        (*day)++;
        if (*day <= ui_days_in_month(*year, *month)) {
            elapsed_seconds--;
            continue;
        }

        *day = 1U;
        (*month)++;
        if (*month <= 12U) {
            elapsed_seconds--;
            continue;
        }

        *month = 1U;
        (*year)++;
        elapsed_seconds--;
    }
}

static uint8_t ui_read_display_datetime(uint16_t *year,
                                        uint8_t *month,
                                        uint8_t *day,
                                        uint8_t *hour,
                                        uint8_t *minute,
                                        uint8_t *second)
{
    uint32_t elapsed_seconds;

    if ((year == NULL) || (month == NULL) || (day == NULL) ||
        (hour == NULL) || (minute == NULL) || (second == NULL) ||
        (g_clock_state.valid == false)) {
        return 0U;
    }

    *year = g_clock_state.year;
    *month = g_clock_state.month;
    *day = g_clock_state.day;
    *hour = g_clock_state.hour;
    *minute = g_clock_state.minute;
    *second = g_clock_state.second;
    elapsed_seconds = (HAL_GetTick() - g_clock_state.base_tick_ms) / 1000U;
    ui_advance_datetime(year, month, day, hour, minute, second, elapsed_seconds);
    return 1U;
}

static uint16_t ui_to_centi(float value)
{
    int32_t scaled = ui_scale_round(value, 100);

    if (scaled < 0) {
        scaled = 0;
    }
    if (scaled > 65535) {
        scaled = 65535;
    }

    return (uint16_t)scaled;
}

static uint16_t ui_to_deci(float value)
{
    int32_t scaled = ui_scale_round(value, 10);

    if (scaled < 0) {
        scaled = 0;
    }
    if (scaled > 65535) {
        scaled = 65535;
    }

    return (uint16_t)scaled;
}

static void ui_push_supply_state(void)
{
    UiRuntimeData_SetSupplyState((uint8_t)g_supply.mode,
                                 g_supply.output_enabled,
                                 ui_to_centi(g_supply.voltage_v),
                                 ui_to_centi(g_supply.current_a));
}

static void ui_push_load_state(void)
{
    UiRuntimeData_SetLoadState((uint8_t)g_load.mode,
                               g_load.output_enabled,
                               ui_to_centi(g_load.current_a),
                               ui_to_deci(g_load.power_w),
                               ui_to_deci(g_load.resistance_ohm));
}

static const char *ui_supply_mode_short_name(void)
{
    return (g_supply.mode == UI_SUPPLY_MODE_CV) ? "CV" : "CC";
}

static const char *ui_load_mode_short_name(void)
{
    if (g_load.mode == UI_LOAD_MODE_CP) {
        return "CP";
    }
    if (g_load.mode == UI_LOAD_MODE_CR) {
        return "CR";
    }
    return "CC";
}

static void ui_sync_load_derived_from_voltage(void)
{
    g_load.power_w = g_load_voltage_v * g_load.current_a;
    if (g_load.current_a > 0.01f) {
        g_load.resistance_ohm = g_load_voltage_v / g_load.current_a;
    } else {
        g_load.resistance_ohm = 300.0f;
    }
    g_load.power_w = ui_clamp_float(g_load.power_w, 0.0f, 150.0f);
    g_load.resistance_ohm = ui_clamp_float(g_load.resistance_ohm, 0.5f, 300.0f);
}

static void ui_sync_load_after_power_change(void)
{
    if (g_load.current_a > 0.01f) {
        g_load_voltage_v = ui_clamp_float(g_load.power_w / g_load.current_a, 0.0f, 150.0f);
        g_load.resistance_ohm = ui_clamp_float(g_load_voltage_v / g_load.current_a, 0.5f, 300.0f);
    } else {
        g_load_voltage_v = 0.0f;
        g_load.resistance_ohm = 300.0f;
    }
}

static void ui_sync_load_after_resistance_change(void)
{
    g_load_voltage_v = ui_clamp_float(g_load.current_a * g_load.resistance_ohm, 0.0f, 150.0f);
    g_load.power_w = ui_clamp_float(g_load_voltage_v * g_load.current_a, 0.0f, 150.0f);
}

static void ui_sync_load_after_current_change(void)
{
    if (g_load.mode == UI_LOAD_MODE_CP) {
        ui_sync_load_after_power_change();
    } else if (g_load.mode == UI_LOAD_MODE_CR) {
        ui_sync_load_after_resistance_change();
    } else {
        ui_sync_load_derived_from_voltage();
    }
}

static void ui_refresh_home_output_button(lv_obj_t *button, bool enabled)
{
    lv_obj_t *label;
    lv_color_t bg = enabled ? lv_color_hex(0x1D845A) : lv_color_hex(0x8D3044);
    lv_color_t grad = enabled ? lv_color_hex(0x32B37D) : lv_color_hex(0xD05673);

    if (button == NULL) {
        return;
    }

    ui_set_checked(button, enabled);
    lv_obj_set_style_bg_color(button, bg, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(button, grad, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, grad, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, bg, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(button, grad, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(button, grad, LV_PART_MAIN | LV_STATE_CHECKED);

    label = ui_get_button_label(button);
    if (label != NULL) {
        ui_label_set_text_if_changed(label, enabled ? "ON" : "OFF");
    }
}

static void ui_refresh_home_metric_disabled(lv_obj_t *panel, bool disabled, lv_color_t accent)
{
    lv_obj_t *bar;
    lv_obj_t *title;
    lv_obj_t *value;

    if (panel == NULL) {
        return;
    }

    bar = lv_obj_get_child(panel, 0);
    title = lv_obj_get_child(panel, 1);
    value = lv_obj_get_child(panel, 2);

    lv_obj_set_style_bg_color(panel,
                              disabled ? lv_color_hex(0x0B1324) : lv_color_hex(0x101A2F),
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel,
                                  disabled ? lv_color_hex(0x1B283B) : lv_color_hex(0x22314A),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(panel, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);

    if (bar != NULL) {
        lv_obj_set_style_bg_color(bar, disabled ? lv_color_hex(0x5B6577) : accent,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (title != NULL) {
        lv_obj_set_style_text_color(title,
                                    disabled ? lv_color_hex(0x64758F) : lv_color_hex(0x7F93B2),
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (value != NULL) {
        lv_obj_set_style_text_color(value,
                                    disabled ? lv_color_hex(0x8492A7) : lv_color_hex(0xF8FAFC),
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void ui_refresh_home_control_states(lv_ui *ui)
{
    lv_obj_t *label;

    if (ui == NULL) {
        return;
    }

    label = ui_get_button_label(ui->screen_home_supply_mode_btn);
    if (label != NULL) {
        ui_label_set_text_if_changed(label, ui_supply_mode_short_name());
    }
    label = ui_get_button_label(ui->screen_home_load_mode_btn);
    if (label != NULL) {
        ui_label_set_text_if_changed(label, ui_load_mode_short_name());
    }

    ui_refresh_home_metric_disabled(ui->screen_home_supply_voltage_panel,
                                    (!g_supply.output_enabled) && (g_supply.mode != UI_SUPPLY_MODE_CV),
                                    lv_color_hex(0x52C3FF));
    ui_refresh_home_metric_disabled(ui->screen_home_supply_current_panel, false, lv_color_hex(0x74E6B8));
    ui_refresh_home_metric_disabled(ui->screen_home_supply_power_panel, !g_supply.output_enabled,
                                    lv_color_hex(0xB9DD6A));
    ui_refresh_home_metric_disabled(ui->screen_home_load_voltage_panel,
                                    (!g_load.output_enabled) && (g_load.mode != UI_LOAD_MODE_CR),
                                    lv_color_hex(0xF4B057));
    ui_refresh_home_metric_disabled(ui->screen_home_load_current_panel, false, lv_color_hex(0xFF7C70));
    ui_refresh_home_metric_disabled(ui->screen_home_load_power_panel,
                                    (!g_load.output_enabled) && (g_load.mode != UI_LOAD_MODE_CP),
                                    lv_color_hex(0xFFD166));

    ui_set_checked(ui->screen_home_supply_mode_btn, g_home_active_control == CUSTOM_HOME_CONTROL_SUPPLY_MODE);
    ui_set_checked(ui->screen_home_supply_voltage_panel,
                   (g_supply.mode == UI_SUPPLY_MODE_CV) &&
                   (g_home_active_control == CUSTOM_HOME_CONTROL_SUPPLY_VOLTAGE));
    ui_set_checked(ui->screen_home_supply_current_panel, g_home_active_control == CUSTOM_HOME_CONTROL_SUPPLY_CURRENT);
    ui_set_checked(ui->screen_home_supply_power_panel, false);
    ui_set_checked(ui->screen_home_load_mode_btn, g_home_active_control == CUSTOM_HOME_CONTROL_LOAD_MODE);
    ui_set_checked(ui->screen_home_load_voltage_panel,
                   (g_load.mode == UI_LOAD_MODE_CR) && (g_home_active_control == CUSTOM_HOME_CONTROL_LOAD_VOLTAGE));
    ui_set_checked(ui->screen_home_load_current_panel, g_home_active_control == CUSTOM_HOME_CONTROL_LOAD_CURRENT);
    ui_set_checked(ui->screen_home_load_power_panel,
                   (g_load.mode == UI_LOAD_MODE_CP) && (g_home_active_control == CUSTOM_HOME_CONTROL_LOAD_POWER));
    ui_refresh_home_output_button(ui->screen_home_supply_output_btn, g_supply.output_enabled);
    ui_refresh_home_output_button(ui->screen_home_load_output_btn, g_load.output_enabled);
}

static void ui_refresh_wifi_slot_label(lv_obj_t *button, const char *text)
{
    lv_obj_t *label_obj;
    const char *display_text;

    if (button == NULL) {
        return;
    }

    display_text = ((text != NULL) && (text[0] != '\0')) ? text : UI_WIFI_EMPTY_TEXT;
    label_obj = ui_get_button_label(button);
    ui_label_set_text_if_changed(label_obj, display_text);
}

static bool ui_wifi_slot_info(lv_ui *ui, lv_obj_t *slot_button, ui_wifi_slot_source_t *source, const char **ssid)
{
    if ((ui == NULL) || (slot_button == NULL) || (ssid == NULL)) {
        return false;
    }

    *ssid = NULL;
    if (source != NULL) {
        *source = UI_WIFI_SLOT_NONE;
    }

    if (slot_button == ui->screen_wifi_btn_avail_1) {
        *ssid = g_screen_sync_state.scan_wifi[0];
        if (source != NULL) *source = UI_WIFI_SLOT_AVAILABLE;
    } else if (slot_button == ui->screen_wifi_btn_avail_2) {
        *ssid = g_screen_sync_state.scan_wifi[1];
        if (source != NULL) *source = UI_WIFI_SLOT_AVAILABLE;
    } else if (slot_button == ui->screen_wifi_btn_avail_3) {
        *ssid = g_screen_sync_state.scan_wifi[2];
        if (source != NULL) *source = UI_WIFI_SLOT_AVAILABLE;
    } else if (slot_button == ui->screen_wifi_btn_saved_1) {
        *ssid = g_screen_sync_state.saved_wifi[0];
        if (source != NULL) *source = UI_WIFI_SLOT_SAVED;
    } else if (slot_button == ui->screen_wifi_btn_saved_2) {
        *ssid = g_screen_sync_state.saved_wifi[1];
        if (source != NULL) *source = UI_WIFI_SLOT_SAVED;
    }

    return ((*ssid != NULL) && ((*ssid)[0] != '\0'));
}

static void ui_apply_remote_sync(lv_ui *ui, const UiRuntimeSnapshot *state)
{
    bool found;
    uint16_t city_index;

    if ((ui == NULL) || (state == NULL) || (state->ready == 0U)) {
        return;
    }

    g_screen_sync_state = *state;
    g_home_button_mask = state->button_mask;
    ui_copy_clock_from_sync(state);

    city_index = ui_find_city_index_by_name(state->city, &found);
    if (found) {
        g_current_city_index = city_index;
        g_city_group_index = ui_city_group_for_index(city_index);
    }

    ui_refresh_home(ui);
    ui_refresh_wifi(ui);
    ui_refresh_settings(ui);
    ui_refresh_city(ui);
}

static void ui_city_play_click_feedback(void)
{
    if (UI_Buzzer_IsEnabled()) {
        UI_Buzzer_Play(12U);
    }
}

static lv_obj_t *ui_city_create_entry_button(lv_obj_t *parent, const char *text, bool checked)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(button);

    lv_obj_set_width(button, 592);
    lv_obj_set_height(button, 42);
    lv_obj_set_style_radius(button, 16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x111B31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x18243D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_HOR, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x2A3E5E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x2D5E87), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x4E9CD6), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(button, lv_color_hex(0x7BD5FF), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_add_flag(button, LV_OBJ_FLAG_GESTURE_BUBBLE);

    lv_label_set_text(label, text);
    lv_obj_set_width(label, 552);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF7FAFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 16, 0);

    if (checked) {
        lv_obj_add_state(button, LV_STATE_CHECKED);
    }

    return button;
}

static lv_obj_t *ui_city_create_index_button(lv_obj_t *parent, char initial, bool checked)
{
    char text[2];
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(button);

    text[0] = initial;
    text[1] = '\0';

    lv_obj_set_width(button, 38);
    lv_obj_set_height(button, 16);
    lv_obj_set_style_radius(button, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x111B31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x18243D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_HOR, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x2A3E5E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x2D5E87), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x4E9CD6), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(button, lv_color_hex(0x7BD5FF), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_GESTURE_BUBBLE);

    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF7FAFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(label);

    if (checked) {
        lv_obj_add_state(button, LV_STATE_CHECKED);
    }

    return button;
}

static void ui_city_entry_event_handler(lv_event_t *e)
{
    uint16_t city_index = (uint16_t)(uintptr_t)lv_event_get_user_data(e);

    ui_city_play_click_feedback();
    custom_set_city(g_active_ui, city_index);
}

static void ui_city_index_event_handler(lv_event_t *e)
{
    uint8_t group_index = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    lv_indev_t *indev = lv_indev_get_act();

    if (group_index >= UI_CITY_GROUP_COUNT) {
        return;
    }

    ui_city_play_click_feedback();
    g_city_group_index = group_index;
    ui_refresh_city(g_active_ui);

    if (indev != NULL) {
        lv_indev_wait_release(indev);
    }
}

static void ui_city_back_event_handler(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_get_act();

    (void)e;

    if (indev != NULL) {
        lv_indev_wait_release(indev);
    }

    custom_navigate_back(g_active_ui);
}

static void ui_city_rebuild_list(lv_ui *ui)
{
    uint16_t start;
    uint16_t count;
    uint16_t i;

    if ((ui == NULL) || (ui->screen_city_list == NULL) || (g_city_group_index >= UI_CITY_GROUP_COUNT)) {
        return;
    }

    start = g_ui_city_groups[g_city_group_index].start;
    count = g_ui_city_groups[g_city_group_index].count;

    if (count > UI_CITY_ENTRY_BUTTON_COUNT_MAX) {
        count = UI_CITY_ENTRY_BUTTON_COUNT_MAX;
    }

    if ((g_last_city_list_group == g_city_group_index) &&
        (g_city_entry_count == count) &&
        ((count == 0U) || (g_city_entry_buttons[0] != NULL))) {
        for (i = 0U; i < g_city_entry_count; i++) {
            uint16_t city_index = (uint16_t)(start + i);
            ui_set_checked(g_city_entry_buttons[i], city_index == g_current_city_index);
        }
        return;
    }

    g_last_city_list_group = g_city_group_index;
    lv_obj_clean(ui->screen_city_list);
    memset(g_city_entry_buttons, 0, sizeof(g_city_entry_buttons));
    g_city_entry_count = 0U;

    for (i = 0U; i < count; i++) {
        uint16_t city_index = (uint16_t)(start + i);
        lv_obj_t *button = ui_city_create_entry_button(ui->screen_city_list,
                                                       ui_city_name(city_index),
                                                       city_index == g_current_city_index);
        lv_obj_add_event_cb(button, ui_city_entry_event_handler, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)city_index);
        lv_obj_add_event_cb(button, ui_city_back_event_handler, LV_EVENT_LONG_PRESSED, NULL);
        g_city_entry_buttons[g_city_entry_count] = button;
        g_city_entry_count++;
    }
}

static void ui_city_refresh_index_buttons(lv_ui *ui)
{
    uint8_t i;

    if ((ui == NULL) || (ui->screen_city_index_panel == NULL)) {
        return;
    }

    if (g_city_index_buttons[0] == NULL) {
        lv_obj_clean(ui->screen_city_index_panel);

        for (i = 0U; i < UI_CITY_GROUP_COUNT; i++) {
            lv_obj_t *button = ui_city_create_index_button(ui->screen_city_index_panel,
                                                           g_ui_city_groups[i].initial,
                                                           i == g_city_group_index);
            lv_obj_add_event_cb(button, ui_city_index_event_handler, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)i);
            lv_obj_add_event_cb(button, ui_city_back_event_handler, LV_EVENT_LONG_PRESSED, NULL);
            g_city_index_buttons[i] = button;
        }
    }

    for (i = 0U; i < UI_CITY_GROUP_COUNT; i++) {
        ui_set_checked(g_city_index_buttons[i], i == g_city_group_index);
    }
}

static int32_t ui_scale_round(float value, int32_t scale)
{
    float scaled = value * (float)scale;

    if (scaled >= 0.0f) {
        return (int32_t)(scaled + 0.5f);
    }

    return (int32_t)(scaled - 0.5f);
}

static void ui_format_fixed(char *buffer, size_t buffer_size, float value, uint8_t decimals, const char *unit)
{
    int32_t scale = 1;
    int32_t scaled;
    int32_t whole;
    int32_t fraction;
    uint8_t i;

    for (i = 0U; i < decimals; i++) {
        scale *= 10;
    }

    scaled = ui_scale_round(value, scale);
    whole = scaled / scale;
    fraction = scaled % scale;
    if (fraction < 0) {
        fraction = -fraction;
    }

    if (decimals == 0U) {
        snprintf(buffer, buffer_size, "%ld %s", (long)whole, unit);
    } else {
        snprintf(buffer, buffer_size, "%ld.%0*ld %s",
                 (long)whole,
                 (int)decimals,
                 (long)fraction,
                 unit);
    }
}

static void ui_format_pomodoro(char *buffer, size_t buffer_size, uint32_t seconds)
{
    uint32_t minutes = seconds / 60U;
    uint32_t remain_seconds = seconds % 60U;

    snprintf(buffer, buffer_size, "%02lu:%02lu",
             (unsigned long)minutes,
             (unsigned long)remain_seconds);
}

static float ui_clamp_float(float value, float min_value, float max_value)
{
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

static float ui_estimate_load_voltage(void)
{
    return g_load_voltage_v;
}

static float ui_read_supply_actual_voltage(void)
{
    return 0.0f;
}

static float ui_read_supply_actual_current(void)
{
    return 0.0f;
}

static float ui_read_load_actual_voltage(void)
{
    return 0.0f;
}

static float ui_read_load_actual_current(void)
{
    return 0.0f;
}

static float ui_read_load_actual_power(void)
{
    return 0.0f;
}

static float ui_read_load_actual_resistance(void)
{
    return 0.0f;
}

static float ui_display_supply_voltage(void)
{
    return g_supply.output_enabled ? ui_read_supply_actual_voltage() : g_supply.voltage_v;
}

static float ui_display_supply_current(void)
{
    return g_supply.output_enabled ? ui_read_supply_actual_current() : g_supply.current_a;
}

static float ui_display_supply_power(void)
{
    return ui_display_supply_voltage() * ui_display_supply_current();
}

static float ui_display_load_voltage(void)
{
    return g_load.output_enabled ? ui_read_load_actual_voltage() : ui_estimate_load_voltage();
}

static float ui_display_load_current(void)
{
    return g_load.output_enabled ? ui_read_load_actual_current() : g_load.current_a;
}

static float ui_display_load_power(void)
{
    return g_load.output_enabled ? ui_read_load_actual_power() : g_load.power_w;
}

static float ui_display_load_resistance(void)
{
    return g_load.output_enabled ? ui_read_load_actual_resistance() : g_load.resistance_ohm;
}

static void pomodoro_timer_cb(lv_timer_t *timer)
{
    (void)timer;

    if (!g_pomodoro.running) {
        return;
    }

    if (g_pomodoro.remaining_sec > 0U) {
        g_pomodoro.remaining_sec--;
    }

    if (g_pomodoro.remaining_sec == 0U) {
        g_pomodoro.running = false;
        if (g_pomodoro_timer != NULL) {
            lv_timer_pause(g_pomodoro_timer);
        }
    }

    ui_refresh_pomodoro(g_active_ui);
}

static void ui_refresh_home(lv_ui *ui)
{
    char buffer[32];
    const char *display_city;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    bool has_datetime;
    static const char *month_names[] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };

    if (ui == NULL) {
        return;
    }

    display_city = ui_display_city_name();
    has_datetime = (ui_read_display_datetime(&year, &month, &day, &hour, &minute, &second) != 0U);

    if (ui->screen_label_supply_voltage_value != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_supply_voltage(), 2U, "V");
        ui_label_set_text_if_changed(ui->screen_label_supply_voltage_value, buffer);
    }
    if (ui->screen_label_time_value != NULL) {
        if (has_datetime) {
            snprintf(buffer, sizeof(buffer), "%02u:%02u", (unsigned int)hour, (unsigned int)minute);
            ui_label_set_text_if_changed(ui->screen_label_time_value, buffer);
        } else {
            ui_label_set_text_if_changed(ui->screen_label_time_value, "--:--");
        }
    }
    if (ui->screen_label_city_value != NULL) {
        ui_label_set_text_if_changed(ui->screen_label_city_value, display_city);
    }
    if (ui->screen_label_date_value != NULL) {
        if (has_datetime) {
            if ((month >= 1U) && (month <= 12U)) {
                snprintf(buffer, sizeof(buffer), "%s %02u", month_names[month - 1U], (unsigned int)day);
            } else {
                snprintf(buffer, sizeof(buffer), "%04u-%02u-%02u",
                         (unsigned int)year,
                         (unsigned int)month,
                         (unsigned int)day);
            }
            ui_label_set_text_if_changed(ui->screen_label_date_value, buffer);
        } else {
            ui_label_set_text_if_changed(ui->screen_label_date_value, "Apr 02");
        }
    }
    if (ui->screen_label_temp_value != NULL) {
        ui_label_set_text_if_changed(ui->screen_label_temp_value,
                                     ((g_screen_sync_state.ready != 0U))
                                         ? ui_remote_text_or_default(g_screen_sync_state.temperature, "26 C")
                                         : "26 C");
    }
    if (ui->screen_label_weather_value != NULL) {
        ui_label_set_text_if_changed(ui->screen_label_weather_value,
                                     ((g_screen_sync_state.ready != 0U))
                                         ? ui_remote_text_or_default(g_screen_sync_state.climate, "Sunny")
                                         : "Sunny");
    }
    if (ui->screen_label_uv_value != NULL) {
        ui_label_set_text_if_changed(ui->screen_label_uv_value,
                                     ((g_screen_sync_state.ready != 0U))
                                         ? ui_remote_text_or_default(g_screen_sync_state.uv, "Low")
                                         : "Low");
    }
    if (ui->screen_label_wear_value != NULL) {
        ui_label_set_text_if_changed(ui->screen_label_wear_value,
                                     ((g_screen_sync_state.ready != 0U))
                                         ? ui_remote_text_or_default(g_screen_sync_state.dressing, "Light coat")
                                         : "Light coat");
    }
    if (ui->screen_label_supply_current_value != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_supply_current(), 2U, "A");
        ui_label_set_text_if_changed(ui->screen_label_supply_current_value, buffer);
    }
    if (ui->screen_label_supply_power_value != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_supply_power(), 1U, "W");
        ui_label_set_text_if_changed(ui->screen_label_supply_power_value, buffer);
    }
    if (ui->screen_label_load_primary_title != NULL) {
        ui_label_set_text_if_changed(ui->screen_label_load_primary_title,
                                     (g_load.mode == UI_LOAD_MODE_CR) ? "Load Resistance" : "Load Voltage");
    }
    if (ui->screen_label_load_voltage_value != NULL) {
        if (g_load.mode == UI_LOAD_MODE_CR) {
            ui_format_fixed(buffer, sizeof(buffer), ui_display_load_resistance(), 1U, "Ohm");
        } else {
            ui_format_fixed(buffer, sizeof(buffer), ui_display_load_voltage(), 2U, "V");
        }
        ui_label_set_text_if_changed(ui->screen_label_load_voltage_value, buffer);
    }
    if (ui->screen_label_load_current_value != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_load_current(), 2U, "A");
        ui_label_set_text_if_changed(ui->screen_label_load_current_value, buffer);
    }
    if (ui->screen_label_load_power_value != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_load_power(), 1U, "W");
        ui_label_set_text_if_changed(ui->screen_label_load_power_value, buffer);
    }
    ui_set_checked(ui->screen_btn_no_off_1, (g_home_button_mask & UI_RUNTIME_BUTTON_1_MASK) != 0U);
    ui_set_checked(ui->screen_btn_no_off_2, (g_home_button_mask & UI_RUNTIME_BUTTON_2_MASK) != 0U);
    ui_set_checked(ui->screen_btn_no_off_3, (g_home_button_mask & UI_RUNTIME_BUTTON_3_MASK) != 0U);
    ui_set_checked(ui->screen_btn_no_off_4, (g_home_button_mask & UI_RUNTIME_BUTTON_4_MASK) != 0U);
    ui_set_checked(ui->screen_btn_voltage_24v, (g_home_voltage_button_mask & UI_HOME_VOLTAGE_BUTTON_1_MASK) != 0U);
    ui_set_checked(ui->screen_btn_voltage_12v, (g_home_voltage_button_mask & UI_HOME_VOLTAGE_BUTTON_2_MASK) != 0U);
    ui_set_checked(ui->screen_btn_voltage_5v, (g_home_voltage_button_mask & UI_HOME_VOLTAGE_BUTTON_3_MASK) != 0U);
    ui_set_checked(ui->screen_btn_voltage_3v3, (g_home_voltage_button_mask & UI_HOME_VOLTAGE_BUTTON_4_MASK) != 0U);
    ui_refresh_home_control_states(ui);
}

static void ui_refresh_supply(lv_ui *ui)
{
    char buffer[32];
    bool voltage_enabled;
    bool current_enabled;

    if (ui == NULL) {
        return;
    }

    if (ui->screen_supply_value_voltage != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_supply_voltage(), 2U, "V");
        ui_label_set_text_if_changed(ui->screen_supply_value_voltage, buffer);
    }
    if (ui->screen_supply_value_current != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_supply_current(), 2U, "A");
        ui_label_set_text_if_changed(ui->screen_supply_value_current, buffer);
    }
    if (ui->screen_supply_status_mode != NULL) {
        ui_label_set_text_if_changed(ui->screen_supply_status_mode,
                                     (g_supply.mode == UI_SUPPLY_MODE_CV) ? "Mode: Constant Voltage" : "Mode: Constant Current");
    }
    if (ui->screen_supply_status_output != NULL) {
        ui_label_set_text_if_changed(ui->screen_supply_status_output,
                                     g_supply.output_enabled ? "Output: Running" : "Output: Stopped");
        lv_obj_set_style_text_color(ui->screen_supply_status_output,
                                    g_supply.output_enabled ? lv_color_hex(0x79E7B2) : lv_color_hex(0xFF8A8A),
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    ui_set_checked(ui->screen_supply_mode_cv, g_supply.mode == UI_SUPPLY_MODE_CV);
    ui_set_checked(ui->screen_supply_mode_cc, g_supply.mode == UI_SUPPLY_MODE_CC);

    voltage_enabled = (g_supply.mode == UI_SUPPLY_MODE_CV);
    current_enabled = (g_supply.mode == UI_SUPPLY_MODE_CC);
    ui_set_enabled_recursive(lv_obj_get_parent(ui->screen_supply_value_voltage), voltage_enabled);
    ui_set_enabled_recursive(ui->screen_supply_btn_v_minus, voltage_enabled);
    ui_set_enabled_recursive(ui->screen_supply_btn_v_plus, voltage_enabled);
    ui_set_enabled_recursive(lv_obj_get_parent(ui->screen_supply_value_current), current_enabled);
    ui_set_enabled_recursive(ui->screen_supply_btn_i_minus, current_enabled);
    ui_set_enabled_recursive(ui->screen_supply_btn_i_plus, current_enabled);
    if (g_last_supply_focus_mode != (uint8_t)g_supply.mode) {
        g_last_supply_focus_mode = (uint8_t)g_supply.mode;
        ui_refresh_encoder_targets_if_active(ui, ui->screen_supply);
    }
}

static void ui_refresh_load(lv_ui *ui)
{
    char buffer[32];
    bool current_enabled;
    bool power_enabled;
    bool resistance_enabled;

    if (ui == NULL) {
        return;
    }

    if (ui->screen_load_value_current != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_load_current(), 2U, "A");
        ui_label_set_text_if_changed(ui->screen_load_value_current, buffer);
    }
    if (ui->screen_load_value_power != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_load_power(), 1U, "W");
        ui_label_set_text_if_changed(ui->screen_load_value_power, buffer);
    }
    if (ui->screen_load_value_resistance != NULL) {
        ui_format_fixed(buffer, sizeof(buffer), ui_display_load_resistance(), 1U, "\xCE\xA9");
        ui_label_set_text_if_changed(ui->screen_load_value_resistance, buffer);
    }
    if (ui->screen_load_status_mode != NULL) {
        if (g_load.mode == UI_LOAD_MODE_CC) {
            ui_label_set_text_if_changed(ui->screen_load_status_mode, "Mode: Constant Current");
        } else if (g_load.mode == UI_LOAD_MODE_CP) {
            ui_label_set_text_if_changed(ui->screen_load_status_mode, "Mode: Constant Power");
        } else {
            ui_label_set_text_if_changed(ui->screen_load_status_mode, "Mode: Constant Resistance");
        }
    }
    if (ui->screen_load_status_output != NULL) {
        ui_label_set_text_if_changed(ui->screen_load_status_output,
                                     g_load.output_enabled ? "Output: Running" : "Output: Stopped");
        lv_obj_set_style_text_color(ui->screen_load_status_output,
                                    g_load.output_enabled ? lv_color_hex(0x79E7B2) : lv_color_hex(0xFF8A8A),
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    ui_set_checked(ui->screen_load_mode_cc, g_load.mode == UI_LOAD_MODE_CC);
    ui_set_checked(ui->screen_load_mode_cp, g_load.mode == UI_LOAD_MODE_CP);
    ui_set_checked(ui->screen_load_mode_cr, g_load.mode == UI_LOAD_MODE_CR);

    current_enabled = true;
    power_enabled = (g_load.mode == UI_LOAD_MODE_CP);
    resistance_enabled = (g_load.mode == UI_LOAD_MODE_CR);

    ui_set_enabled_recursive(lv_obj_get_parent(ui->screen_load_value_current), current_enabled);
    ui_set_enabled_recursive(ui->screen_load_btn_i_minus, current_enabled);
    ui_set_enabled_recursive(ui->screen_load_btn_i_plus, current_enabled);

    ui_set_enabled_recursive(lv_obj_get_parent(ui->screen_load_value_power), power_enabled);
    ui_set_enabled_recursive(ui->screen_load_btn_p_minus, power_enabled);
    ui_set_enabled_recursive(ui->screen_load_btn_p_plus, power_enabled);

    ui_set_enabled_recursive(lv_obj_get_parent(ui->screen_load_value_resistance), resistance_enabled);
    ui_set_enabled_recursive(ui->screen_load_btn_r_minus, resistance_enabled);
    ui_set_enabled_recursive(ui->screen_load_btn_r_plus, resistance_enabled);
    if (g_last_load_focus_mode != (uint8_t)g_load.mode) {
        g_last_load_focus_mode = (uint8_t)g_load.mode;
        ui_refresh_encoder_targets_if_active(ui, ui->screen_load);
    }
}

static void ui_refresh_wifi(lv_ui *ui)
{
    char buffer[192];
    const char *saved_0 = "";
    const char *saved_1 = "";
    const char *scan_0 = "";
    const char *scan_1 = "";
    const char *scan_2 = "";

    if ((ui == NULL) || (ui->screen_wifi_status_label == NULL)) {
        return;
    }

    if (g_screen_sync_state.saved_count > 0U) {
        saved_0 = g_screen_sync_state.saved_wifi[0];
    }
    if (g_screen_sync_state.saved_count > 1U) {
        saved_1 = g_screen_sync_state.saved_wifi[1];
    }
    if (g_screen_sync_state.scan_count > 0U) {
        scan_0 = g_screen_sync_state.scan_wifi[0];
    }
    if (g_screen_sync_state.scan_count > 1U) {
        scan_1 = g_screen_sync_state.scan_wifi[1];
    }
    if (g_screen_sync_state.scan_count > 2U) {
        scan_2 = g_screen_sync_state.scan_wifi[2];
    }

    ui_refresh_wifi_slot_label(ui->screen_wifi_btn_saved_1, saved_0);
    ui_refresh_wifi_slot_label(ui->screen_wifi_btn_saved_2, saved_1);
    ui_refresh_wifi_slot_label(ui->screen_wifi_btn_avail_1, scan_0);
    ui_refresh_wifi_slot_label(ui->screen_wifi_btn_avail_2, scan_1);
    ui_refresh_wifi_slot_label(ui->screen_wifi_btn_avail_3, scan_2);

    if ((ui->screen_wifi_dialog != NULL) && !lv_obj_has_flag(ui->screen_wifi_dialog, LV_OBJ_FLAG_HIDDEN)) {
        snprintf(buffer,
                 sizeof(buffer),
                 "Enter password for %s.",
                 (g_wifi_selected_ssid[0] != '\0') ? g_wifi_selected_ssid : "selected network");
        ui_label_set_text_if_changed(ui->screen_wifi_status_label, buffer);
    } else {
        const char *wifi_state = (g_screen_sync_state.ready == 0U) ? "Loading local snapshot"
                              : ((g_screen_sync_state.wifi_connected != 0U) ? "Connected" : "Disconnected");
        const char *wifi_name = ((g_screen_sync_state.ready != 0U) && (g_screen_sync_state.wifi_ssid[0] != '\0'))
                                    ? g_screen_sync_state.wifi_ssid
                                    : "-";
        const char *web_entry = ((g_screen_sync_state.ready != 0U) && (g_screen_sync_state.web_mdns[0] != '\0'))
                                    ? g_screen_sync_state.web_mdns
                                    : (((g_screen_sync_state.ready != 0U) && (g_screen_sync_state.web_url[0] != '\0'))
                                           ? g_screen_sync_state.web_url
                                           : "-");
        snprintf(buffer,
                 sizeof(buffer),
                 "WiFi: %s (%s) | Web: %s",
                 wifi_state,
                 wifi_name,
                 web_entry);
        ui_label_set_text_if_changed(ui->screen_wifi_status_label, buffer);
    }
}

static void ui_refresh_pomodoro(lv_ui *ui)
{
    char buffer[16];

    if (ui == NULL) {
        return;
    }

    if (ui->screen_pomodoro_value_time != NULL) {
        ui_format_pomodoro(buffer, sizeof(buffer), g_pomodoro.remaining_sec);
        ui_label_set_text_if_changed(ui->screen_pomodoro_value_time, buffer);
    }

    if (ui->screen_pomodoro_status != NULL) {
        if (g_pomodoro.running) {
            ui_label_set_text_if_changed(ui->screen_pomodoro_status, "Focus timer is running");
        } else if (g_pomodoro.remaining_sec == 0U) {
            ui_label_set_text_if_changed(ui->screen_pomodoro_status, "This round is finished. Press Start to begin again.");
        } else if (g_pomodoro.remaining_sec == g_pomodoro.duration_sec) {
            ui_label_set_text_if_changed(ui->screen_pomodoro_status, "Ready for the next focus session");
        } else {
            ui_label_set_text_if_changed(ui->screen_pomodoro_status, "Paused. Resume when you are ready.");
        }
    }

    if (ui->screen_pomodoro_btn_start_label != NULL) {
        if (g_pomodoro.running) {
            ui_label_set_text_if_changed(ui->screen_pomodoro_btn_start_label, "Pause");
        } else if (g_pomodoro.remaining_sec == g_pomodoro.duration_sec) {
            ui_label_set_text_if_changed(ui->screen_pomodoro_btn_start_label, "Start");
        } else {
            ui_label_set_text_if_changed(ui->screen_pomodoro_btn_start_label, "Resume");
        }
    }

    ui_set_checked(ui->screen_pomodoro_btn_15, g_pomodoro.duration_sec == 900U);
    ui_set_checked(ui->screen_pomodoro_btn_25, g_pomodoro.duration_sec == 1500U);
    ui_set_checked(ui->screen_pomodoro_btn_50, g_pomodoro.duration_sec == 3000U);
}

static void ui_refresh_settings(lv_ui *ui)
{
    if ((ui == NULL) || (ui->screen_settings_label_city == NULL)) {
        return;
    }

    ui_label_set_text_if_changed(ui->screen_settings_label_city, ui_display_city_name());
}

static void ui_refresh_city(lv_ui *ui)
{
    char buffer[72];

    if (ui == NULL) {
        return;
    }

    if (ui->screen_city_label_current != NULL) {
        snprintf(buffer, sizeof(buffer), "Current City: %s", ui_display_city_name());
        ui_label_set_text_if_changed(ui->screen_city_label_current, buffer);
    }

    ui_city_refresh_index_buttons(ui);
    ui_city_rebuild_list(ui);
    ui_refresh_encoder_targets_if_active(ui, ui->screen_city);
}

void custom_init(lv_ui *ui)
{
    g_active_ui = ui;
    g_nav_depth = 0U;
    g_wifi_selected_slot = NULL;
    g_wifi_selected_source = UI_WIFI_SLOT_NONE;
    g_wifi_selected_ssid[0] = '\0';
    g_menu_last_focus = NULL;
    g_current_city_index = UI_CITY_DEFAULT_INDEX;
    g_city_group_index = ui_city_group_for_index(g_current_city_index);
    memset(&g_screen_sync_state, 0, sizeof(g_screen_sync_state));
    memset(&g_clock_state, 0, sizeof(g_clock_state));
    memset(g_city_index_buttons, 0, sizeof(g_city_index_buttons));
    memset(g_city_entry_buttons, 0, sizeof(g_city_entry_buttons));
    g_city_entry_count = 0U;
    g_last_city_list_group = 0xFFU;
    g_last_supply_focus_mode = 0xFFU;
    g_last_load_focus_mode = 0xFFU;
    g_last_sync_sequence = 0U;
    g_last_clock_render_second = 0xFFFFFFFFUL;
    g_home_button_mask = 0U;
    g_home_voltage_button_mask = 0U;
    g_home_active_control = 0U;
    ui_sync_load_derived_from_voltage();

    UiRuntimeData_GetSnapshot(&g_screen_sync_state);
    g_home_button_mask = g_screen_sync_state.button_mask;
    ui_copy_clock_from_sync(&g_screen_sync_state);

    if (g_pomodoro_timer == NULL) {
        g_pomodoro_timer = lv_timer_create(pomodoro_timer_cb, 1000U, NULL);
    }

    if (g_pomodoro_timer != NULL) {
        lv_timer_pause(g_pomodoro_timer);
    }

    ui_home_ai_glow_init(ui);
    ui_home_ai_glow_stop();

    ui_push_supply_state();
    ui_push_load_state();
    UiRuntimeData_SetButtonMask(g_home_button_mask);
}

void custom_sync_ui(lv_ui *ui)
{
    ui_refresh_home(ui);
    ui_refresh_supply(ui);
    ui_refresh_load(ui);
    ui_refresh_wifi(ui);
    ui_refresh_pomodoro(ui);
    ui_refresh_settings(ui);
    ui_refresh_city(ui);

    if ((ui != NULL) && (ui->screen_settings_switch_beep != NULL)) {
        ui_set_checked(ui->screen_settings_switch_beep, UI_Buzzer_IsEnabled());
    }

    if ((g_screen_sync_state.ready != 0U) && (ui != NULL)) {
        ui_apply_remote_sync(ui, &g_screen_sync_state);
    }
}

void custom_on_screen_loaded(lv_ui *ui, lv_obj_t *screen)
{
    lv_group_t *group;
    lv_obj_t *focus_obj = NULL;
    lv_obj_t *previous_focus;

    if ((ui == NULL) || (screen == NULL)) {
        return;
    }

    g_active_ui = ui;
    group = lv_port_encoder_group();

    if (group == NULL) {
        return;
    }

    previous_focus = lv_group_get_focused(group);
    lv_group_remove_all_objs(group);
    lv_group_set_editing(group, false);
    if (screen != ui->screen) {
        g_home_active_control = 0U;
        ui_home_ai_glow_stop();
    }

    if (screen == ui->screen) {
        ui_refresh_home(ui);
        add_encoder_target(group, ui->screen_home_encoder_target);
        focus_obj = ui->screen_home_encoder_target;
    } else if (screen == ui->screen_menu) {
        add_encoder_target(group, ui->screen_menu_btn_supply);
        add_encoder_target(group, ui->screen_menu_btn_load);
        add_encoder_target(group, ui->screen_menu_btn_pomodoro);
        add_encoder_target(group, ui->screen_menu_btn_wifi);
        add_encoder_target(group, ui->screen_menu_btn_settings);
        focus_obj = g_menu_last_focus;
        if (focus_obj == NULL) {
            focus_obj = ui->screen_menu_btn_supply;
        }
    } else if (screen == ui->screen_supply) {
        add_encoder_target(group, ui->screen_supply_mode_cv);
        add_encoder_target(group, ui->screen_supply_mode_cc);
        if (g_supply.mode == UI_SUPPLY_MODE_CV) {
            add_encoder_target(group, ui->screen_supply_btn_v_minus);
            add_encoder_target(group, ui->screen_supply_btn_v_plus);
        } else {
            add_encoder_target(group, ui->screen_supply_btn_i_minus);
            add_encoder_target(group, ui->screen_supply_btn_i_plus);
        }
        add_encoder_target(group, ui->screen_supply_btn_start);
        add_encoder_target(group, ui->screen_supply_btn_stop);
        focus_obj = (g_supply.mode == UI_SUPPLY_MODE_CC) ? ui->screen_supply_mode_cc : ui->screen_supply_mode_cv;
        if (ui_supply_focus_is_valid(ui, previous_focus)) {
            focus_obj = previous_focus;
        }
    } else if (screen == ui->screen_load) {
        add_encoder_target(group, ui->screen_load_mode_cc);
        add_encoder_target(group, ui->screen_load_mode_cp);
        add_encoder_target(group, ui->screen_load_mode_cr);
        add_encoder_target(group, ui->screen_load_btn_i_minus);
        add_encoder_target(group, ui->screen_load_btn_i_plus);
        if (g_load.mode == UI_LOAD_MODE_CP) {
            add_encoder_target(group, ui->screen_load_btn_p_minus);
            add_encoder_target(group, ui->screen_load_btn_p_plus);
        } else if (g_load.mode == UI_LOAD_MODE_CR) {
            add_encoder_target(group, ui->screen_load_btn_r_minus);
            add_encoder_target(group, ui->screen_load_btn_r_plus);
        }
        add_encoder_target(group, ui->screen_load_btn_start);
        add_encoder_target(group, ui->screen_load_btn_stop);
        if (g_load.mode == UI_LOAD_MODE_CC) {
            focus_obj = ui->screen_load_mode_cc;
        } else if (g_load.mode == UI_LOAD_MODE_CP) {
            focus_obj = ui->screen_load_mode_cp;
        } else {
            focus_obj = ui->screen_load_mode_cr;
        }
        if (ui_load_focus_is_valid(ui, previous_focus)) {
            focus_obj = previous_focus;
        }
    } else if (screen == ui->screen_wifi) {
        if ((ui->screen_wifi_dialog != NULL) && !lv_obj_has_flag(ui->screen_wifi_dialog, LV_OBJ_FLAG_HIDDEN)) {
            add_encoder_target(group, ui->screen_wifi_btn_save);
            add_encoder_target(group, ui->screen_wifi_btn_cancel);
            focus_obj = ui->screen_wifi_btn_save;
        } else {
            add_encoder_target(group, ui->screen_wifi_btn_refresh);
            add_encoder_target(group, ui->screen_wifi_btn_avail_1);
            add_encoder_target(group, ui->screen_wifi_btn_avail_2);
            add_encoder_target(group, ui->screen_wifi_btn_avail_3);
            add_encoder_target(group, ui->screen_wifi_btn_saved_1);
            add_encoder_target(group, ui->screen_wifi_btn_saved_2);
            focus_obj = ui->screen_wifi_btn_refresh;
        }
    } else if (screen == ui->screen_pomodoro) {
        add_encoder_target(group, ui->screen_pomodoro_btn_15);
        add_encoder_target(group, ui->screen_pomodoro_btn_25);
        add_encoder_target(group, ui->screen_pomodoro_btn_50);
        add_encoder_target(group, ui->screen_pomodoro_btn_start);
        add_encoder_target(group, ui->screen_pomodoro_btn_reset);
        focus_obj = ui->screen_pomodoro_btn_25;
    } else if (screen == ui->screen_settings) {
        add_encoder_target(group, ui->screen_settings_switch_beep);
        add_encoder_target(group, ui->screen_settings_btn_calibrate);
        add_encoder_target(group, ui->screen_settings_btn_about);
        focus_obj = ui->screen_settings_btn_calibrate;
    } else if (screen == ui->screen_city) {
        uint8_t i;

        for (i = 0U; i < UI_CITY_GROUP_COUNT; i++) {
            add_encoder_target(group, g_city_index_buttons[i]);
        }
        for (i = 0U; i < g_city_entry_count; i++) {
            add_encoder_target(group, g_city_entry_buttons[i]);
            if ((g_ui_city_groups[g_city_group_index].start + i) == g_current_city_index) {
                focus_obj = g_city_entry_buttons[i];
            }
        }
        if ((focus_obj == NULL) && (g_city_entry_count > 0U)) {
            focus_obj = g_city_entry_buttons[0];
        }
    } else if (screen == ui->screen_contact) {
        add_encoder_target(group, ui->screen_contact_btn_email);
        focus_obj = ui->screen_contact_btn_email;
    }

    if (focus_obj != NULL) {
        lv_group_focus_obj(focus_obj);
    }
}

void custom_show_directory(lv_ui *ui)
{
    if ((ui == NULL) || (ui->screen_menu == NULL)) {
        return;
    }

    ui_open_screen(ui, ui->screen_menu);
}

void custom_open_supply(lv_ui *ui)
{
    if ((ui != NULL) && (ui->screen_supply != NULL)) {
        ui_open_screen(ui, ui->screen_supply);
    }
}

void custom_open_load(lv_ui *ui)
{
    if ((ui != NULL) && (ui->screen_load != NULL)) {
        ui_open_screen(ui, ui->screen_load);
    }
}

void custom_open_wifi(lv_ui *ui)
{
    if ((ui != NULL) && (ui->screen_wifi != NULL)) {
        ui_open_screen(ui, ui->screen_wifi);
    }
}

void custom_open_pomodoro(lv_ui *ui)
{
    if ((ui != NULL) && (ui->screen_pomodoro != NULL)) {
        ui_open_screen(ui, ui->screen_pomodoro);
    }
}

void custom_open_settings(lv_ui *ui)
{
    if ((ui != NULL) && (ui->screen_settings != NULL)) {
        ui_open_screen(ui, ui->screen_settings);
    }
}

void custom_open_city(lv_ui *ui)
{
    if ((ui != NULL) && (ui->screen_city != NULL)) {
        g_city_group_index = ui_city_group_for_index(g_current_city_index);
        ui_refresh_city(ui);
        ui_open_screen(ui, ui->screen_city);
    }
}

void custom_open_contact(lv_ui *ui)
{
    if ((ui != NULL) && (ui->screen_contact != NULL)) {
        ui_open_screen(ui, ui->screen_contact);
    }
}

void custom_navigate_back(lv_ui *ui)
{
    lv_obj_t *target_screen;

    if (ui == NULL) {
        ui = g_active_ui;
    }

    if (ui == NULL) {
        return;
    }

    if ((lv_scr_act() == ui->screen_wifi) &&
        (ui->screen_wifi_dialog != NULL) &&
        !lv_obj_has_flag(ui->screen_wifi_dialog, LV_OBJ_FLAG_HIDDEN)) {
        custom_wifi_close_editor(ui);
        return;
    }

    target_screen = ui_pop_previous_screen();
    if (target_screen == NULL) {
        target_screen = ui->screen;
    }

    if ((target_screen == NULL) || (target_screen == lv_scr_act())) {
        return;
    }

    ui_load_screen_fast(target_screen, false);
    custom_on_screen_loaded(ui, target_screen);
}

void custom_supply_set_mode(lv_ui *ui, bool constant_voltage)
{
    g_supply.mode = constant_voltage ? UI_SUPPLY_MODE_CV : UI_SUPPLY_MODE_CC;
    ui_refresh_supply(ui);
    ui_refresh_home(ui);
    ui_push_supply_state();
}

void custom_supply_adjust_voltage(lv_ui *ui, int direction)
{
    g_supply.voltage_v = ui_clamp_float(g_supply.voltage_v + (0.10f * (float)direction), 0.00f, 30.00f);
    ui_refresh_supply(ui);
    ui_refresh_home(ui);
    ui_push_supply_state();
}

void custom_supply_adjust_current(lv_ui *ui, int direction)
{
    g_supply.current_a = ui_clamp_float(g_supply.current_a + (0.05f * (float)direction), 0.00f, 5.00f);
    ui_refresh_supply(ui);
    ui_refresh_home(ui);
    ui_push_supply_state();
}

void custom_supply_output_set(lv_ui *ui, bool enabled)
{
    g_supply.output_enabled = enabled;
    ui_refresh_supply(ui);
    ui_refresh_home(ui);
    ui_push_supply_state();
}

void custom_load_set_mode(lv_ui *ui, uint8_t mode)
{
    if (mode <= (uint8_t)UI_LOAD_MODE_CR) {
        g_load.mode = (ui_load_mode_t)mode;
    }

    ui_refresh_load(ui);
    ui_refresh_home(ui);
    ui_push_load_state();
}

void custom_load_adjust_current(lv_ui *ui, int direction)
{
    g_load.current_a = ui_clamp_float(g_load.current_a + (0.05f * (float)direction), 0.00f, 10.00f);
    ui_sync_load_after_current_change();
    ui_refresh_load(ui);
    ui_refresh_home(ui);
    ui_push_load_state();
}

void custom_load_adjust_power(lv_ui *ui, int direction)
{
    if (g_load.mode != UI_LOAD_MODE_CP) {
        return;
    }

    g_load.power_w = ui_clamp_float(g_load.power_w + (1.0f * (float)direction), 0.0f, 150.0f);
    ui_sync_load_after_power_change();
    ui_refresh_load(ui);
    ui_refresh_home(ui);
    ui_push_load_state();
}

void custom_load_adjust_resistance(lv_ui *ui, int direction)
{
    if (g_load.mode != UI_LOAD_MODE_CR) {
        return;
    }

    g_load.resistance_ohm = ui_clamp_float(g_load.resistance_ohm + (0.5f * (float)direction), 0.5f, 300.0f);
    ui_sync_load_after_resistance_change();
    ui_refresh_load(ui);
    ui_refresh_home(ui);
    ui_push_load_state();
}

void custom_load_output_set(lv_ui *ui, bool enabled)
{
    g_load.output_enabled = enabled;
    ui_refresh_load(ui);
    ui_refresh_home(ui);
    ui_push_load_state();
}

void custom_wifi_refresh(lv_ui *ui)
{
    if ((ui != NULL) && (ui->screen_wifi_status_label != NULL)) {
        ui_label_set_text_if_changed(ui->screen_wifi_status_label, "Refreshing local WiFi snapshot...");
    }

    UiRuntimeData_RequestWiFiScan();
}

void custom_wifi_open_editor(lv_ui *ui, lv_obj_t *slot_button)
{
    char title[128];
    const char *ssid;

    if ((ui == NULL) || (slot_button == NULL)) {
        return;
    }

    if (!ui_wifi_slot_info(ui, slot_button, &g_wifi_selected_source, &ssid)) {
        if (ui->screen_wifi_status_label != NULL) {
            ui_label_set_text_if_changed(ui->screen_wifi_status_label, "This slot is empty.");
        }
        return;
    }

    g_wifi_selected_slot = slot_button;
    UiRuntimeData_CopyText(g_wifi_selected_ssid, sizeof(g_wifi_selected_ssid), ssid);

    if (g_wifi_selected_source == UI_WIFI_SLOT_SAVED) {
        UiRuntimeData_RequestWiFiSelect(g_wifi_selected_ssid);
        if (ui->screen_wifi_status_label != NULL) {
            snprintf(title, sizeof(title), "Connecting to saved network: %s", g_wifi_selected_ssid);
            ui_label_set_text_if_changed(ui->screen_wifi_status_label, title);
        }
        g_wifi_selected_slot = NULL;
        g_wifi_selected_source = UI_WIFI_SLOT_NONE;
        g_wifi_selected_ssid[0] = '\0';
        return;
    }

    if ((ui->screen_wifi_dialog == NULL) ||
        (ui->screen_wifi_textarea == NULL) ||
        (ui->screen_wifi_keyboard == NULL)) {
        return;
    }

    lv_textarea_set_text(ui->screen_wifi_textarea, "");
    if (ui->screen_wifi_dialog_title != NULL) {
        snprintf(title, sizeof(title), "Password for %s", g_wifi_selected_ssid);
        ui_label_set_text_if_changed(ui->screen_wifi_dialog_title, title);
    }

    lv_keyboard_set_textarea(ui->screen_wifi_keyboard, ui->screen_wifi_textarea);
    lv_obj_clear_flag(ui->screen_wifi_dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui->screen_wifi_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(ui->screen_wifi_dialog);
    lv_obj_move_foreground(ui->screen_wifi_keyboard);
    ui_refresh_wifi(ui);
    custom_on_screen_loaded(ui, ui->screen_wifi);
}

void custom_wifi_save_editor(lv_ui *ui)
{
    char status[128];
    const char *password;
    bool has_status = false;

    if ((ui == NULL) || (g_wifi_selected_slot == NULL) || (ui->screen_wifi_textarea == NULL)) {
        custom_wifi_close_editor(ui);
        return;
    }

    password = lv_textarea_get_text(ui->screen_wifi_textarea);
    if ((g_wifi_selected_source == UI_WIFI_SLOT_AVAILABLE) && (g_wifi_selected_ssid[0] != '\0')) {
        UiRuntimeData_RequestWiFiConnect(g_wifi_selected_ssid, password);
        snprintf(status, sizeof(status), "Connecting to %s...", g_wifi_selected_ssid);
        has_status = true;
    }

    custom_wifi_close_editor(ui);
    if (has_status && (ui->screen_wifi_status_label != NULL)) {
        ui_label_set_text_if_changed(ui->screen_wifi_status_label, status);
    }
}

void custom_wifi_close_editor(lv_ui *ui)
{
    if (ui == NULL) {
        return;
    }

    if (ui->screen_wifi_dialog != NULL) {
        lv_obj_add_flag(ui->screen_wifi_dialog, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui->screen_wifi_keyboard != NULL) {
        lv_obj_add_flag(ui->screen_wifi_keyboard, LV_OBJ_FLAG_HIDDEN);
    }

    g_wifi_selected_slot = NULL;
    g_wifi_selected_source = UI_WIFI_SLOT_NONE;
    g_wifi_selected_ssid[0] = '\0';
    ui_refresh_wifi(ui);
    custom_on_screen_loaded(ui, ui->screen_wifi);
}

void custom_pomodoro_set_preset(lv_ui *ui, uint16_t minutes)
{
    g_pomodoro.duration_sec = (uint32_t)minutes * 60U;
    g_pomodoro.remaining_sec = g_pomodoro.duration_sec;
    g_pomodoro.running = false;

    if (g_pomodoro_timer != NULL) {
        lv_timer_pause(g_pomodoro_timer);
    }

    ui_refresh_pomodoro(ui);
}

void custom_pomodoro_toggle(lv_ui *ui)
{
    if (g_pomodoro.remaining_sec == 0U) {
        g_pomodoro.remaining_sec = g_pomodoro.duration_sec;
    }

    g_pomodoro.running = !g_pomodoro.running;

    if (g_pomodoro_timer != NULL) {
        if (g_pomodoro.running) {
            lv_timer_resume(g_pomodoro_timer);
        } else {
            lv_timer_pause(g_pomodoro_timer);
        }
    }

    ui_refresh_pomodoro(ui);
}

void custom_pomodoro_reset(lv_ui *ui)
{
    g_pomodoro.running = false;
    g_pomodoro.remaining_sec = g_pomodoro.duration_sec;

    if (g_pomodoro_timer != NULL) {
        lv_timer_pause(g_pomodoro_timer);
    }

    ui_refresh_pomodoro(ui);
}

void custom_settings_set_key_feedback(lv_ui *ui, bool enabled)
{
    UI_Buzzer_SetEnabled(enabled);

    if ((ui != NULL) && (ui->screen_settings_switch_beep != NULL)) {
        ui_set_checked(ui->screen_settings_switch_beep, enabled);
    }
}

void custom_set_city(lv_ui *ui, uint16_t city_index)
{
    if (city_index >= UI_CITY_CATALOG_COUNT) {
        return;
    }

    g_current_city_index = city_index;
    g_city_group_index = ui_city_group_for_index(city_index);
    UiRuntimeData_CopyText(g_screen_sync_state.city, sizeof(g_screen_sync_state.city), ui_city_name(city_index));
    ui_refresh_home(ui);
    ui_refresh_settings(ui);
    ui_refresh_city(ui);
    UiRuntimeData_SetCity(ui_city_name(city_index));
}

void custom_home_toggle_button(lv_ui *ui, uint8_t button_index)
{
    uint8_t bit = 0U;
    bool enabled;

    if (button_index == 1U) {
        bit = UI_RUNTIME_BUTTON_1_MASK;
    } else if (button_index == 2U) {
        bit = UI_RUNTIME_BUTTON_2_MASK;
    } else if (button_index == 3U) {
        bit = UI_RUNTIME_BUTTON_3_MASK;
    } else if (button_index == 4U) {
        bit = UI_RUNTIME_BUTTON_4_MASK;
    } else {
        return;
    }

    g_home_button_mask ^= bit;
    enabled = (g_home_button_mask & bit) != 0U;
    ui_refresh_home(ui);
    UiRuntimeData_ReportButtonEvent(button_index, enabled);
    UiRuntimeData_SetButtonMask(g_home_button_mask);
}

void custom_home_toggle_voltage_button(lv_ui *ui, uint8_t button_index)
{
    uint8_t bit = 0U;

    if (button_index == 1U) {
        bit = UI_HOME_VOLTAGE_BUTTON_1_MASK;
    } else if (button_index == 2U) {
        bit = UI_HOME_VOLTAGE_BUTTON_2_MASK;
    } else if (button_index == 3U) {
        bit = UI_HOME_VOLTAGE_BUTTON_3_MASK;
    } else if (button_index == 4U) {
        bit = UI_HOME_VOLTAGE_BUTTON_4_MASK;
    } else {
        return;
    }

    g_home_voltage_button_mask ^= bit;
    ui_refresh_home(ui);
}

void custom_home_select_control(lv_ui *ui, uint8_t control)
{
    if ((control < CUSTOM_HOME_CONTROL_SUPPLY_MODE) ||
        (control > CUSTOM_HOME_CONTROL_SUPPLY_POWER)) {
        return;
    }

    if ((control == CUSTOM_HOME_CONTROL_SUPPLY_POWER) ||
        ((control == CUSTOM_HOME_CONTROL_SUPPLY_VOLTAGE) && (g_supply.mode != UI_SUPPLY_MODE_CV)) ||
        ((control == CUSTOM_HOME_CONTROL_LOAD_VOLTAGE) && (g_load.mode != UI_LOAD_MODE_CR)) ||
        ((control == CUSTOM_HOME_CONTROL_LOAD_POWER) && (g_load.mode != UI_LOAD_MODE_CP))) {
        g_home_active_control = 0U;
        ui_refresh_home(ui);
        return;
    }

    g_home_active_control = control;
    ui_refresh_home(ui);
}

void custom_home_toggle_supply_output(lv_ui *ui)
{
    custom_supply_output_set(ui, !g_supply.output_enabled);
}

void custom_home_toggle_load_output(lv_ui *ui)
{
    custom_load_output_set(ui, !g_load.output_enabled);
}

bool custom_home_encoder_turn(int direction)
{
    lv_ui *ui = g_active_ui;
    int step;
    int count;
    bool supply_changed = false;
    bool load_changed = false;

    if ((ui == NULL) || (direction == 0) || (lv_scr_act() != ui->screen) ||
        (g_home_active_control == 0U)) {
        return false;
    }

    step = (direction > 0) ? 1 : -1;
    count = (direction > 0) ? direction : -direction;

    while (count > 0) {
        switch (g_home_active_control) {
        case CUSTOM_HOME_CONTROL_SUPPLY_MODE:
            g_supply.mode = (g_supply.mode == UI_SUPPLY_MODE_CV) ? UI_SUPPLY_MODE_CC : UI_SUPPLY_MODE_CV;
            supply_changed = true;
            break;

        case CUSTOM_HOME_CONTROL_SUPPLY_VOLTAGE:
            if (g_supply.mode == UI_SUPPLY_MODE_CV) {
                g_supply.voltage_v = ui_clamp_float(g_supply.voltage_v + (0.10f * (float)step), 0.00f, 30.00f);
                supply_changed = true;
            }
            break;

        case CUSTOM_HOME_CONTROL_SUPPLY_CURRENT:
            g_supply.current_a = ui_clamp_float(g_supply.current_a + (0.05f * (float)step), 0.00f, 5.00f);
            supply_changed = true;
            break;

        case CUSTOM_HOME_CONTROL_LOAD_MODE:
            if (step > 0) {
                g_load.mode = (g_load.mode == UI_LOAD_MODE_CR) ? UI_LOAD_MODE_CC : (ui_load_mode_t)((uint8_t)g_load.mode + 1U);
            } else {
                g_load.mode = (g_load.mode == UI_LOAD_MODE_CC) ? UI_LOAD_MODE_CR : (ui_load_mode_t)((uint8_t)g_load.mode - 1U);
            }
            load_changed = true;
            break;

        case CUSTOM_HOME_CONTROL_LOAD_VOLTAGE:
            if (g_load.mode == UI_LOAD_MODE_CR) {
                g_load.resistance_ohm = ui_clamp_float(g_load.resistance_ohm + (0.5f * (float)step), 0.5f, 300.0f);
                ui_sync_load_after_resistance_change();
                load_changed = true;
            }
            break;

        case CUSTOM_HOME_CONTROL_LOAD_CURRENT:
            g_load.current_a = ui_clamp_float(g_load.current_a + (0.05f * (float)step), 0.00f, 10.00f);
            ui_sync_load_after_current_change();
            load_changed = true;
            break;

        case CUSTOM_HOME_CONTROL_LOAD_POWER:
            if (g_load.mode == UI_LOAD_MODE_CP) {
                g_load.power_w = ui_clamp_float(g_load.power_w + (1.0f * (float)step), 0.0f, 150.0f);
                ui_sync_load_after_power_change();
                load_changed = true;
            }
            break;

        default:
            return true;
        }
        count--;
    }

    if (supply_changed) {
        ui_refresh_supply(ui);
        ui_push_supply_state();
    }
    if (load_changed) {
        ui_refresh_load(ui);
        ui_push_load_state();
    }
    ui_refresh_home(ui);
    return true;
}

void custom_home_activate_ai(lv_ui *ui)
{
    if (ui == NULL) {
        ui = g_active_ui;
    }

    if ((ui == NULL) || (ui->screen == NULL) || (lv_scr_act() != ui->screen)) {
        return;
    }

    ui_home_ai_glow_init(ui);

    if (g_ai_glow_layers[0U][UI_AI_GLOW_TOP] == NULL) {
        return;
    }

    g_ai_glow_active = true;
    g_ai_glow_elapsed_ms = 0U;
    g_ai_glow_phase = (uint16_t)((g_ai_glow_phase + 38U) % 360U);

    ui_home_ai_glow_move_foreground();
    ui_home_ai_glow_set_hidden(false);
    ui_home_ai_glow_apply();

    if (g_ai_glow_timer != NULL) {
        lv_timer_resume(g_ai_glow_timer);
    }

    UI_Buzzer_Play(30U);
}

void custom_set_directory_focus(lv_obj_t *obj)
{
    g_menu_last_focus = obj;
}

bool custom_should_play_encoder_feedback(void)
{
    lv_ui *ui = g_active_ui;

    if (ui == NULL) {
        return true;
    }

    if (lv_scr_act() == ui->screen) {
        return ((g_home_active_control == CUSTOM_HOME_CONTROL_SUPPLY_MODE) ||
                (g_home_active_control == CUSTOM_HOME_CONTROL_LOAD_MODE));
    }

    return true;
}

void custom_poll_external_data(lv_ui *ui)
{
    UiRuntimeSnapshot state;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint32_t clock_stamp;

    if (ui == NULL) {
        ui = g_active_ui;
    }
    if (ui == NULL) {
        return;
    }

    UiRuntimeData_GetSnapshot(&state);
    if ((state.ready != 0U) && (state.sequence != g_last_sync_sequence)) {
        g_last_sync_sequence = state.sequence;
        ui_apply_remote_sync(ui, &state);
    }

    if (ui_read_display_datetime(&year, &month, &day, &hour, &minute, &second) == 0U) {
        return;
    }

    clock_stamp = ((((((uint32_t)year * 13U) + (uint32_t)month) * 32U) +
                    (uint32_t)day) * 24U +
                   (uint32_t)hour) * 3600U +
                  ((uint32_t)minute * 60U) +
                  (uint32_t)second;
    if (clock_stamp != g_last_clock_render_second) {
        g_last_clock_render_second = clock_stamp;
        ui_refresh_home(ui);
    }
}
