@echo off
setlocal
set SEED=%~1
set VSPATH=%~2
set KVER=%~3
set KITS=%ProgramFiles(x86)%\Windows Kits\10
set INC=%KITS%\Include\%KVER%
set LIBP=%KITS%\Lib\%KVER%
if not exist "%INC%\km\ntifs.h" ( echo [!] WDK %KVER% invalido & exit /b 3 )
if not exist "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" ( echo [!] vcvars ausente & exit /b 2 )
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 2
cl /nologo /GS- /kernel /c /O2 /W4 /DUNICODE /D_UNICODE /D_AMD64_ /DBUILD_SEED=%SEED% ^
   /I"%INC%\km" /I"%INC%\km\crt" /I"%INC%\shared" /I"%INC%\ucrt" main.c stealth.c
if errorlevel 1 exit /b 4
link /nologo /DRIVER /ENTRY:DriverEntry /SUBSYSTEM:NATIVE /OUT:memory.efi ^
   main.obj stealth.obj /LIBPATH:"%LIBP%\km\x64" /LIBPATH:"%LIBP%\ucrt\x64" ^
   ntoskrnl.lib hal.lib
if errorlevel 1 exit /b 5
echo [+] memory.efi gerado
