# Adjustable Power Supply Design

Date: 2026-04-15

## Goal

Add an adjustable power-supply controller to the existing firmware while keeping the electronic load running in the same image.

The power supply uses:

- `I2C2` on `PB10/PB11`
- `MCP4725A0T-E/CH` with `A0 = GND` (`0x60`)
- `ADS1115IDGSR` with `ADDR = GND` (`0x48`)
- `PE15` as enable output, active high
- `PE13` as `ADC-RDY`

The output stage is controlled through the board DAC and measured through the board ADC.

## Confirmed Requirements

### Power-stage behavior

- DAC output and supply output voltage are inversely related.
- When DAC output is about `3.0V`, supply output should be about `0V`.
- When DAC output is `0V`, supply output should be about `30V`.
- This relation must be calibratable.

### ADC channel mapping

- `ADS1115 CH0`: actual output voltage divided by `10`
- `ADS1115 CH1`: current-sense voltage from `10mR` shunt amplified by `50`
- `ADS1115 CH2`: tied to GND, unused
- `ADS1115 CH3`: tied to GND, unused

### Control modes

- `CV` uses direct calibrated mapping only, not software voltage PID.
- `CC` is used as automatic current limiting.
- Normal operation is `auto`: regulate voltage normally, and when current reaches the user limit, transition into current limiting and hold current instead of faulting.
- User-adjustable current-limit maximum is `6A`.

### Coexistence with electronic load

- Electronic load and power supply must run in parallel in one firmware image.
- Electronic load remains on `I2C1`.
- Power supply remains on `I2C2`.
- Serial console must support both subsystems without command conflicts.

## Recommended Architecture

Implement on top of the existing power-supply skeleton instead of rewriting the whole control layer.

Reasoning:

- The project already contains `power_supply.c/.h` and `power_console.c/.h`.
- `I2C2`, `PE13`, and `PE15` are already configured in CubeMX.
- This minimizes risk to the existing electronic-load implementation.

## Runtime Model

Two FreeRTOS control tasks run in parallel:

- `ElectronicLoad_Task`
- `PowerSupply_Task`

Each subsystem owns its own ADC, DAC, control state, protection counters, and serial command namespace.

## Power Supply Control Design

### Modes

Three software-selectable modes are exposed:

- `cv`
- `cc`
- `auto`

Practical meaning:

- `cv`: force voltage-output mode using calibrated DAC mapping only
- `cc`: force current-output limiting mode using PID on current
- `auto`: default operating mode, using CV until current reaches the user limit, then CC regulation

### CV path

No software voltage PID is used.

Instead:

1. Read `target_voltage_v`
2. Convert to DAC command through a calibrated inverse linear mapping
3. Clamp DAC command to the valid DAC range
4. Write DAC

Base relation:

- `Vout = 0V` maps to about `Vdac = 3.0V`
- `Vout = 30V` maps to about `Vdac = 0V`

The implementation must keep this mapping calibratable with gain/offset style parameters.

### CC path

Current limiting uses software PID with `ADS1115 CH1` current feedback.

When current limiting is active:

1. Measure actual current
2. Compare measured current against the user limit
3. Use PID to adjust DAC command
4. Hold measured current near the configured limit

The PID output directly adjusts the DAC command in the direction that reduces output current when over limit.

### Auto mode switching

`auto` behaves as follows:

1. Compute the CV DAC command from voltage mapping
2. Measure output current
3. If current is below the configured limit, use the CV command
4. If current reaches or exceeds the limit, enter CC regulation
5. Expose the active state in status as either `cv` or `cc`

This is normal operating behavior, not a fault condition.

## Measurements and Conversion

### Voltage

- Raw ADC input voltage comes from `ADS1115 CH0`
- Supply output voltage is:

`measured_voltage_raw_v = sensed_voltage_input_v * 10`

- Then apply voltage calibration:

`measured_voltage_v = measured_voltage_raw_v * vcal_gain + vcal_offset`

### Current

- Raw ADC input voltage comes from `ADS1115 CH1`
- Current before calibration is:

`measured_current_raw_a = sensed_current_input_v / (0.01 * 50)`

- Then apply current calibration:

`measured_current_a = measured_current_raw_a * ical_gain + ical_offset`

### ADC ready handling

`PE13` remains the primary `ADS1115 ALERT/RDY` signal.

However, the implementation keeps the same robustness pattern already used elsewhere:

- use `EXTI` notification when available
- if `RDY` does not arrive in time, fall back to polling the ADS1115 conversion-ready state

This avoids false lockups from missing or miswired `RDY` signals.

## Calibration Parameters

The power-supply context exposes separate calibration groups:

### CV mapping calibration

- `map_gain`
- `map_offset`

Purpose:

- map target output voltage to DAC command voltage
- account for the inverse relationship between DAC voltage and supply output voltage

Model:

`vdac_cmd = map_offset - map_gain * target_voltage_v`

Constraints:

- larger `target_voltage_v` produces smaller `vdac_cmd`
- mapping remains linearly calibratable

### Voltage measurement calibration

- `vcal_gain`
- `vcal_offset`

### Current measurement calibration

- `ical_gain`
- `ical_offset`

## Enable and Fault Behavior

### Enable

- `PE15` is the power-supply enable output
- active high

### Faults

Keep only communication and measurement-path faults as lockable faults in the first implementation:

- `adc_timeout`
- `i2c`

Optional over-voltage and hard over-current shutdown features are not in scope for this iteration.

Crossing the configured current limit in auto mode must not create a fault. It must transition into normal CC limiting.

## Serial Command Design

Power-supply commands must be namespaced with `ps` to avoid conflict with the existing electronic-load console.

### Required commands

- `ps status`
- `ps enable <0|1>`
- `ps mode <cv|cc|auto>`
- `ps set v <V>`
- `ps set ilim <A>`
- `ps set manual <0|1>`
- `ps set dac <V>`
- `ps set map_gain <x>`
- `ps set map_offset <x>`
- `ps set vcal_gain <x>`
- `ps set vcal_offset <x>`
- `ps set ical_gain <x>`
- `ps set ical_offset <x>`
- `ps set cc kp <x>`
- `ps set cc ki <x>`
- `ps set cc kd <x>`
- `ps clear`

### Status output

Status includes:

- requested mode
- active mode
- enable state
- target voltage
- current limit
- measured voltage
- measured current
- DAC voltage
- DAC code
- raw/calibrated voltage values
- raw/calibrated current values
- CC PID contribution
- ADC timeout count
- I2C error count
- ADC IRQ count

## File-Level Change Scope

Primary files to update:

- `Core/Inc/power_supply.h`
- `Core/Src/power_supply.c`
- `Core/Inc/power_console.h`
- `Core/Src/power_console.c`

Integration points to verify:

- `Core/Src/main.c`
- `Core/Src/freertos.c`
- shared UART command dispatch
- `free_project.ioc`

CubeMX synchronization remains minimal and is limited to confirming:

- `I2C2`
- `PE13`
- `PE15`

No unrelated changes should be made to the already-working electronic-load pinout.

## Testing Strategy

### Step 1: Open-loop DAC verification

- Enable manual DAC mode
- Sweep DAC voltage
- Verify inverse output relation:
  - near `3V DAC` => near `0V output`
  - near `0V DAC` => near `30V output`

### Step 2: Voltage measurement calibration

- Compare `ps status` voltage with external meter
- tune `vcal_gain` / `vcal_offset`

### Step 3: Current measurement calibration

- Compare `ps status` current with external meter
- tune `ical_gain` / `ical_offset`

### Step 4: CV verification

- Set target voltage in `cv`
- verify output follows mapped target without PID oscillation

### Step 5: Auto current limiting verification

- Set target voltage and current limit
- increase load
- confirm mode transitions from `cv` to `cc`
- confirm current stabilizes near the configured limit instead of faulting

## Scope Boundaries

This iteration does not include:

- software voltage PID for CV
- advanced power-supply telemetry streaming format
- persistent parameter storage
- additional high-threshold hard shutdown beyond communication/measurement faults

## Notes

This workspace is currently not a git repository, so the design document cannot be committed from here unless version control is initialized above this project.
