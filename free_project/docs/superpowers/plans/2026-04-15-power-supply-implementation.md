# Adjustable Power Supply Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a parallel adjustable power-supply subsystem that runs beside the electronic load, uses `I2C2`, supports `cv` / `cc` / `auto`, and exposes `ps`-prefixed serial commands.

**Architecture:** Keep the existing electronic-load implementation on `I2C1` and extend the existing power-supply skeleton on `I2C2`. Replace the current duplicate UART receive ownership with a shared `USART1` line router, keep `CV` as calibrated inverse DAC mapping, and use current PID only for current limiting in `cc` / `auto`.

**Tech Stack:** STM32F407 HAL, FreeRTOS CMSIS v1, ADS1115, MCP4725, USART1, CubeMX-generated peripheral init, arm-none-eabi-gcc syntax checks

**Version-control note:** This workspace is not currently inside a git repository. Treat each "Commit" step as a checkpoint; if git is initialized later, use the listed `git add` / `git commit` commands verbatim.

---

## File Map

- `Core/Inc/console_router.h`
  Own the shared `USART1` RX API, line buffering, prefix dispatch, and UART callback entry points.
- `Core/Src/console_router.c`
  Implement shared UART receive, line assembly, `ps` / `el` dispatch, and common error recovery.
- `Core/Inc/eload_console.h`
  Convert the electronic-load console into a line handler instead of a UART owner.
- `Core/Src/eload_console.c`
  Remove direct `HAL_UART_Receive_IT()` ownership and expose a public `ELoadConsole_HandleLine()` entry point.
- `Core/Inc/power_console.h`
  Convert the power-supply console into a line handler instead of a UART owner.
- `Core/Src/power_console.c`
  Add `ps`-prefixed commands and expose a public `PowerConsole_HandleLine()` entry point.
- `Core/Inc/power_supply.h`
  Extend the power-supply state with measurement calibration, CV mapping parameters, current-limit state, and richer status fields.
- `Core/Src/power_supply.c`
  Implement `I2C2` ADS1115 sampling, fallback-ready polling, CV mapping, auto current limiting, and CC PID control.
- `Core/Inc/ads1115.h`
  Reuse the conversion-ready polling helper from the load side for the power-supply path.
- `Core/Src/ads1115.c`
  Ensure the driver exposes a polling-based conversion-ready helper used by the power-supply task.
- `Core/Src/main.c`
  Call both `ElectronicLoad_Init()` and `PowerSupply_Init()`, then initialize the shared console router.
- `Core/Src/freertos.c`
  Run the electronic-load and power-supply loops as separate FreeRTOS threads so both subsystems execute concurrently.
- `free_project.ioc`
  Keep `I2C2`, `PE13`, and `PE15` aligned with the implementation and do not disturb the working load-side pinout.
- `build_check/test_console_router_symbols.c`
  One-off compile-smoke file that fails before the new shared UART router exists.
- `build_check/test_power_supply_context_fields.c`
  One-off compile-smoke file that fails until the new power-supply context fields exist.

### Task 1: Shared USART1 Console Router

**Files:**
- Create: `E:\STM32project\STM32project\free_project\Core\Inc\console_router.h`
- Create: `E:\STM32project\STM32project\free_project\Core\Src\console_router.c`
- Create: `E:\STM32project\STM32project\free_project\build_check\test_console_router_symbols.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Inc\eload_console.h`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\eload_console.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Inc\power_console.h`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_console.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\stm32f4xx_it.c`

- [ ] **Step 1: Write the failing compile-smoke test**

```c
/* build_check/test_console_router_symbols.c */
#include "console_router.h"

int main(void)
{
  ConsoleRouter_Init();
  ConsoleRouter_Process();
  ConsoleRouter_RxCpltCallback(&huart1);
  ConsoleRouter_ErrorCallback(&huart1);
  return 0;
}
```

- [ ] **Step 2: Run the compile-smoke test to verify it fails**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  build_check\test_console_router_symbols.c
```

Expected: FAIL with missing `console_router.h` / missing symbol errors.

- [ ] **Step 3: Write the minimal shared-router implementation**

Create the public contract:

```c
/* Core/Inc/console_router.h */
#ifndef __CONSOLE_ROUTER_H__
#define __CONSOLE_ROUTER_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "usart.h"

void ConsoleRouter_Init(void);
void ConsoleRouter_Process(void);
void ConsoleRouter_RxCpltCallback(UART_HandleTypeDef *huart);
void ConsoleRouter_ErrorCallback(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif
```

Implement prefix dispatch:

```c
/* Core/Src/console_router.c */
static void ConsoleRouter_DispatchLine(char *line)
{
  if ((strncmp(line, "ps ", 3) == 0) || (strcmp(line, "ps") == 0))
  {
    PowerConsole_HandleLine((line[2] == '\0') ? &line[2] : &line[3]);
  }
  else if ((strncmp(line, "el ", 3) == 0) || (strcmp(line, "el") == 0))
  {
    ELoadConsole_HandleLine((line[2] == '\0') ? &line[2] : &line[3]);
  }
  else
  {
    ELoadConsole_HandleLine(line);
  }
}
```

Refactor both consoles so they no longer call `HAL_UART_Receive_IT()` themselves. Replace the current init/IRQ ownership with public line-handler entry points:

```c
/* Core/Inc/eload_console.h */
void ELoadConsole_InitState(void);
void ELoadConsole_HandleLine(char *line);
```

```c
/* Core/Inc/power_console.h */
void PowerConsole_InitState(void);
void PowerConsole_HandleLine(char *line);
```

In `stm32f4xx_it.c`, keep `USART1_IRQHandler()` as-is and change the HAL callback glue so the shared router owns RX completion:

```c
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  ConsoleRouter_RxCpltCallback(huart);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  ConsoleRouter_ErrorCallback(huart);
}
```

- [ ] **Step 4: Run the compile-smoke test to verify it passes**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  build_check\test_console_router_symbols.c Core\Src\console_router.c
```

Expected: PASS with no syntax errors.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Inc/console_router.h Core/Src/console_router.c `
        Core/Inc/eload_console.h Core/Src/eload_console.c `
        Core/Inc/power_console.h Core/Src/power_console.c `
        Core/Src/stm32f4xx_it.c build_check/test_console_router_symbols.c
git commit -m "refactor: share USART1 command routing"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 2: Extend the Power-Supply State and Console Contract

**Files:**
- Create: `E:\STM32project\STM32project\free_project\build_check\test_power_supply_context_fields.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Inc\power_supply.h`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_supply.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_console.c`

- [ ] **Step 1: Write the failing compile-smoke test**

```c
/* build_check/test_power_supply_context_fields.c */
#include "power_supply.h"

int main(void)
{
  PowerSupplyContext_t ctx = {0};

  ctx.current_limit_a = 6.0f;
  ctx.measured_voltage_raw_v = 0.0f;
  ctx.measured_current_raw_a = 0.0f;
  ctx.voltage_calibration_gain = 1.0f;
  ctx.voltage_calibration_offset_v = 0.0f;
  ctx.current_calibration_gain = 1.0f;
  ctx.current_calibration_offset_a = 0.0f;
  ctx.cv_map_gain = 0.1f;
  ctx.cv_map_offset_v = 3.0f;
  ctx.cv_mapped_dac_v = 3.0f;
  ctx.cc_pid_trim_v = 0.0f;

  return (ctx.current_limit_a > 0.0f) ? 0 : 1;
}
```

- [ ] **Step 2: Run the compile-smoke test to verify it fails**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  build_check\test_power_supply_context_fields.c
```

Expected: FAIL because the new fields do not yet exist in `PowerSupplyContext_t`.

- [ ] **Step 3: Write the minimal state-model changes**

Extend `PowerSupplyContext_t` with the new power-supply-specific contract:

```c
/* Core/Inc/power_supply.h */
float current_limit_a;
float measured_voltage_raw_v;
float measured_current_raw_a;
float voltage_calibration_gain;
float voltage_calibration_offset_v;
float current_calibration_gain;
float current_calibration_offset_a;
float cv_map_gain;
float cv_map_offset_v;
float cv_mapped_dac_v;
float cc_pid_trim_v;
```

Initialize them in `PowerSupply_LoadDefaults()` with these defaults:

```c
ctx->current_limit_a = 1.0f;
ctx->measured_voltage_raw_v = 0.0f;
ctx->measured_current_raw_a = 0.0f;
ctx->voltage_calibration_gain = 1.0f;
ctx->voltage_calibration_offset_v = 0.0f;
ctx->current_calibration_gain = 1.0f;
ctx->current_calibration_offset_a = 0.0f;
ctx->cv_map_gain = 0.1f;       /* 30V -> 0V DAC span over ~3.0V */
ctx->cv_map_offset_v = 3.0f;
ctx->cv_mapped_dac_v = 3.0f;
ctx->cc_pid_trim_v = 0.0f;
ctx->current_pid.params.direction = PID_DIRECTION_REVERSE;
```

Update the power console command/status surface to match the approved spec:

```c
/* Core/Src/power_console.c */
PowerConsole_Printf("  ps set v <V>\r\n");
PowerConsole_Printf("  ps set ilim <A>\r\n");
PowerConsole_Printf("  ps set map_gain <x>\r\n");
PowerConsole_Printf("  ps set map_offset <x>\r\n");
PowerConsole_Printf("  ps set vcal_gain <x>\r\n");
PowerConsole_Printf("  ps set vcal_offset <x>\r\n");
PowerConsole_Printf("  ps set ical_gain <x>\r\n");
PowerConsole_Printf("  ps set ical_offset <x>\r\n");
```

- [ ] **Step 4: Run the compile-smoke test to verify it passes**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  build_check\test_power_supply_context_fields.c
```

Expected: PASS with no missing-field errors.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Inc/power_supply.h Core/Src/power_supply.c `
        Core/Src/power_console.c build_check/test_power_supply_context_fields.c
git commit -m "feat: extend power supply state and console contract"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 3: Implement Power-Supply Sampling, CV Mapping, and Auto Current Limiting

**Files:**
- Modify: `E:\STM32project\STM32project\free_project\Core\Inc\ads1115.h`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\ads1115.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_supply.c`

- [ ] **Step 1: Write the failing manual smoke test**

Use the current board image and verify the existing failure before the fix:

```text
1. Flash the pre-change firmware.
2. Send: ps status
3. Send: ps enable 1
4. Send: ps status
```

Expected failure before implementation:

```text
- no valid ps-prefixed status
- or output stays in one mode only
- or current limiting never takes over when load increases
```

- [ ] **Step 2: Add the measurement path with RDY fallback**

Reuse the ADS1115 conversion-ready polling helper pattern already proven on the load side:

```c
/* Core/Src/power_supply.c */
static HAL_StatusTypeDef PowerSupply_SampleChannel(PowerSupplyContext_t *ctx,
                                                   ADS1115_Channel_t channel,
                                                   int16_t *raw_code,
                                                   float *input_voltage)
{
  HAL_StatusTypeDef status;

  while (ulTaskNotifyTake(pdTRUE, 0U) != 0U) {}

  status = ADS1115_StartSingleEnded(&s_ads1115, channel);
  if (status != HAL_OK) { return status; }

  if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(PowerSupply_GetTimeoutMs(ctx))) == 0U)
  {
    status = ADS1115_WaitConversionReady(&s_ads1115, PowerSupply_GetTimeoutMs(ctx));
    if (status != HAL_OK) { return status; }
  }

  status = ADS1115_ReadRaw(&s_ads1115, raw_code);
  if (status != HAL_OK) { return status; }

  *input_voltage = ADS1115_RawToVoltage(&s_ads1115, *raw_code);
  return HAL_OK;
}
```

Convert raw readings into calibrated engineering units:

```c
ctx->measured_voltage_raw_v = ctx->sensed_voltage_input_v * ctx->voltage_divider_ratio;
ctx->measured_voltage_v = (ctx->measured_voltage_raw_v * ctx->voltage_calibration_gain) +
                          ctx->voltage_calibration_offset_v;

ctx->measured_current_raw_a = ctx->sensed_current_input_v /
                              (ctx->current_shunt_ohm * ctx->current_amplifier_gain);
ctx->measured_current_a = (ctx->measured_current_raw_a * ctx->current_calibration_gain) +
                          ctx->current_calibration_offset_a;
```

- [ ] **Step 3: Implement CV mapping and auto CC limiting**

Map voltage request directly to DAC voltage:

```c
ctx->cv_mapped_dac_v = PID_Clamp(ctx->cv_map_offset_v -
                                 (ctx->cv_map_gain * ctx->target_voltage_v),
                                 ctx->dac_min_voltage_v,
                                 ctx->dac_max_voltage_v);
```

Implement mode behavior:

```c
if (ctx->requested_mode == POWER_SUPPLY_MODE_CV)
{
  ctx->active_mode = POWER_SUPPLY_MODE_CV;
  ctx->cc_pid_trim_v = 0.0f;
  desired_dac_v = ctx->cv_mapped_dac_v;
  PID_Reset(&ctx->current_pid, 0.0f, ctx->measured_current_a);
}
else
{
  uint8_t limit_active = (ctx->requested_mode == POWER_SUPPLY_MODE_CC) ||
                         ((ctx->requested_mode == POWER_SUPPLY_MODE_CV_CC_AUTO) &&
                          (ctx->measured_current_a >= ctx->current_limit_a));

  if (limit_active != 0U)
  {
    ctx->active_mode = POWER_SUPPLY_MODE_CC;
    ctx->cc_pid_trim_v = PID_Update(&ctx->current_pid,
                                    ctx->current_limit_a,
                                    ctx->measured_current_a);
    desired_dac_v = PID_Clamp(ctx->cv_mapped_dac_v + ctx->cc_pid_trim_v,
                              ctx->dac_min_voltage_v,
                              ctx->dac_max_voltage_v);
  }
  else
  {
    ctx->active_mode = POWER_SUPPLY_MODE_CV;
    ctx->cc_pid_trim_v = 0.0f;
    desired_dac_v = ctx->cv_mapped_dac_v;
    PID_Reset(&ctx->current_pid, 0.0f, ctx->measured_current_a);
  }
}
```

Keep communication faults as lockable faults, but do **not** fault on the normal current-limit transition.

- [ ] **Step 4: Run source-level verification**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  Core\Src\ads1115.c
```

Then run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  -IDrivers\CMSIS\RTOS\Template `
  -IMiddlewares\Third_Party\FreeRTOS\Source\CMSIS_RTOS `
  Core\Src\power_supply.c
```

Expected: PASS for `ads1115.c`; `power_supply.c` passes once the include set matches the current project and no missing symbols remain.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Inc/ads1115.h Core/Src/ads1115.c Core/Src/power_supply.c
git commit -m "feat: add power supply control loop and auto current limiting"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 4: Integrate Parallel Runtime and CubeMX-Synced Configuration

**Files:**
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\main.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\freertos.c`
- Modify: `E:\STM32project\STM32project\free_project\free_project.ioc`

- [ ] **Step 1: Write the failing runtime smoke test**

Use the current firmware before integration:

```text
1. Reset the board.
2. Observe USART1 startup text.
3. Send: el status
4. Send: ps status
```

Expected failure before implementation:

```text
- electronic load works
- power supply task does not run in parallel
- ps-prefixed commands are missing or ignored
```

- [ ] **Step 2: Initialize the new subsystem and run it as a second task**

In `main.c`, initialize both subsystems and the shared router:

```c
MX_USART1_UART_Init();
ElectronicLoad_Init();
PowerSupply_Init();
ConsoleRouter_Init();
```

In `freertos.c`, add a dedicated power task instead of trying to run both loops in one infinite function:

```c
osThreadId powerTaskHandle;

osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 2048);
defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);

osThreadDef(powerTask, StartPowerTask, osPriorityNormal, 0, 2048);
powerTaskHandle = osThreadCreate(osThread(powerTask), NULL);

void StartDefaultTask(void const * argument)
{
  ElectronicLoad_Task(argument);
}

void StartPowerTask(void const * argument)
{
  PowerSupply_Task(argument);
}
```

Keep `free_project.ioc` aligned with the implementation and confirm:

```text
- I2C2 on PB10/PB11
- PE13 as falling-edge EXTI with pull-up
- PE15 as push-pull output, reset low
```

- [ ] **Step 3: Run syntax checks on integration files**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  -IDrivers\CMSIS\RTOS\Template `
  -IMiddlewares\Third_Party\FreeRTOS\Source\CMSIS_RTOS `
  Core\Src\main.c Core\Src\freertos.c
```

Expected: PASS with no syntax errors.

- [ ] **Step 4: Run hardware bring-up verification**

Flash the firmware and verify:

```text
1. Reset board.
2. Confirm USART1 prints both subsystem banners.
3. Send: el status
4. Send: ps status
5. Send: ps set manual 1
6. Send: ps set dac 3.0
7. Confirm output is near 0V.
8. Send: ps set dac 0.0
9. Confirm output is near 30V.
10. Send: ps set manual 0
11. Send: ps mode auto
12. Send: ps set v 12
13. Send: ps set ilim 1.0
14. Increase external load and confirm mode changes from cv to cc while current stays near 1.0A.
```

Expected:

```text
- ps status responds
- measured voltage and current update
- manual DAC sweep is inverse to output voltage
- auto mode limits current without latching a fault
```

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Src/main.c Core/Src/freertos.c free_project.ioc
git commit -m "feat: run power supply in parallel with electronic load"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 5: Final Calibration and Console Polish

**Files:**
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_console.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_supply.c`

- [ ] **Step 1: Write the failing status-format smoke test**

Use the integrated firmware before the polish pass:

```text
1. Send: ps status
2. Check whether current limit, raw/calibrated values, mapped DAC value, and cc PID trim are all visible.
```

Expected failure before the polish pass:

```text
- at least one required status field is missing
- or the command names do not exactly match the approved spec
```

- [ ] **Step 2: Align status output and command names with the spec**

Make `ps status` report the agreed fields:

```c
PowerConsole_Printf("target V=%.3f ilim=%.3f | meas V=%.3f I=%.3f | dac=%.3f(code=%u)\r\n",
                    status.target_voltage_v,
                    status.current_limit_a,
                    status.measured_voltage_v,
                    status.measured_current_a,
                    status.dac_command_voltage_v,
                    status.dac_code);
PowerConsole_Printf("v raw=%.3f cal=%.3f gain=%.6f offset=%.6f\r\n",
                    status.measured_voltage_raw_v,
                    status.measured_voltage_v,
                    status.voltage_calibration_gain,
                    status.voltage_calibration_offset_v);
PowerConsole_Printf("i raw=%.3f cal=%.3f gain=%.6f offset=%.6f\r\n",
                    status.measured_current_raw_a,
                    status.measured_current_a,
                    status.current_calibration_gain,
                    status.current_calibration_offset_a);
PowerConsole_Printf("cv map=%.3f trim=%.3f active=%s adc_to=%lu i2c_err=%lu adc_irq=%lu\r\n",
                    status.cv_mapped_dac_v,
                    status.cc_pid_trim_v,
                    PowerConsole_ModeToString(status.active_mode),
                    (unsigned long)status.adc_timeout_count,
                    (unsigned long)status.i2c_error_count,
                    (unsigned long)status.adc_ready_irq_count);
```

Ensure the command parser accepts the agreed names:

```c
ps set ilim <A>
ps set map_gain <x>
ps set map_offset <x>
ps set vcal_gain <x>
ps set vcal_offset <x>
ps set ical_gain <x>
ps set ical_offset <x>
```

- [ ] **Step 3: Run the final manual calibration sequence**

Use:

```text
ps set manual 1
ps set dac 3.0
ps set dac 0.0
ps set manual 0
ps set map_gain 0.100000
ps set map_offset 3.000000
ps set vcal_gain 1.000000
ps set vcal_offset 0.000000
ps set ical_gain 1.000000
ps set ical_offset 0.000000
ps status
```

Expected:

```text
- status shows every required field
- command names match the approved spec
- calibration values can be adjusted live
```

- [ ] **Step 4: Checkpoint**

```powershell
git add Core/Src/power_console.c Core/Src/power_supply.c
git commit -m "feat: finalize power supply calibration interface"
```

If git is still unavailable, record the checkpoint in your task log and continue.
