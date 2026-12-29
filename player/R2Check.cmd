@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "report=%TEMP%\Dayin-R28.txt"
(
echo Dayin R2.8 - environment and file check
"support\check32.exe"
echo Model folders in preference order. Absent folders are optional.
for %%M in (small base) do (
    if exist "%%M\" (
        echo Checking %%M
        for %%F in (worker.exe worker32.exe ort32.dll onnxruntime.dll int8.bin int8.onnx units.txt) do if not exist "%%M\%%F" echo Missing %%M\%%F
    ) else echo %%M not included
)
if exist "legacy\" (
    for %%F in (DayinPlugins.exe SSNAPI.dll Core.dll con_rule.dat plugins\Braille.dll config\zh_CN\Core.ini) do if not exist "legacy\%%F" echo Missing legacy\%%F
    for %%F in (MSIDE.exe ViewFrm.dll xmlPerse.dll) do if not exist "daisy\%%F" echo Missing daisy\%%F
)
echo Check complete
) >"%report%" 2>&1
popd
if /i "%~1"=="quiet" (type "%report%" & exit /b)
start "" "%SystemRoot%\System32\notepad.exe" "%report%"
