@echo off
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" >nul
cl.exe /nologo /EHsc /O2 /std:c++20 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^
 /Fe:SevenColor.exe ^
 main.cpp config.cpp server.cpp overlay.cpp capture.cpp detector.cpp aim.cpp input.cpp backend.cpp ^
 qrcodegen.cpp imgui.cpp imgui_draw.cpp imgui_widgets.cpp imgui_tables.cpp ^
 imgui_impl_dx11.cpp imgui_impl_win32.cpp ^
 /link /SUBSYSTEM:WINDOWS /MANIFESTUAC:level=requireAdministrator ^
 user32.lib gdi32.lib shell32.lib ws2_32.lib d3d11.lib dxgi.lib dwmapi.lib advapi32.lib
