@echo off
setlocal
if not exist "%~dp0ExternalValorant.cpp" (
  echo [!] ExternalValorant.cpp not found next to this script.
  exit /b 1
)
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 call "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 call "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
where cl >nul 2>&1
if errorlevel 1 (
  echo [!] cl.exe not found. Open a "x64 Native Tools Command Prompt for VS".
  exit /b 1
)
cl /nologo /EHsc /O2 /std:c++17 /DUNICODE /D_UNICODE /D_AMD64_ /W4 /permissive- ^
  "%~dp0ExternalValorant.cpp" ^
  /link /OUT:"%~dp0ValorantExternal.exe" user32.lib gdi32.lib dwmapi.lib kernel32.lib psapi.lib
if errorlevel 1 exit /b 1
echo [+] Built ValorantExternal.exe

