# UI Frame Rate Optimization Design

Date: 2026-04-18
Project: `E:\STM32project\STM32project\UI\UI`
Target MCU: `STM32F429ZG`

## Goal

Improve UI frame rate and interaction smoothness without changing the visible UI, page structure, animation style, or user interaction flow.

## Constraints

- Keep the current UI appearance unchanged.
- Keep existing screen transitions and widget layout unchanged.
- Do not remove features to gain speed.
- Prefer software-side optimizations before deeper architecture changes.
- Keep the current `LVGL 8.3.x + LTDC + SDRAM double framebuffer` architecture.

## Current Findings

### 1. Display flush path blocks the main loop

Current display flushing in `Middlewares/LVGL/GUI/lvgl/examples/porting/lv_port_disp_template.c` uses:

- `direct_mode = 1`
- two full-screen SDRAM framebuffers
- `HAL_LTDC_SetAddress_NoReload()`
- `HAL_LTDC_Reload(..., LTDC_RELOAD_VERTICAL_BLANKING)`
- a busy wait loop in `wait_for_ltdc_reload()`

This busy wait can stall the main loop for up to the next vertical blanking period, and the current timeout path allows up to `20 ms` of blocking. That directly reduces UI responsiveness and available CPU time for LVGL.

### 2. High-frequency UI refresh functions perform many redundant writes

`myGUI/custom.c` contains large refresh functions such as:

- `ui_refresh_home()`
- `ui_refresh_supply()`
- `ui_refresh_load()`
- `ui_refresh_signal()`
- `ui_refresh_wifi()`
- `ui_refresh_city()`

These functions repeatedly call:

- `lv_label_set_text()`
- `lv_obj_add_state()` / `lv_obj_clear_state()`
- `lv_obj_set_style_*()`
- recursive enable/disable helpers

even when the target text or state is unchanged. This creates unnecessary invalidation, style recomputation, and redraw work.

### 3. Some refresh paths redraw more than required

Examples:

- home data is refreshed every second in `custom_poll_external_data()`
- remote sync applies `ui_refresh_home()`, `ui_refresh_wifi()`, `ui_refresh_settings()`, and `ui_refresh_city()` together
- many parameter edits refresh both the active page and the home page

These are functionally correct, but they do more work than necessary when only a small subset of values actually changed.

### 4. DMA2D is initialized but not actually used by LVGL

`Core/Src/dma2d.c` is initialized in `main.c`, but current LVGL config has `LV_USE_GPU_STM32_DMA2D 0`, and there is no custom DMA2D-backed fill/blend path connected into the display driver.

This means DMA2D currently consumes init/config complexity without providing rendering acceleration.

### 5. Touch and UART are not the primary bottleneck right now

- touch reads use I2C polling, but the code path is relatively small compared with the display stall
- UART transport is simple and not in the hottest render path

These should not be the first optimization target.

## Chosen Approach

Use a conservative, behavior-preserving optimization pass focused on render-path blocking and redundant UI work.

This design intentionally avoids:

- visual redesign
- animation removal
- widget restructuring
- protocol changes
- risky framebuffer architecture changes

## Optimization Plan

### A. Make LTDC framebuffer swap event-driven instead of busy-waiting

Replace the blocking wait in the display flush path with an interrupt/callback-driven reload completion flow.

Planned implementation:

1. Keep the current double framebuffer + `direct_mode` approach.
2. Keep vertical blanking reload to avoid visible tearing.
3. Remove the polling loop from `disp_flush()`.
4. Enable LTDC reload interrupt (`LTDC_IT_RR`).
5. Add LTDC IRQ handling through `stm32f4xx_it.c`.
6. Use `HAL_LTDC_ReloadEventCallback()` to finalize any pending display-side bookkeeping.

Expected effect:

- main loop no longer stalls inside `flush_cb`
- `lv_timer_handler()` returns faster
- more CPU time remains for input handling and UI logic

### B. Add no-op guards for repeated text and state writes

Introduce lightweight helper wrappers in `custom.c` for common UI updates:

- set label text only if the new text differs from current text
- set checked state only if checked state actually changes
- set enabled/disabled state only if object state actually changes

This applies especially to:

- home status labels
- supply/load/signal labels
- WiFi status text and slot labels
- mode and selection buttons
- recursive enable/disable trees

Expected effect:

- fewer invalidated objects
- fewer redraw regions
- less repeated style/state churn

### C. Narrow refresh scope for remote sync and periodic updates

Retain current behavior, but reduce redundant work:

- keep the one-second home clock refresh
- only touch widgets whose underlying values changed
- avoid rebuilding or rewriting unchanged WiFi/city UI text
- preserve existing page refresh triggers for correctness, but make them cheap when data is unchanged

Expected effect:

- same user-visible behavior
- significantly lower redraw pressure during idle and partial updates

### D. Leave DMA2D integration out of this pass

DMA2D-backed LVGL acceleration is a valid future optimization, but it is not part of this first pass.

Reason:

- current biggest bottlenecks are already clear in software
- DMA2D integration increases validation cost
- a first pass should improve responsiveness without changing display architecture risk

## Non-Goals

- no UI redesign
- no animation removal
- no new RTOS/task model
- no protocol redesign
- no external asset pipeline changes
- no migration away from LVGL direct mode in this pass

## Files Expected To Change In Implementation

- `Middlewares/LVGL/GUI/lvgl/examples/porting/lv_port_disp_template.c`
- `Core/Src/stm32f4xx_it.c`
- `Core/Inc/stm32f4xx_it.h`
- `Core/Src/ltdc.c` or nearby LTDC integration points if interrupt enable is best placed there
- `myGUI/custom.c`

Not part of this first pass:

- `UI.ioc`

## Validation Plan

### Functional validation

- UI appearance remains unchanged
- screen switching still behaves the same
- touch and encoder interaction remain unchanged
- no tearing or obvious frame swap artifacts

### Performance validation

- confirm `disp_flush()` no longer busy-waits on LTDC reload
- confirm repeated calls with identical label/state values no longer trigger writes
- confirm home clock still updates once per second
- confirm parameter changes still update the expected widgets immediately

### Build validation

- compile all touched files successfully
- if full project build is available, run it after changes

## Risks

### LTDC interrupt integration risk

If reload interrupt hookup is incomplete, the display can miss synchronization events or leave stale pending state.

Mitigation:

- keep the current reload mode
- implement only the minimal interrupt path needed
- verify display remains stable on real hardware

### Hidden dependency on redundant LVGL writes

Some code may implicitly rely on unconditional `lv_label_set_text()` or state writes to retrigger layout or invalidation.

Mitigation:

- apply no-op guards only to clearly idempotent label/state operations
- keep value formatting unchanged
- verify each affected screen still updates correctly

## Recommendation

Proceed with the conservative optimization pass first:

1. event-driven LTDC reload handling
2. no-op guards for repeated LVGL text/state writes
3. refresh-scope tightening without visible behavior change

This is the best risk/reward point for increasing frame rate while preserving the existing UI exactly as it is.
