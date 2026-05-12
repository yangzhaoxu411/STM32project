$errors = @()

$freertos = Get-Content -Raw 'Core/Src/freertos.c'
if ($freertos -notmatch 'osThreadDef\s*\(\s*defaultTask\s*,\s*StartDefaultTask\s*,\s*osPriorityNormal\s*,\s*0\s*,\s*2048\s*\)') {
  $errors += 'freertos.c defaultTask stack is not 2048'
}
if ($freertos -notmatch 'osThreadDef\s*\(\s*powerTask\s*,\s*StartPowerTask\s*,\s*osPriorityNormal\s*,\s*0\s*,\s*1024\s*\)') {
  $errors += 'freertos.c powerTask stack is not 1024'
}

$ioc = Get-Content -Raw 'free_project.ioc'
if ($ioc -notmatch 'FREERTOS\.Tasks01=defaultTask,0,2048,StartDefaultTask,Default,NULL,Dynamic,NULL,NULL') {
  $errors += 'free_project.ioc defaultTask stack is not 2048'
}
if ($ioc -notmatch 'FREERTOS\.Tasks02=powerTask,0,1024,StartPowerTask,As external,NULL,Dynamic,NULL,NULL') {
  $errors += 'free_project.ioc powerTask stack is not 1024'
}

$config = Get-Content -Raw 'Core/Inc/FreeRTOSConfig.h'
if ($config -notmatch 'configTOTAL_HEAP_SIZE\s+\(\(size_t\)15360\)') {
  $errors += 'configTOTAL_HEAP_SIZE changed unexpectedly'
}

if ($errors.Count -gt 0) {
  $errors | ForEach-Object { Write-Host $_ }
  exit 1
}

Write-Host 'PASS FreeRTOS stack sizing matches method 1'
