# Build the Keil project from the command line (used by VS Code tasks)
$ErrorActionPreference = 'Continue'
$root = $PSScriptRoot
if (-not $root) { $root = Split-Path -Parent $MyInvocation.MyCommand.Path }

$uv   = 'E:\Keil_v5\UV4\UV4.exe'
$proj = Join-Path $root 'Project.uvprojx'
$log  = Join-Path $root 'build_output.log'

if (-not (Test-Path -LiteralPath $uv))   { Write-Host "Keil not found: $uv" -ForegroundColor Red; exit 1 }
if (-not (Test-Path -LiteralPath $proj)) { Write-Host "Project not found: $proj" -ForegroundColor Red; exit 1 }

if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }

$p = Start-Process -FilePath $uv -ArgumentList @('-b', $proj, '-j0', '-o', $log) -Wait -PassThru

if (Test-Path -LiteralPath $log) {
    Get-Content -LiteralPath $log -Encoding UTF8
}

if ((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -Pattern '0 Error\(s\)' -Quiet)) {
    Write-Host 'BUILD OK' -ForegroundColor Green
    exit 0
} else {
    Write-Host 'BUILD FAILED' -ForegroundColor Red
    exit 1
}
