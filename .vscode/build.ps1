$ErrorActionPreference = 'Stop'

$uv4  = 'E:\Keil_v5\UV4\UV4.exe'
$proj = Join-Path $PSScriptRoot '..\FallDetect_F407\Project.uvprojx'
$log  = Join-Path $PSScriptRoot '..\FallDetect_F407\build.log'

if (-not (Test-Path $uv4))  { Write-Error "找不到 Keil UV4: $uv4";  exit 1 }
if (-not (Test-Path $proj)) { Write-Error "找不到工程文件: $proj"; exit 1 }

$p = Start-Process -FilePath $uv4 `
    -ArgumentList @('-b', "`"$proj`"", '-j0', '-o', "`"$log`"") `
    -WorkingDirectory (Split-Path $proj) `
    -Wait -PassThru

if (Test-Path $log) { Get-Content $log }

# Keil: 0=成功 1=有警告 2=有错误 3=致命错误 ...
if ($p.ExitCode -ge 2) {
    Write-Host "Keil 编译失败 (ExitCode=$($p.ExitCode))" -ForegroundColor Red
    exit 1
}

Write-Host "Keil 编译完成 (ExitCode=$($p.ExitCode))" -ForegroundColor Green
exit 0
