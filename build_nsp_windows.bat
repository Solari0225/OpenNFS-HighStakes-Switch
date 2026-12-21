@echo off
chcp 65001 >nul
setlocal
pushd "%~dp0" >nul

set "PS_EXE=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
if not exist "%PS_EXE%" set "PS_EXE=powershell"

if "%~1"=="" (
    "%PS_EXE%" -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_nsp_windows.ps1"
) else if exist "%~1" (
    "%PS_EXE%" -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_nsp_windows.ps1" -Iso "%~1"
) else (
    "%PS_EXE%" -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_nsp_windows.ps1" %*
)
set "RC=%ERRORLEVEL%"

popd >nul
pause
exit /b %RC%
