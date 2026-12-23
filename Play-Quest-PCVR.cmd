@echo off
setlocal
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Tools\VR\Play.ps1" %*
set "launchCode=%errorlevel%"
if not "%launchCode%"=="0" if "%~1"=="" pause
exit /b %launchCode%
