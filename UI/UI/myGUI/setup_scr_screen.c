/*
* Copyright 2026 NXP
* NXP Proprietary. This software is owned or controlled by NXP and may only be used strictly in
* accordance with the applicable license terms. By expressly accepting such terms or by downloading, installing,
* activating and/or otherwise using the software, you are agreeing that you have read, and that you agree to
* comply with and are bound by, such license terms.  If you do not agree to be bound by the applicable license
* terms, then you may not retain, install, activate or otherwise use the software.
*/

#include "lvgl.h"
#include "../Middlewares/LVGL/GUI/lvgl/src/font/lv_font_fmt_txt.h"

#include "gui_guider.h"

#define UI_WIFI_EMPTY_TEXT "Empty"

/* Minimal fallback font for U+03A9 so the load resistance label can render "Ohm". */
static LV_ATTRIBUTE_LARGE_CONST const uint8_t ui_font_load_omega_24_bitmap[] = {
    0x0f, 0xc0, 0x1f, 0xe0, 0x38, 0x70, 0x70, 0x38,
    0xe0, 0x1c, 0xe0, 0x1c, 0xe0, 0x1c, 0xe0, 0x1c,
    0xe0, 0x1c, 0xe0, 0x1c, 0xf0, 0x3c, 0x78, 0x78,
    0x3c, 0xf0, 0x1f, 0xe0, 0x07, 0x80, 0x1c, 0xe0,
    0x38, 0x70, 0x70, 0x38
};

static const lv_font_fmt_txt_glyph_dsc_t ui_font_load_omega_24_glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 0, .adv_w = 256, .box_w = 16, .box_h = 18, .ofs_x = 0, .ofs_y = 0}
};

static const lv_font_fmt_txt_cmap_t ui_font_load_omega_24_cmaps[] = {
    {
        .range_start = 0x03A9,
        .range_length = 1,
        .glyph_id_start = 1,
        .unicode_list = NULL,
        .glyph_id_ofs_list = NULL,
        .list_length = 0,
        .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    }
};

static LV_ATTRIBUTE_LARGE_CONST const lv_font_fmt_txt_dsc_t ui_font_load_omega_24_dsc = {
    .glyph_bitmap = ui_font_load_omega_24_bitmap,
    .glyph_dsc = ui_font_load_omega_24_glyph_dsc,
    .cmaps = ui_font_load_omega_24_cmaps,
    .kern_dsc = NULL,
    .kern_scale = 0,
    .cmap_num = 1,
    .bpp = 1,
    .kern_classes = 0,
    .bitmap_format = LV_FONT_FMT_TXT_PLAIN,
    .cache = NULL
};

static const lv_font_t ui_font_load_omega_24 = {
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = 27,
    .base_line = 5,
    .subpx = LV_FONT_SUBPX_NONE,
    .underline_position = -3,
    .underline_thickness = 1,
    .dsc = &ui_font_load_omega_24_dsc,
    .fallback = &lv_font_montserrat_24
};

static const lv_font_t *ui_cn_font(void)
{
    return &lv_font_montserrat_16;
}

static lv_obj_t * ui_create_card(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                                 lv_color_t bg, lv_color_t border)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, w, h);
    lv_obj_set_pos(card, x, y);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(card, 24, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(card, bg, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(card, border, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(card, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(card, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(card, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(card, LV_OBJ_FLAG_GESTURE_BUBBLE);
    return card;
}

static lv_obj_t * ui_create_status_chip(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w,
                                        const char *title, const char *value)
{
    lv_obj_t *chip = ui_create_card(parent, x, y, w, 54, lv_color_hex(0x111A2D), lv_color_hex(0x24334E));
    lv_obj_set_style_radius(chip, 18, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *title_label = lv_label_create(chip);
    lv_label_set_text(title_label, title);
    lv_obj_set_style_text_font(title_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0x7F93B2), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(title_label, 12, 8);

    lv_obj_t *value_label = lv_label_create(chip);
    lv_label_set_text(value_label, value);
    lv_obj_set_style_text_font(value_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(value_label, lv_color_hex(0xF5F7FA), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(value_label, 12, 26);

    return value_label;
}

static void ui_create_metric_block(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w,
                                   const char *label, const char *value, lv_color_t accent,
                                   lv_obj_t **panel_obj, lv_obj_t **title_obj, lv_obj_t **value_obj)
{
    lv_obj_t *panel = ui_create_card(parent, x, y, w, 88, lv_color_hex(0x101A2F), lv_color_hex(0x22314A));
    lv_obj_set_style_radius(panel, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (panel_obj != NULL) {
        lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(panel, LV_OBJ_FLAG_CHECKABLE);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x172845), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_grad_color(panel, lv_color_hex(0x203B66), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_border_color(panel, accent, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_border_width(panel, 2, LV_PART_MAIN | LV_STATE_CHECKED);
        *panel_obj = panel;
    }

    lv_obj_t *accent_bar = lv_obj_create(panel);
    lv_obj_set_size(accent_bar, 5, 56);
    lv_obj_set_pos(accent_bar, 12, 16);
    lv_obj_clear_flag(accent_bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(accent_bar, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(accent_bar, accent, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(accent_bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *label_obj = lv_label_create(panel);
    lv_label_set_text(label_obj, label);
    lv_obj_set_style_text_font(label_obj, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_obj, lv_color_hex(0x7F93B2), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_width(label_obj, w - 36);
    lv_label_set_long_mode(label_obj, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(label_obj, 28, 12);
    if (title_obj != NULL) {
        *title_obj = label_obj;
    }

    *value_obj = lv_label_create(panel);
    lv_label_set_text(*value_obj, value);
    lv_obj_set_width(*value_obj, w - 36);
    lv_label_set_long_mode(*value_obj, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(*value_obj, &lv_font_montserrat_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(*value_obj, lv_color_hex(0xF8FAFC), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(*value_obj, 28, 48);
}

static lv_obj_t *ui_create_home_control_button(lv_obj_t *parent, lv_coord_t x, lv_coord_t y,
                                               lv_coord_t w, lv_coord_t h,
                                               const char *text, lv_color_t accent)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(button);

    lv_obj_set_size(button, w, h);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_style_radius(button, 18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x111B31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x18243D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_HOR, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x2A3E5E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, accent, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(button, lv_color_mix(lv_color_white(), accent, LV_OPA_30),
                                   LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(button, accent, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_GESTURE_BUBBLE);

    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF7FAFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(label);

    return button;
}

static lv_obj_t * ui_create_card_title(lv_obj_t *parent, const char *title, const char *subtitle, lv_color_t accent)
{
    lv_obj_t *title_obj = lv_label_create(parent);
    lv_label_set_text(title_obj, title);
    lv_obj_set_style_text_font(title_obj, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title_obj, accent, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(title_obj, 20, (subtitle != NULL && subtitle[0] != '\0') ? 18 : 22);

    if ((subtitle == NULL) || (subtitle[0] == '\0')) {
        return title_obj;
    }

    lv_obj_t *sub_obj = lv_label_create(parent);
    lv_label_set_text(sub_obj, subtitle);
    lv_obj_set_style_text_font(sub_obj, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(sub_obj, lv_color_hex(0x8EA3C1), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(sub_obj, 20, 46);

    return sub_obj;
}

static lv_obj_t * ui_create_sized_action_button(lv_obj_t *parent, const char *text,
                                                lv_coord_t w, lv_coord_t h,
                                                lv_color_t bg_start, lv_color_t bg_end, lv_color_t border)
{
    static bool transition_ready = false;
    static lv_style_transition_dsc_t transition_dsc;
    static const lv_style_prop_t transition_props[] = {
        LV_STYLE_BG_COLOR,
        LV_STYLE_BG_GRAD_COLOR,
        LV_STYLE_BORDER_COLOR,
        LV_STYLE_TRANSLATE_Y,
        0
    };

    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *button_label;

    if(!transition_ready) {
        lv_style_transition_dsc_init(&transition_dsc, transition_props, lv_anim_path_ease_out, 140, 0, NULL);
        transition_ready = true;
    }

    lv_obj_set_size(button, w, h);
    lv_obj_set_style_radius(button, 22, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, bg_start, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(button, bg_end, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_HOR, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, border, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transition(button, &transition_dsc, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_GESTURE_BUBBLE);

    lv_obj_set_style_bg_color(button, lv_color_hex(0xC43D3D), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0xE55E5E), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(button, lv_color_hex(0xFF9898), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(button, lv_color_hex(0xA92B2B), LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0xCB4D4D), LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(button, lv_color_hex(0xFFB0B0), LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_translate_y(button, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_translate_y(button, 0, LV_PART_MAIN | LV_STATE_CHECKED);

    button_label = lv_label_create(button);
    lv_label_set_text(button_label, text);
    lv_obj_set_style_text_font(button_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(button_label, lv_color_hex(0xF7FAFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(button_label);

    return button;
}

static lv_obj_t * ui_create_action_button(lv_obj_t *parent, const char *text,
                                          lv_color_t bg_start, lv_color_t bg_end, lv_color_t border)
{
    return ui_create_sized_action_button(parent, text, 178, 58, bg_start, bg_end, border);
}

static lv_obj_t * ui_create_menu_button(lv_obj_t *parent, lv_coord_t y, const char *title,
                                        const char *subtitle, lv_color_t accent)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *accent_obj;
    lv_obj_t *title_label;
    lv_obj_t *subtitle_label;
    lv_obj_t *arrow_label;

    lv_obj_set_size(button, 548, 50);
    lv_obj_set_pos(button, 18, y);
    lv_obj_set_style_radius(button, 18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x111B31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x18253F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_HOR, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x243654), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x1A2742), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x223456), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_flag(button, LV_OBJ_FLAG_GESTURE_BUBBLE);

    accent_obj = lv_obj_create(button);
    lv_obj_set_size(accent_obj, 6, 28);
    lv_obj_set_pos(accent_obj, 16, 11);
    lv_obj_clear_flag(accent_obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(accent_obj, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(accent_obj, accent, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(accent_obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    title_label = lv_label_create(button);
    lv_label_set_text(title_label, title);
    lv_obj_set_style_text_font(title_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0xF5F7FA), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(title_label, 34, 6);

    subtitle_label = lv_label_create(button);
    lv_label_set_text(subtitle_label, subtitle);
    lv_obj_set_style_text_font(subtitle_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(subtitle_label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(subtitle_label, 34, 26);

    arrow_label = lv_label_create(button);
    lv_label_set_text(arrow_label, ">");
    lv_obj_set_style_text_font(arrow_label, &lv_font_montserrat_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(arrow_label, accent, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(arrow_label, 516, 14);

    return button;
}

void setup_scr_screen(lv_ui *ui)
{
    lv_obj_t *status_bar;
    lv_obj_t *supply_card;
    lv_obj_t *load_card;
    lv_obj_t *voltage_bar;
    lv_obj_t *button_bar;

    ui->screen = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen, 800, 480);
    lv_obj_clear_flag(ui->screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen, lv_color_hex(0x08101E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui->screen, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui->screen, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen, lv_color_hex(0x0D1830), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui->screen_home_encoder_target = lv_btn_create(ui->screen);
    lv_obj_set_size(ui->screen_home_encoder_target, 1, 1);
    lv_obj_set_pos(ui->screen_home_encoder_target, 0, 0);
    lv_obj_set_style_bg_opa(ui->screen_home_encoder_target, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_home_encoder_target, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_home_encoder_target, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(ui->screen_home_encoder_target, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_width(ui->screen_home_encoder_target, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_shadow_width(ui->screen_home_encoder_target, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui->screen_home_encoder_target, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    status_bar = ui_create_card(ui->screen, 16, 12, 768, 66, lv_color_hex(0x0E172A), lv_color_hex(0x1F2C46));
    lv_obj_set_style_radius(status_bar, 28, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui->screen_label_time_value = ui_create_status_chip(status_bar, 12, 6, 92, "TIME", "08:30");
    ui->screen_label_date_value = ui_create_status_chip(status_bar, 110, 6, 110, "DATE", "Apr 02");
    ui->screen_label_city_value = ui_create_status_chip(status_bar, 226, 6, 112, "CITY", "Shanghai");
    lv_obj_set_width(ui->screen_label_city_value, 88);
    lv_label_set_long_mode(ui->screen_label_city_value, LV_LABEL_LONG_DOT);
    ui->screen_label_temp_value = ui_create_status_chip(status_bar, 344, 6, 88, "TEMP", "26 C");
    ui->screen_label_weather_value = ui_create_status_chip(status_bar, 438, 6, 112, "WEATHER", "Sunny");
    ui->screen_label_uv_value = ui_create_status_chip(status_bar, 556, 6, 72, "UV", "Low");
    ui->screen_label_wear_value = ui_create_status_chip(status_bar, 634, 6, 122, "WEAR", "Light coat");

    supply_card = ui_create_card(ui->screen, 16, 92, 626, 150, lv_color_hex(0x0D172A), lv_color_hex(0x213150));
    ui_create_card_title(supply_card, "Adjustable Power", "", lv_color_hex(0x73C7FF));
    ui_create_metric_block(supply_card, 20, 52, 144, "Output Voltage", "12.00 V", lv_color_hex(0x52C3FF),
                           &ui->screen_home_supply_voltage_panel,
                           NULL,
                           &ui->screen_label_supply_voltage_value);
    ui_create_metric_block(supply_card, 172, 52, 144, "Output Current", "1.50 A", lv_color_hex(0x74E6B8),
                           &ui->screen_home_supply_current_panel,
                           NULL,
                           &ui->screen_label_supply_current_value);
    ui_create_metric_block(supply_card, 324, 52, 144, "Output Power", "18.0 W", lv_color_hex(0xB9DD6A),
                           &ui->screen_home_supply_power_panel,
                           NULL,
                           &ui->screen_label_supply_power_value);
    ui->screen_home_supply_mode_btn = ui_create_home_control_button(supply_card, 488, 52, 118, 42, "CV",
                                                                    lv_color_hex(0x52C3FF));
    ui->screen_home_supply_output_btn = ui_create_home_control_button(supply_card, 488, 100, 118, 42, "Output",
                                                                      lv_color_hex(0x32B37D));

    load_card = ui_create_card(ui->screen, 16, 246, 626, 150, lv_color_hex(0x0D172A), lv_color_hex(0x213150));
    ui_create_card_title(load_card, "Load Unit", "", lv_color_hex(0xF6A04D));
    ui_create_metric_block(load_card, 20, 52, 144, "Load Voltage", "11.98 V", lv_color_hex(0xF4B057),
                           &ui->screen_home_load_voltage_panel,
                           &ui->screen_label_load_primary_title,
                           &ui->screen_label_load_voltage_value);
    ui_create_metric_block(load_card, 172, 52, 144, "Load Current", "1.48 A", lv_color_hex(0xFF7C70),
                           &ui->screen_home_load_current_panel,
                           NULL,
                           &ui->screen_label_load_current_value);
    ui_create_metric_block(load_card, 324, 52, 144, "Load Power", "18.0 W", lv_color_hex(0xFFD166),
                           &ui->screen_home_load_power_panel,
                           NULL,
                           &ui->screen_label_load_power_value);
    ui->screen_home_load_mode_btn = ui_create_home_control_button(load_card, 488, 52, 118, 42, "CC",
                                                                  lv_color_hex(0xF6A04D));
    ui->screen_home_load_output_btn = ui_create_home_control_button(load_card, 488, 100, 118, 42, "Output",
                                                                    lv_color_hex(0x32B37D));

    voltage_bar = lv_obj_create(ui->screen);
    lv_obj_set_size(voltage_bar, 126, 304);
    lv_obj_set_pos(voltage_bar, 658, 92);
    lv_obj_clear_flag(voltage_bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(voltage_bar, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(voltage_bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(voltage_bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_layout(voltage_bar, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(voltage_bar, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(voltage_bar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    ui->screen_btn_voltage_24v = ui_create_sized_action_button(voltage_bar, "24V", 126, 58,
                                                               lv_color_hex(0x1B3348), lv_color_hex(0x265A80), lv_color_hex(0x3E89B8));
    ui->screen_btn_voltage_12v = ui_create_sized_action_button(voltage_bar, "12V", 126, 58,
                                                               lv_color_hex(0x1C3A38), lv_color_hex(0x246B65), lv_color_hex(0x37A099));
    ui->screen_btn_voltage_5v = ui_create_sized_action_button(voltage_bar, "5V", 126, 58,
                                                              lv_color_hex(0x2F3421), lv_color_hex(0x5D6530), lv_color_hex(0x89934B));
    ui->screen_btn_voltage_3v3 = ui_create_sized_action_button(voltage_bar, "3.3V", 126, 58,
                                                               lv_color_hex(0x3B2A25), lv_color_hex(0x7A4D36), lv_color_hex(0xB3724E));

    button_bar = lv_obj_create(ui->screen);
    lv_obj_set_size(button_bar, 768, 58);
    lv_obj_set_pos(button_bar, 16, 410);
    lv_obj_clear_flag(button_bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(button_bar, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button_bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(button_bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_layout(button_bar, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(button_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(button_bar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    ui->screen_btn_no_off_1 = ui_create_action_button(button_bar, "NO/OFF",
                                                      lv_color_hex(0x1A2944), lv_color_hex(0x223A62), lv_color_hex(0x355785));
    ui->screen_btn_no_off_2 = ui_create_action_button(button_bar, "NO/OFF",
                                                      lv_color_hex(0x1C2840), lv_color_hex(0x29455D), lv_color_hex(0x3B6886));
    ui->screen_btn_no_off_3 = ui_create_action_button(button_bar, "NO/OFF",
                                                      lv_color_hex(0x31213C), lv_color_hex(0x4A2E57), lv_color_hex(0x684382));
    ui->screen_btn_no_off_4 = ui_create_action_button(button_bar, "NO/OFF",
                                                      lv_color_hex(0x26321E), lv_color_hex(0x3E5633), lv_color_hex(0x5B8048));

}

void setup_scr_screen_menu(lv_ui *ui)
{
    lv_obj_t *label;

    ui->screen_menu = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen_menu, 800, 480);
    lv_obj_clear_flag(ui->screen_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen_menu, lv_color_hex(0x07101D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen_menu, lv_color_hex(0x0B1B31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen_menu, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_menu, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui->screen_menu, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui->screen_menu_panel = ui_create_card(ui->screen_menu, 108, 24, 584, 432,
                                           lv_color_hex(0x0E172A), lv_color_hex(0x223250));
    lv_obj_set_style_radius(ui->screen_menu_panel, 28, LV_PART_MAIN | LV_STATE_DEFAULT);

    label = lv_label_create(ui->screen_menu_panel);
    lv_label_set_text(label, "Directory");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 22, 18);

    label = lv_label_create(ui->screen_menu_panel);
    lv_label_set_text(label, "Rotate to browse, press to enter, hold to go back");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x86A0C3), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 24, 56);

    ui->screen_menu_btn_supply = ui_create_menu_button(ui->screen_menu_panel, 104, "Adjustable Power",
                                                       "Voltage and current control", lv_color_hex(0x65C6FF));
    ui->screen_menu_btn_load = ui_create_menu_button(ui->screen_menu_panel, 172, "Load Unit",
                                                     "Current, power, and resistance", lv_color_hex(0xF6A04D));
    ui->screen_menu_btn_pomodoro = ui_create_menu_button(ui->screen_menu_panel, 240, "Pomodoro",
                                                         "Focus countdown", lv_color_hex(0x7EDAA4));
    ui->screen_menu_btn_wifi = ui_create_menu_button(ui->screen_menu_panel, 308, "Wi-Fi",
                                                     "Network list and connection", lv_color_hex(0x59D5D0));
    ui->screen_menu_btn_settings = ui_create_menu_button(ui->screen_menu_panel, 376, "Settings",
                                                         "System preferences", lv_color_hex(0xF37EA1));

}

static void ui_create_page_header(lv_obj_t *screen, const char *title, const char *subtitle, lv_color_t accent)
{
    lv_obj_t *header = ui_create_card(screen, 16, 12, 768, 68, lv_color_hex(0x0E172A), lv_color_hex(0x223250));
    lv_obj_t *title_label;
    lv_obj_t *subtitle_label;
    lv_obj_t *hint_chip;
    lv_obj_t *hint_label;

    title_label = lv_label_create(header);
    lv_label_set_text(title_label, title);
    lv_obj_set_width(title_label, 430);
    lv_label_set_long_mode(title_label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(title_label, 22, 10);

    subtitle_label = lv_label_create(header);
    lv_label_set_text(subtitle_label, subtitle);
    lv_obj_set_width(subtitle_label, 440);
    lv_label_set_long_mode(subtitle_label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(subtitle_label, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(subtitle_label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(subtitle_label, 24, 40);

    hint_chip = ui_create_card(header, 600, 14, 148, 38, lv_color_hex(0x121E35), lv_color_hex(0x314A73));
    lv_obj_set_style_radius(hint_chip, 19, LV_PART_MAIN | LV_STATE_DEFAULT);

    hint_label = lv_label_create(hint_chip);
    lv_label_set_text(hint_label, "HOLD: BACK");
    lv_obj_set_style_text_font(hint_label, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(hint_label, accent, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(hint_label);
}

static lv_obj_t *ui_create_select_button(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                                         const char *text, lv_color_t accent)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(button);

    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, h);
    lv_obj_set_style_radius(button, 18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x111B31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x18243D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_HOR, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x2A3E5E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, accent, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(button, lv_color_mix(lv_color_white(), accent, LV_OPA_30),
                                   LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(button, accent, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x1C2A45), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x0E1524), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x121B2B), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_border_color(button, lv_color_hex(0x243145), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_GESTURE_BUBBLE);

    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF7FAFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x66758D), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_center(label);

    return button;
}

static lv_obj_t *ui_create_command_button(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                                          const char *text, lv_color_t bg, lv_color_t border)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(button);

    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, h);
    lv_obj_set_style_radius(button, 18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, bg, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(button, lv_color_mix(lv_color_white(), bg, LV_OPA_20),
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_HOR, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, border, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_mix(lv_color_black(), bg, LV_OPA_30), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x0E1524), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x121B2B), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_border_color(button, lv_color_hex(0x243145), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_add_flag(button, LV_OBJ_FLAG_GESTURE_BUBBLE);

    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF6F8FC), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x66758D), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_center(label);

    return button;
}

static void ui_create_value_panel(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                                  const char *title, const char *value, lv_color_t accent, lv_obj_t **value_obj)
{
    lv_obj_t *panel = ui_create_card(parent, x, y, w, h, lv_color_hex(0x101A2F), lv_color_hex(0x263654));
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_t *bar = lv_obj_create(panel);
    const lv_font_t *value_font = &lv_font_montserrat_28;
    lv_coord_t value_y = 52;

    lv_obj_set_style_radius(panel, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B1324), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x1B283B), LV_PART_MAIN | LV_STATE_DISABLED);

    lv_obj_set_size(bar, 40, 4);
    lv_obj_set_pos(bar, 18, 16);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(bar, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(bar, accent, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x5B6577), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_border_width(bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_label_set_text(label, title);
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x64758F), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_pos(label, 18, 28);

    if (h <= 90) {
        value_font = &lv_font_montserrat_24;
        value_y = 40;
    }

    *value_obj = lv_label_create(panel);
    lv_label_set_text(*value_obj, value);
    lv_obj_set_style_text_font(*value_obj, value_font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(*value_obj, lv_color_hex(0xF7FAFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(*value_obj, lv_color_hex(0x8492A7), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_pos(*value_obj, 18, value_y);
}

void setup_scr_screen_supply(lv_ui *ui)
{
    lv_obj_t *left_card;
    lv_obj_t *right_card;
    lv_obj_t *label;

    ui->screen_supply = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen_supply, 800, 480);
    lv_obj_clear_flag(ui->screen_supply, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen_supply, lv_color_hex(0x08101E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen_supply, lv_color_hex(0x0D1830), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen_supply, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_supply, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_create_page_header(ui->screen_supply, "Adjustable Power",
                          "Set voltage or current limit, then control the output", lv_color_hex(0x65C6FF));

    left_card = ui_create_card(ui->screen_supply, 16, 90, 248, 350, lv_color_hex(0x0D172A), lv_color_hex(0x223250));
    right_card = ui_create_card(ui->screen_supply, 280, 90, 504, 350, lv_color_hex(0x0D172A), lv_color_hex(0x223250));

    ui_create_card_title(left_card, "Work Mode", "Choose CV or CC", lv_color_hex(0x65C6FF));
    ui->screen_supply_mode_cv = ui_create_select_button(left_card, 20, 78, 96, 46, "CV", lv_color_hex(0x65C6FF));
    ui->screen_supply_mode_cc = ui_create_select_button(left_card, 130, 78, 96, 46, "CC", lv_color_hex(0x65C6FF));

    label = lv_label_create(left_card);
    lv_label_set_text(label, "Status");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 20, 136);

    ui->screen_supply_status_mode = lv_label_create(left_card);
    lv_label_set_text(ui->screen_supply_status_mode, "Mode: Constant Voltage");
    lv_obj_set_style_text_font(ui->screen_supply_status_mode, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_supply_status_mode, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_supply_status_mode, 20, 162);

    ui->screen_supply_status_output = lv_label_create(left_card);
    lv_label_set_text(ui->screen_supply_status_output, "Output: Stopped");
    lv_obj_set_style_text_font(ui->screen_supply_status_output, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_supply_status_output, lv_color_hex(0xFF8A8A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_supply_status_output, 20, 190);

    ui->screen_supply_btn_start = ui_create_command_button(left_card, 20, 240, 206, 48, "Start Output",
                                                           lv_color_hex(0x1D845A), lv_color_hex(0x32B37D));
    ui->screen_supply_btn_stop = ui_create_command_button(left_card, 20, 294, 206, 48, "Stop Output",
                                                          lv_color_hex(0x8D3044), lv_color_hex(0xD05673));

    ui_create_card_title(right_card, "Setpoints", "Use buttons to tune output", lv_color_hex(0x7BD5FF));
    ui_create_value_panel(right_card, 20, 62, 228, 106, "Voltage Setpoint", "12.00 V",
                          lv_color_hex(0x5EC8FF), &ui->screen_supply_value_voltage);
    ui->screen_supply_btn_v_minus = ui_create_command_button(right_card, 270, 86, 96, 50, "V-",
                                                             lv_color_hex(0x22395D), lv_color_hex(0x4A7DB8));
    ui->screen_supply_btn_v_plus = ui_create_command_button(right_card, 382, 86, 96, 50, "V+",
                                                            lv_color_hex(0x20556C), lv_color_hex(0x3CAAD0));

    ui_create_value_panel(right_card, 20, 182, 228, 106, "Current Limit", "1.50 A",
                          lv_color_hex(0x79E7B2), &ui->screen_supply_value_current);
    ui->screen_supply_btn_i_minus = ui_create_command_button(right_card, 270, 206, 96, 50, "I-",
                                                             lv_color_hex(0x294252), lv_color_hex(0x4E8B9A));
    ui->screen_supply_btn_i_plus = ui_create_command_button(right_card, 382, 206, 96, 50, "I+",
                                                            lv_color_hex(0x225E47), lv_color_hex(0x3DBB88));
}

void setup_scr_screen_load(lv_ui *ui)
{
    lv_obj_t *left_card;
    lv_obj_t *right_card;
    lv_obj_t *label;

    ui->screen_load = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen_load, 800, 480);
    lv_obj_clear_flag(ui->screen_load, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen_load, lv_color_hex(0x08101E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen_load, lv_color_hex(0x0D1830), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen_load, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_load, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_create_page_header(ui->screen_load, "Load Unit",
                          "Tune current, power, or resistance, then control the load", lv_color_hex(0xF6A04D));

    left_card = ui_create_card(ui->screen_load, 16, 90, 248, 350, lv_color_hex(0x0D172A), lv_color_hex(0x223250));
    right_card = ui_create_card(ui->screen_load, 280, 90, 504, 350, lv_color_hex(0x0D172A), lv_color_hex(0x223250));

    ui_create_card_title(left_card, "Control Mode", "CC / CP / CR", lv_color_hex(0xF6A04D));
    ui->screen_load_mode_cc = ui_create_select_button(left_card, 18, 76, 64, 44, "CC", lv_color_hex(0xF6A04D));
    ui->screen_load_mode_cp = ui_create_select_button(left_card, 92, 76, 64, 44, "CP", lv_color_hex(0xF6A04D));
    ui->screen_load_mode_cr = ui_create_select_button(left_card, 166, 76, 64, 44, "CR", lv_color_hex(0xF6A04D));

    label = lv_label_create(left_card);
    lv_label_set_text(label, "Status");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 20, 136);

    ui->screen_load_status_mode = lv_label_create(left_card);
    lv_label_set_text(ui->screen_load_status_mode, "Mode: Constant Current");
    lv_obj_set_style_text_font(ui->screen_load_status_mode, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_load_status_mode, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_load_status_mode, 20, 162);

    ui->screen_load_status_output = lv_label_create(left_card);
    lv_label_set_text(ui->screen_load_status_output, "Output: Stopped");
    lv_obj_set_style_text_font(ui->screen_load_status_output, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_load_status_output, lv_color_hex(0xFF8A8A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_load_status_output, 20, 190);

    ui->screen_load_btn_start = ui_create_command_button(left_card, 20, 240, 206, 48, "Start Load",
                                                         lv_color_hex(0x1D845A), lv_color_hex(0x32B37D));
    ui->screen_load_btn_stop = ui_create_command_button(left_card, 20, 294, 206, 48, "Stop Load",
                                                        lv_color_hex(0x8D3044), lv_color_hex(0xD05673));

    ui_create_card_title(right_card, "Setpoints", "Adjust each channel independently", lv_color_hex(0xF6A04D));

    ui_create_value_panel(right_card, 18, 58, 220, 78, "Current", "1.20 A",
                          lv_color_hex(0xFDBA74), &ui->screen_load_value_current);
    ui->screen_load_btn_i_minus = ui_create_command_button(right_card, 256, 76, 88, 40, "I-",
                                                           lv_color_hex(0x3C2B1F), lv_color_hex(0xA86A2A));
    ui->screen_load_btn_i_plus = ui_create_command_button(right_card, 360, 76, 88, 40, "I+",
                                                          lv_color_hex(0x6B3D1E), lv_color_hex(0xF2994A));

    ui_create_value_panel(right_card, 18, 154, 220, 78, "Power", "15.0 W",
                          lv_color_hex(0xF9737A), &ui->screen_load_value_power);
    ui->screen_load_btn_p_minus = ui_create_command_button(right_card, 256, 172, 88, 40, "P-",
                                                           lv_color_hex(0x41242A), lv_color_hex(0xAD5666));
    ui->screen_load_btn_p_plus = ui_create_command_button(right_card, 360, 172, 88, 40, "P+",
                                                          lv_color_hex(0x6C2835), lv_color_hex(0xEC6279));

    ui_create_value_panel(right_card, 18, 250, 220, 78, "Resistance", "\x31\x30\x2E\x30\x20\xCE\xA9",
                          lv_color_hex(0x7DD3FC), &ui->screen_load_value_resistance);
    lv_obj_set_style_text_font(ui->screen_load_value_resistance, &ui_font_load_omega_24,
                               LV_PART_MAIN | LV_STATE_DEFAULT);
    ui->screen_load_btn_r_minus = ui_create_command_button(right_card, 256, 268, 88, 40, "R-",
                                                           lv_color_hex(0x22354C), lv_color_hex(0x5487B8));
    ui->screen_load_btn_r_plus = ui_create_command_button(right_card, 360, 268, 88, 40, "R+",
                                                          lv_color_hex(0x1F5260), lv_color_hex(0x4FC0E8));
}

static lv_obj_t *ui_create_wifi_slot(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w,
                                     const char *text, lv_color_t accent)
{
    lv_obj_t *button = ui_create_command_button(parent, x, y, w, 46, text, lv_color_hex(0x111B31), accent);
    lv_obj_t *label = lv_obj_get_child(button, 0);

    if (label != NULL) {
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_obj_set_width(label, w - 24);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 12, 0);
    }

    return button;
}

static void ui_create_setting_row(lv_obj_t *parent, lv_coord_t y, const char *title,
                                  const char *subtitle, lv_color_t accent, lv_obj_t **switch_obj)
{
    lv_obj_t *row = ui_create_card(parent, 18, y, 394, 82, lv_color_hex(0x101A2F), lv_color_hex(0x263654));
    lv_obj_t *title_label = lv_label_create(row);
    lv_obj_t *sub_label = lv_label_create(row);

    lv_label_set_text(title_label, title);
    lv_obj_set_style_text_font(title_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0xF7FAFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(title_label, 18, 16);

    lv_label_set_text(sub_label, subtitle);
    lv_obj_set_style_text_font(sub_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(sub_label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(sub_label, 18, 44);

    *switch_obj = lv_switch_create(row);
    lv_obj_set_pos(*switch_obj, 314, 22);
    lv_obj_set_style_bg_color(*switch_obj, lv_color_hex(0x142338), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(*switch_obj, accent, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(*switch_obj, lv_color_hex(0xF7FAFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_add_flag(*switch_obj, LV_OBJ_FLAG_GESTURE_BUBBLE);
}

void setup_scr_screen_wifi(lv_ui *ui)
{
    lv_obj_t *left_card;
    lv_obj_t *right_card;
    lv_obj_t *status_card;
    lv_obj_t *label;

    ui->screen_wifi = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen_wifi, 800, 480);
    lv_obj_clear_flag(ui->screen_wifi, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen_wifi, lv_color_hex(0x08101E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen_wifi, lv_color_hex(0x0D1830), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen_wifi, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_wifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_create_page_header(ui->screen_wifi, "Wi-Fi",
                          "The master controller will fill scan results later", lv_color_hex(0x59D5D0));

    ui->screen_wifi_btn_refresh = ui_create_command_button(ui->screen_wifi, 620, 22, 144, 42, "Refresh",
                                                           lv_color_hex(0x1F5D6C), lv_color_hex(0x46C9D7));

    left_card = ui_create_card(ui->screen_wifi, 16, 96, 376, 280, lv_color_hex(0x0D172A), lv_color_hex(0x223250));
    right_card = ui_create_card(ui->screen_wifi, 408, 96, 376, 280, lv_color_hex(0x0D172A), lv_color_hex(0x223250));
    status_card = ui_create_card(ui->screen_wifi, 16, 390, 768, 74, lv_color_hex(0x0D172A), lv_color_hex(0x223250));

    ui_create_card_title(left_card, "Available Networks", "Scanned hotspots", lv_color_hex(0x59D5D0));
    ui->screen_wifi_btn_avail_1 = ui_create_wifi_slot(left_card, 20, 72, 336, UI_WIFI_EMPTY_TEXT, lv_color_hex(0x59D5D0));
    ui->screen_wifi_btn_avail_2 = ui_create_wifi_slot(left_card, 20, 128, 336, UI_WIFI_EMPTY_TEXT, lv_color_hex(0x59D5D0));
    ui->screen_wifi_btn_avail_3 = ui_create_wifi_slot(left_card, 20, 184, 336, UI_WIFI_EMPTY_TEXT, lv_color_hex(0x59D5D0));

    ui_create_card_title(right_card, "Saved Networks", "Stored on controller", lv_color_hex(0x7BD5FF));
    ui->screen_wifi_btn_saved_1 = ui_create_wifi_slot(right_card, 20, 72, 336, UI_WIFI_EMPTY_TEXT, lv_color_hex(0x7BD5FF));
    ui->screen_wifi_btn_saved_2 = ui_create_wifi_slot(right_card, 20, 128, 336, UI_WIFI_EMPTY_TEXT, lv_color_hex(0x7BD5FF));

    label = lv_label_create(status_card);
    lv_label_set_text(label, "Status");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 20, 12);

    ui->screen_wifi_status_label = lv_label_create(status_card);
    lv_label_set_text(ui->screen_wifi_status_label, "No master-controller data yet. Available and saved lists are empty.");
    lv_obj_set_width(ui->screen_wifi_status_label, 720);
    lv_obj_set_style_text_font(ui->screen_wifi_status_label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_wifi_status_label, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_wifi_status_label, 20, 34);

    ui->screen_wifi_dialog = ui_create_card(ui->screen_wifi, 160, 98, 480, 154,
                                            lv_color_hex(0x121E35), lv_color_hex(0x3A4E72));
    lv_obj_add_flag(ui->screen_wifi_dialog, LV_OBJ_FLAG_HIDDEN);

    ui->screen_wifi_dialog_title = lv_label_create(ui->screen_wifi_dialog);
    lv_label_set_text(ui->screen_wifi_dialog_title, "Edit Network Name");
    lv_obj_set_style_text_font(ui->screen_wifi_dialog_title, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_wifi_dialog_title, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_wifi_dialog_title, 20, 16);

    ui->screen_wifi_textarea = lv_textarea_create(ui->screen_wifi_dialog);
    lv_obj_set_pos(ui->screen_wifi_textarea, 20, 50);
    lv_obj_set_size(ui->screen_wifi_textarea, 440, 44);
    lv_textarea_set_one_line(ui->screen_wifi_textarea, true);
    lv_textarea_set_placeholder_text(ui->screen_wifi_textarea, "Enter SSID");
    lv_obj_set_style_text_font(ui->screen_wifi_textarea, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui->screen_wifi_textarea, ui_cn_font(), LV_PART_TEXTAREA_PLACEHOLDER | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui->screen_wifi_textarea, lv_color_hex(0x0E172A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_wifi_textarea, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui->screen_wifi_textarea, lv_color_hex(0x3A5A86), LV_PART_MAIN | LV_STATE_DEFAULT);

    ui->screen_wifi_btn_save = ui_create_command_button(ui->screen_wifi_dialog, 20, 106, 208, 34, "Save",
                                                        lv_color_hex(0x1D845A), lv_color_hex(0x32B37D));
    ui->screen_wifi_btn_cancel = ui_create_command_button(ui->screen_wifi_dialog, 252, 106, 208, 34, "Cancel",
                                                          lv_color_hex(0x8D3044), lv_color_hex(0xD05673));

    ui->screen_wifi_keyboard = lv_keyboard_create(ui->screen_wifi);
    lv_obj_set_size(ui->screen_wifi_keyboard, 780, 170);
    lv_obj_set_pos(ui->screen_wifi_keyboard, 10, 300);
    lv_keyboard_set_mode(ui->screen_wifi_keyboard, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(ui->screen_wifi_keyboard, ui->screen_wifi_textarea);
    lv_obj_add_flag(ui->screen_wifi_keyboard, LV_OBJ_FLAG_HIDDEN);
}

void setup_scr_screen_pomodoro(lv_ui *ui)
{
    lv_obj_t *left_card;
    lv_obj_t *right_card;
    lv_obj_t *label;

    ui->screen_pomodoro = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen_pomodoro, 800, 480);
    lv_obj_clear_flag(ui->screen_pomodoro, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen_pomodoro, lv_color_hex(0x08101E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen_pomodoro, lv_color_hex(0x0D1830), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen_pomodoro, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_pomodoro, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_create_page_header(ui->screen_pomodoro, "Pomodoro",
                          "Simple focus timer", lv_color_hex(0x7EDAA4));

    left_card = ui_create_card(ui->screen_pomodoro, 16, 90, 460, 350, lv_color_hex(0x0D172A), lv_color_hex(0x223250));
    right_card = ui_create_card(ui->screen_pomodoro, 492, 90, 292, 350, lv_color_hex(0x0D172A), lv_color_hex(0x223250));

    ui_create_card_title(left_card, "Focus Timer", "Keep the current task clear and visible", lv_color_hex(0x7EDAA4));
    ui->screen_pomodoro_value_time = lv_label_create(left_card);
    lv_label_set_text(ui->screen_pomodoro_value_time, "25:00");
    lv_obj_set_style_text_font(ui->screen_pomodoro_value_time, &lv_font_montserrat_36, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_pomodoro_value_time, lv_color_hex(0xF7FAFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_pomodoro_value_time, 28, 112);

    ui->screen_pomodoro_status = lv_label_create(left_card);
    lv_label_set_text(ui->screen_pomodoro_status, "Ready for the next focus session");
    lv_obj_set_width(ui->screen_pomodoro_status, 404);
    lv_obj_set_style_text_font(ui->screen_pomodoro_status, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_pomodoro_status, lv_color_hex(0xB9C9DD), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_pomodoro_status, 28, 196);

    label = lv_label_create(right_card);
    lv_label_set_text(label, "Presets");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 22, 22);

    ui->screen_pomodoro_btn_15 = ui_create_select_button(right_card, 20, 56, 76, 44, "15m", lv_color_hex(0x7EDAA4));
    ui->screen_pomodoro_btn_25 = ui_create_select_button(right_card, 108, 56, 76, 44, "25m", lv_color_hex(0x7EDAA4));
    ui->screen_pomodoro_btn_50 = ui_create_select_button(right_card, 196, 56, 76, 44, "50m", lv_color_hex(0x7EDAA4));

    ui->screen_pomodoro_btn_start = ui_create_command_button(right_card, 22, 150, 248, 54, "Start",
                                                             lv_color_hex(0x1D845A), lv_color_hex(0x32B37D));
    ui->screen_pomodoro_btn_start_label = lv_obj_get_child(ui->screen_pomodoro_btn_start, 0);
    ui->screen_pomodoro_btn_reset = ui_create_command_button(right_card, 22, 218, 248, 54, "Reset",
                                                             lv_color_hex(0x8D3044), lv_color_hex(0xD05673));
}

void setup_scr_screen_settings(lv_ui *ui)
{
    lv_obj_t *left_card;
    lv_obj_t *right_card;
    lv_obj_t *label;

    ui->screen_settings = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen_settings, 800, 480);
    lv_obj_clear_flag(ui->screen_settings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen_settings, lv_color_hex(0x08101E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen_settings, lv_color_hex(0x0D1830), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen_settings, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_settings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_create_page_header(ui->screen_settings, "Settings",
                          "Choose city, contact details, and local sound feedback", lv_color_hex(0xF37EA1));

    left_card = ui_create_card(ui->screen_settings, 16, 96, 430, 360, lv_color_hex(0x0D172A), lv_color_hex(0x223250));
    right_card = ui_create_card(ui->screen_settings, 462, 96, 322, 360, lv_color_hex(0x0D172A), lv_color_hex(0x223250));

    ui_create_card_title(left_card, "Preferences", "Core local options", lv_color_hex(0xF37EA1));
    ui_create_setting_row(left_card, 70, "Key Feedback", "Enable or disable buzzer feedback",
                          lv_color_hex(0x7BD5FF), &ui->screen_settings_switch_beep);
    ui->screen_settings_btn_calibrate = ui_create_command_button(left_card, 18, 172, 394, 62, "Choose City",
                                                                 lv_color_hex(0x233455), lv_color_hex(0x5675B2));
    ui->screen_settings_btn_about = ui_create_command_button(left_card, 18, 252, 394, 62, "Contact Us",
                                                             lv_color_hex(0x2D2D55), lv_color_hex(0x8D7BE5));

    ui_create_card_title(right_card, "System Info", "Current profile and support", lv_color_hex(0xF37EA1));

    label = lv_label_create(right_card);
    lv_label_set_text(label, "Current City");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 24, 84);

    ui->screen_settings_label_city = lv_label_create(right_card);
    lv_label_set_text(ui->screen_settings_label_city, "Shanghai");
    lv_obj_set_width(ui->screen_settings_label_city, 270);
    lv_label_set_long_mode(ui->screen_settings_label_city, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(ui->screen_settings_label_city, &lv_font_montserrat_24, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_settings_label_city, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_settings_label_city, 24, 108);

    label = lv_label_create(right_card);
    lv_label_set_text(label,
                      "Use Choose City to switch the weather location.\nUse Contact Us for support details.");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xB9C9DD), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_width(label, 270);
    lv_obj_set_pos(label, 24, 192);
}

void setup_scr_screen_city(lv_ui *ui)
{
    lv_obj_t *card;
    lv_obj_t *list_title;
    lv_obj_t *index_title;

    ui->screen_city = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen_city, 800, 480);
    lv_obj_clear_flag(ui->screen_city, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen_city, lv_color_hex(0x08101E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen_city, lv_color_hex(0x0D1830), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen_city, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_city, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_create_page_header(ui->screen_city, "Choose City",
                          "Select the city used by the home weather bar", lv_color_hex(0x7BD5FF));

    card = ui_create_card(ui->screen_city, 16, 96, 768, 360, lv_color_hex(0x0D172A), lv_color_hex(0x223250));
    ui_create_card_title(card, "Cities", "Browse the national catalog and press to apply", lv_color_hex(0x7BD5FF));

    ui->screen_city_label_current = lv_label_create(card);
    lv_label_set_text(ui->screen_city_label_current, "Current City: Shanghai");
    lv_obj_set_width(ui->screen_city_label_current, 520);
    lv_label_set_long_mode(ui->screen_city_label_current, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(ui->screen_city_label_current, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui->screen_city_label_current, lv_color_hex(0xF6F8FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui->screen_city_label_current, 22, 72);

    list_title = lv_label_create(card);
    lv_label_set_text(list_title, "City List");
    lv_obj_set_style_text_font(list_title, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(list_title, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(list_title, 22, 104);

    index_title = lv_label_create(card);
    lv_label_set_text(index_title, "Index");
    lv_obj_set_style_text_font(index_title, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(index_title, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(index_title, 660, 104);

    ui->screen_city_list = lv_obj_create(card);
    lv_obj_set_pos(ui->screen_city_list, 22, 128);
    lv_obj_set_size(ui->screen_city_list, 616, 218);
    lv_obj_set_style_radius(ui->screen_city_list, 18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui->screen_city_list, lv_color_hex(0x101A2F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui->screen_city_list, lv_color_hex(0x263654), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_city_list, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(ui->screen_city_list, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(ui->screen_city_list, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(ui->screen_city_list, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(ui->screen_city_list, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(ui->screen_city_list, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(ui->screen_city_list, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollbar_mode(ui->screen_city_list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_layout(ui->screen_city_list, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(ui->screen_city_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(ui->screen_city_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);

    ui->screen_city_index_panel = lv_obj_create(card);
    lv_obj_set_pos(ui->screen_city_index_panel, 652, 128);
    lv_obj_set_size(ui->screen_city_index_panel, 96, 218);
    lv_obj_set_style_radius(ui->screen_city_index_panel, 18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui->screen_city_index_panel, lv_color_hex(0x101A2F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui->screen_city_index_panel, lv_color_hex(0x263654), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_city_index_panel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(ui->screen_city_index_panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(ui->screen_city_index_panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(ui->screen_city_index_panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(ui->screen_city_index_panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(ui->screen_city_index_panel, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(ui->screen_city_index_panel, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(ui->screen_city_index_panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollbar_mode(ui->screen_city_index_panel, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_layout(ui->screen_city_index_panel, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(ui->screen_city_index_panel, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(ui->screen_city_index_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
}

void setup_scr_screen_contact(lv_ui *ui)
{
    lv_obj_t *card;
    lv_obj_t *label;

    ui->screen_contact = lv_obj_create(NULL);
    lv_obj_set_size(ui->screen_contact, 800, 480);
    lv_obj_clear_flag(ui->screen_contact, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui->screen_contact, lv_color_hex(0x08101E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui->screen_contact, lv_color_hex(0x0D1830), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(ui->screen_contact, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui->screen_contact, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_create_page_header(ui->screen_contact, "Contact Us",
                          "Support and feedback channel", lv_color_hex(0xD59BFF));

    card = ui_create_card(ui->screen_contact, 120, 116, 560, 248, lv_color_hex(0x0D172A), lv_color_hex(0x223250));
    ui_create_card_title(card, "Email", "Reach out any time and I will reply when available", lv_color_hex(0xD59BFF));

    label = lv_label_create(card);
    lv_label_set_text(label, "Support Mailbox");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x8BA1C0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 24, 92);

    ui->screen_contact_btn_email = ui_create_command_button(card, 24, 126, 512, 60,
                                                            "x",
                                                            lv_color_hex(0x2D2D55), lv_color_hex(0x8D7BE5));

    label = lv_label_create(card);
    lv_label_set_text(label, "You can keep this page as the default support reference.");
    lv_obj_set_style_text_font(label, ui_cn_font(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xB9C9DD), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(label, 24, 198);
}
