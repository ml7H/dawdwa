@echo off
dotnet publish Client.csproj -c Release -r win-x64 -o out
if errorlevel 1 exit /b 1
echo [+] RuntimeBrokerSvc.exe em Client\out

