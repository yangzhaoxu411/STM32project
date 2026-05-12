# Adjustable Power Supply Driver Design

Date: 2026-04-18

## Goal

Restore the adjustable power-supply module as a real hardware service that can run in parallel with the electronic load without interfering with it.

This iteration is intentionally limited to the driver and measurement layer:

- initialize and drive the power-side MCP4725 DAC on `I2C2`
- initialize and sample the power-side ADS1115 ADC on `I2C2`
- manage power enable on `PE15` and ADC ready notification on `PE13`
- convert ADC samples into engineering values for output voltage and output current
- keep a periodic `PowerSupply_Task()` running beside `ElectronicLoad_Task()`

This iteration does **not** implement CV/CC control, console commands, or full protection behavior.

## Confirmed Hardware Mapping

### I2C bus

- power-supply peripherals are on `I2C2`
- `PB10` = `I2C2_SCL`
- `PB11` = `I2C2_SDA`

### Enable and ready pins

- `PE15` = `EN_POWER`
- `PE15` is active high
- `PE13` = `ADC_RDY`

### DAC

- device: `MCP4725`
- address-select pin is tied to `GND`
- I2C address = `0x60`
- DAC output range used by the application = `0V` to `3V`
- DAC output and actual power-supply output are inversely related:
  - about `3.0V DAC` corresponds to about `0V` output
  - about `0V DAC` corresponds to about `30V` output

### ADC

- device: `ADS1115`
- address-select pin is tied to `GND`
- I2C address = `0x48`
- `CH0` samples output voltage after a `10:1` divider
- `CH1` samples the `10mR` shunt voltage after `50x` amplification
- `CH2` and `CH3` are unused in this iteration

## Scope Boundaries

### In scope

- true `PowerSupply_Init()`
- true `PowerSupply_Task()`
- true `PowerSupply_NotifyGpioExti()`
- DAC write path on `I2C2`
- ADC single-shot sampling path on `I2C2`
- ready-interrupt plus polling fallback behavior
- engineering-unit conversion for measured voltage and current
- context updates inside `g_power_supply`
- FreeRTOS task integration so the power-supply service runs independently from the load task

### Out of scope

- CV loop
- CC loop
- auto CV/CC mode switching
- console protocol for the power supply
- fault latching beyond basic counters/status updates
- persistent storage of settings

## Recommended Architecture

Use the same layered pattern already proven on the electronic-load side:

1. shared chip drivers stay generic:
   - `ads1115.c/.h`
   - `mcp4725.c/.h`
2. power-side orchestration lives in:
   - `power_supply.c/.h`
3. power-side tasking is independent from load-side tasking:
   - `PowerSupply_Task()`
   - `ElectronicLoad_Task()`

This gives both subsystems the same shape while keeping the buses isolated:

- load side uses `I2C1`
- power side uses `I2C2`

That separation is the main reason both modules can run in parallel without interfering with each other.

## Runtime Model

### Initialization

`PowerSupply_Init()` is responsible for:

- loading power-supply default parameters into `g_power_supply`
- initializing the power-side ADS1115 handle with `hi2c2` and address `0x48`
- initializing the power-side MCP4725 handle with `hi2c2` and address `0x60`
- forcing `PE15` low so output starts disabled
- writing a safe startup DAC value of `3.0V`

The startup condition must always be safe:

- output disabled
- DAC driven to the low-output end of the analog mapping

### Periodic task

`PowerSupply_Task()` runs as its own FreeRTOS thread.

Each loop does the following:

1. apply the requested enable state to `PE15`
2. sample `ADS1115 CH0`
3. sample `ADS1115 CH1`
4. convert both readings into engineering values
5. update the public context fields
6. maintain counters such as:
   - `loop_counter`
   - `adc_ready_irq_count`
   - `adc_timeout_count`
   - `i2c_error_count`

This task is a hardware-service loop only. It does not yet compute a target DAC command from voltage or current targets.

## Public Interface Design

Keep the existing public entry points and make them meaningful again:

- `void PowerSupply_Init(void);`
- `void PowerSupply_Task(void const *argument);`
- `void PowerSupply_NotifyGpioExti(uint16_t gpio_pin);`

Add a small explicit hardware-control surface so subsequent control features can reuse it cleanly:

- `HAL_StatusTypeDef PowerSupply_SetDacVoltage(float dac_voltage_v);`
- `void PowerSupply_SetOutputEnable(uint8_t enable);`

Behavior:

- `PowerSupply_SetDacVoltage()` clamps to the supported DAC range and updates the context
- `PowerSupply_SetOutputEnable()` updates the requested and effective enable state consistently

These functions are intentionally low-level. They expose direct hardware control without embedding CV/CC behavior.

## Measurement Design

### ADS1115 sampling model

Follow the same model already used on the electronic-load side:

- start a single-shot conversion
- wait for `PE13` interrupt notification if it arrives in time
- if the interrupt does not arrive, fall back to `ADS1115_WaitConversionReady()`
- read the raw conversion register
- convert raw code to ADC input voltage using `ADS1115_RawToVoltage()`

This preserves robustness if the `ALERT/RDY` signal is missing, delayed, or noisy.

### Voltage conversion

For channel 0:

- `sensed_voltage_input_v` is the ADC input voltage
- actual output voltage before calibration is:

`measured_voltage_raw_v = sensed_voltage_input_v * 10.0f`

- calibrated output voltage is:

`measured_voltage_v = measured_voltage_raw_v * voltage_calibration_gain + voltage_calibration_offset_v`

### Current conversion

For channel 1:

- `sensed_current_input_v` is the amplified shunt voltage seen by the ADC
- with a `10mR` shunt and `50x` gain:

`measured_current_raw_a = sensed_current_input_v / (0.01f * 50.0f)`

- calibrated output current is:

`measured_current_a = measured_current_raw_a * current_calibration_gain + current_calibration_offset_a`

## DAC Control Design

The power-side DAC path is manual in this iteration.

`PowerSupply_SetDacVoltage()` must:

- accept a requested DAC voltage
- clamp it to the configured safe range
- convert voltage to a 12-bit MCP4725 code
- write the code over `I2C2`
- update:
  - `dac_command_voltage_v`
  - `dac_code`
  - `last_hal_status`

Recommended defaults:

- `dac_min_voltage_v = 0.0f`
- `dac_max_voltage_v = 3.0f`
- `dac_safe_voltage_v = 3.0f`
- `manual_dac_voltage_v = 3.0f`

The actual `30V -> 0V` inverse mapping is documented in the context, but full automatic mapping logic remains outside this driver-only iteration.

## Enable Control Design

`PE15` is the hardware output enable.

Driver rules:

- high level enables the power stage
- low level disables the power stage
- initialization always forces low
- task loop mirrors the requested enable state into the pin

This keeps the output state explicit and predictable even before higher-level control logic exists.

## Interrupt Ownership

Both the load and power subsystems need GPIO EXTI notifications:

- load side:
  - `PE12` for `LOAD_ADC_RDY`
  - `PA5` for fan speed pulses
- power side:
  - `PE13` for `ADC_RDY`

There must be exactly one `HAL_GPIO_EXTI_Callback()` implementation in the firmware.

Recommended design:

- move callback ownership out of `electronic_load.c`
- centralize `HAL_GPIO_EXTI_Callback()` in `Core/Src/stm32f4xx_it.c`
- dispatch each interrupt to:
  - `ElectronicLoad_NotifyGpioExti(GPIO_Pin)`
  - `PowerSupply_NotifyGpioExti(GPIO_Pin)`

This is the cleanest way to let both services coexist without symbol conflicts or hidden ownership.

## File-Level Change Scope

Primary files to update:

- `Core/Inc/power_supply.h`
- `Core/Src/power_supply.c`
- `Core/Src/main.c`
- `Core/Src/freertos.c`
- `Core/Src/stm32f4xx_it.c`

Files expected to remain generic and reusable:

- `Core/Inc/ads1115.h`
- `Core/Src/ads1115.c`
- `Core/Inc/mcp4725.h`
- `Core/Src/mcp4725.c`

The generic ADC/DAC chip drivers should not become power-supply-specific.

## Error Handling

This iteration uses lightweight fault handling instead of full protection logic.

### On ADS1115 timeout

- increment `adc_timeout_count`
- set `last_hal_status = HAL_TIMEOUT`
- mark measurement invalid for that cycle
- keep the task running

### On I2C failure

- increment `i2c_error_count`
- set `last_hal_status` to the HAL error code
- keep the task running

### On startup or recovery

- hold `PE15` low
- restore DAC to `dac_safe_voltage_v`

The service must never block forever waiting for the ADC ready signal.

## Testing Strategy

### Source-level verification

- confirm `PowerSupply_Init()` initializes ADS1115 with `hi2c2` and `0x48`
- confirm `PowerSupply_Init()` initializes MCP4725 with `hi2c2` and `0x60`
- confirm `PowerSupply_Init()` drives `PE15` low
- confirm a shared `HAL_GPIO_EXTI_Callback()` exists only once
- confirm `freertos.c` creates a dedicated `powerTask`

### Board-level verification

1. boot firmware
2. confirm output starts disabled
3. manually set DAC to `3.0V`
4. confirm actual output is near `0V`
5. manually lower DAC voltage
6. confirm actual output rises inversely
7. confirm ADC channel 0 reading tracks output voltage with the `10:1` divider
8. confirm ADC channel 1 reading tracks load current using `10mR` and `50x` gain
9. confirm load-side operation still works in parallel

## Notes

This workspace is currently not inside a git repository, so the design document cannot be committed from here unless version control is initialized above the project directory.
