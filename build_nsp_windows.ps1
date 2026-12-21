<#
.SYNOPSIS
    《极品飞车 4：孤注一掷》Switch 移植版 — Windows 一键从 nfs4.iso 构建一体式 NSP 脚本
.EXAMPLE
    .\build_nsp_windows.ps1
    .\build_nsp_windows.ps1 -Rebuild
    .\build_nsp_windows.ps1 -AlsoNro
    .\build_nsp_windows.ps1 -Engine py
#>
param(
    [string]$Iso = "",
    [string]$Keys = "",
    [string]$Out = "",
    [switch]$Rebuild,
    [switch]$AlsoNro,
    [ValidateSet("auto", "hacbrewpack", "py")]
    [string]$Engine = "auto"
)

$ErrorActionPreference = "Stop"
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[Console]::OutputEncoding = $utf8NoBom
$OutputEncoding = $utf8NoBom

Write-Host "================================================================"
Write-Host "  《极品飞车 4：孤注一掷》Switch 一体式 NSP 一键构建 (Windows)"
Write-Host "================================================================"
Write-Host "请确认已将以下两个文件放入 input\ 目录："
Write-Host "  1) input\nfs4.iso   (1999 原版 PC 光盘镜像)"
Write-Host "  2) input\prod.keys  (您自有 Switch 导出的密钥文件)"
Write-Host ""

$KitRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$Pipeline = Join-Path $KitRoot "scripts\build_pipeline.py"

function Find-Python3 {
    $prevPref = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try {
        foreach ($cmd in @("py", "python", "python3")) {
            $found = Get-Command $cmd -ErrorAction SilentlyContinue
            if (-not $found) { continue }
            $exePath = $found.Source
            if (-not $exePath) { continue }
            # 跳过 Microsoft Store 零字节占位别名，避免弹窗打开商店或挂起
            if ($exePath -like "*\WindowsApps\*") { continue }
            if ($cmd -eq "py") {
                try {
                    & $exePath -3 --version *> $null
                    if ($LASTEXITCODE -eq 0) { return @($exePath, "-3") }
                } catch {}
            } else {
                try {
                    $ver = & $exePath -c "import sys; print(sys.version_info.major)" 2>$null
                    if ($LASTEXITCODE -eq 0 -and ($ver | Out-String).Trim() -eq "3") { return @($exePath) }
                } catch {}
            }
        }
    } finally {
        $ErrorActionPreference = $prevPref
    }
    return $null
}

$pyCmd = Find-Python3
if (-not $pyCmd) {
    Write-Host "[错误] 未检测到可用的 Python 3！" -ForegroundColor Red
    Write-Host "请前往 https://www.python.org/downloads/windows/ 安装 Python 3.9+（安装时勾选 Add Python to PATH），无需安装任何额外 pip 包！" -ForegroundColor Yellow
    exit 1
}

$argsList = @()
if ($pyCmd.Length -gt 1) { $argsList += $pyCmd[1..($pyCmd.Length - 1)] }
$argsList += $Pipeline
if ($Iso -ne "")  { $argsList += @("--iso", $Iso) }
if ($Keys -ne "") { $argsList += @("--keys", $Keys) }
if ($Out -ne "")  { $argsList += @("--out", $Out) }
if ($Rebuild)     { $argsList += "--rebuild" }
if ($AlsoNro)     { $argsList += "--also-nro" }
if ($Engine -ne "auto") { $argsList += @("--engine", $Engine) }

$ErrorActionPreference = "Continue"
& $pyCmd[0] @argsList
$rc = if ($null -ne $LASTEXITCODE) { [int]$LASTEXITCODE } else { 0 }
Write-Host ""
if ($rc -eq 0) {
    Write-Host ">>> 构建成功！成品位于 output\OpenNFS-HighStakes-Switch-v1.0.0-AllInOne.nsp" -ForegroundColor Green
} else {
    Write-Host ">>> 构建失败（退出码：$rc），请根据上方提示检查 input\ 目录与 Python 3 环境后重试。" -ForegroundColor Red
}
exit $rc
