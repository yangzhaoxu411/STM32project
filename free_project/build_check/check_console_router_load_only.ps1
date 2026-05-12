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
