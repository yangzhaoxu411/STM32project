# Load-Only Shell Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Keep only the electronic load active at runtime while preserving power-supply compatibility symbols as inert shells.

**Architecture:** Remove the power-supply subsystem from the startup path, FreeRTOS task graph, and USART1 command routing. Keep `power_supply.*` and `power_console.*` compiled in the project, but reduce their implementations to no-op shells so public headers, global symbols, and build-compatibility checks continue to work.

**Tech Stack:** STM32F407 HAL, FreeRTOS CMSIS v1, PowerShell source-contract checks, existing `build_check` compile-smoke files, `arm-none-eabi-gcc` syntax checks

**Version-control note:** This workspace is not currently inside a git repository. Treat each "Commit" step as a checkpoint; if git is initialized later, use the listed `git add` / `git commit` commands verbatim.

---

## File Map

- `E:\STM32project\STM32project\free_project\Core\Src\main.c`
  Owns firmware startup and must stop calling `PowerSupply_Init()`.
- `E:\STM32project\STM32project\free_project\Core\Src\freertos.c`
  Owns task creation and must stop creating `powerTask`.
- `E:\STM32project\STM32project\free_project\Core\Src\console_router.c`
  Owns shared USART1 line dispatch and must become electronic-load-only.
- `E:\STM32project\STM32project\free_project\Core\Src\power_supply.c`
  Must become a pure compatibility shell that exports `g_power_supply` and inert `PowerSupply_*` functions without hardware ownership.
- `E:\STM32project\STM32project\free_project\Core\Src\power_console.c`
  Must become a pure compatibility shell that exports inert `PowerConsole_*` functions without console ownership.
- `E:\STM32project\STM32project\free_project\build_check\check_load_only_runtime.ps1`
  Failing-first source-contract check for startup/task removal.
- `E:\STM32project\STM32project\free_project\build_check\check_console_router_load_only.ps1`
  Failing-first source-contract check for load-only console routing.
- `E:\STM32project\STM32project\free_project\build_check\check_power_shells.ps1`
  Failing-first source-contract check for inert power-supply shell behavior.
- `E:\STM32project\STM32project\free_project\build_check\test_console_router_symbols.c`
  Existing compile-smoke file that keeps the router API available.
- `E:\STM32project\STM32project\free_project\build_check\test_power_supply_context_fields.c`
  Existing compile-smoke file that keeps `PowerSupplyContext_t` fields available.

### Task 1: Remove Power-Supply Startup and Task Ownership

**Files:**
- Create: `E:\STM32project\STM32project\free_project\build_check\check_load_only_runtime.ps1`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\main.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\freertos.c`

- [ ] **Step 1: Write the failing source-contract check**

```powershell
# build_check/check_load_only_runtime.ps1
$errors = @()

$main = Get-Content -Raw 'Core/Src/main.c'
if ($main -match '#include\s+"power_supply.h"') {
  $errors += 'main.c still includes power_supply.h'
}
if ($main -match 'PowerSupply_Init\s*\(') {
  $errors += 'main.c still calls PowerSupply_Init()'
}

$freertos = Get-Content -Raw 'Core/Src/freertos.c'
if ($freertos -match '#include\s+"power_supply.h"') {
  $errors += 'freertos.c still includes power_supply.h'
}
if ($freertos -match '\bpowerTaskHandle\b') {
  $errors += 'freertos.c still declares powerTaskHandle'
}
if ($freertos -match '\bStartPowerTask\b') {
  $errors += 'freertos.c still references StartPowerTask'
}
if ($freertos -match 'osThreadDef\s*\(\s*powerTask') {
  $errors += 'freertos.c still creates powerTask'
}

if ($errors.Count -gt 0) {
  $errors | ForEach-Object { Write-Host $_ }
  exit 1
}

Write-Host 'PASS runtime startup is electronic-load-only'
```

- [ ] **Step 2: Run the check and verify it fails**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_load_only_runtime.ps1
```

Expected: FAIL with messages showing `main.c` still calls `PowerSupply_Init()` and `freertos.c` still creates `powerTask`.

- [ ] **Step 3: Write the minimal runtime-only implementation**

Update `main.c` so the private includes and initialization block no longer mention the power supply:

```c
/* Core/Src/main.c */
/* USER CODE BEGIN Includes */
#include "electronic_load.h"

/* USER CODE END Includes */

...

  MX_TIM3_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  ElectronicLoad_Init();

  /* USER CODE END 2 */
```

Update `freertos.c` so only the electronic-load thread remains:

```c
/* Core/Src/freertos.c */
/* USER CODE BEGIN Includes */
#include "electronic_load.h"

/* USER CODE END Includes */

...

osThreadId defaultTaskHandle;

...

void StartDefaultTask(void const * argument);

...

void MX_FREERTOS_Init(void) {
  ...

  /* Create the thread(s) */
  osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 2048);
  defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);
}

void StartDefaultTask(void const * argument)
{
  ElectronicLoad_Task(argument);
}
```

- [ ] **Step 4: Re-run the check and verify it passes**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_load_only_runtime.ps1
```

Expected: PASS with `runtime startup is electronic-load-only`.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Src/main.c Core/Src/freertos.c build_check/check_load_only_runtime.ps1
git commit -m "refactor: remove power supply runtime startup"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 2: Convert USART1 Routing to Electronic-Load-Only

**Files:**
- Create: `E:\STM32project\STM32project\free_project\build_check\check_console_router_load_only.ps1`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\console_router.c`

- [ ] **Step 1: Write the failing router check**

```powershell
# build_check/check_console_router_load_only.ps1
$errors = @()
$router = Get-Content -Raw 'Core/Src/console_router.c'

if ($router -match '#include\s+"power_console.h"') {
  $errors += 'console_router.c still includes power_console.h'
}
if ($router -match '\bg_power_supply\b') {
  $errors += 'console_router.c still touches g_power_supply'
}
if ($router -match '\bPowerConsole_HandleLine\b') {
  $errors += 'console_router.c still dispatches to PowerConsole_HandleLine'
}
if ($router -match '"ps"') {
  $errors += 'console_router.c still contains ps-prefixed dispatch logic'
}

if ($errors.Count -gt 0) {
  $errors | ForEach-Object { Write-Host $_ }
  exit 1
}

Write-Host 'PASS console router is electronic-load-only'
```

- [ ] **Step 2: Run the check and verify it fails**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_console_router_load_only.ps1
```

Expected: FAIL because the router still includes `power_console.h`, updates `g_power_supply.console_rx_overflow_count`, and handles the `ps` prefix.

- [ ] **Step 3: Write the minimal load-only router**

Replace the top-level includes and dispatch helpers with the load-only form:

```c
/* Core/Src/console_router.c */
#include "console_router.h"

#include "eload_console.h"

#include <ctype.h>

...

static void ConsoleRouter_IncrementOverflowCounters(void)
{
  g_electronic_load.console_rx_overflow_count++;
}

static void ConsoleRouter_DispatchLine(char *line)
{
  ELoadConsole_HandleLine(line);
}
```

Delete the now-unused power-routing helper:

```c
/* Delete this helper from Core/Src/console_router.c */
static char *ConsoleRouter_StripPrefix(char *line, const char *prefix)
{
  ...
}
```

Keep all UART ring-buffer, RX completion, and error-recovery logic unchanged so only the dispatch target changes.

- [ ] **Step 4: Re-run the check and run a syntax smoke**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_console_router_load_only.ps1
```

Expected: PASS with `console router is electronic-load-only`.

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
  -IMiddlewares\Third_Party\FreeRTOS\Source\portable\RVDS\ARM_CM4F `
  Core\Src\console_router.c
```

Expected: PASS with no syntax errors.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Src/console_router.c build_check/check_console_router_load_only.ps1
git commit -m "refactor: route USART1 commands only to electronic load"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 3: Replace Power Modules With Inert Compatibility Shells

**Files:**
- Create: `E:\STM32project\STM32project\free_project\build_check\check_power_shells.ps1`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_supply.c`
- Modify: `E:\STM32project\STM32project\free_project\Core\Src\power_console.c`

- [ ] **Step 1: Write the failing shell check**

```powershell
# build_check/check_power_shells.ps1
$errors = @()

$powerSupply = Get-Content -Raw 'Core/Src/power_supply.c'
if ($powerSupply -match '\bHAL_GPIO_EXTI_Callback\b') {
  $errors += 'power_supply.c still defines HAL_GPIO_EXTI_Callback'
}
if ($powerSupply -match '\bADS1115_Init\b') {
  $errors += 'power_supply.c still initializes ADS1115 hardware'
}
if ($powerSupply -match '\bMCP4725_Init\b') {
  $errors += 'power_supply.c still initializes MCP4725 hardware'
}
if ($powerSupply -match 'HAL_GPIO_WritePin\s*\(\s*EN_POWER_GPIO_Port') {
  $errors += 'power_supply.c still drives EN_POWER'
}

$powerConsole = Get-Content -Raw 'Core/Src/power_console.c'
if ($powerConsole -match '\bConsoleRouter_Init\s*\(') {
  $errors += 'power_console.c still initializes the shared console router'
}
if ($powerConsole -match 'Power console ready on USART1 115200') {
  $errors += 'power_console.c still prints a power console banner'
}
if ($powerConsole -match '\bPowerConsole_HandleCommand\b') {
  $errors += 'power_console.c still contains command parsing'
}

if ($errors.Count -gt 0) {
  $errors | ForEach-Object { Write-Host $_ }
  exit 1
}

Write-Host 'PASS power modules are inert shells'
```

- [ ] **Step 2: Run the check and verify it fails**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_power_shells.ps1
```

Expected: FAIL because `power_supply.c` still owns hardware and `power_console.c` still owns command parsing and console startup.

- [ ] **Step 3: Write the minimal shell implementations**

Replace `power_supply.c` with this inert compatibility implementation:

```c
/* Core/Src/power_supply.c */
#include "power_supply.h"

volatile PowerSupplyContext_t g_power_supply = {0};

static void PowerSupply_ResetShellContext(void)
{
  g_power_supply = (PowerSupplyContext_t){0};
  g_power_supply.requested_mode = POWER_SUPPLY_MODE_CV;
  g_power_supply.active_mode = POWER_SUPPLY_MODE_CV;
  g_power_supply.fault_code = POWER_SUPPLY_FAULT_NONE;
  g_power_supply.last_hal_status = HAL_OK;
}

void PowerSupply_Init(void)
{
  PowerSupply_ResetShellContext();
}

void PowerSupply_Task(void const *argument)
{
  (void)argument;
}

void PowerSupply_NotifyGpioExti(uint16_t gpio_pin)
{
  (void)gpio_pin;
}
```

Replace `power_console.c` with this inert compatibility implementation:

```c
/* Core/Src/power_console.c */
#include "power_console.h"

void PowerConsole_InitState(void)
{
}

void PowerConsole_HandleLine(char *line)
{
  (void)line;
}

void PowerConsole_Init(void)
{
  PowerConsole_InitState();
}

void PowerConsole_Process(void)
{
}
```

Do not change `power_supply.h`, `power_console.h`, or `PowerSupplyContext_t`; the existing headers remain the compatibility contract.

- [ ] **Step 4: Re-run the check and run syntax/contract verification**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_power_shells.ps1
```

Expected: PASS with `power modules are inert shells`.

Then run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  Core\Src\power_supply.c Core\Src\power_console.c `
  build_check\test_power_supply_context_fields.c `
  build_check\test_console_router_symbols.c
```

Expected: PASS with no syntax errors and no missing symbol errors.

- [ ] **Step 5: Checkpoint**

```powershell
git add Core/Src/power_supply.c Core/Src/power_console.c `
        build_check/check_power_shells.ps1
git commit -m "refactor: retain power supply as inert compatibility shell"
```

If git is still unavailable, record the checkpoint in your task log and continue.

### Task 4: Run Integrated Verification for the Load-Only Firmware

**Files:**
- Test: `E:\STM32project\STM32project\free_project\build_check\check_load_only_runtime.ps1`
- Test: `E:\STM32project\STM32project\free_project\build_check\check_console_router_load_only.ps1`
- Test: `E:\STM32project\STM32project\free_project\build_check\check_power_shells.ps1`
- Test: `E:\STM32project\STM32project\free_project\build_check\test_console_router_symbols.c`
- Test: `E:\STM32project\STM32project\free_project\build_check\test_power_supply_context_fields.c`

- [ ] **Step 1: Run the source-contract checks together**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File build_check\check_load_only_runtime.ps1
powershell -ExecutionPolicy Bypass -File build_check\check_console_router_load_only.ps1
powershell -ExecutionPolicy Bypass -File build_check\check_power_shells.ps1
```

Expected:

```text
PASS runtime startup is electronic-load-only
PASS console router is electronic-load-only
PASS power modules are inert shells
```

- [ ] **Step 2: Run syntax checks on all touched firmware sources**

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
  -IMiddlewares\Third_Party\FreeRTOS\Source\portable\RVDS\ARM_CM4F `
  Core\Src\main.c Core\Src\freertos.c Core\Src\console_router.c `
  Core\Src\power_supply.c Core\Src\power_console.c
```

Expected: PASS with no syntax errors.

- [ ] **Step 3: Run the existing compatibility compile-smoke checks**

Run:

```powershell
arm-none-eabi-gcc -fsyntax-only -mcpu=cortex-m4 -mthumb -std=gnu11 `
  -DUSE_HAL_DRIVER -DSTM32F407xx `
  -ICore\Inc -IDrivers\STM32F4xx_HAL_Driver\Inc `
  -IDrivers\STM32F4xx_HAL_Driver\Inc\Legacy `
  -IDrivers\CMSIS\Device\ST\STM32F4xx\Include `
  -IDrivers\CMSIS\Include `
  build_check\test_power_supply_context_fields.c `
  build_check\test_console_router_symbols.c
```

Expected: PASS with no missing-header or missing-field errors.

- [ ] **Step 4: Run the manual board-level smoke check**

Use this sequence on the target:

```text
1. Flash the updated firmware.
2. Reset the board and open USART1 at 115200.
3. Confirm only the electronic-load banner appears.
4. Send: status
5. Confirm the electronic-load status output still responds.
6. Send: ps status
7. Confirm the command is rejected as unknown instead of entering a power console.
8. Trigger normal load-side operations and confirm fan, telemetry, and protections still respond.
```

Expected:

```text
- no power-console banner
- electronic-load console remains functional
- ps-prefixed command no longer activates a power-supply path
```

- [ ] **Step 5: Final checkpoint**

```powershell
git add Core/Src/main.c Core/Src/freertos.c Core/Src/console_router.c `
        Core/Src/power_supply.c Core/Src/power_console.c `
        build_check/check_load_only_runtime.ps1 `
        build_check/check_console_router_load_only.ps1 `
        build_check/check_power_shells.ps1
git commit -m "refactor: keep only electronic load active at runtime"
```

If git is still unavailable, record the checkpoint in your task log and stop after capturing verification evidence.
