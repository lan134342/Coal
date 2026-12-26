@echo off
setlocal
cd /d "%~dp0"
if not exist "..\build" mkdir "..\build"
if not defined VCToolsInstallDir (
  if exist "D:\VS\winui\VC\Auxiliary\Build\vcvars64.bat" (
    call "D:\VS\winui\VC\Auxiliary\Build\vcvars64.bat" >nul
  ) else (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
  )
)
cd ..\build
set OPT=/nologo /std:c++20 /MT /utf-8 /W4 /O2 /fp:fast /EHsc /DUNICODE /D_UNICODE /DNOMINMAX
if "%1"=="check" (
  cl %OPT% ..\native\check.cpp || exit /b 1
  check.exe %2
  exit /b
)
rc /nologo /fo coal.res /i ..\native ..\native\coal.rc || exit /b 1
cl %OPT% ..\native\coal.cpp coal.res /link user32.lib gdi32.lib shell32.lib advapi32.lib ole32.lib oleaut32.lib uuid.lib /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /OUT:Coal.exe


