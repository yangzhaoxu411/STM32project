/**
 * @file lv_port_disp_templ.c
 *
 */

/*Copy this file as "lv_port_disp.c" and set this value to "1" to enable content*/
#if 1

/*********************
 *      INCLUDES
 *********************/
#include "lv_port_disp_template.h"
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "ltdc.h"
#include "sdram.h"

/*********************
 *      DEFINES
 *********************/
#define MY_DISP_HOR_RES        LCD_HOR_RES
#define MY_DISP_VER_RES        LCD_VER_RES
#define MY_DISP_BUF_PIXELS     (MY_DISP_HOR_RES * MY_DISP_VER_RES)
#define MY_DISP_LAYER          LTDC_LAYER_1

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void disp_init(void);
static void disp_flush(lv_disp_drv_t * disp_drv, const lv_area_t * area, lv_color_t * color_p);

/**********************
 *  STATIC VARIABLES
 **********************/
volatile bool disp_flush_enabled = true;
static volatile bool s_flush_pending;
static lv_disp_drv_t * volatile s_pending_disp_drv;

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_port_disp_init(void)
{
    static lv_disp_draw_buf_t draw_buf_dsc_1;
    static lv_color_t *buf_1 = (lv_color_t *)LCD_BUFFER_ADDR;
    static lv_color_t *buf_2 = (lv_color_t *)LCD_BUFFER_BACK_ADDR;
    static lv_disp_drv_t disp_drv;

    disp_init();

    lv_disp_draw_buf_init(&draw_buf_dsc_1, buf_1, buf_2, MY_DISP_BUF_PIXELS);
    lv_disp_drv_init(&disp_drv);

    disp_drv.hor_res = MY_DISP_HOR_RES;
    disp_drv.ver_res = MY_DISP_VER_RES;
    disp_drv.flush_cb = disp_flush;
    disp_drv.draw_buf = &draw_buf_dsc_1;
    disp_drv.direct_mode = 1;

    lv_disp_drv_register(&disp_drv);
}

void disp_enable_update(void)
{
    disp_flush_enabled = true;
}

void disp_disable_update(void)
{
    disp_flush_enabled = false;
}

void lv_port_disp_on_ltdc_reload(void)
{
    lv_disp_drv_t *disp_drv;

    if (!s_flush_pending) {
        return;
    }

    disp_drv = s_pending_disp_drv;
    s_pending_disp_drv = NULL;
    s_flush_pending = false;

    if (disp_drv != NULL) {
        lv_disp_flush_ready(disp_drv);
    }
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void disp_init(void)
{
    LCD_Init();
    (void)HAL_LTDC_SetAddress(&hltdc, LCD_BUFFER_ADDR, MY_DISP_LAYER);
}

static void disp_flush(lv_disp_drv_t * disp_drv, const lv_area_t * area, lv_color_t * color_p)
{
    (void)area;

    if (disp_flush_enabled && disp_drv->draw_buf->flushing_last) {
        uint32_t frame_addr = (uint32_t)(uintptr_t)color_p;

        if (HAL_LTDC_SetAddress_NoReload(&hltdc, frame_addr, MY_DISP_LAYER) == HAL_OK) {
            __HAL_LTDC_CLEAR_FLAG(&hltdc, LTDC_FLAG_RR);
            s_pending_disp_drv = disp_drv;
            s_flush_pending = true;
            if (HAL_LTDC_Reload(&hltdc, LTDC_RELOAD_VERTICAL_BLANKING) == HAL_OK) {
                return;
            }

            s_pending_disp_drv = NULL;
            s_flush_pending = false;
        }

        (void)HAL_LTDC_SetAddress(&hltdc, frame_addr, MY_DISP_LAYER);
    }

    lv_disp_flush_ready(disp_drv);
}

#else /*Enable this file at the top*/

/*This dummy typedef exists purely to silence -Wpedantic.*/
typedef int keep_pedantic_happy;
#endif
