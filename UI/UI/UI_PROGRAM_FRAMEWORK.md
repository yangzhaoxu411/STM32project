# UI Program Framework

## Goal
- Keep the UI board focused on display, touch, encoder, buzzer, and local page logic.
- Remove all software-IIC communication code from the UI project.
- Use `USART1 (PA9/PA10)` as the only external link.

## Recommended Layering
1. `Core/Src/main.c`
- Hardware bring-up and main loop scheduling only.
- No business logic.

2. `Core/Src/usart.c`
- Hardware `USART1` initialization.

3. `Core/Src/ui_uart_link.c`
- Byte receive interrupt, line framing, UART send helper.

4. `Core/Src/ui_runtime_data.c`
- Local runtime snapshot for clock, city, weather text, WiFi list, and home button state.
- Acts as the only data gateway used by the UI layer.
- Parses AT-like commands from UART and emits `+UI:` reports back to the master.

5. `myGUI/custom.c`
- UI behavior layer.
  - Handles page navigation, widget refresh, encoder focus, button logic, and local feature state.
- Reads runtime snapshot and pushes local changes back into `ui_runtime_data`.

6. `Middlewares/LVGL/...`
- LVGL core, display port, input port.
- Keep as pure middleware/driver adaptation.

7. Device drivers
- `touch.c`: touch controller
- `lv_port_disp_template.c`: display flush path
- `lv_port_indev_template.c`: encoder/touch input path
- `gpio.c`: buzzer/backlight/basic GPIO

## Main Loop
1. Initialize hardware and LVGL.
2. Initialize `USART1` and `UiUartLink`.
3. Initialize `UiRuntimeData`.
4. Build UI with `setup_ui`.
5. Loop:
- `UiRuntimeData_Task()`
- `custom_poll_external_data()`
- `lv_port_encoder_poll()`
- `UI_Buzzer_Process()`
- `lv_timer_handler()`

## Current Local Data Ownership
- Home, supply, load, and pomodoro state: `custom.c`
- Top status bar and WiFi snapshot: `ui_runtime_data.c`
- UART framing and transport: `ui_uart_link.c`
- Encoder/buzzer interaction state: `custom.c` + `lv_port_indev_template.c`

## Transport Rule
- If the protocol changes later, update `ui_runtime_data.c` and `ui_uart_link.c`.
- Do not let `custom.c` call `HAL_UART` directly.

This keeps `main.c` stable and avoids coupling page code to bus details again.
