# Adjustable Power Supply Driver Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Restore the adjustable power-supply module as a real `I2C2` ADC/DAC hardware service that runs in parallel with the electronic load and updates measured voltage/current values, without adding CV/CC control yet.

**Architecture:** Re-enable `power_supply.c` as an independent FreeRTOS service that owns the power-side `ADS1115` and `MCP4725` on `I2C2`, keeps `PE15` as the active-high enable, and samples `PE13`-driven ADC conversions with polling fallback. Centralize `HAL_GPIO_EXTI_Callback()` in `stm32f4xx_it.c` so both the load subsystem and the power subsystem can receive GPIO notifications without symbol conflicts.

**Tech Stack:** STM32F407 HAL, FreeRTOS CMSIS v1, ADS1115, MCP4725, PowerShell source-contract checks, `arm-none-eabi-gcc` syntax checks, STM32Cube FreeRTOS GCC `ARM_CM4F` port headers

**Version-control note:** This workspace is not currently inside a git repository. Treat each "Commit" step as a checkpoint; if git is initialized later, use the listed `git add` / `git commit` commands verbatim.

---

## File Map

- `E:\STM32project\STM32project\free_project\Core\Inc\power_supply.h`
  Own the public power-supply driver API and keep `PowerSupplyContext_t` as the shared state contract.
- `E:\STM32project\STM32project\free_project\Core\Src\power_supply.c`
  Own `I2C2` ADS1115/MCP4725 initialization, DAC writes, enable-pin control, ADC-ready notification handling, measurement conversion, and the periodic `PowerSupply_Task()`.
- `E:\STM32project\STM32project\free_project\Core\Src\main.c`
  Restore `PowerSupply_Init()` to the boot sequence.
- `E:\STM32project\STM32project\free_project\Core\Src\freertos.c`
  Restore a dedicated `powerTask` so the power-supply service runs beside `defaultTask`.
- `E:\STM32project\STM32project\free_project\Core\Src\electronic_load.c`
  Stop owning `HAL_GPIO_EXTI_Callback()` directly so EXTI dispatch can be shared.
- `E:\STM32project\STM32project\free_project\Core\Src\stm32f4xx_it.c`
  Own the single shared `HAL_GPIO_EXTI_Callback()` and dispatch GPIO notifications to both subsystems.
- `E:\STM32project\STM32project\free_project\build_check\check_power_task_integration.ps1`
  Failing-first source-contract check for restored startup, task creation, and shared EXTI ownership.
- `E:\STM32project\STM32project\free_project\build_check\test_power_supply_driver_api.c`
  Failing-first compile-smoke file for the new public driver API.
- `E:\STM32project\STM32project\free_project\build_check\check_power_measurement_service.ps1`
  Failing-first source-contract check for `I2C2` initialization, `PE15`/`PE13` handling, ADC channel use, and engineering-value conversion.

### Task 1: Restore Startup, Tasking, and Shared EXTI Ownership

**Files:**
- Create: `E:\STM32project\STM32project\free_project\build_check\check_power_task_integration.ps1`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\main.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\freertos.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\electronic_load.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\stm32f4xx_it.c`

- [ ] **Step 1: Write the failing source-contract check**

```powershell
# build_check/check_power_task_integration.ps1
$errors = @()

$main = Get-Content -Raw 'Core/Src/main.c'
if ($main -notmatch '#include\s+"power_supply.h"') {
  $errors += 'main.c is missing #include "power_supply.h"'
}
if ($main -notmatch 'PowerSupply_Init\s*\(') {
  $errors += 'main.c is missing PowerSupply_Init() in startup'
}

$freertos = Get-Content -Raw 'Core/Src/freertos.c'
if ($freertos -notmatch '#include\s+"power_supply.h"') {
  $errors += 'freertos.c is missing #include "power_supply.h"'
}
if ($freertos -notmatch '\bpowerTaskHandle\b') {
  $errors += 'freertos.c is missing powerTaskHandle'
}
if ($freertos -notmatch '\bStartPowerTask\b') {
  $errors += 'freertos.c is missing StartPowerTask'
}
if ($freertos -notmatch 'osThreadDef\s*\(\s*powerTask') {
  $errors += 'freertos.c is missing osThreadDef(powerTask, ...)'
}

$eload = Get-Content -Raw 'Core/Src/electronic_load.c'
if ($eload -match '\bHAL_GPIO_EXTI_Callback\b') {
  $errors += 'electronic_load.c still defines HAL_GPIO_EXTI_Callback'
}

$it = Get-Content -Raw 'Core/Src/stm32f4xx_it.c'
if ($it -notmatch '#include\s+"electronic_load.h"') {
  $errors += 'stm32f4xx_it.c is missing #include "electronic_load.h"'
}
if ($it -notmatch '#include\s+"power_supply.h"') {
  $errors += 'stm32f4xx_it.c is missing #include "power_supply.h"'
}
if ($it -notmatch 'void\s+HAL_GPIO_EXTI_Callback\s*\(\s*uint16_t\s+GPIO_Pin\s*\)') {
  $errors += 'stm32f4xx_it.c is missing HAL_GPIO_EXTI_Callback'
}
if ($it -notmatch 'ElectronicLoad_NotifyGpioExti\s*\(\s*GPIO_Pin\s*\)') {
  $errors += 'stm32f4xx_it.c does not dispatch EXTI to ElectronicLoad_NotifyGpioExti'
}
if ($it -notmatch 'PowerSupply_NotifyGpioExti\s*\(\s*GPIO_Pin\s*\)') {
  $errors += 'stm32f4xx_it.c does not dispatch EXTI to PowerSupply_NotifyGpioExti'
}

if ($errors.Count -gt 0) {
  $errors | ForEach-Object { Write-Host $_ }
  exit 1
}

Write-Host 'PASS startup, tasking, and EXTI ownership are restored for power supply'
```

- [ ] **Step 2: Run the check and verify it fails**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_power_task_integration.ps1
```

Expected: FAIL because `main.c` and `freertos.c` currently do not reference `power_supply`, `electronic_load.c` still owns `HAL_GPIO_EXTI_Callback()`, and `stm32f4xx_it.c` does not yet dispatch EXTI to both subsystems.

- [ ] **Step 3: Write the minimal integration code**

Update the user include block and startup block in `main.c` to exactly this form:

```c
/* Core/Src/main.c */
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "electronic_load.h"
#include "power_supply.h"

/* USER CODE END Includes */

...

  MX_ADC1_Init();
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_I2C2_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  ElectronicLoad_Init();
  PowerSupply_Init();

  /* USER CODE END 2 */
```

Update `freertos.c` so the power-supply task is restored:

```c
/* Core/Src/freertos.c */
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "electronic_load.h"
#include "power_supply.h"

/* USER CODE END Includes */

...

osThreadId defaultTaskHandle;
osThreadId powerTaskHandle;

...

void StartDefaultTask(void const * argument);
void StartPowerTask(void const * argument);

...

void MX_FREERTOS_Init(void) {
  ...

  osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 2048);
  defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);

  osThreadDef(powerTask, StartPowerTask, osPriorityNormal, 0, 2048);
  powerTaskHandle = osThreadCreate(osThread(powerTask), NULL);
}

void StartDefaultTask(void const * argument)
{
  ElectronicLoad_Task(argument);
}

void StartPowerTask(void const * argument)
{
  PowerSupply_Task(argument);
}
```

Delete the callback ownership from `electronic_load.c` by removing this entire block:

```c
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  ElectronicLoad_NotifyGpioExti(GPIO_Pin);
}
```

Add shared EXTI dispatch to `stm32f4xx_it.c`:

```c
/* Core/Src/stm32f4xx_it.c */
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "electronic_load.h"
#include "power_supply.h"
/* USER CODE END Includes */

...

/* USER CODE BEGIN 1 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  ElectronicLoad_NotifyGpioExti(GPIO_Pin);
  PowerSupply_NotifyGpioExti(GPIO_Pin);
}
/* USER CODE END 1 */
```

Leave the existing UART callback forwarding in `stm32f4xx_it.c` unchanged.

- [ ] **Step 4: Re-run the check and verify syntax**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_power_task_integration.ps1
```

Expected: PASS with `startup, tasking, and EXTI ownership are restored for power supply`.

Then run:

```powershell
arm-none-eabi-gcc -fsyntax-only -Werror -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  -IMiddlewares\Third_Party\FreeRTOS\Source\include `
  -IMiddlewares\Third_Party\FreeRTOS\Source\CMSIS_RTOS `
  -I"C:\Users\28382\STM32Cube\Repository\STM32Cube_FW_F4_V1.28.3\Middlewares\Third_Party\FreeRTOS\Source\portable\GCC\ARM_CM4F" `
  Core\Src\main.c Core\Src\freertos.c Core\Src\electronic_load.c Core\Src\stm32f4xx_it.c
```

Expected: PASS with no syntax errors.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Src/main.c Core/Src/freertos.c Core/Src/electronic_load.c `
        Core/Src/stm32f4xx_it.c build_check/check_power_task_integration.ps1
git commit -m "feat: restore power supply task and shared EXTI dispatch"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 2: Restore the Public Power-Supply Driver API and Safe Hardware Init

**Files:**
- Create: `E:\STM32project\STM32project\free_project\build_check\test_power_supply_driver_api.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Inc\power_supply.h`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_supply.c`

- [ ] **Step 1: Write the failing compile-smoke test**

```c
/* build_check/test_power_supply_driver_api.c */
#include "main.h"
#include "power_supply.h"

int main(void)
{
  HAL_StatusTypeDef status;

  PowerSupply_Init();
  PowerSupply_SetOutputEnable(1U);
  status = PowerSupply_SetDacVoltage(3.0f);
  PowerSupply_NotifyGpioExti(ADC_RDY_Pin);

  return (status == HAL_OK) ? 0 : 0;
}
```

- [ ] **Step 2: Run the compile-smoke test and verify it fails**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  build_check\test_power_supply_driver_api.c
```

Expected: FAIL because `PowerSupply_SetDacVoltage()` and `PowerSupply_SetOutputEnable()` are not declared in `power_supply.h`, and `-Werror` turns the implicit-declaration warnings into a hard failure.

- [ ] **Step 3: Write the minimal safe-init driver implementation**

Add the two new API declarations to `power_supply.h`:

```c
/* Core/Inc/power_supply.h */
HAL_StatusTypeDef PowerSupply_SetDacVoltage(float dac_voltage_v);
void PowerSupply_SetOutputEnable(uint8_t enable);
```

Replace `power_supply.c` with a real safe-init driver skeleton that starts exactly like this:

```c
/* Core/Src/power_supply.c */
#include "power_supply.h"

#include "FreeRTOS.h"
#include "i2c.h"
#include "main.h"
#include "task.h"

volatile PowerSupplyContext_t g_power_supply = {0};

static ADS1115_Handle_t s_power_ads1115;
static MCP4725_Handle_t s_power_mcp4725;
static TaskHandle_t s_power_task_handle = NULL;

static PowerSupplyContext_t *PowerSupply_GetContext(void)
{
  return (PowerSupplyContext_t *)&g_power_supply;
}

static void PowerSupply_SetEnablePin(uint8_t enable)
{
  HAL_GPIO_WritePin(EN_POWER_GPIO_Port, EN_POWER_Pin, enable ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void PowerSupply_LoadDefaults(PowerSupplyContext_t *ctx)
{
  *ctx = (PowerSupplyContext_t){0};
  ctx->requested_mode = POWER_SUPPLY_MODE_CV;
  ctx->active_mode = POWER_SUPPLY_MODE_CV;
  ctx->fault_code = POWER_SUPPLY_FAULT_NONE;
  ctx->last_hal_status = HAL_OK;
  ctx->control_period_ms = 10U;
  ctx->adc_timeout_ms = 10U;
  ctx->adc_fail_limit = 3U;
  ctx->i2c_fail_limit = 3U;
  ctx->measurement_valid = 0U;
  ctx->output_enable_request = 0U;
  ctx->control_enable = 0U;
  ctx->manual_dac_override = 1U;
  ctx->target_voltage_v = 0.0f;
  ctx->target_current_a = 0.0f;
  ctx->current_limit_a = 0.0f;
  ctx->voltage_divider_ratio = 10.0f;
  ctx->current_shunt_ohm = 0.01f;
  ctx->current_amplifier_gain = 50.0f;
  ctx->voltage_calibration_gain = 1.0f;
  ctx->voltage_calibration_offset_v = 0.0f;
  ctx->current_calibration_gain = 1.0f;
  ctx->current_calibration_offset_a = 0.0f;
  ctx->dac_min_voltage_v = 0.0f;
  ctx->dac_max_voltage_v = 3.0f;
  ctx->dac_safe_voltage_v = 3.0f;
  ctx->dac_command_voltage_v = 3.0f;
  ctx->manual_dac_voltage_v = 3.0f;
  ctx->cv_map_gain = 0.1f;
  ctx->cv_map_offset_v = 3.0f;
  ctx->cv_mapped_dac_v = 3.0f;
}

HAL_StatusTypeDef PowerSupply_SetDacVoltage(float dac_voltage_v)
{
  HAL_StatusTypeDef status;
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();

  dac_voltage_v = PID_Clamp(dac_voltage_v, ctx->dac_min_voltage_v, ctx->dac_max_voltage_v);
  status = MCP4725_SetVoltage(&s_power_mcp4725, dac_voltage_v, &ctx->dac_code);
  ctx->dac_command_voltage_v = dac_voltage_v;
  ctx->manual_dac_voltage_v = dac_voltage_v;
  ctx->last_hal_status = (uint32_t)status;

  if (status != HAL_OK)
  {
    ctx->i2c_error_count++;
  }

  return status;
}

void PowerSupply_SetOutputEnable(uint8_t enable)
{
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();

  ctx->output_enable_request = (enable != 0U) ? 1U : 0U;
  PowerSupply_SetEnablePin(ctx->output_enable_request);
}

void PowerSupply_Init(void)
{
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();
  HAL_StatusTypeDef status;

  PowerSupply_LoadDefaults(ctx);
  PowerSupply_SetEnablePin(0U);

  status = ADS1115_Init(&s_power_ads1115, &hi2c2, ADS1115_ADDRESS_GND);
  if (status != HAL_OK)
  {
    ctx->last_hal_status = (uint32_t)status;
    ctx->i2c_error_count++;
  }

  status = MCP4725_Init(&s_power_mcp4725, &hi2c2, MCP4725_ADDRESS_GND, 5.0f);
  if (status != HAL_OK)
  {
    ctx->last_hal_status = (uint32_t)status;
    ctx->i2c_error_count++;
  }

  (void)PowerSupply_SetDacVoltage(ctx->dac_safe_voltage_v);
}
```

Keep `PowerSupply_Task()` and `PowerSupply_NotifyGpioExti()` as minimal placeholders for now:

```c
void PowerSupply_Task(void const *argument)
{
  (void)argument;
  s_power_task_handle = xTaskGetCurrentTaskHandle();

  for (;;)
  {
    vTaskDelay(portMAX_DELAY);
  }
}

void PowerSupply_NotifyGpioExti(uint16_t gpio_pin)
{
  (void)gpio_pin;
}
```

- [ ] **Step 4: Re-run the compile-smoke test and verify syntax**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -Werror -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  build_check\test_power_supply_driver_api.c
```

Expected: PASS with no missing-declaration errors.

Then run:

```powershell
arm-none-eabi-gcc -fsyntax-only -Werror -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  -IMiddlewares\Third_Party\FreeRTOS\Source\include `
  -IMiddlewares\Third_Party\FreeRTOS\Source\CMSIS_RTOS `
  -I"C:\Users\28382\STM32Cube\Repository\STM32Cube_FW_F4_V1.28.3\Middlewares\Third_Party\FreeRTOS\Source\portable\GCC\ARM_CM4F" `
  Core\Src\power_supply.c
```

Expected: PASS with no syntax errors.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Inc/power_supply.h Core/Src/power_supply.c `
        build_check/test_power_supply_driver_api.c
git commit -m "feat: restore power supply driver init and manual DAC control"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 3: Add Periodic ADC Sampling, Engineering Conversion, and PE13 Notification Handling

**Files:**
- Create: `E:\STM32project\STM32project\free_project\build_check\check_power_measurement_service.ps1`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_supply.c`

- [ ] **Step 1: Write the failing measurement-service check**

```powershell
# build_check/check_power_measurement_service.ps1
$errors = @()
$power = Get-Content -Raw 'Core/Src/power_supply.c'

if ($power -notmatch 'ADS1115_CHANNEL_0') {
  $errors += 'power_supply.c is not sampling ADS1115 channel 0'
}
if ($power -notmatch 'ADS1115_CHANNEL_1') {
  $errors += 'power_supply.c is not sampling ADS1115 channel 1'
}
if ($power -notmatch 'ADS1115_WaitConversionReady') {
  $errors += 'power_supply.c is missing ADS1115_WaitConversionReady fallback'
}
if ($power -notmatch 'vTaskNotifyGiveFromISR') {
  $errors += 'power_supply.c is missing PE13 task notification handling'
}
if ($power -notmatch 'ADC_RDY_Pin') {
  $errors += 'power_supply.c is not checking ADC_RDY_Pin'
}
if ($power -notmatch 'measured_voltage_raw_v\s*=\s*ctx->sensed_voltage_input_v\s*\*\s*ctx->voltage_divider_ratio') {
  $errors += 'power_supply.c is missing the output-voltage conversion formula'
}
if ($power -notmatch 'measured_current_raw_a\s*=\s*ctx->sensed_current_input_v\s*/') {
  $errors += 'power_supply.c is missing the current conversion formula'
}
if ($power -notmatch 'vTaskDelayUntil') {
  $errors += 'power_supply.c is missing the periodic task delay'
}

if ($errors.Count -gt 0) {
  $errors | ForEach-Object { Write-Host $_ }
  exit 1
}

Write-Host 'PASS power measurement service is implemented'
```

- [ ] **Step 2: Run the check and verify it fails**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_power_measurement_service.ps1
```

Expected: FAIL because `power_supply.c` does not yet implement channel sampling, conversion fallback, GPIO notification, or the periodic loop.

- [ ] **Step 3: Write the minimal periodic measurement service**

Add these helper functions to `power_supply.c`:

```c
static uint32_t PowerSupply_GetPeriodMs(const PowerSupplyContext_t *ctx)
{
  return (ctx->control_period_ms == 0U) ? 1U : ctx->control_period_ms;
}

static uint32_t PowerSupply_GetTimeoutMs(const PowerSupplyContext_t *ctx)
{
  return (ctx->adc_timeout_ms == 0U) ? 1U : ctx->adc_timeout_ms;
}

static HAL_StatusTypeDef PowerSupply_SampleChannel(PowerSupplyContext_t *ctx,
                                                   ADS1115_Channel_t channel,
                                                   int16_t *raw_code,
                                                   float *input_voltage)
{
  HAL_StatusTypeDef status;
  TickType_t timeout_ticks;

  while (ulTaskNotifyTake(pdTRUE, 0U) != 0U)
  {
  }

  status = ADS1115_StartSingleEnded(&s_power_ads1115, channel);
  if (status != HAL_OK)
  {
    ctx->i2c_error_count++;
    ctx->last_hal_status = (uint32_t)status;
    return status;
  }

  timeout_ticks = pdMS_TO_TICKS(PowerSupply_GetTimeoutMs(ctx));
  if (timeout_ticks == 0U)
  {
    timeout_ticks = 1U;
  }

  if (ulTaskNotifyTake(pdTRUE, timeout_ticks) == 0U)
  {
    status = ADS1115_WaitConversionReady(&s_power_ads1115, PowerSupply_GetTimeoutMs(ctx));
    if (status != HAL_OK)
    {
      if (status == HAL_TIMEOUT)
      {
        ctx->adc_timeout_count++;
      }
      else
      {
        ctx->i2c_error_count++;
      }
      ctx->last_hal_status = (uint32_t)status;
      return status;
    }
  }

  status = ADS1115_ReadRaw(&s_power_ads1115, raw_code);
  if (status != HAL_OK)
  {
    ctx->i2c_error_count++;
    ctx->last_hal_status = (uint32_t)status;
    return status;
  }

  *input_voltage = ADS1115_RawToVoltage(&s_power_ads1115, *raw_code);
  if (*input_voltage < 0.0f)
  {
    *input_voltage = 0.0f;
  }

  return HAL_OK;
}

static HAL_StatusTypeDef PowerSupply_RefreshMeasurements(PowerSupplyContext_t *ctx)
{
  HAL_StatusTypeDef status;

  status = PowerSupply_SampleChannel(ctx,
                                     ADS1115_CHANNEL_0,
                                     &ctx->raw_voltage_code,
                                     &ctx->sensed_voltage_input_v);
  if (status != HAL_OK)
  {
    ctx->measurement_valid = 0U;
    return status;
  }

  status = PowerSupply_SampleChannel(ctx,
                                     ADS1115_CHANNEL_1,
                                     &ctx->raw_current_code,
                                     &ctx->sensed_current_input_v);
  if (status != HAL_OK)
  {
    ctx->measurement_valid = 0U;
    return status;
  }

  ctx->measured_voltage_raw_v = ctx->sensed_voltage_input_v * ctx->voltage_divider_ratio;
  ctx->measured_voltage_v = (ctx->measured_voltage_raw_v * ctx->voltage_calibration_gain) +
                            ctx->voltage_calibration_offset_v;
  if (ctx->measured_voltage_v < 0.0f)
  {
    ctx->measured_voltage_v = 0.0f;
  }

  if ((ctx->current_shunt_ohm <= 0.0f) || (ctx->current_amplifier_gain <= 0.0f))
  {
    ctx->last_hal_status = HAL_ERROR;
    ctx->measurement_valid = 0U;
    return HAL_ERROR;
  }

  ctx->measured_current_raw_a = ctx->sensed_current_input_v /
                                (ctx->current_shunt_ohm * ctx->current_amplifier_gain);
  ctx->measured_current_a = (ctx->measured_current_raw_a * ctx->current_calibration_gain) +
                            ctx->current_calibration_offset_a;
  if (ctx->measured_current_a < 0.0f)
  {
    ctx->measured_current_a = 0.0f;
  }

  ctx->measurement_valid = 1U;
  ctx->last_hal_status = HAL_OK;
  return HAL_OK;
}
```

Replace `PowerSupply_Task()` and `PowerSupply_NotifyGpioExti()` with these implementations:

```c
void PowerSupply_Task(void const *argument)
{
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();
  TickType_t last_wake_time;

  (void)argument;
  s_power_task_handle = xTaskGetCurrentTaskHandle();
  last_wake_time = xTaskGetTickCount();

  for (;;)
  {
    PowerSupply_SetEnablePin(ctx->output_enable_request);
    (void)PowerSupply_RefreshMeasurements(ctx);
    ctx->loop_counter++;
    vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(PowerSupply_GetPeriodMs(ctx)));
  }
}

void PowerSupply_NotifyGpioExti(uint16_t gpio_pin)
{
  BaseType_t higher_priority_task_woken = pdFALSE;
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();

  if ((gpio_pin == ADC_RDY_Pin) && (s_power_task_handle != NULL))
  {
    ctx->adc_ready_irq_count++;
    vTaskNotifyGiveFromISR(s_power_task_handle, &higher_priority_task_woken);
    portYIELD_FROM_ISR(higher_priority_task_woken);
  }
}
```

Keep the task as a pure hardware service:

- no PID updates
- no CV mapping logic
- no console handling

- [ ] **Step 4: Re-run the check and verify syntax**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_power_measurement_service.ps1
```

Expected: PASS with `power measurement service is implemented`.

Then run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  -IMiddlewares\Third_Party\FreeRTOS\Source\include `
  -IMiddlewares\Third_Party\FreeRTOS\Source\CMSIS_RTOS `
  -I"C:\Users\28382\STM32Cube\Repository\STM32Cube_FW_F4_V1.28.3\Middlewares\Third_Party\FreeRTOS\Source\portable\GCC\ARM_CM4F" `
  Core\Src\power_supply.c
```

Expected: PASS with no syntax errors.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Src/power_supply.c build_check/check_power_measurement_service.ps1
git commit -m "feat: add periodic power supply sampling service"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 4: Run Integrated Verification for the Restored Power-Supply Driver

**Files:**
- Test: `E:\STM32project\STM32project\free_project\build_check\check_power_task_integration.ps1`
- Test: `E:\STM32project\STM32project\free_project\build_check\test_power_supply_driver_api.c`
- Test: `E:\STM32project\STM32project\free_project\build_check\check_power_measurement_service.ps1`
- Test: `E:\STM32project\STM32project\free_project\build_check\test_power_supply_context_fields.c`

- [ ] **Step 1: Run the source-contract checks together**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_power_task_integration.ps1
powershell -ExecutionPolicy Bypass -File build_check\check_power_measurement_service.ps1
```

Expected:

```text
PASS startup, tasking, and EXTI ownership are restored for power supply
PASS power measurement service is implemented
```

- [ ] **Step 2: Run compile-smoke verification for the public API and context**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  build_check\test_power_supply_driver_api.c `
  build_check\test_power_supply_context_fields.c
```

Expected: PASS with no missing symbol or missing field errors.

- [ ] **Step 3: Run syntax checks on the touched runtime sources**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  -IMiddlewares\Third_Party\FreeRTOS\Source\include `
  -IMiddlewares\Third_Party\FreeRTOS\Source\CMSIS_RTOS `
  -I"C:\Users\28382\STM32Cube\Repository\STM32Cube_FW_F4_V1.28.3\Middlewares\Third_Party\FreeRTOS\Source\portable\GCC\ARM_CM4F" `
  Core\Src\main.c Core\Src\freertos.c Core\Src\electronic_load.c `
  Core\Src\stm32f4xx_it.c Core\Src\power_supply.c
```

Expected: PASS with no syntax errors.

- [ ] **Step 4: Run the board-level smoke check**

Use this sequence on the target:

```text
1. Flash the updated firmware.
2. Reset the board.
3. Confirm the power output starts disabled because PE15 is low.
4. Open a watch window for:
   - g_power_supply.measured_voltage_v
   - g_power_supply.measured_current_a
   - g_power_supply.dac_command_voltage_v
   - g_power_supply.adc_ready_irq_count
5. Confirm measured voltage/current values update while the load-side task still runs.
6. In the debugger's function-evaluation window, call PowerSupply_SetDacVoltage(3.0f).
7. Measure the power output and confirm it is near 0V.
8. In the debugger's function-evaluation window, call PowerSupply_SetDacVoltage(1.0f).
9. Measure the power output and confirm it rises relative to the 3.0V case.
10. Confirm g_power_supply.measured_voltage_v tracks the divided output voltage and g_power_supply.measured_current_a tracks the shunt current.
11. Toggle PowerSupply_SetOutputEnable(1U) and PowerSupply_SetOutputEnable(0U) from the debugger and confirm PE15 follows.
```

Expected:

```text
- the power task runs in parallel with the electronic load task
- output starts disabled
- DAC writes affect output inversely
- PE13 notifications increment adc_ready_irq_count when conversions complete
- measured voltage and current update in engineering units
```

- [ ] **Step 5: Final checkpoint**

```powershell
git add Core/Inc/power_supply.h Core/Src/power_supply.c Core/Src/main.c `
        Core/Src/freertos.c Core/Src/electronic_load.c Core/Src/stm32f4xx_it.c `
        build_check/check_power_task_integration.ps1 `
        build_check/test_power_supply_driver_api.c `
        build_check/check_power_measurement_service.ps1
git commit -m "feat: restore adjustable power supply driver service"
```

If git is still unavailable, record the checkpoint in your task log and stop after capturing verification evidence.
