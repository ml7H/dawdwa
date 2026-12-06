$ErrorActionPreference = 'Stop'
$root = 'C:\Users\marlo\Downloads\val-external'
$log  = Join-Path $root 'install.log'

function Say($m, $c = 'Gray') { Write-Host $m -ForegroundColor $c; try { Add-Content $log $m } catch { } }
function Die($m) { Say "[X] $m" Red; Say "Log: $log"; Rollback; Read-Host 'Enter para sair'; exit 1 }
function Native($c) { $p = $ErrorActionPreference; $ErrorActionPreference = 'Continue'; cmd /c $c 2>&1 | Tee-Object -Append -FilePath $log | Out-Null; $x = $LASTEXITCODE; $ErrorActionPreference = $p; return $x }

if (-not (Test-Path $root)) { Write-Host "[X] $root nao existe" Red; Read-Host; exit 1 }
Set-Content $log "=== $(Get-Date) ==="

$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $admin) { Start-Process powershell "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`"" -Verb RunAs; exit }

$script:esp = $null
$script:bcdDone = $false
$script:dbDone = $false

function Rollback {
    if ($script:dbDone) { Say '  rollback: db alterado, nao revertido' Yellow }
    if ($script:bcdDone) { Native 'bcdedit /set {bootmgr} path \EFI\Microsoft\Boot\bootmgfw.efi' | Out-Null; Say '  rollback: bcdedit restaurado' Yellow }
    if ($script:esp) {
        if (Test-Path "$script:esp\EFI\Microsoft\Boot\bootmgfw.efi.bak") {
            Copy-Item "$script:esp\EFI\Microsoft\Boot\bootmgfw.efi.bak" "$script:esp\EFI\Microsoft\Boot\bootmgfw.efi" -Force
            Remove-Item "$script:esp\EFI\Microsoft\Boot\loader.efi","$script:esp\EFI\Microsoft\Boot\memory.efi" -Force -ErrorAction SilentlyContinue
            Say '  rollback: ESP restaurada' Yellow
        }
        Native "mountvol $script:esp /D" | Out-Null
    }
}

Say '[1/11] arquivos de origem'
foreach ($f in "$root\Driver\main.c", "$root\Driver\stealth.c", "$root\Driver\stealth.h",
               "$root\Driver\EFI\Boot\bootx64.efi", "$root\Client\Driver.cs", "$root\Client\Game.cs") {
    if (-not (Test-Path $f)) { Die "faltando: $f" }
}
Say '  ok' Green

Say '[2/11] ambiente'
$sb = 'desconhecido'
try { $sb = if (Confirm-SecureBootUEFI) { 'ATIVO' } else { 'desativado' } } catch { }
Say "  Secure Boot: $sb | Win11: $([Environment]::OSVersion.Version.Build -ge 22000)"
if ($sb -eq 'ATIVO') { Say '  assinatura e enrolamento serao feitos' Yellow }

Say '[3/11] toolchain'
$vs = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vs)) { Die 'Visual Studio ausente' }
$vsp = (& $vs -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)
if (-not $vsp) { Die 'VS sem workload C++ x64' }
$vsp = $vsp.Trim()
if (-not (Test-Path "$vsp\VC\Auxiliary\Build\vcvars64.bat")) { Die 'vcvars64.bat ausente' }

$kits = "${env:ProgramFiles(x86)}\Windows Kits\10"
if (-not (Test-Path "$kits\Include")) { Die 'WDK ausente: https://learn.microsoft.com/windows-hardware/drivers/download-the-wdk' }
$k = Get-ChildItem "$kits\Include" -Directory |
     Where-Object { Test-Path "$($_.FullName)\km\ntifs.h" } |
     Sort-Object Name -Descending | Select-Object -First 1
if (-not $k) { Die 'ntifs.h nao encontrado - WDK incompleto' }

$inc  = $k.FullName
$libp = "$kits\Lib\$($k.Name)"
if (-not (Test-Path "$inc\km\ntifs.h")) { Die "ntifs.h sumiu de $inc" }
if (-not (Test-Path "$libp\km\x64\ntoskrnl.lib")) { Die "ntoskrnl.lib ausente em $libp\km\x64" }

$signtool = Get-ChildItem "$kits\bin" -Directory | Sort-Object Name -Descending |
            ForEach-Object { Join-Path $_.FullName 'x64\signtool.exe' } |
            Where-Object { Test-Path $_ } | Select-Object -First 1
Say "  ok (WDK $($k.Name))" Green
Say "  include: $inc" DarkGray
if ($sb -eq 'ATIVO' -and -not $signtool) { Die 'signtool nao encontrado no WDK' }

Say '[4/11] csproj'
$csproj = "$root\Client\Client.csproj"
(Get-Content $csproj -Raw) -replace '<OutputType>WinExe</OutputType>', '<OutputType>Exe</OutputType>' | Set-Content $csproj -Encoding ASCII
Say '  ok' Green

Say '[5/11] cliente'
if (-not (Select-String -Path "$root\Client\Program.cs" -Pattern 'CaptureKey' -Quiet)) { Die 'Program.cs sem captura de tecla' }
Say '  ok' Green

Say '[6/11] build_driver.bat'
Set-Content "$root\Driver\build_driver.bat" -Encoding ASCII -Value @'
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
'@
Say '  ok' Green

Say '[7/11] build do driver'
$mf = "$root\Driver\memory.efi"
$old = if (Test-Path $mf) { (Get-Item $mf).LastWriteTimeUtc } else { [datetime]::MinValue }
Push-Location "$root\Driver"
$c = Native "build_driver.bat 0x5A17C0DE `"$vsp`" $($k.Name)"
Pop-Location
if ($c -ne 0) {
    Say "  diagnostico:" Yellow
    Get-ChildItem "$inc\km" -Filter 'ntifs.h' -ErrorAction SilentlyContinue | ForEach-Object { Say "    $($_.FullName)" Yellow }
    Get-ChildItem "$libp\km\x64" -Filter 'ntoskrnl.lib' -ErrorAction SilentlyContinue | ForEach-Object { Say "    $($_.FullName)" Yellow }
    Die "build do driver falhou ($c)"
}
if ((Get-Item $mf).LastWriteTimeUtc -le $old) { Die 'memory.efi nao regenerado' }
Say "  ok ($((Get-Item $mf).Length) bytes)" Green

Say '[8/11] build do cliente'
Push-Location "$root\Client"; $c = Native 'build_client.bat'; Pop-Location
if ($c -ne 0) { Die "build do cliente falhou ($c)" }
if (-not (Test-Path "$root\Client\out\RuntimeBrokerSvc.exe")) { Die 'exe nao gerado' }
Say '  ok' Green

Say '[9/11] particao EFI'
foreach ($l in 'S','T','U','V','W') {
    if (Test-Path "${l}:\") { continue }
    Native "mountvol ${l}: /S" | Out-Null
    if (Test-Path "${l}:\EFI") { $script:esp = "${l}:"; break }
}
if (-not $script:esp) { Die 'nao consegui montar a ESP' }
$boot = "$script:esp\EFI\Microsoft\Boot"
if (-not (Test-Path "$boot\bootmgfw.efi")) { Die "bootmgfw.efi ausente em $boot" }

if (-not (Test-Path "$boot\bootmgfw.efi.bak")) { Copy-Item "$boot\bootmgfw.efi" "$boot\bootmgfw.efi.bak" -Force }
Copy-Item "$root\Driver\EFI\Boot\bootx64.efi" "$boot\loader.efi" -Force
Copy-Item $mf "$boot\memory.efi" -Force
if ((Get-Item "$boot\loader.efi").Length -ne (Get-Item "$root\Driver\EFI\Boot\bootx64.efi").Length) { Die 'loader truncado' }
if ((Get-Item "$boot\memory.efi").Length -ne (Get-Item $mf).Length) { Die 'payload truncado' }
Say '  copiado e verificado' Green

if ($sb -eq 'ATIVO') {
    Say '[10/11] assinatura e db'
    $subj = 'CN=ValExt-EFI'
    Get-ChildItem Cert:\LocalMachine\My | Where-Object { $_.Subject -eq $subj } | Remove-Item -ErrorAction SilentlyContinue
    $cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject $subj -CertStoreLocation Cert:\LocalMachine\My -NotAfter (Get-Date).AddYears(5)
    $pw  = [Convert]::ToBase64String((1..18 | ForEach-Object { [byte](Get-Random -Max 256) }))
    $pfx = "$root\sign.pfx"
    $cer = "$root\val-ext.cer"
    Export-PfxCertificate -Cert $cert -FilePath $pfx -Password (ConvertTo-SecureString $pw -AsPlainText -Force) | Out-Null
    Export-Certificate -Cert $cert -FilePath $cer | Out-Null

    foreach ($f in "$boot\loader.efi", "$boot\memory.efi") {
        if ((Native "`"$signtool`" sign /fd SHA256 /f `"$pfx`" /p $pw `"$f`"") -ne 0) { Die "assinatura falhou: $f" }
        if ((Native "`"$signtool`" verify /pa `"$f`"") -ne 0) { Die "verificacao falhou: $f" }
    }
    Say '  assinado e verificado' Green

    $cb = [IO.File]::ReadAllBytes($cer)
    $tg = [Guid]'a5c059a1-94e4-4aa7-87b5-ab155c2bf072'
    $ss = 16 + $cb.Length
    $ms = New-Object IO.MemoryStream
    $bw = New-Object IO.BinaryWriter($ms)
    $bw.Write($tg.ToByteArray()); $bw.Write([uint32](28 + $ss)); $bw.Write([uint32]0); $bw.Write([uint32]$ss)
    $bw.Write([Guid]::Empty.ToByteArray()); $bw.Write($cb); $bw.Flush()

    try {
        $db = Get-SecureBootUEFI -Name db -OutputAsByteArray
        Set-SecureBootUEFI -Name db -Content ($db.Bytes + $ms.ToArray())
        $script:dbDone = $true
        Say '  certificado enrolado no db' Green
    } catch {
        Say "  enrolamento automatico falhou: $_" Yellow
        Say "  enrola $cer na BIOS antes de reiniciar" Yellow
    }
    Remove-Item $pfx -Force -ErrorAction SilentlyContinue
} else {
    Say '[10/11] Secure Boot desativado, assinatura pulada'
}

Say '[11/11] bcdedit'
if ((Native 'bcdedit /set {bootmgr} path \EFI\Microsoft\Boot\loader.efi') -ne 0) { Die 'bcdedit falhou' }
$script:bcdDone = $true
Native "mountvol $script:esp /D" | Out-Null
$script:esp = $null
Say '  ok' Green

Set-Content "$root\start.bat" -Encoding ASCII -Value @'
@echo off
cd /d "%~dp0Client\out"
RuntimeBrokerSvc.exe
pause
'@
Set-Content "$root\desinstalar.bat" -Encoding ASCII -Value @'
@echo off
bcdedit /set {bootmgr} path \EFI\Microsoft\Boot\bootmgfw.efi
echo Revertido. Reinicie.
pause
'@

Say ''
Say ' Instalado.' Green
Say ' Reinicie. Depois: BORDERLESS, start.bat, aperte a tecla que ele pedir.' DarkGray
if ($sb -eq 'ATIVO' -and -not $script:dbDone) {
    Say ''
    Say ' PENDENTE: enrolar val-ext.cer na BIOS, senao o boot volta pro Windows.' Yellow
}
Say ''
if ((Read-Host 'Reiniciar agora? (S/N)') -match '^[Ss]') { Restart-Computer -Force }