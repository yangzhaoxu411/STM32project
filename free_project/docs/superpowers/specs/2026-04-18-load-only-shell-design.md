# Load-Only Runtime With Power-Supply Shell Design

Date: 2026-04-18

## Goal

Keep the electronic-load firmware as the only active runtime subsystem while retaining power-supply compatibility symbols as inert shells.

This change is intended to:

- leave the load task and load console fully operational
- stop the power-supply subsystem from owning hardware, tasks, interrupts, or serial commands
- preserve the `power_supply` and `power_console` public interfaces so existing includes, build checks, and project file references do not break

## Confirmed Direction

The approved approach is `keep shells`, not physical deletion.

That means:

- `power_supply.h` and `power_console.h` remain in the project
- `PowerSupplyContext_t` remains available
- `g_power_supply` remains linkable
- `PowerSupply_*` and `PowerConsole_*` functions remain linkable
- the real firmware startup path must no longer initialize or schedule the power-supply subsystem

## Runtime Model After Change

Only the electronic load is active at runtime.

Active runtime pieces:

- `ElectronicLoad_Init()`
- `ElectronicLoad_Task()`
- `ELoadConsole_*`
- the existing load-side ADC, DAC, fan, GPIO, and console flow

Inactive compatibility pieces:

- `PowerSupply_Init()`
- `PowerSupply_Task()`
- `PowerSupply_NotifyGpioExti()`
- `PowerConsole_InitState()`
- `PowerConsole_Init()`
- `PowerConsole_Process()`
- `PowerConsole_HandleLine()`

The inactive functions must behave as no-op shells and must not touch `I2C2`, `EN_POWER`, `ADC_RDY`, DAC devices, ADS1115 devices, UART routing, or EXTI ownership.

## Module Design

### `power_supply.h`

Keep the existing public API and data structure layout available to other code.

Reasoning:

- `build_check/test_power_supply_context_fields.c` directly validates field visibility
- leaving the structure in place avoids unnecessary compatibility breakage
- downstream code can still include the header even though the runtime feature is disabled

### `power_supply.c`

Convert the implementation into an inert compatibility module.

Required behavior:

- define `volatile PowerSupplyContext_t g_power_supply = {0};`
- keep exported functions linkable
- `PowerSupply_Init()` may reset the shell context to a safe empty state, but must not initialize hardware
- `PowerSupply_Task()` must not run a control loop or access hardware
- `PowerSupply_NotifyGpioExti()` must safely ignore notifications
- remove the local `HAL_GPIO_EXTI_Callback()` implementation so EXTI ownership belongs only to the electronic-load side

### `power_console.c`

Keep the public functions, but make them inert.

Required behavior:

- no console banner
- no command parsing
- no UART routing side effects
- `PowerConsole_HandleLine()` may ignore input
- `PowerConsole_Process()` must not compete with the load console for router ownership

## Integration Changes

### `main.c`

Startup must initialize only the electronic load.

Required change:

- remove `#include "power_supply.h"`
- remove `PowerSupply_Init()`

### `freertos.c`

FreeRTOS must schedule only the electronic-load thread.

Required change:

- remove `#include "power_supply.h"`
- remove `powerTaskHandle`
- remove `StartPowerTask()`
- remove `powerTask` thread definition and creation

### `console_router.c`

The UART router becomes electronic-load-only.

Required change:

- remove `#include "power_console.h"`
- remove power-supply overflow accounting
- remove `ps` command dispatch
- dispatch every accepted command line to `ELoadConsole_HandleLine()`

This keeps the existing shared UART buffering logic while eliminating dual-subsystem behavior.

## Non-Goals For This Iteration

The following should remain unchanged unless required to restore compilation:

- `free_project.ioc`
- `Core/Inc/main.h` pin definitions such as `EN_POWER_Pin` and `ADC_RDY_Pin`
- Keil project file entries that still list `power_supply.c` or `power_console.c`
- build-check source files that only require public compatibility symbols

Reasoning:

- the user selected shell retention rather than hard removal
- avoiding pin and project-file cleanup lowers risk
- keeping source file entries is acceptable when those sources compile as shells

## Safety Rules

After the change, the power-supply shell must not:

- initialize `I2C2`
- start ADS1115 conversions on the power path
- program the power DAC
- drive `EN_POWER`
- register its own EXTI callback behavior
- emit console text that suggests the power supply is active

The electronic load must remain the only subsystem that:

- owns `HAL_GPIO_EXTI_Callback()`
- processes console commands
- starts the periodic control task
- updates load telemetry

## Expected User-Visible Behavior

After flashing the firmware:

- only the electronic-load console banner appears
- only load commands are accepted
- no `ps` command namespace remains available in practice
- the load control loop, fan control, protections, and telemetry continue to function
- power-supply compatibility symbols still exist for builds and references

## File-Level Change Scope

Primary files:

- `Core/Src/main.c`
- `Core/Src/freertos.c`
- `Core/Src/console_router.c`
- `Core/Src/power_supply.c`
- `Core/Src/power_console.c`

Headers expected to remain public and mostly stable:

- `Core/Inc/power_supply.h`
- `Core/Inc/power_console.h`

## Verification Strategy

### Source-level verification

- confirm `main.c` no longer calls `PowerSupply_Init()`
- confirm `freertos.c` no longer creates `powerTask`
- confirm `console_router.c` no longer references `PowerConsole_*` or `g_power_supply`
- confirm `power_supply.c` no longer defines `HAL_GPIO_EXTI_Callback()`

### Build-compatibility verification

- confirm `build_check/test_power_supply_context_fields.c` still compiles against `power_supply.h`
- confirm project sources still resolve `PowerSupply_*` and `PowerConsole_*` symbols

### Runtime-intent verification

- confirm only the electronic-load console is initialized
- confirm only the electronic-load EXTI path remains active in user code

## Notes

This workspace is currently not inside a git repository, so the design document cannot be committed from here unless version control is initialized at or above the project directory.
