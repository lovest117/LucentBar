@echo off
setlocal EnableExtensions
rem LucentBar - release build (single static-CRT exe)
rem Requires VS Build Tools with MSVC x64 + Windows SDK (rc.exe, link.exe).

cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSINSTALL="
if exist "%VSWHERE%" (
  for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
)
if not defined VSINSTALL (
  if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VSINSTALL=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
)
if not defined VSINSTALL (
  echo [build] Visual Studio C++ build tools not found.
  exit /b 1
)

call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1

if not exist "build" mkdir "build"
if not exist "build\obj" mkdir "build\obj"

rem Text-only mirrors store the icon as base64; decode it when the binary is absent.
if not exist "resources\app.ico" (
  if exist "resources\app.ico.b64" (
    certutil -decode "resources\app.ico.b64" "resources\app.ico" >nul
    if errorlevel 1 (
      echo [build] failed to decode resources\app.ico.b64
      exit /b 1
    )
  ) else (
    echo [build] missing resources\app.ico
    exit /b 1
  )
)

rc.exe /nologo /fo "build\app.res" "resources\app.rc"
if errorlevel 1 exit /b 1

cl.exe /nologo /c /O1 /Os /GL /Gy /MT /utf-8 /std:c++17 /W4 /EHs-c- /D_HAS_EXCEPTIONS=0 ^
  /DNDEBUG /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /I"src" /I"resources" ^
  /Fo"build\obj\\" ^
  "src\main.cpp" "src\ui.cpp" "src\config.cpp" "src\i18n.cpp" "src\taskbar.cpp"
if errorlevel 1 exit /b 1

link.exe /nologo /OUT:"LucentBar.exe" /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup ^
  /LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO /MANIFEST:NO /DYNAMICBASE /NXCOMPAT /DEBUG:NONE ^
  /RELEASE ^
  "build\obj\main.obj" "build\obj\ui.obj" "build\obj\config.obj" "build\obj\i18n.obj" "build\obj\taskbar.obj" ^
  "build\app.res" ^
  user32.lib gdi32.lib advapi32.lib shell32.lib comdlg32.lib dwmapi.lib msimg32.lib gdiplus.lib ^
  oleacc.lib oleaut32.lib ole32.lib uuid.lib
if errorlevel 1 exit /b 1

echo [build] OK: %CD%\LucentBar.exe
endlocal
exit /b 0
