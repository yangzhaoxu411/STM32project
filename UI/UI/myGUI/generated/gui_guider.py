# Copyright 2026 NXP
# NXP Proprietary. This software is owned or controlled by NXP and may only be used strictly in
# accordance with the applicable license terms. By expressly accepting such terms or by downloading, installing,
# activating and/or otherwise using the software, you are agreeing that you have read, and that you agree to
# comply with and are bound by, such license terms.  If you do not agree to be bound by the applicable license
# terms, then you may not retain, install, activate or otherwise use the software.

import SDL
import utime as time
import usys as sys
import lvgl as lv
import lodepng as png
import ustruct
import fs_driver

lv.init()
SDL.init(w=800,h=480)

# Register SDL display driver.
disp_buf1 = lv.disp_draw_buf_t()
buf1_1 = bytearray(800*480*4)
disp_buf1.init(buf1_1, None, len(buf1_1)//4)
disp_drv = lv.disp_drv_t()
disp_drv.init()
disp_drv.draw_buf = disp_buf1
disp_drv.flush_cb = SDL.monitor_flush
disp_drv.hor_res = 800
disp_drv.ver_res = 480
disp_drv.register()

# Regsiter SDL mouse driver
indev_drv = lv.indev_drv_t()
indev_drv.init()
indev_drv.type = lv.INDEV_TYPE.POINTER
indev_drv.read_cb = SDL.mouse_read
indev_drv.register()

fs_drv = lv.fs_drv_t()
fs_driver.fs_register(fs_drv, 'Z')

# Below: Taken from https://github.com/lvgl/lv_binding_micropython/blob/master/driver/js/imagetools.py#L22-L94

COLOR_SIZE = lv.color_t.__SIZE__
COLOR_IS_SWAPPED = hasattr(lv.color_t().ch,'green_h')

class lodepng_error(RuntimeError):
    def __init__(self, err):
        if type(err) is int:
            super().__init__(png.error_text(err))
        else:
            super().__init__(err)

# Parse PNG file header
# Taken from https://github.com/shibukawa/imagesize_py/blob/ffef30c1a4715c5acf90e8945ceb77f4a2ed2d45/imagesize.py#L63-L85

def get_png_info(decoder, src, header):
    # Only handle variable image types

    if lv.img.src_get_type(src) != lv.img.SRC.VARIABLE:
        return lv.RES.INV

    data = lv.img_dsc_t.__cast__(src).data
    if data == None:
        return lv.RES.INV

    png_header = bytes(data.__dereference__(24))

    if png_header.startswith(b'\211PNG\r\n\032\n'):
        if png_header[12:16] == b'IHDR':
            start = 16
        # Maybe this is for an older PNG version.
        else:
            start = 8
        try:
            width, height = ustruct.unpack(">LL", png_header[start:start+8])
        except ustruct.error:
            return lv.RES.INV
    else:
        return lv.RES.INV

    header.always_zero = 0
    header.w = width
    header.h = height
    header.cf = lv.img.CF.TRUE_COLOR_ALPHA

    return lv.RES.OK

def convert_rgba8888_to_bgra8888(img_view):
    for i in range(0, len(img_view), lv.color_t.__SIZE__):
        ch = lv.color_t.__cast__(img_view[i:i]).ch
        ch.red, ch.blue = ch.blue, ch.red

# Read and parse PNG file

def open_png(decoder, dsc):
    img_dsc = lv.img_dsc_t.__cast__(dsc.src)
    png_data = img_dsc.data
    png_size = img_dsc.data_size
    png_decoded = png.C_Pointer()
    png_width = png.C_Pointer()
    png_height = png.C_Pointer()
    error = png.decode32(png_decoded, png_width, png_height, png_data, png_size)
    if error:
        raise lodepng_error(error)
    img_size = png_width.int_val * png_height.int_val * 4
    img_data = png_decoded.ptr_val
    img_view = img_data.__dereference__(img_size)

    if COLOR_SIZE == 4:
        convert_rgba8888_to_bgra8888(img_view)
    else:
        raise lodepng_error("Error: Color mode not supported yet!")

    dsc.img_data = img_data
    return lv.RES.OK

# Above: Taken from https://github.com/lvgl/lv_binding_micropython/blob/master/driver/js/imagetools.py#L22-L94

decoder = lv.img.decoder_create()
decoder.info_cb = get_png_info
decoder.open_cb = open_png

def anim_x_cb(obj, v):
    obj.set_x(v)

def anim_y_cb(obj, v):
    obj.set_y(v)

def anim_width_cb(obj, v):
    obj.set_width(v)

def anim_height_cb(obj, v):
    obj.set_height(v)

def anim_img_zoom_cb(obj, v):
    obj.set_zoom(v)

def anim_img_rotate_cb(obj, v):
    obj.set_angle(v)

global_font_cache = {}
def test_font(font_family, font_size):
    global global_font_cache
    if font_family + str(font_size) in global_font_cache:
        return global_font_cache[font_family + str(font_size)]
    if font_size % 2:
        candidates = [
            (font_family, font_size),
            (font_family, font_size-font_size%2),
            (font_family, font_size+font_size%2),
            ("montserrat", font_size-font_size%2),
            ("montserrat", font_size+font_size%2),
            ("montserrat", 16)
        ]
    else:
        candidates = [
            (font_family, font_size),
            ("montserrat", font_size),
            ("montserrat", 16)
        ]
    for (family, size) in candidates:
        try:
            if eval(f'lv.font_{family}_{size}'):
                global_font_cache[font_family + str(font_size)] = eval(f'lv.font_{family}_{size}')
                if family != font_family or size != font_size:
                    print(f'WARNING: lv.font_{family}_{size} is used!')
                return eval(f'lv.font_{family}_{size}')
        except AttributeError:
            try:
                load_font = lv.font_load(f"Z:MicroPython/lv_font_{family}_{size}.fnt")
                global_font_cache[font_family + str(font_size)] = load_font
                return load_font
            except:
                if family == font_family and size == font_size:
                    print(f'WARNING: lv.font_{family}_{size} is NOT supported!')

global_image_cache = {}
def load_image(file):
    global global_image_cache
    if file in global_image_cache:
        return global_image_cache[file]
    try:
        with open(file,'rb') as f:
            data = f.read()
    except:
        print(f'Could not open {file}')
        sys.exit()

    img = lv.img_dsc_t({
        'data_size': len(data),
        'data': data
    })
    global_image_cache[file] = img
    return img

def calendar_event_handler(e,obj):
    code = e.get_code()

    if code == lv.EVENT.VALUE_CHANGED:
        source = e.get_current_target()
        date = lv.calendar_date_t()
        if source.get_pressed_date(date) == lv.RES.OK:
            source.set_highlighted_dates([date], 1)

def spinbox_increment_event_cb(e, obj):
    code = e.get_code()
    if code == lv.EVENT.SHORT_CLICKED or code == lv.EVENT.LONG_PRESSED_REPEAT:
        obj.increment()
def spinbox_decrement_event_cb(e, obj):
    code = e.get_code()
    if code == lv.EVENT.SHORT_CLICKED or code == lv.EVENT.LONG_PRESSED_REPEAT:
        obj.decrement()

def digital_clock_cb(timer, obj, current_time, show_second, use_ampm):
    hour = int(current_time[0])
    minute = int(current_time[1])
    second = int(current_time[2])
    ampm = current_time[3]
    second = second + 1
    if second == 60:
        second = 0
        minute = minute + 1
        if minute == 60:
            minute = 0
            hour = hour + 1
            if use_ampm:
                if hour == 12:
                    if ampm == 'AM':
                        ampm = 'PM'
                    elif ampm == 'PM':
                        ampm = 'AM'
                if hour > 12:
                    hour = hour % 12
    hour = hour % 24
    if use_ampm:
        if show_second:
            obj.set_text("%d:%02d:%02d %s" %(hour, minute, second, ampm))
        else:
            obj.set_text("%d:%02d %s" %(hour, minute, ampm))
    else:
        if show_second:
            obj.set_text("%d:%02d:%02d" %(hour, minute, second))
        else:
            obj.set_text("%d:%02d" %(hour, minute))
    current_time[0] = hour
    current_time[1] = minute
    current_time[2] = second
    current_time[3] = ampm

def analog_clock_cb(timer, obj):
    datetime = time.localtime()
    hour = datetime[3]
    if hour >= 12: hour = hour - 12
    obj.set_time(hour, datetime[4], datetime[5])

def datetext_event_handler(e, obj):
    code = e.get_code()
    target = e.get_target()
    if code == lv.EVENT.FOCUSED:
        if obj is None:
            bg = lv.layer_top()
            bg.add_flag(lv.obj.FLAG.CLICKABLE)
            obj = lv.calendar(bg)
            scr = target.get_screen()
            scr_height = scr.get_height()
            scr_width = scr.get_width()
            obj.set_size(int(scr_width * 0.8), int(scr_height * 0.8))
            datestring = target.get_text()
            year = int(datestring.split('/')[0])
            month = int(datestring.split('/')[1])
            day = int(datestring.split('/')[2])
            obj.set_showed_date(year, month)
            highlighted_days=[lv.calendar_date_t({'year':year, 'month':month, 'day':day})]
            obj.set_highlighted_dates(highlighted_days, 1)
            obj.align(lv.ALIGN.CENTER, 0, 0)
            lv.calendar_header_arrow(obj)
            obj.add_event_cb(lambda e: datetext_calendar_event_handler(e, target), lv.EVENT.ALL, None)
            scr.update_layout()

def datetext_calendar_event_handler(e, obj):
    code = e.get_code()
    target = e.get_current_target()
    if code == lv.EVENT.VALUE_CHANGED:
        date = lv.calendar_date_t()
        if target.get_pressed_date(date) == lv.RES.OK:
            obj.set_text(f"{date.year}/{date.month}/{date.day}")
            bg = lv.layer_top()
            bg.clear_flag(lv.obj.FLAG.CLICKABLE)
            bg.set_style_bg_opa(lv.OPA.TRANSP, 0)
            target.delete()

# Create screen
screen = lv.obj()
screen.set_size(800, 480)
screen.set_scrollbar_mode(lv.SCROLLBAR_MODE.OFF)
# Set style for screen, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen.set_style_bg_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen.set_style_bg_color(lv.color_hex(0x000000), lv.PART.MAIN|lv.STATE.DEFAULT)
screen.set_style_bg_grad_dir(lv.GRAD_DIR.NONE, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_USB2
screen_USB2 = lv.btn(screen)
screen_USB2_label = lv.label(screen_USB2)
screen_USB2_label.set_text("USB2")
screen_USB2_label.set_long_mode(lv.label.LONG.WRAP)
screen_USB2_label.set_width(lv.pct(100))
screen_USB2_label.align(lv.ALIGN.CENTER, 0, 0)
screen_USB2.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_USB2.set_pos(326, 419)
screen_USB2.set_size(140, 50)
# Set style for screen_USB2, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_USB2.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_border_width(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_border_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_border_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_border_side(lv.BORDER_SIDE.FULL, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_text_font(test_font("montserratMedium", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB2.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_USB1
screen_USB1 = lv.btn(screen)
screen_USB1_label = lv.label(screen_USB1)
screen_USB1_label.set_text("USB1")
screen_USB1_label.set_long_mode(lv.label.LONG.WRAP)
screen_USB1_label.set_width(lv.pct(100))
screen_USB1_label.align(lv.ALIGN.CENTER, 0, 0)
screen_USB1.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_USB1.set_pos(161, 419)
screen_USB1.set_size(140, 50)
# Set style for screen_USB1, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_USB1.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_border_width(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_border_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_border_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_border_side(lv.BORDER_SIDE.FULL, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_text_font(test_font("montserratMedium", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB1.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_USB3
screen_USB3 = lv.btn(screen)
screen_USB3_label = lv.label(screen_USB3)
screen_USB3_label.set_text("USB3")
screen_USB3_label.set_long_mode(lv.label.LONG.WRAP)
screen_USB3_label.set_width(lv.pct(100))
screen_USB3_label.align(lv.ALIGN.CENTER, 0, 0)
screen_USB3.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_USB3.set_pos(494, 416)
screen_USB3.set_size(140, 50)
# Set style for screen_USB3, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_USB3.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_border_width(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_border_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_border_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_border_side(lv.BORDER_SIDE.FULL, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_text_font(test_font("montserratMedium", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_USB3.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_typec
screen_typec = lv.btn(screen)
screen_typec_label = lv.label(screen_typec)
screen_typec_label.set_text("TYPC")
screen_typec_label.set_long_mode(lv.label.LONG.WRAP)
screen_typec_label.set_width(lv.pct(100))
screen_typec_label.align(lv.ALIGN.CENTER, 0, 0)
screen_typec.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_typec.set_pos(652, 415)
screen_typec.set_size(147, 50)
# Set style for screen_typec, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_typec.set_style_bg_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_bg_color(lv.color_hex(0x000000), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_bg_grad_dir(lv.GRAD_DIR.NONE, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_border_width(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_border_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_border_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_border_side(lv.BORDER_SIDE.FULL, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_text_font(test_font("montserratMedium", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_typec.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_fuzai_I
screen_fuzai_I = lv.label(screen)
screen_fuzai_I.set_text("电流：00.00A")
screen_fuzai_I.set_long_mode(lv.label.LONG.WRAP)
screen_fuzai_I.set_width(lv.pct(100))
screen_fuzai_I.set_pos(30, 210)
screen_fuzai_I.set_size(186, 30)
# Set style for screen_fuzai_I, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_fuzai_I.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_text_font(test_font("SourceHanSerifSC_Regular", 25), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_I.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_fuzai_v
screen_fuzai_v = lv.label(screen)
screen_fuzai_v.set_text("电压：00.00V")
screen_fuzai_v.set_long_mode(lv.label.LONG.WRAP)
screen_fuzai_v.set_width(lv.pct(100))
screen_fuzai_v.set_pos(30, 155)
screen_fuzai_v.set_size(191, 30)
# Set style for screen_fuzai_v, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_fuzai_v.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_text_font(test_font("SourceHanSerifSC_Regular", 25), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_v.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_fuzai_P
screen_fuzai_P = lv.label(screen)
screen_fuzai_P.set_text("功率：00.00W")
screen_fuzai_P.set_long_mode(lv.label.LONG.WRAP)
screen_fuzai_P.set_width(lv.pct(100))
screen_fuzai_P.set_pos(30, 265)
screen_fuzai_P.set_size(230, 30)
# Set style for screen_fuzai_P, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_fuzai_P.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_text_font(test_font("SourceHanSerifSC_Regular", 25), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_P.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_fuzai_T
screen_fuzai_T = lv.label(screen)
screen_fuzai_T.set_text("温度：00.00℃")
screen_fuzai_T.set_long_mode(lv.label.LONG.WRAP)
screen_fuzai_T.set_width(lv.pct(100))
screen_fuzai_T.set_pos(30, 320)
screen_fuzai_T.set_size(185, 30)
# Set style for screen_fuzai_T, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_fuzai_T.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_text_font(test_font("SourceHanSerifSC_Regular", 25), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_fuzai_T.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_label_6
screen_label_6 = lv.label(screen)
screen_label_6.set_text("可调电源")
screen_label_6.set_long_mode(lv.label.LONG.WRAP)
screen_label_6.set_width(lv.pct(100))
screen_label_6.set_pos(410, 85)
screen_label_6.set_size(130, 40)
# Set style for screen_label_6, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_label_6.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_text_color(lv.color_hex(0x61f5ca), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_text_font(test_font("SourceHanSerifSC_Regular", 30), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_6.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_label_2
screen_label_2 = lv.label(screen)
screen_label_2.set_text("负载机")
screen_label_2.set_long_mode(lv.label.LONG.WRAP)
screen_label_2.set_width(lv.pct(100))
screen_label_2.set_pos(10, 85)
screen_label_2.set_size(100, 40)
# Set style for screen_label_2, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_label_2.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_text_color(lv.color_hex(0xf56177), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_text_font(test_font("SourceHanSerifSC_Regular", 30), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_2.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_day
screen_day = lv.label(screen)
screen_day.set_text("2026/12/22")
screen_day.set_long_mode(lv.label.LONG.WRAP)
screen_day.set_width(lv.pct(100))
screen_day.set_pos(-6, 19)
screen_day.set_size(132, 32)
# Set style for screen_day, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_day.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_text_font(test_font("SourceHanSerifSC_Regular", 20), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_day.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_time
screen_time = lv.label(screen)
screen_time.set_text("12：59：59")
screen_time.set_long_mode(lv.label.LONG.WRAP)
screen_time.set_width(lv.pct(100))
screen_time.set_pos(138, 19)
screen_time.set_size(132, 32)
# Set style for screen_time, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_time.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_text_font(test_font("SourceHanSerifSC_Regular", 20), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_time.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_temperature
screen_temperature = lv.label(screen)
screen_temperature.set_text("温度：00℃")
screen_temperature.set_long_mode(lv.label.LONG.WRAP)
screen_temperature.set_width(lv.pct(100))
screen_temperature.set_pos(270, 19)
screen_temperature.set_size(132, 32)
# Set style for screen_temperature, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_temperature.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_text_font(test_font("SourceHanSerifSC_Regular", 20), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_temperature.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_shidu
screen_shidu = lv.label(screen)
screen_shidu.set_text("湿度：00")
screen_shidu.set_long_mode(lv.label.LONG.WRAP)
screen_shidu.set_width(lv.pct(100))
screen_shidu.set_pos(410, 19)
screen_shidu.set_size(132, 32)
# Set style for screen_shidu, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_shidu.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_text_font(test_font("SourceHanSerifSC_Regular", 20), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_shidu.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_climate
screen_climate = lv.label(screen)
screen_climate.set_text("天气：")
screen_climate.set_long_mode(lv.label.LONG.WRAP)
screen_climate.set_width(lv.pct(100))
screen_climate.set_pos(552, 19)
screen_climate.set_size(66, 32)
# Set style for screen_climate, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_climate.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_text_font(test_font("SourceHanSerifSC_Regular", 20), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_climate.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_line_1
screen_line_1 = lv.line(screen)
screen_line_1_line_points = [{"x":0, "y":0},{"x":0, "y":60},]
screen_line_1.set_points(screen_line_1_line_points, 2)
screen_line_1.set_pos(397, 3)
screen_line_1.set_size(29, 60)
# Set style for screen_line_1, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_line_1.set_style_line_width(2, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_1.set_style_line_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_1.set_style_line_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_1.set_style_line_rounded(True, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_line_2
screen_line_2 = lv.line(screen)
screen_line_2_line_points = [{"x":0, "y":0},{"x":0, "y":60},]
screen_line_2.set_points(screen_line_2_line_points, 2)
screen_line_2.set_pos(535, 3)
screen_line_2.set_size(13, 60)
# Set style for screen_line_2, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_line_2.set_style_line_width(2, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_2.set_style_line_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_2.set_style_line_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_2.set_style_line_rounded(True, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_line_3
screen_line_3 = lv.line(screen)
screen_line_3_line_points = [{"x":0, "y":0},{"x":0, "y":60},]
screen_line_3.set_points(screen_line_3_line_points, 2)
screen_line_3.set_pos(256, 3)
screen_line_3.set_size(9, 60)
# Set style for screen_line_3, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_line_3.set_style_line_width(2, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_3.set_style_line_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_3.set_style_line_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_3.set_style_line_rounded(True, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_line_4
screen_line_4 = lv.line(screen)
screen_line_4_line_points = [{"x":0, "y":0},{"x":0, "y":60},]
screen_line_4.set_points(screen_line_4_line_points, 2)
screen_line_4.set_pos(132, 3)
screen_line_4.set_size(15, 60)
# Set style for screen_line_4, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_line_4.set_style_line_width(2, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_4.set_style_line_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_4.set_style_line_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_4.set_style_line_rounded(True, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_line_5
screen_line_5 = lv.line(screen)
screen_line_5_line_points = [{"x":0, "y":0},{"x":1000, "y":0},]
screen_line_5.set_points(screen_line_5_line_points, 2)
screen_line_5.set_pos(0, 66)
screen_line_5.set_size(800, 23)
# Set style for screen_line_5, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_line_5.set_style_line_width(2, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_5.set_style_line_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_5.set_style_line_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_5.set_style_line_rounded(True, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_line_6
screen_line_6 = lv.line(screen)
screen_line_6_line_points = [{"x":0, "y":0},{"x":1000, "y":0},]
screen_line_6.set_points(screen_line_6_line_points, 2)
screen_line_6.set_pos(-2, 399)
screen_line_6.set_size(800, 4)
# Set style for screen_line_6, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_line_6.set_style_line_width(2, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_6.set_style_line_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_6.set_style_line_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_6.set_style_line_rounded(True, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_line_7
screen_line_7 = lv.line(screen)
screen_line_7_line_points = [{"x":0, "y":0},{"x":0, "y":400},]
screen_line_7.set_points(screen_line_7_line_points, 2)
screen_line_7.set_pos(401, 66)
screen_line_7.set_size(31, 329)
# Set style for screen_line_7, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_line_7.set_style_line_width(2, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_7.set_style_line_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_7.set_style_line_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_7.set_style_line_rounded(True, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_dianyuan_P
screen_dianyuan_P = lv.label(screen)
screen_dianyuan_P.set_text("功率：00.00W")
screen_dianyuan_P.set_long_mode(lv.label.LONG.WRAP)
screen_dianyuan_P.set_width(lv.pct(100))
screen_dianyuan_P.set_pos(430, 265)
screen_dianyuan_P.set_size(230, 30)
# Set style for screen_dianyuan_P, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_dianyuan_P.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_text_font(test_font("SourceHanSerifSC_Regular", 25), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_P.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_dianyuan_I
screen_dianyuan_I = lv.label(screen)
screen_dianyuan_I.set_text("电流：00.00A")
screen_dianyuan_I.set_long_mode(lv.label.LONG.WRAP)
screen_dianyuan_I.set_width(lv.pct(100))
screen_dianyuan_I.set_pos(430, 210)
screen_dianyuan_I.set_size(186, 30)
# Set style for screen_dianyuan_I, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_dianyuan_I.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_text_font(test_font("SourceHanSerifSC_Regular", 25), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_I.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_dianyuan_V
screen_dianyuan_V = lv.label(screen)
screen_dianyuan_V.set_text("电压：00.00V")
screen_dianyuan_V.set_long_mode(lv.label.LONG.WRAP)
screen_dianyuan_V.set_width(lv.pct(100))
screen_dianyuan_V.set_pos(430, 155)
screen_dianyuan_V.set_size(191, 30)
# Set style for screen_dianyuan_V, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_dianyuan_V.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_text_font(test_font("SourceHanSerifSC_Regular", 25), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_text_align(lv.TEXT_ALIGN.LEFT, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_dianyuan_V.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_btn_1
screen_btn_1 = lv.btn(screen)
screen_btn_1_label = lv.label(screen_btn_1)
screen_btn_1_label.set_text("番茄钟")
screen_btn_1_label.set_long_mode(lv.label.LONG.WRAP)
screen_btn_1_label.set_width(lv.pct(100))
screen_btn_1_label.align(lv.ALIGN.CENTER, 0, 0)
screen_btn_1.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_btn_1.set_pos(4, 399)
screen_btn_1.set_size(55, 43)
# Set style for screen_btn_1, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_btn_1.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_1.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_1.set_style_text_color(lv.color_hex(0xffbf95), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_1.set_style_text_font(test_font("SourceHanSerifSC_Regular", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_1.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_1.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_1.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_1.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_label_7
screen_label_7 = lv.label(screen)
screen_label_7.set_text("12：59：59")
screen_label_7.set_long_mode(lv.label.LONG.WRAP)
screen_label_7.set_width(lv.pct(100))
screen_label_7.set_pos(10, 442)
screen_label_7.set_size(132, 32)
# Set style for screen_label_7, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_label_7.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_text_font(test_font("SourceHanSerifSC_Regular", 20), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_7.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_line_8
screen_line_8 = lv.line(screen)
screen_line_8_line_points = [{"x":0, "y":0},{"x":0, "y":60},]
screen_line_8.set_points(screen_line_8_line_points, 2)
screen_line_8.set_pos(660, 3)
screen_line_8.set_size(21, 60)
# Set style for screen_line_8, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_line_8.set_style_line_width(2, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_8.set_style_line_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_8.set_style_line_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_line_8.set_style_line_rounded(True, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_label_8
screen_label_8 = lv.label(screen)
screen_label_8.set_text("")
screen_label_8.set_long_mode(lv.label.LONG.WRAP)
screen_label_8.set_width(lv.pct(100))
screen_label_8.set_pos(664, 19)
screen_label_8.set_size(134, 40)
# Set style for screen_label_8, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_label_8.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_text_font(test_font("SourceHanSerifSC_Regular", 20), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_label_8.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_btn_2
screen_btn_2 = lv.btn(screen)
screen_btn_2_label = lv.label(screen_btn_2)
screen_btn_2_label.set_text("")
screen_btn_2_label.set_long_mode(lv.label.LONG.WRAP)
screen_btn_2_label.set_width(lv.pct(100))
screen_btn_2_label.align(lv.ALIGN.CENTER, 0, 0)
screen_btn_2.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_btn_2.set_pos(14, 437)
screen_btn_2.set_size(132, 32)
# Set style for screen_btn_2, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_btn_2.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_2.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_2.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_2.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_2.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_2.set_style_text_font(test_font("montserratMedium", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_2.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_2.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_btn_3
screen_btn_3 = lv.btn(screen)
screen_btn_3_label = lv.label(screen_btn_3)
screen_btn_3_label.set_text("")
screen_btn_3_label.set_long_mode(lv.label.LONG.WRAP)
screen_btn_3_label.set_width(lv.pct(100))
screen_btn_3_label.align(lv.ALIGN.CENTER, 0, 0)
screen_btn_3.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_btn_3.set_pos(667, 10)
screen_btn_3.set_size(130, 50)
# Set style for screen_btn_3, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_btn_3.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_3.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_3.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_3.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_3.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_3.set_style_text_font(test_font("montserratMedium", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_3.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_btn_3.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)

screen.update_layout()
# Create screen_1
screen_1 = lv.obj()
screen_1.set_size(800, 480)
screen_1.set_scrollbar_mode(lv.SCROLLBAR_MODE.OFF)
# Set style for screen_1, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_1.set_style_bg_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1.set_style_bg_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1.set_style_bg_grad_dir(lv.GRAD_DIR.NONE, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_1_btn_1
screen_1_btn_1 = lv.btn(screen_1)
screen_1_btn_1_label = lv.label(screen_1_btn_1)
screen_1_btn_1_label.set_text("return")
screen_1_btn_1_label.set_long_mode(lv.label.LONG.WRAP)
screen_1_btn_1_label.set_width(lv.pct(100))
screen_1_btn_1_label.align(lv.ALIGN.CENTER, 0, 0)
screen_1_btn_1.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_1_btn_1.set_pos(661, 400)
screen_1_btn_1.set_size(100, 50)
# Set style for screen_1_btn_1, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_1_btn_1.set_style_bg_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_bg_color(lv.color_hex(0x2195f6), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_bg_grad_dir(lv.GRAD_DIR.NONE, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_text_font(test_font("montserratMedium", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_1_btn_1.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)

screen_1.update_layout()
# Create screen_2
screen_2 = lv.obj()
screen_2.set_size(800, 480)
screen_2.set_scrollbar_mode(lv.SCROLLBAR_MODE.OFF)
# Set style for screen_2, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_2.set_style_bg_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2.set_style_bg_color(lv.color_hex(0xffffce), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2.set_style_bg_grad_dir(lv.GRAD_DIR.NONE, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_2_label_1
screen_2_label_1 = lv.label(screen_2)
screen_2_label_1.set_text("")
screen_2_label_1.set_long_mode(lv.label.LONG.WRAP)
screen_2_label_1.set_width(lv.pct(100))
screen_2_label_1.set_pos(18, 23)
screen_2_label_1.set_size(150, 60)
# Set style for screen_2_label_1, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_2_label_1.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_radius(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_text_color(lv.color_hex(0x9acf9c), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_text_font(test_font("SourceHanSerifSC_Regular", 30), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_text_letter_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_text_line_space(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_bg_opa(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_pad_top(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_pad_right(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_pad_bottom(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_pad_left(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_label_1.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)

# Create screen_2_btn_1
screen_2_btn_1 = lv.btn(screen_2)
screen_2_btn_1_label = lv.label(screen_2_btn_1)
screen_2_btn_1_label.set_text("return")
screen_2_btn_1_label.set_long_mode(lv.label.LONG.WRAP)
screen_2_btn_1_label.set_width(lv.pct(100))
screen_2_btn_1_label.align(lv.ALIGN.CENTER, 0, 0)
screen_2_btn_1.set_style_pad_all(0, lv.STATE.DEFAULT)
screen_2_btn_1.set_pos(661, 400)
screen_2_btn_1.set_size(100, 50)
# Set style for screen_2_btn_1, Part: lv.PART.MAIN, State: lv.STATE.DEFAULT.
screen_2_btn_1.set_style_bg_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_bg_color(lv.color_hex(0x2195f6), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_bg_grad_dir(lv.GRAD_DIR.NONE, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_border_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_radius(5, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_shadow_width(0, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_text_color(lv.color_hex(0xffffff), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_text_font(test_font("montserratMedium", 16), lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_text_opa(255, lv.PART.MAIN|lv.STATE.DEFAULT)
screen_2_btn_1.set_style_text_align(lv.TEXT_ALIGN.CENTER, lv.PART.MAIN|lv.STATE.DEFAULT)

screen_2.update_layout()

def screen_btn_1_event_handler(e):
    code = e.get_code()
    if (code == lv.EVENT.CLICKED):
        pass
        lv.scr_load_anim(screen_1, lv.SCR_LOAD_ANIM.NONE, 200, 200, False)
screen_btn_1.add_event_cb(lambda e: screen_btn_1_event_handler(e), lv.EVENT.ALL, None)

def screen_label_8_event_handler(e):
    code = e.get_code()
    if (code == lv.EVENT.CLICKED):
        pass
        lv.scr_load_anim(screen_2, lv.SCR_LOAD_ANIM.NONE, 200, 200, False)
screen_label_8.add_event_cb(lambda e: screen_label_8_event_handler(e), lv.EVENT.ALL, None)

def screen_btn_2_event_handler(e):
    code = e.get_code()
    if (code == lv.EVENT.CLICKED):
        pass
        lv.scr_load_anim(screen_1, lv.SCR_LOAD_ANIM.NONE, 200, 200, False)
screen_btn_2.add_event_cb(lambda e: screen_btn_2_event_handler(e), lv.EVENT.ALL, None)

def screen_btn_3_event_handler(e):
    code = e.get_code()
    if (code == lv.EVENT.CLICKED):
        pass
        lv.scr_load_anim(screen_2, lv.SCR_LOAD_ANIM.NONE, 200, 200, False)
screen_btn_3.add_event_cb(lambda e: screen_btn_3_event_handler(e), lv.EVENT.ALL, None)

def screen_1_btn_1_event_handler(e):
    code = e.get_code()
    if (code == lv.EVENT.CLICKED):
        pass
        lv.scr_load_anim(screen, lv.SCR_LOAD_ANIM.NONE, 200, 200, False)
screen_1_btn_1.add_event_cb(lambda e: screen_1_btn_1_event_handler(e), lv.EVENT.ALL, None)

def screen_2_btn_1_event_handler(e):
    code = e.get_code()
    if (code == lv.EVENT.CLICKED):
        pass
        lv.scr_load_anim(screen, lv.SCR_LOAD_ANIM.NONE, 200, 200, False)
screen_2_btn_1.add_event_cb(lambda e: screen_2_btn_1_event_handler(e), lv.EVENT.ALL, None)

# content from custom.py

# Load the default screen
lv.scr_load(screen)

while SDL.check():
    time.sleep_ms(5)
