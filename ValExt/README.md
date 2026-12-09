# ValExt

External (RPM) para Valorant. Sem injecao, sem driver.

## Uso
1. Rode como **administrador**.
2. Deixe o jogo em **Janela sem borda** (fullscreen exclusivo esconde o overlay).
3. INSERT alterna o overlay, END fecha.

## Camada de leitura
`process.cpp` tenta, nesta ordem:
1. `OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION)` elevado
2. `NtReadVirtualMemory` em vez de `ReadProcessMemory`
3. Duplicacao de handle existente via `NtQuerySystemInformation`

O passo 3 existe porque o Vanguard faz `ObRegisterCallbacks` e remove
`PROCESS_VM_READ` do handle. Se os tres falharem, o log mostra
`PROC all_open_methods_failed`.

## Offsets
`offsets.json`. Assinaturas de `GWorld`/`GObjects` no topo, resto sao
deslocamentos da cadeia UE4. Depois de cada patch do jogo, atualize.
`ext.log` registra `OFF gworld at=... -> ...` para conferir se a assinatura
resolveu (0x0 = assinatura morta).

## Ajuste de mira
`smoothness` (3), `flickTime` (0.14), `reactionMs` (45), `jitter` (0.30),
`overshoot` (0.88). Calibre `countsPerFov` com sensibilidade 1.0.