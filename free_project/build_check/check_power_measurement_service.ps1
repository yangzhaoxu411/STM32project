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
