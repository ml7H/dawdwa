# val-external (EFI)

## Ordem

1. Driver: abra o x64 Native Tools Command Prompt, va em Driver\, rode `build_driver.bat 0x5A17C0DE`
   (a seed TEM que ser 0x5A17C0DE para casar com o cliente).
2. Copie Driver\memory.efi e Driver\EFI\Boot\bootx64.efi para a particao EFI.
3. Cliente: em Client\, rode `build_client.bat`.
4. Jogo em BORDERLESS. Rode RuntimeBrokerSvc.exe. Insert encerra.

## Estado

- globais: assinatura de cifra -> varredura por valor -> RVA fixa
- offsets: conjunto unico em Client\Game.cs, atualizar por patch
- deteccao: nome de device e IOCTLs por seed, modulo e driver object ocultos

