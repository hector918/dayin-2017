@echo off
setlocal
set "report=%TEMP%\Dayin-report.txt"
(
  echo Dayin offline compatibility check
  ver
  echo Architecture %PROCESSOR_ARCHITECTURE% %PROCESSOR_ARCHITEW6432%
  echo Processors %NUMBER_OF_PROCESSORS%
  reg query "HKLM\SOFTWARE\Microsoft\NET Framework Setup\NDP\v4\Full" /v Release
  sc query sshd
  if exist "%~dp0check32.exe" "%~dp0check32.exe"
  if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" if exist "%~dp0check64.exe" "%~dp0check64.exe"
  if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" if exist "%~dp0check64.exe" "%~dp0check64.exe"
) > "%report%" 2>&1
type "%report%"
echo Report saved to "%report%"
start "" notepad.exe "%report%"
