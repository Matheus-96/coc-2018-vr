# Primeira sessão com o UEVR sem modificações

2026-12-23, cerca de 4 minutos e meio com o jogo aberto, no Quest 2 por Virtual Desktop.

**Veredito do usuário no headset: "tudo funcionou muito bem".** O UEVR fica como base técnica. O usuário não detalhou item por item: escala, leitura, diálogos e defeitos em um olho só seguem para o QA do lote 1.

## Configuração usada

| Item | Valor |
|---|---|
| UEVR | 1.05, padrão de fábrica |
| Runtime | OpenXR do Virtual Desktop (Streamer 1.34.25) |
| Modo de renderização | **Native Stereo** (`VR_RenderingMethod=0`) |
| Escala | `VR_WorldScale=1.0` |
| Resolução por olho | 2112 × 2304 |
| Gráficos do jogo | Todos os grupos `sg.*` em 3, `ResolutionQuality` 100, VSync ligado, sem limite de fps |

O fps não foi medido.

## Observado nos logs e no disco

- O jogo roda em **D3D11**. O UEVR tenta D3D12 primeiro, desiste em cerca de 1 s e segue.
- A versão exata da engine é **4.15.2**.
- A entrada passa por `xinput1_3.dll`, e os dois Touch são reconhecidos.
- Injeção feita cerca de 20 s depois de a janela do jogo aparecer. A janela ficou alguns segundos sem responder e voltou sozinha.
- O log do UEVR traz erros que não impediram a sessão, entre eles `Failed to find stereo rendering device`, `Depth texture is null` e `Failed to find backbuffer format cvar`.
- Configuração em `%LOCALAPPDATA%\CallOfCthulhu\Saved\Config\WindowsNoEditor`, saves em `Saved\SaveGames` (`SaveSlot_00.sav`, `Configuration.sav`) e relatórios de erro em `Saved\Logs`.
- Perfil e log do UEVR em `%APPDATA%\UnrealVRMod\CallOfCthulhu`.

## Defeito: erro ao sair pelo menu

Ao sair pelo menu, o jogo caiu com um erro de memória e o processo ficou preso por cerca de um minuto:

```
LowLevelFatalError [MallocBinned2.cpp, linha 1027]
FMallocBinned2 Attempt to realloc an unrecognized block ... canary == 0x9b != 0xe3
```

O save tinha sido gravado 32 s antes. Aconteceu na única saída feita, então não se sabe se é sempre, nem se ocorre sem o UEVR. **Corrigido em 2026-12-24 pelo nosso plugin.** A causa e as medições estão em [`saida-do-jogo.md`](saida-do-jogo.md).

A mensagem indica memória reservada por um alocador e devolvida a outro, possivelmente entre o UEVR e o jogo [hipótese].

## Abrir programas a partir de um agente

O Claude Code desta máquina pode rodar na sessão 0 do Windows, de serviços. Um programa aberto dali não aparece na área de trabalho e não enxerga o headset. Antes de abrir o jogo, compare `(Get-Process -Id $PID).SessionId` com a sessão do `explorer`. Se for diferente, use uma tarefa agendada temporária com `LogonType Interactive`, e apague a tarefa depois.

## Rodar o jogo sem aparecer na tela

Testado em 2026-12-23, com outra pessoa usando o PC. Jogo sem UEVR, em janela de 1280 × 720.

| Forma | Resultado |
|---|---|
| Sessão 0, de serviços | **Não funciona.** `CreateSwapChain` falha com `887A0022` e o jogo fecha com erro |
| Área de trabalho oculta na sessão do usuário (`CreateDesktopW` e `lpDesktop = winsta0\nome`) | **Roda.** 48 s estáveis, cerca de 1,5 GB de memória e 19% da GPU, medidos uma vez |

- `-nosound` não impediu o jogo de abrir uma sessão de áudio. Ela foi silenciada só para o processo do jogo, uns 7 s após abrir, e o volume foi devolvido no fim.
- `PrintWindow` devolveu imagens brancas. A imagem tem de ser capturada por dentro, pelo headset simulado.
- Sequência usada: copiar saves e configuração; criar a área oculta; abrir o jogo nela com `CreateProcessW`, em prioridade baixa; silenciar a sessão de áudio do processo assim que ela surgir; no fim, suspender o processo, devolver o volume, encerrar só esse processo e restaurar os arquivos.
- O jogo reescreveu `Engine.ini`. Os testes devem copiar e restaurar `Saved\Config` e `Saved\SaveGames`.

### Com o UEVR e o plugin

Testado em 2026-12-23, duas vezes, por 48 s e 45 s, na área de trabalho oculta e sem headset. `XR_RUNTIME_JSON` apontava para um arquivo inexistente, para não acordar o Virtual Desktop nem o SteamVR.

- **A injeção funciona na área oculta.** A janela surgiu em 7 s. Com mais 15 s de espera, `openxr_loader.dll` e depois `UEVRBackend.dll` foram carregadas no processo por `LoadLibraryW`, sem o `UEVRInjector.exe`.
- O UEVR achou o nosso plugin na pasta `plugins` do perfil e o iniciou menos de 1 s depois. A versão saiu no `log.txt`. Na segunda vez, ele também leu na carga um `coc2018vr.ini` com `main_hand = left` e avisou da linha inválida.
- Com `openxr_loader.dll` já carregada, o UEVR não tenta o OpenVR: `OpenVR failed to load: OpenXR already loaded`.
- **Sem runtime, o tick da engine não chega aos plugins.** O UEVR registrou `Could not create openxr instance: -51` e não interceptou `UGameEngine::Tick`. Na sessão com o headset, o log mostra `Hooked UGameEngine::Tick!` e a primeira chamada. O que depende do tick, como reler a configuração, só pode ser visto no jogo com o headset simulado.
- O áudio foi silenciado cerca de 1 s depois de a janela aparecer, procurando a sessão do processo a cada 0,15 s.
- `conhost.exe --headless powershell.exe ...` na tarefa agendada evita que uma janela de console pisque na tela [hipótese: ninguém estava olhando].
- Saves, configuração e perfil do UEVR foram restaurados e conferidos por hash, sem diferenças.

### Com o UEVR e o headset simulado

Testado em 2026-12-23, três vezes, na área de trabalho oculta, com 1056 × 1152 por olho e sem o nosso plugin. Uso e arquivos em [`headset-simulado.md`](headset-simulado.md).

- **A imagem sai nos dois olhos**, no menu inicial, com o fundo em 3D e a interface do jogo em um painel. Girar a cabeça 60° para a direita levou o painel para a esquerda; andar 0,5 m para o lado também o deslocou.
- O UEVR interceptou `UGameEngine::Tick`, o que não acontece sem runtime. Nenhum `xrEndFrame` foi recusado nas três vezes (2331, 1194 e 2008 quadros).
- **Os controles simulados funcionam.** O analógico mudou a seleção no menu do UEVR, e L3 + R3 o fechou. Com ele fechado, o A passou da tela de título para o menu principal, e o analógico mudou a seleção de New Game para Load Game.
- O menu do UEVR abre sozinho e fica na frente do jogo, recebendo os controles. O roteiro precisa fechá-lo com `stickclick` nos dois lados.
- A sessão chegou a `FOCUSED` cerca de 5 s depois da injeção. A tela de título apareceu entre 11 e 17 s do tempo do roteiro.
- Nenhuma vibração foi pedida nos menus. O registro de vibrações só foi provado pelo teste sem o jogo.
- Saves, configuração e perfil do UEVR foram restaurados e conferidos por hash, sem diferenças.

### Um jogo novo, até andar

Testado em 2026-12-24 com `scripts\game.ps1`, que reúne tudo o que está acima. Uso em [`testes-no-jogo.md`](testes-no-jogo.md).

- **O roteiro sai do título, começa um jogo novo em um lugar vazio, passa pelo vídeo e chega à caverna do primeiro sonho.** Lá, o analógico esquerdo andou até a escada, o direito girou a visão e mover a cabeça 0,3 m para o lado mudou o ponto de vista.
- **A cena sai nos dois olhos, com perspectiva.** Com 1056 px por olho, o painel do menu aparece deslocado em 89 px em todos os pontos; na caverna, o deslocamento vai de 78 a 117 px, conforme o ponto da cena.
- Com o nosso plugin instalado, o log do UEVR mostra que ele foi carregado e que `UGameEngine::Tick` foi interceptado.
- A janela surgiu 8 a 9 s depois de abrir o jogo. O headset simulado começou 23 a 25 s depois de `UEVRBackend.dll` ser carregada.
- Com o vídeo ou a tela de carregamento em um painel, o cenário 3D já carregado aparece em volta dele. No lote 2, isso precisa ser tratado.
- Uma sonda na área de trabalho do usuário, a cada 0,1 s durante dois testes, não viu janela do jogo, nem foco nele, nem mudança de foco, nem o cursor preso a uma área.
- **O Windows guarda o mudo do jogo mesmo que o processo seja morto.** Quem silencia tem de devolver o som com o jogo aberto; senão, ele abre mudo na próxima vez.
- Fechado à força o jogo, o som ainda pôde ser devolvido depois, pela sessão de áudio que já estava em mãos.
- Fechado à força o jogo, o `game.ps1` ou o runner, o jogo não ficou aberto, e os arquivos voltaram (no caso do runner, com `-Restore`).
