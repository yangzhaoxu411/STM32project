# UI Frame Rate Optimization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Remove avoidable UI render stalls and redundant LVGL writes so the existing interface feels smoother without changing appearance or interaction flow.

**Architecture:** Keep the current `LVGL 8.3 + LTDC + SDRAM double framebuffer + direct_mode` design, but stop blocking inside the display flush path and make repeated widget refreshes cheap when data has not changed. The first pass stays inside user code and port glue only, so the UI layout, assets, animations, and CubeMX configuration remain unchanged.

**Tech Stack:** `STM32F429ZG`, `HAL LTDC`, `LVGL 8.3.x`, `PowerShell`, `arm-none-eabi-gcc`

---

> Workspace note: `E:\STM32project\STM32project\UI` is not a git repository, so commit steps are intentionally omitted in this plan.

## File Structure

- Modify: `E:\STM32project\STM32project\UI\UI\Middlewares\LVGL\GUI\lvgl\examples\porting\lv_port_disp_template.h`
  - Add a small LTDC-facing hook so the IRQ callback can notify the LVGL port that a pending frame swap completed.
- Modify: `E:\STM32project\STM32project\UI\UI\Middlewares\LVGL\GUI\lvgl\examples\porting\lv_port_disp_template.c`
  - Replace the blocking LTDC reload wait with pending-flush bookkeeping and an interrupt-driven completion path.
- Modify: `E:\STM32project\STM32project\UI\UI\Core\Inc\stm32f4xx_it.h`
  - Declare the LTDC IRQ handler.
- Modify: `E:\STM32project\STM32project\UI\UI\Core\Src\stm32f4xx_it.c`
  - Route the LTDC peripheral IRQ into `HAL_LTDC_IRQHandler`.
- Modify: `E:\STM32project\STM32project\UI\UI\Core\Src\ltdc.c`
  - Enable the LTDC IRQ in MSP init/deinit and implement `HAL_LTDC_ReloadEventCallback`.
- Modify: `E:\STM32project\STM32project\UI\UI\myGUI\custom.c`
  - Add cheap guards for label/state writes and avoid rebuilding city/WiFi/home widgets when their values did not change.

### Task 1: Make LTDC Flush Completion Event-Driven

**Files:**
- Modify: `E:\STM32project\STM32project\UI\UI\Middlewares\LVGL\GUI\lvgl\examples\porting\lv_port_disp_template.h`
- Modify: `E:\STM32project\STM32project\UI\UI\Middlewares\LVGL\GUI\lvgl\examples\porting\lv_port_disp_template.c`
- Modify: `E:\STM32project\STM32project\UI\UI\Core\Inc\stm32f4xx_it.h`
- Modify: `E:\STM32project\STM32project\UI\UI\Core\Src\stm32f4xx_it.c`
- Modify: `E:\STM32project\STM32project\UI\UI\Core\Src\ltdc.c`
- Test: `E:\STM32project\STM32project\UI\UI\Middlewares\LVGL\GUI\lvgl\examples\porting\lv_port_disp_template.c`

- [ ] **Step 1: Add the LTDC reload completion hook declaration**

```c
/* Notify the LVGL display port that the LTDC register reload completed. */
void lv_port_disp_on_ltdc_reload(void);
```

- [ ] **Step 2: Add pending-flush bookkeeping in the LVGL display port**

```c
static volatile bool s_flush_pending;
static lv_disp_drv_t *s_pending_disp_drv;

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
```

- [ ] **Step 3: Replace the blocking wait in `disp_flush()`**

```c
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
```

- [ ] **Step 4: Wire LTDC IRQ handling into HAL**

```c
/* stm32f4xx_it.h */
void LTDC_IRQHandler(void);
```

```c
/* stm32f4xx_it.c */
#include "ltdc.h"

extern LTDC_HandleTypeDef hltdc;

void LTDC_IRQHandler(void)
{
    HAL_LTDC_IRQHandler(&hltdc);
}
```

```c
/* ltdc.c */
#include "lv_port_disp_template.h"

HAL_NVIC_SetPriority(LTDC_IRQn, 5, 0);
HAL_NVIC_EnableIRQ(LTDC_IRQn);

void HAL_LTDC_ReloadEventCallback(LTDC_HandleTypeDef *hltdc)
{
    if ((hltdc != NULL) && (hltdc->Instance == LTDC)) {
        lv_port_disp_on_ltdc_reload();
    }
}
```

- [ ] **Step 5: Disable the LTDC IRQ in MSP deinit**

```c
HAL_NVIC_DisableIRQ(LTDC_IRQn);
```

- [ ] **Step 6: Compile the LTDC/LVGL port files to catch integration errors early**

Run:

```powershell
arm-none-eabi-gcc -c 'E:\STM32project\STM32project\UI\UI\Middlewares\LVGL\GUI\lvgl\examples\porting\lv_port_disp_template.c' -mcpu=cortex-m4 -mthumb -DUSE_HAL_DRIVER -DSTM32F429xx -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc -IDrivers\CMSIS\Device\ST\STM32F4xx\Include -IDrivers\CMSIS\Include -IMiddlewares\LVGL\GUI -IMiddlewares\LVGL\GUI\lvgl -IMiddlewares\LVGL\GUI\lvgl\src -IMiddlewares\LVGL\GUI\lvgl\examples -ImyGUI -o NUL
arm-none-eabi-gcc -c 'E:\STM32project\STM32project\UI\UI\Core\Src\ltdc.c' -mcpu=cortex-m4 -mthumb -DUSE_HAL_DRIVER -DSTM32F429xx -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc -IDrivers\CMSIS\Device\ST\STM32F4xx\Include -IDrivers\CMSIS\Include -IMiddlewares\LVGL\GUI -IMiddlewares\LVGL\GUI\lvgl -IMiddlewares\LVGL\GUI\lvgl\src -IMiddlewares\LVGL\GUI\lvgl\examples -ImyGUI -o NUL
arm-none-eabi-gcc -c 'E:\STM32project\STM32project\UI\UI\Core\Src\stm32f4xx_it.c' -mcpu=cortex-m4 -mthumb -DUSE_HAL_DRIVER -DSTM32F429xx -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc -IDrivers\CMSIS\Device\ST\STM32F4xx\Include -IDrivers\CMSIS\Include -IMiddlewares\LVGL\GUI -IMiddlewares\LVGL\GUI\lvgl -IMiddlewares\LVGL\GUI\lvgl\src -IMiddlewares\LVGL\GUI\lvgl\examples -ImyGUI -o NUL
```

Expected: all three commands exit with code `0`.

### Task 2: Short-Circuit Redundant LVGL Label and State Updates

**Files:**
- Modify: `E:\STM32project\STM32project\UI\UI\myGUI\custom.c`
- Test: `E:\STM32project\STM32project\UI\UI\myGUI\custom.c`

- [ ] **Step 1: Add reusable no-op guards near the existing widget helpers**

```c
static bool ui_obj_has_state(lv_obj_t *obj, lv_state_t state)
{
    return (obj != NULL) && ((lv_obj_get_state(obj) & state) != 0U);
}

static bool ui_label_text_equals(lv_obj_t *label, const char *text)
{
    const char *current_text;
    const char *next_text = (text != NULL) ? text : "";

    if (label == NULL) {
        return false;
    }

    current_text = lv_label_get_text(label);
    if (current_text == NULL) {
        current_text = "";
    }

    return strcmp(current_text, next_text) == 0;
}

static void ui_label_set_text_if_changed(lv_obj_t *label, const char *text)
{
    const char *next_text = (text != NULL) ? text : "";

    if ((label == NULL) || ui_label_text_equals(label, next_text)) {
        return;
    }

    lv_label_set_text(label, next_text);
}
```

- [ ] **Step 2: Guard checked and disabled state writes**

```c
static void ui_set_enabled_recursive(lv_obj_t *obj, bool enabled)
{
    uint32_t child_count;
    uint32_t i;
    bool disabled;

    if (obj == NULL) {
        return;
    }

    disabled = ui_obj_has_state(obj, LV_STATE_DISABLED);
    if (disabled == (!enabled)) {
        return;
    }

    if (enabled) {
        lv_obj_clear_state(obj, LV_STATE_DISABLED);
    } else {
        lv_obj_add_state(obj, LV_STATE_DISABLED);
    }

    child_count = lv_obj_get_child_cnt(obj);
    for (i = 0U; i < child_count; i++) {
        ui_set_enabled_recursive(lv_obj_get_child(obj, i), enabled);
    }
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
```

- [ ] **Step 3: Replace unconditional label writes in the hot refresh functions**

```c
ui_label_set_text_if_changed(ui->screen_label_supply_voltage_value, buffer);
ui_label_set_text_if_changed(ui->screen_label_time_value, buffer);
ui_label_set_text_if_changed(ui->screen_label_city_value, ui_display_city_name());
ui_label_set_text_if_changed(ui->screen_supply_status_mode,
                             (g_supply.mode == UI_SUPPLY_MODE_CV) ? "Mode: Constant Voltage" : "Mode: Constant Current");
ui_label_set_text_if_changed(ui->screen_load_status_output,
                             g_load.output_enabled ? "Output: Running" : "Output: Stopped");
ui_label_set_text_if_changed(ui->screen_signal_value_wave, g_signal_waves[g_signal.wave_index]);
ui_label_set_text_if_changed(button_label, g_signal.output_enabled ? "Stop Output" : "Start Output");
ui_label_set_text_if_changed(ui->screen_wifi_status_label, buffer);
ui_label_set_text_if_changed(ui->screen_settings_label_city, ui_display_city_name());
```

- [ ] **Step 4: Apply the same guard to WiFi slot labels and the home buttons**

```c
static void ui_refresh_wifi_slot_label(lv_obj_t *button, const char *text)
{
    lv_obj_t *label_obj;
    const char *display_text = ((text != NULL) && (text[0] != '\0')) ? text : UI_WIFI_EMPTY_TEXT;

    if (button == NULL) {
        return;
    }

    label_obj = ui_get_button_label(button);
    ui_label_set_text_if_changed(label_obj, display_text);
}
```

- [ ] **Step 5: Compile `custom.c` after converting the hottest refresh calls**

Run:

```powershell
arm-none-eabi-gcc -c 'E:\STM32project\STM32project\UI\UI\myGUI\custom.c' -mcpu=cortex-m4 -mthumb -DUSE_HAL_DRIVER -DSTM32F429xx -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc -IDrivers\CMSIS\Device\ST\STM32F4xx\Include -IDrivers\CMSIS\Include -IMiddlewares\LVGL\GUI -IMiddlewares\LVGL\GUI\lvgl -IMiddlewares\LVGL\GUI\lvgl\src -IMiddlewares\LVGL\GUI\lvgl\examples -ImyGUI -o NUL
```

Expected: exit code `0`.

### Task 3: Reduce Expensive Full-Refresh Work Without Changing Behavior

**Files:**
- Modify: `E:\STM32project\STM32project\UI\UI\myGUI\custom.c`
- Test: `E:\STM32project\STM32project\UI\UI\myGUI\custom.c`

- [ ] **Step 1: Skip city list rebuilds when the selected group did not change**

```c
static uint8_t g_last_city_list_group = 0xFFU;

static void ui_city_rebuild_list(lv_ui *ui)
{
    uint16_t start;
    uint16_t count;
    uint16_t i;

    if ((ui == NULL) || (ui->screen_city_list == NULL) || (g_city_group_index >= UI_CITY_GROUP_COUNT)) {
        return;
    }

    if ((g_last_city_list_group == g_city_group_index) && (g_city_entry_count > 0U)) {
        for (i = 0U; i < g_city_entry_count; i++) {
            uint16_t city_index = (uint16_t)(g_ui_city_groups[g_city_group_index].start + i);
            ui_set_checked(g_city_entry_buttons[i], city_index == g_current_city_index);
        }
        return;
    }

    g_last_city_list_group = g_city_group_index;
    lv_obj_clean(ui->screen_city_list);
    memset(g_city_entry_buttons, 0, sizeof(g_city_entry_buttons));
    g_city_entry_count = 0U;
    /* recreate buttons exactly as today */
}
```

- [ ] **Step 2: Only apply remote-sync screen refreshes after state copy, relying on the new no-op guards**

```c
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
```

Note: this step keeps the same refresh order on purpose; the optimization comes from making each refresh cheap when data is unchanged.

- [ ] **Step 3: Re-initialize the city rebuild cache in `custom_init()`**

```c
g_last_city_list_group = 0xFFU;
```

- [ ] **Step 4: Re-run compilation for all touched files**

Run:

```powershell
arm-none-eabi-gcc -c 'E:\STM32project\STM32project\UI\UI\Middlewares\LVGL\GUI\lvgl\examples\porting\lv_port_disp_template.c' -mcpu=cortex-m4 -mthumb -DUSE_HAL_DRIVER -DSTM32F429xx -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc -IDrivers\CMSIS\Device\ST\STM32F4xx\Include -IDrivers\CMSIS\Include -IMiddlewares\LVGL\GUI -IMiddlewares\LVGL\GUI\lvgl -IMiddlewares\LVGL\GUI\lvgl\src -IMiddlewares\LVGL\GUI\lvgl\examples -ImyGUI -o NUL
arm-none-eabi-gcc -c 'E:\STM32project\STM32project\UI\UI\Core\Src\ltdc.c' -mcpu=cortex-m4 -mthumb -DUSE_HAL_DRIVER -DSTM32F429xx -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc -IDrivers\CMSIS\Device\ST\STM32F4xx\Include -IDrivers\CMSIS\Include -IMiddlewares\LVGL\GUI -IMiddlewares\LVGL\GUI\lvgl -IMiddlewares\LVGL\GUI\lvgl\src -IMiddlewares\LVGL\GUI\lvgl\examples -ImyGUI -o NUL
arm-none-eabi-gcc -c 'E:\STM32project\STM32project\UI\UI\Core\Src\stm32f4xx_it.c' -mcpu=cortex-m4 -mthumb -DUSE_HAL_DRIVER -DSTM32F429xx -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc -IDrivers\CMSIS\Device\ST\STM32F4xx\Include -IDrivers\CMSIS\Include -IMiddlewares\LVGL\GUI -IMiddlewares\LVGL\GUI\lvgl -IMiddlewares\LVGL\GUI\lvgl\src -IMiddlewares\LVGL\GUI\lvgl\examples -ImyGUI -o NUL
arm-none-eabi-gcc -c 'E:\STM32project\STM32project\UI\UI\myGUI\custom.c' -mcpu=cortex-m4 -mthumb -DUSE_HAL_DRIVER -DSTM32F429xx -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc -IDrivers\CMSIS\Device\ST\STM32F4xx\Include -IDrivers\CMSIS\Include -IMiddlewares\LVGL\GUI -IMiddlewares\LVGL\GUI\lvgl -IMiddlewares\LVGL\GUI\lvgl\src -IMiddlewares\LVGL\GUI\lvgl\examples -ImyGUI -o NUL
```

Expected: all commands exit with code `0`.

## Self-Review

- Spec coverage:
  - LTDC event-driven flush from the spec is covered by Task 1.
  - No-op label/state guards from the spec are covered by Task 2.
  - Reducing refresh scope without changing visible behavior is covered by Task 3.
  - DMA2D is intentionally untouched, matching the spec's non-goals.
  - `UI.ioc` is intentionally untouched, matching the approved first pass.
- Placeholder scan:
  - Removed vague “optimize later” language and tied every change to exact files, code snippets, and commands.
- Type consistency:
  - The plan consistently uses `lv_port_disp_on_ltdc_reload`, `ui_label_set_text_if_changed`, `ui_set_checked`, and `ui_set_enabled_recursive`.
