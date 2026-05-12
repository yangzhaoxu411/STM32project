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
