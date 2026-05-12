/*
* Copyright 2026 NXP
* NXP Proprietary. This software is owned or controlled by NXP and may only be used strictly in
* accordance with the applicable license terms. By expressly accepting such terms or by downloading, installing,
* activating and/or otherwise using the software, you are agreeing that you have read, and that you agree to
* comply with and are bound by, such license terms.  If you do not agree to be bound by the applicable license
* terms, then you may not retain, install, activate or otherwise use the software.
*/

#ifndef GUI_GUIDER_H
#define GUI_GUIDER_H
#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

typedef struct
{
    lv_obj_t *screen;
    bool screen_del;
    lv_obj_t *screen_home_encoder_target;
    lv_obj_t *screen_label_time_value;
    lv_obj_t *screen_label_date_value;
    lv_obj_t *screen_label_city_value;
    lv_obj_t *screen_label_temp_value;
    lv_obj_t *screen_label_weather_value;
    lv_obj_t *screen_label_uv_value;
    lv_obj_t *screen_label_wear_value;
    lv_obj_t *screen_label_supply_voltage_value;
    lv_obj_t *screen_label_supply_current_value;
    lv_obj_t *screen_label_supply_power_value;
    lv_obj_t *screen_label_load_voltage_value;
    lv_obj_t *screen_label_load_current_value;
    lv_obj_t *screen_label_load_power_value;
    lv_obj_t *screen_label_load_primary_title;
    lv_obj_t *screen_home_supply_voltage_panel;
    lv_obj_t *screen_home_supply_current_panel;
    lv_obj_t *screen_home_supply_power_panel;
    lv_obj_t *screen_home_supply_mode_btn;
    lv_obj_t *screen_home_supply_output_btn;
    lv_obj_t *screen_home_load_voltage_panel;
    lv_obj_t *screen_home_load_current_panel;
    lv_obj_t *screen_home_load_power_panel;
    lv_obj_t *screen_home_load_mode_btn;
    lv_obj_t *screen_home_load_output_btn;
    lv_obj_t *screen_btn_no_off_1;
    lv_obj_t *screen_btn_no_off_2;
    lv_obj_t *screen_btn_no_off_3;
    lv_obj_t *screen_btn_no_off_4;
    lv_obj_t *screen_btn_voltage_24v;
    lv_obj_t *screen_btn_voltage_12v;
    lv_obj_t *screen_btn_voltage_5v;
    lv_obj_t *screen_btn_voltage_3v3;

    lv_obj_t *screen_menu;
    bool screen_menu_del;
    lv_obj_t *screen_menu_panel;
    lv_obj_t *screen_menu_btn_supply;
    lv_obj_t *screen_menu_btn_load;
    lv_obj_t *screen_menu_btn_pomodoro;
    lv_obj_t *screen_menu_btn_wifi;
    lv_obj_t *screen_menu_btn_settings;

    lv_obj_t *screen_supply;
    bool screen_supply_del;
    lv_obj_t *screen_supply_mode_cv;
    lv_obj_t *screen_supply_mode_cc;
    lv_obj_t *screen_supply_value_voltage;
    lv_obj_t *screen_supply_value_current;
    lv_obj_t *screen_supply_status_mode;
    lv_obj_t *screen_supply_status_output;
    lv_obj_t *screen_supply_btn_v_minus;
    lv_obj_t *screen_supply_btn_v_plus;
    lv_obj_t *screen_supply_btn_i_minus;
    lv_obj_t *screen_supply_btn_i_plus;
    lv_obj_t *screen_supply_btn_start;
    lv_obj_t *screen_supply_btn_stop;

    lv_obj_t *screen_load;
    bool screen_load_del;
    lv_obj_t *screen_load_mode_cc;
    lv_obj_t *screen_load_mode_cp;
    lv_obj_t *screen_load_mode_cr;
    lv_obj_t *screen_load_value_current;
    lv_obj_t *screen_load_value_power;
    lv_obj_t *screen_load_value_resistance;
    lv_obj_t *screen_load_status_mode;
    lv_obj_t *screen_load_status_output;
    lv_obj_t *screen_load_btn_i_minus;
    lv_obj_t *screen_load_btn_i_plus;
    lv_obj_t *screen_load_btn_p_minus;
    lv_obj_t *screen_load_btn_p_plus;
    lv_obj_t *screen_load_btn_r_minus;
    lv_obj_t *screen_load_btn_r_plus;
    lv_obj_t *screen_load_btn_start;
    lv_obj_t *screen_load_btn_stop;

    lv_obj_t *screen_wifi;
    bool screen_wifi_del;
    lv_obj_t *screen_wifi_status_label;
    lv_obj_t *screen_wifi_btn_refresh;
    lv_obj_t *screen_wifi_btn_avail_1;
    lv_obj_t *screen_wifi_btn_avail_2;
    lv_obj_t *screen_wifi_btn_avail_3;
    lv_obj_t *screen_wifi_btn_saved_1;
    lv_obj_t *screen_wifi_btn_saved_2;
    lv_obj_t *screen_wifi_dialog;
    lv_obj_t *screen_wifi_dialog_title;
    lv_obj_t *screen_wifi_textarea;
    lv_obj_t *screen_wifi_keyboard;
    lv_obj_t *screen_wifi_btn_save;
    lv_obj_t *screen_wifi_btn_cancel;

    lv_obj_t *screen_pomodoro;
    bool screen_pomodoro_del;
    lv_obj_t *screen_pomodoro_value_time;
    lv_obj_t *screen_pomodoro_status;
    lv_obj_t *screen_pomodoro_btn_15;
    lv_obj_t *screen_pomodoro_btn_25;
    lv_obj_t *screen_pomodoro_btn_50;
    lv_obj_t *screen_pomodoro_btn_start;
    lv_obj_t *screen_pomodoro_btn_start_label;
    lv_obj_t *screen_pomodoro_btn_reset;

    lv_obj_t *screen_settings;
    bool screen_settings_del;
    lv_obj_t *screen_settings_switch_backlight;
    lv_obj_t *screen_settings_switch_beep;
    lv_obj_t *screen_settings_switch_anim;
    lv_obj_t *screen_settings_btn_calibrate;
    lv_obj_t *screen_settings_btn_about;
    lv_obj_t *screen_settings_label_city;

    lv_obj_t *screen_city;
    bool screen_city_del;
    lv_obj_t *screen_city_label_current;
    lv_obj_t *screen_city_list;
    lv_obj_t *screen_city_index_panel;
    lv_obj_t *screen_city_btn_shanghai;
    lv_obj_t *screen_city_btn_beijing;
    lv_obj_t *screen_city_btn_shenzhen;
    lv_obj_t *screen_city_btn_hangzhou;
    lv_obj_t *screen_city_btn_nanjing;
    lv_obj_t *screen_city_btn_chengdu;

    lv_obj_t *screen_contact;
    bool screen_contact_del;
    lv_obj_t *screen_contact_btn_email;
} lv_ui;

typedef void (*ui_setup_scr_t)(lv_ui *ui);

void ui_init_style(lv_style_t *style);
void ui_load_scr_animation(lv_ui *ui, lv_obj_t **new_scr, bool new_scr_del, bool *old_scr_del,
                           ui_setup_scr_t setup_scr, lv_scr_load_anim_t anim_type,
                           uint32_t time, uint32_t delay, bool is_clean, bool auto_del);
void ui_animation(void *var, int32_t duration, int32_t delay, int32_t start_value, int32_t end_value,
                  lv_anim_path_cb_t path_cb, uint16_t repeat_cnt, uint32_t repeat_delay,
                  uint32_t playback_time, uint32_t playback_delay, lv_anim_exec_xcb_t exec_cb,
                  lv_anim_start_cb_t start_cb, lv_anim_ready_cb_t ready_cb,
                  lv_anim_deleted_cb_t deleted_cb);

void init_scr_del_flag(lv_ui *ui);
void setup_ui(lv_ui *ui);
void init_keyboard(lv_ui *ui);

void setup_scr_screen(lv_ui *ui);
void setup_scr_screen_menu(lv_ui *ui);
void setup_scr_screen_supply(lv_ui *ui);
void setup_scr_screen_load(lv_ui *ui);
void setup_scr_screen_wifi(lv_ui *ui);
void setup_scr_screen_pomodoro(lv_ui *ui);
void setup_scr_screen_settings(lv_ui *ui);
void setup_scr_screen_city(lv_ui *ui);
void setup_scr_screen_contact(lv_ui *ui);

extern lv_ui guider_ui;

#ifdef __cplusplus
}
#endif
#endif
