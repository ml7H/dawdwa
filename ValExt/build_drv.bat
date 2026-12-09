@echo off
cd /d "%~dp0"
call "C:\Users\marlo\Downloads\ValExt\tools\_vcvars.bat" || ( echo vcvars falhou & exit /b 1 )
del /q valext_drv.obj ValExtDrv.sys 2>nul
cl.exe /nologo /kernel /GS- /O2 /D_AMD64_ /DAMD64 /D_WIN64 /D_WIN32_WINNT=0x0A00 /DPOOL_NX_OPTIN=1 ^
 /I "C:\Program Files (x86)\Windows Kits\10\Include\10.0.28000.0\km" /I "C:\Program Files (x86)\Windows Kits\10\Include\10.0.28000.0\km\crt" ^
 /c valext_drv.c
if errorlevel 1 ( echo COMPILE FAILED & exit /b 1 )
link.exe /nologo /DRIVER /SUBSYSTEM:NATIVE /ENTRY:DriverEntry /MACHINE:X64 /INCREMENTAL:NO /OPT:REF ^
 /OUT:ValExtDrv.sys valext_drv.obj ^
 /LIBPATH:"C:\Program Files (x86)\Windows Kits\10\Lib\10.0.28000.0\km\x64" ntoskrnl.lib hal.lib
if errorlevel 1 ( echo LINK FAILED & exit /b 1 )
echo DRV OK
