/*
* Copyright 2026 NXP
* NXP Proprietary. This software is owned or controlled by NXP and may only be used strictly in
* accordance with the applicable license terms. By expressly accepting such terms or by downloading, installing,
* activating and/or otherwise using the software, you are agreeing that you have read, and that you agree to
* comply with and are bound by, such license terms.  If you do not agree to be bound by the applicable license
* terms, then you may not retain, install, activate or otherwise use the software.
*/

#ifndef __CUSTOM_H_
#define __CUSTOM_H_
#ifdef __cplusplus
extern "C" {
#endif

#include "gui_guider.h"

#define CUSTOM_HOME_CONTROL_SUPPLY_MODE     1U
#define CUSTOM_HOME_CONTROL_SUPPLY_VOLTAGE  2U
#define CUSTOM_HOME_CONTROL_SUPPLY_CURRENT  3U
#define CUSTOM_HOME_CONTROL_LOAD_MODE       4U
#define CUSTOM_HOME_CONTROL_LOAD_VOLTAGE    5U
#define CUSTOM_HOME_CONTROL_LOAD_CURRENT    6U
#define CUSTOM_HOME_CONTROL_LOAD_POWER      7U
#define CUSTOM_HOME_CONTROL_SUPPLY_POWER    8U

void custom_init(lv_ui *ui);
void custom_sync_ui(lv_ui *ui);
void custom_poll_external_data(lv_ui *ui);
void custom_on_screen_loaded(lv_ui *ui, lv_obj_t *screen);
void custom_show_directory(lv_ui *ui);
void custom_open_supply(lv_ui *ui);
void custom_open_load(lv_ui *ui);
void custom_open_wifi(lv_ui *ui);
void custom_open_pomodoro(lv_ui *ui);
void custom_open_settings(lv_ui *ui);
void custom_open_city(lv_ui *ui);
void custom_open_contact(lv_ui *ui);
void custom_navigate_back(lv_ui *ui);

void custom_supply_set_mode(lv_ui *ui, bool constant_voltage);
void custom_supply_adjust_voltage(lv_ui *ui, int direction);
void custom_supply_adjust_current(lv_ui *ui, int direction);
void custom_supply_output_set(lv_ui *ui, bool enabled);

void custom_load_set_mode(lv_ui *ui, uint8_t mode);
void custom_load_adjust_current(lv_ui *ui, int direction);
void custom_load_adjust_power(lv_ui *ui, int direction);
void custom_load_adjust_resistance(lv_ui *ui, int direction);
void custom_load_output_set(lv_ui *ui, bool enabled);

void custom_wifi_refresh(lv_ui *ui);
void custom_wifi_open_editor(lv_ui *ui, lv_obj_t *slot_button);
void custom_wifi_save_editor(lv_ui *ui);
void custom_wifi_close_editor(lv_ui *ui);

void custom_pomodoro_set_preset(lv_ui *ui, uint16_t minutes);
void custom_pomodoro_toggle(lv_ui *ui);
void custom_pomodoro_reset(lv_ui *ui);

void custom_settings_set_key_feedback(lv_ui *ui, bool enabled);
void custom_set_city(lv_ui *ui, uint16_t city_index);
void custom_home_toggle_button(lv_ui *ui, uint8_t button_index);
void custom_home_toggle_voltage_button(lv_ui *ui, uint8_t button_index);
void custom_home_select_control(lv_ui *ui, uint8_t control);
void custom_home_toggle_supply_output(lv_ui *ui);
void custom_home_toggle_load_output(lv_ui *ui);
bool custom_home_encoder_turn(int direction);
void custom_home_activate_ai(lv_ui *ui);
void custom_set_directory_focus(lv_obj_t *obj);
bool custom_should_play_encoder_feedback(void);

#ifdef __cplusplus
}
#endif
#endif /* __CUSTOM_H_ */
