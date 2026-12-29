@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "report=%TEMP%\Dayin-T1.txt"
echo Dayin T1 - Checking audio devices and Base. Please wait...
type "support\header.txt" >"%report%"
"support\check32.exe" >>"%report%" 2>&1
set "engine=worker32.exe"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "engine=worker.exe"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "engine=worker.exe"
ver | "%SystemRoot%\System32\findstr.exe" /L "6.1." >nul && set "engine=worker32.exe"
echo Base %engine%>>"%report%"
"base\%engine%" "support\aud005.wav" >>"%report%" 2>&1
>>"%report%" echo Base_exit=%errorlevel%
popd
if /i "%~1"=="quiet" (type "%report%" & exit /b)
start "" "%SystemRoot%\System32\notepad.exe" "%report%"
