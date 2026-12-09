@echo off
cd /d "%~dp0"
set "VSPATH="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=%ProgramFiles%\Microsoft Visual Studio\2022\Professional"
if not defined VSPATH if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=%ProgramFiles%\Microsoft Visual Studio\2022\Community"
if not defined VSPATH if exist "%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools"
if not defined VSPATH ( echo vcvars nao encontrado & exit /b 1 )
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul || ( echo vcvars falhou & exit /b 1 )
cl.exe /nologo /EHsc /O2 /std:c++20 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^
 /Fe:SevenColor.exe ^
 main.cpp config.cpp server.cpp overlay.cpp capture.cpp detector.cpp aim.cpp input.cpp backend.cpp ^
 qrcodegen.cpp imgui.cpp imgui_draw.cpp imgui_widgets.cpp imgui_tables.cpp ^
 imgui_impl_dx11.cpp imgui_impl_win32.cpp ^
 /link /SUBSYSTEM:WINDOWS /MANIFESTUAC:level=requireAdministrator ^
 user32.lib gdi32.lib shell32.lib ws2_32.lib d3d11.lib dxgi.lib dwmapi.lib advapi32.lib