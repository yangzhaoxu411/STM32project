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
