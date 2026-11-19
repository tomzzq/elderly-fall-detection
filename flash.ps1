# Flash the built HEX via ST-Link (used by VS Code tasks)
$ErrorActionPreference = 'Continue'
$root = $PSScriptRoot
if (-not $root) { $root = Split-Path -Parent $MyInvocation.MyCommand.Path }

$cli = 'E:\ST\STM32CubeCLT_1.20.0\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe'
$hex = Join-Path $root 'Objects\FallDetect.hex'

if (-not (Test-Path -LiteralPath $cli)) { Write-Host "STM32_Programmer_CLI not found: $cli" -ForegroundColor Red; exit 1 }
if (-not (Test-Path -LiteralPath $hex)) { Write-Host "HEX not found, build first: $hex" -ForegroundColor Red; exit 1 }

& $cli -c port=SWD freq=4000 -w $hex -v -rst
exit $LASTEXITCODE
