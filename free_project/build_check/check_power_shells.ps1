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
