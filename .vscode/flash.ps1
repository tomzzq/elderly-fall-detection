$ErrorActionPreference = 'Stop'

$cli = 'C:\Users\ZZQ\AppData\Local\stm32cube\bundles\programmer\2.23.0\bin\STM32_Programmer_CLI.exe'
$axf = Join-Path $PSScriptRoot '..\FallDetect_F407\Objects\FallDetect.axf'

if (-not (Test-Path $cli)) { Write-Error "找不到 STM32_Programmer_CLI: $cli"; exit 1 }
if (-not (Test-Path $axf)) { Write-Error "找不到固件: $axf（请先编译）"; exit 1 }

# 释放可能被调试会话占用的 ST-Link
Get-Process ST-LINK_gdbserver, stlinkserver -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue

& $cli -c port=SWD mode=UR -w $axf -v -rst
if ($LASTEXITCODE -ne 0) {
    Write-Host "烧录失败 (ExitCode=$LASTEXITCODE)" -ForegroundColor Red
    exit 1
}

Write-Host "烧录成功，已复位运行" -ForegroundColor Green
exit 0
