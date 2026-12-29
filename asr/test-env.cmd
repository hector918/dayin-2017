@echo off
setlocal
set "report=%TEMP%\Dayin-Environment-%RANDOM%.txt"
set "arch=%PROCESSOR_ARCHITECTURE%"
if defined PROCESSOR_ARCHITEW6432 set "arch=%PROCESSOR_ARCHITEW6432%"
(
  echo Dayin - Windows environment
  ver
  echo CPU architecture: %arch%
  echo Logical processors: %NUMBER_OF_PROCESSORS%
  reg query "HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion" /v ProductName
  reg query "HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion" /v CSDVersion
  powershell.exe -NoProfile -NonInteractive -Command "Get-WmiObject Win32_OperatingSystem | Select-Object Caption,Version,ServicePackMajorVersion,OSArchitecture,TotalVisibleMemorySize | Format-List"
  echo .NET Framework v4 Full - Release
  reg query "HKLM\SOFTWARE\Microsoft\NET Framework Setup\NDP\v4\Full" /v Release /reg:32
  echo WMP ProgID x86
  reg query "HKCR\WMPlayer.OCX\CLSID" /ve /reg:32
    reg query "HKCR\CLSID\{6BF52A52-394A-11D3-B153-00C04F79FAA6}\InprocServer32" /ve /reg:32
  if /i not "%arch%"=="x86" (
    echo WMP ProgID x64
    reg query "HKCR\WMPlayer.OCX\CLSID" /ve /reg:64
    reg query "HKCR\CLSID\{6BF52A52-394A-11D3-B153-00C04F79FAA6}\InprocServer32" /ve /reg:64
  )
) > "%report%" 2>&1
type "%report%"
