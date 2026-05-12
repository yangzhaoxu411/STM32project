/*
* Copyright 2026 NXP
* NXP Proprietary. This software is owned or controlled by NXP and may only be used strictly in
* accordance with the applicable license terms. By expressly accepting such terms or by downloading, installing,
* activating and/or otherwise using the software, you are agreeing that you have read, and that you agree to
* comply with and are bound by, such license terms.  If you do not agree to be bound by the applicable license
* terms, then you may not retain, install, activate or otherwise use the software.
*/

#include "events_init.h"

#include "custom.h"
#include "gpio.h"

static lv_ui *s_ui;
static bool s_ignore_settings_beep_toggle_once;

static void ui_feedback_short_handler(lv_event_t *e)
{
    (void)e;
    UI_Buzzer_Play(12U);
}

static void ui_nav_back_handler(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_get_act();

    if ((s_ui != NULL) && (lv_scr_act() == s_ui->screen_settings) &&
        (lv_event_get_target(e) == s_ui->screen_settings_switch_beep)) {
        s_ignore_settings_beep_toggle_once = true;
    }

    if (indev != NULL) {
        lv_indev_wait_release(indev);
    }

    custom_navigate_back(s_ui);
}

static void gesture_back_handler(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_get_act();

    (void)e;

    if ((indev != NULL) && (lv_indev_get_gesture_dir(indev) == LV_DIR_LEFT)) {
        lv_indev_wait_release(indev);
        custom_navigate_back(s_ui);
    }
}

static void home_event_handler(lv_event_t *e)
{
    (void)e;
    custom_show_directory(s_ui);
}

static void home_ai_long_press_handler(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_get_act();

    (void)e;

    if (indev != NULL) {
        lv_indev_wait_release(indev);
    }

    custom_home_activate_ai(s_ui);
}

static void home_button_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_btn_no_off_1) {
        custom_home_toggle_button(s_ui, 1U);
    } else if (target == s_ui->screen_btn_no_off_2) {
        custom_home_toggle_button(s_ui, 2U);
    } else if (target == s_ui->screen_btn_no_off_3) {
        custom_home_toggle_button(s_ui, 3U);
    } else if (target == s_ui->screen_btn_no_off_4) {
        custom_home_toggle_button(s_ui, 4U);
    }
}

static void home_voltage_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_btn_voltage_24v) {
        custom_home_toggle_voltage_button(s_ui, 1U);
    } else if (target == s_ui->screen_btn_voltage_12v) {
        custom_home_toggle_voltage_button(s_ui, 2U);
    } else if (target == s_ui->screen_btn_voltage_5v) {
        custom_home_toggle_voltage_button(s_ui, 3U);
    } else if (target == s_ui->screen_btn_voltage_3v3) {
        custom_home_toggle_voltage_button(s_ui, 4U);
    }
}

static void home_control_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_home_supply_mode_btn) {
        custom_home_select_control(s_ui, CUSTOM_HOME_CONTROL_SUPPLY_MODE);
    } else if (target == s_ui->screen_home_supply_voltage_panel) {
        custom_home_select_control(s_ui, CUSTOM_HOME_CONTROL_SUPPLY_VOLTAGE);
    } else if (target == s_ui->screen_home_supply_current_panel) {
        custom_home_select_control(s_ui, CUSTOM_HOME_CONTROL_SUPPLY_CURRENT);
    } else if (target == s_ui->screen_home_supply_power_panel) {
        custom_home_select_control(s_ui, CUSTOM_HOME_CONTROL_SUPPLY_POWER);
    } else if (target == s_ui->screen_home_supply_output_btn) {
        custom_home_toggle_supply_output(s_ui);
    } else if (target == s_ui->screen_home_load_mode_btn) {
        custom_home_select_control(s_ui, CUSTOM_HOME_CONTROL_LOAD_MODE);
    } else if (target == s_ui->screen_home_load_voltage_panel) {
        custom_home_select_control(s_ui, CUSTOM_HOME_CONTROL_LOAD_VOLTAGE);
    } else if (target == s_ui->screen_home_load_current_panel) {
        custom_home_select_control(s_ui, CUSTOM_HOME_CONTROL_LOAD_CURRENT);
    } else if (target == s_ui->screen_home_load_power_panel) {
        custom_home_select_control(s_ui, CUSTOM_HOME_CONTROL_LOAD_POWER);
    } else if (target == s_ui->screen_home_load_output_btn) {
        custom_home_toggle_load_output(s_ui);
    }
}

static void menu_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    custom_set_directory_focus(target);

    if (target == s_ui->screen_menu_btn_supply) {
        custom_open_supply(s_ui);
    } else if (target == s_ui->screen_menu_btn_load) {
        custom_open_load(s_ui);
    } else if (target == s_ui->screen_menu_btn_pomodoro) {
        custom_open_pomodoro(s_ui);
    } else if (target == s_ui->screen_menu_btn_wifi) {
        custom_open_wifi(s_ui);
    } else if (target == s_ui->screen_menu_btn_settings) {
        custom_open_settings(s_ui);
    }
}

static void supply_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_supply_mode_cv) {
        custom_supply_set_mode(s_ui, true);
    } else if (target == s_ui->screen_supply_mode_cc) {
        custom_supply_set_mode(s_ui, false);
    } else if (target == s_ui->screen_supply_btn_v_minus) {
        custom_supply_adjust_voltage(s_ui, -1);
    } else if (target == s_ui->screen_supply_btn_v_plus) {
        custom_supply_adjust_voltage(s_ui, 1);
    } else if (target == s_ui->screen_supply_btn_i_minus) {
        custom_supply_adjust_current(s_ui, -1);
    } else if (target == s_ui->screen_supply_btn_i_plus) {
        custom_supply_adjust_current(s_ui, 1);
    } else if (target == s_ui->screen_supply_btn_start) {
        custom_supply_output_set(s_ui, true);
    } else if (target == s_ui->screen_supply_btn_stop) {
        custom_supply_output_set(s_ui, false);
    }
}

static void load_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_load_mode_cc) {
        custom_load_set_mode(s_ui, 0U);
    } else if (target == s_ui->screen_load_mode_cp) {
        custom_load_set_mode(s_ui, 1U);
    } else if (target == s_ui->screen_load_mode_cr) {
        custom_load_set_mode(s_ui, 2U);
    } else if (target == s_ui->screen_load_btn_i_minus) {
        custom_load_adjust_current(s_ui, -1);
    } else if (target == s_ui->screen_load_btn_i_plus) {
        custom_load_adjust_current(s_ui, 1);
    } else if (target == s_ui->screen_load_btn_p_minus) {
        custom_load_adjust_power(s_ui, -1);
    } else if (target == s_ui->screen_load_btn_p_plus) {
        custom_load_adjust_power(s_ui, 1);
    } else if (target == s_ui->screen_load_btn_r_minus) {
        custom_load_adjust_resistance(s_ui, -1);
    } else if (target == s_ui->screen_load_btn_r_plus) {
        custom_load_adjust_resistance(s_ui, 1);
    } else if (target == s_ui->screen_load_btn_start) {
        custom_load_output_set(s_ui, true);
    } else if (target == s_ui->screen_load_btn_stop) {
        custom_load_output_set(s_ui, false);
    }
}

static void wifi_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_wifi_btn_refresh) {
        custom_wifi_refresh(s_ui);
    } else if (target == s_ui->screen_wifi_btn_save) {
        custom_wifi_save_editor(s_ui);
    } else if (target == s_ui->screen_wifi_btn_cancel) {
        custom_wifi_close_editor(s_ui);
    } else {
        custom_wifi_open_editor(s_ui, target);
    }
}

static void wifi_keyboard_event_handler(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_READY) {
        custom_wifi_save_editor(s_ui);
    } else if (code == LV_EVENT_CANCEL) {
        custom_wifi_close_editor(s_ui);
    }
}

static void pomodoro_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_pomodoro_btn_15) {
        custom_pomodoro_set_preset(s_ui, 15U);
    } else if (target == s_ui->screen_pomodoro_btn_25) {
        custom_pomodoro_set_preset(s_ui, 25U);
    } else if (target == s_ui->screen_pomodoro_btn_50) {
        custom_pomodoro_set_preset(s_ui, 50U);
    } else if (target == s_ui->screen_pomodoro_btn_start) {
        custom_pomodoro_toggle(s_ui);
    } else if (target == s_ui->screen_pomodoro_btn_reset) {
        custom_pomodoro_reset(s_ui);
    }
}

static void settings_value_changed_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_settings_switch_beep) {
        if (s_ignore_settings_beep_toggle_once) {
            s_ignore_settings_beep_toggle_once = false;
            custom_settings_set_key_feedback(s_ui, UI_Buzzer_IsEnabled());
            return;
        }
        custom_settings_set_key_feedback(s_ui, lv_obj_has_state(target, LV_STATE_CHECKED));
    }
}

static void settings_action_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_settings_btn_calibrate) {
        custom_open_city(s_ui);
    } else if (target == s_ui->screen_settings_btn_about) {
        custom_open_contact(s_ui);
    }
}

static void city_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);

    if (target == s_ui->screen_city_btn_shanghai) {
        custom_set_city(s_ui, 0U);
    } else if (target == s_ui->screen_city_btn_beijing) {
        custom_set_city(s_ui, 1U);
    } else if (target == s_ui->screen_city_btn_shenzhen) {
        custom_set_city(s_ui, 2U);
    } else if (target == s_ui->screen_city_btn_hangzhou) {
        custom_set_city(s_ui, 3U);
    } else if (target == s_ui->screen_city_btn_nanjing) {
        custom_set_city(s_ui, 4U);
    } else if (target == s_ui->screen_city_btn_chengdu) {
        custom_set_city(s_ui, 5U);
    }
}

static void bind_short(lv_obj_t *obj, lv_event_cb_t cb)
{
    if (obj != NULL) {
        lv_obj_add_event_cb(obj, ui_feedback_short_handler, LV_EVENT_SHORT_CLICKED, NULL);
        lv_obj_add_event_cb(obj, cb, LV_EVENT_SHORT_CLICKED, NULL);
    }
}

static void bind_back(lv_obj_t *obj)
{
    if (obj != NULL) {
        lv_obj_add_event_cb(obj, ui_nav_back_handler, LV_EVENT_LONG_PRESSED, NULL);
    }
}

static void bind_gesture_back(lv_obj_t *obj)
{
    if (obj != NULL) {
        lv_obj_add_event_cb(obj, gesture_back_handler, LV_EVENT_GESTURE, NULL);
    }
}

static void bind_short_and_back(lv_obj_t *obj, lv_event_cb_t cb)
{
    bind_short(obj, cb);
    bind_back(obj);
}

void events_init(lv_ui *ui)
{
    s_ui = ui;
    s_ignore_settings_beep_toggle_once = false;

    if (ui == NULL) {
        return;
    }

    bind_short(ui->screen_home_encoder_target, home_event_handler);
    if (ui->screen_home_encoder_target != NULL) {
        lv_obj_add_event_cb(ui->screen_home_encoder_target, home_ai_long_press_handler, LV_EVENT_LONG_PRESSED, NULL);
    }
    bind_short(ui->screen_btn_no_off_1, home_button_event_handler);
    bind_short(ui->screen_btn_no_off_2, home_button_event_handler);
    bind_short(ui->screen_btn_no_off_3, home_button_event_handler);
    bind_short(ui->screen_btn_no_off_4, home_button_event_handler);
    bind_short(ui->screen_btn_voltage_24v, home_voltage_event_handler);
    bind_short(ui->screen_btn_voltage_12v, home_voltage_event_handler);
    bind_short(ui->screen_btn_voltage_5v, home_voltage_event_handler);
    bind_short(ui->screen_btn_voltage_3v3, home_voltage_event_handler);
    bind_short(ui->screen_home_supply_mode_btn, home_control_event_handler);
    bind_short(ui->screen_home_supply_voltage_panel, home_control_event_handler);
    bind_short(ui->screen_home_supply_current_panel, home_control_event_handler);
    bind_short(ui->screen_home_supply_power_panel, home_control_event_handler);
    bind_short(ui->screen_home_supply_output_btn, home_control_event_handler);
    bind_short(ui->screen_home_load_mode_btn, home_control_event_handler);
    bind_short(ui->screen_home_load_voltage_panel, home_control_event_handler);
    bind_short(ui->screen_home_load_current_panel, home_control_event_handler);
    bind_short(ui->screen_home_load_power_panel, home_control_event_handler);
    bind_short(ui->screen_home_load_output_btn, home_control_event_handler);

    bind_short_and_back(ui->screen_menu_btn_supply, menu_event_handler);
    bind_short_and_back(ui->screen_menu_btn_load, menu_event_handler);
    bind_short_and_back(ui->screen_menu_btn_pomodoro, menu_event_handler);
    bind_short_and_back(ui->screen_menu_btn_wifi, menu_event_handler);
    bind_short_and_back(ui->screen_menu_btn_settings, menu_event_handler);

    bind_short_and_back(ui->screen_supply_mode_cv, supply_event_handler);
    bind_short_and_back(ui->screen_supply_mode_cc, supply_event_handler);
    bind_short_and_back(ui->screen_supply_btn_v_minus, supply_event_handler);
    bind_short_and_back(ui->screen_supply_btn_v_plus, supply_event_handler);
    bind_short_and_back(ui->screen_supply_btn_i_minus, supply_event_handler);
    bind_short_and_back(ui->screen_supply_btn_i_plus, supply_event_handler);
    bind_short_and_back(ui->screen_supply_btn_start, supply_event_handler);
    bind_short_and_back(ui->screen_supply_btn_stop, supply_event_handler);

    bind_short_and_back(ui->screen_load_mode_cc, load_event_handler);
    bind_short_and_back(ui->screen_load_mode_cp, load_event_handler);
    bind_short_and_back(ui->screen_load_mode_cr, load_event_handler);
    bind_short_and_back(ui->screen_load_btn_i_minus, load_event_handler);
    bind_short_and_back(ui->screen_load_btn_i_plus, load_event_handler);
    bind_short_and_back(ui->screen_load_btn_p_minus, load_event_handler);
    bind_short_and_back(ui->screen_load_btn_p_plus, load_event_handler);
    bind_short_and_back(ui->screen_load_btn_r_minus, load_event_handler);
    bind_short_and_back(ui->screen_load_btn_r_plus, load_event_handler);
    bind_short_and_back(ui->screen_load_btn_start, load_event_handler);
    bind_short_and_back(ui->screen_load_btn_stop, load_event_handler);

    bind_short_and_back(ui->screen_wifi_btn_refresh, wifi_event_handler);
    bind_short_and_back(ui->screen_wifi_btn_avail_1, wifi_event_handler);
    bind_short_and_back(ui->screen_wifi_btn_avail_2, wifi_event_handler);
    bind_short_and_back(ui->screen_wifi_btn_avail_3, wifi_event_handler);
    bind_short_and_back(ui->screen_wifi_btn_saved_1, wifi_event_handler);
    bind_short_and_back(ui->screen_wifi_btn_saved_2, wifi_event_handler);
    bind_short_and_back(ui->screen_wifi_btn_save, wifi_event_handler);
    bind_short_and_back(ui->screen_wifi_btn_cancel, wifi_event_handler);

    if (ui->screen_wifi_keyboard != NULL) {
        lv_obj_add_event_cb(ui->screen_wifi_keyboard, wifi_keyboard_event_handler, LV_EVENT_READY, NULL);
        lv_obj_add_event_cb(ui->screen_wifi_keyboard, wifi_keyboard_event_handler, LV_EVENT_CANCEL, NULL);
    }

    bind_short_and_back(ui->screen_pomodoro_btn_15, pomodoro_event_handler);
    bind_short_and_back(ui->screen_pomodoro_btn_25, pomodoro_event_handler);
    bind_short_and_back(ui->screen_pomodoro_btn_50, pomodoro_event_handler);
    bind_short_and_back(ui->screen_pomodoro_btn_start, pomodoro_event_handler);
    bind_short_and_back(ui->screen_pomodoro_btn_reset, pomodoro_event_handler);

    bind_back(ui->screen_settings_switch_beep);
    bind_short_and_back(ui->screen_settings_btn_calibrate, settings_action_handler);
    bind_short_and_back(ui->screen_settings_btn_about, settings_action_handler);

    bind_short_and_back(ui->screen_city_btn_shanghai, city_event_handler);
    bind_short_and_back(ui->screen_city_btn_beijing, city_event_handler);
    bind_short_and_back(ui->screen_city_btn_shenzhen, city_event_handler);
    bind_short_and_back(ui->screen_city_btn_hangzhou, city_event_handler);
    bind_short_and_back(ui->screen_city_btn_nanjing, city_event_handler);
    bind_short_and_back(ui->screen_city_btn_chengdu, city_event_handler);

    bind_back(ui->screen_contact_btn_email);

    if (ui->screen_settings_switch_beep != NULL) {
        lv_obj_add_event_cb(ui->screen_settings_switch_beep, settings_value_changed_handler, LV_EVENT_VALUE_CHANGED, NULL);
    }

    bind_gesture_back(ui->screen_menu);
    bind_gesture_back(ui->screen_supply);
    bind_gesture_back(ui->screen_load);
    bind_gesture_back(ui->screen_wifi);
    bind_gesture_back(ui->screen_pomodoro);
    bind_gesture_back(ui->screen_settings);
    bind_gesture_back(ui->screen_city);
    bind_gesture_back(ui->screen_contact);
}
