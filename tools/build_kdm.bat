@echo off
cd /d "C:\Users\marlo\Downloads\ValExt\tools\kdm-src\kdmapper-master\kdmapper"
call "C:\Users\marlo\Downloads\ValExt\tools\_vcvars.bat" || exit /b 1
cl.exe /nologo /EHsc /O2 /std:c++17 /D_UNICODE /DUNICODE /DNOMINMAX /I include main.cpp kdmapper.cpp intel_driver.cpp portable_executable.cpp service.cpp utils.cpp KDSymbolsHandler.cpp /Fe:"C:\Users\marlo\Downloads\ValExt\tools\kdmapper.exe" /link user32.lib advapi32.lib version.lib
