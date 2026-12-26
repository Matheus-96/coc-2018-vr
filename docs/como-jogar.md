# Como jogar

Do zero até a primeira cena, com um Quest 2 e o Virtual Desktop. O mod ainda está em construção: por enquanto, ele é compilado no seu PC.

Marca **[não testado]**: passo tirado da documentação de outro programa, que ainda não repetimos aqui.

## 1. Preparar o PC, uma vez só

1. **O jogo**: Call of Cthulhu (2018), versão GOG. Abra uma vez sem VR, para ele criar as configurações, e feche.
2. **.NET 6**: o UEVR precisa dele. Baixe o instalador x64 em <https://dotnet.microsoft.com/en-us/download/dotnet/6.0>.
3. **UEVR 1.05**: baixe o `UEVR.zip` em <https://github.com/praydog/UEVR/releases/tag/1.05>. Crie a pasta `Tools\UEVR-1.05\app` dentro da sua pasta de usuário e extraia tudo nela. O arquivo `UEVRInjector.exe` tem de ficar direto em `app`. Se preferir outro lugar, veja o passo 2.
4. **Visual Studio Build Tools**, para compilar o mod: o que marcar está em [`build.md`](build.md).
5. **Virtual Desktop**: o aplicativo no Quest e o Virtual Desktop Streamer no PC. No Streamer, em Options, deixe **OpenXR Runtime** em **VDXR** [não testado: a sessão aprovada usou o OpenXR do Virtual Desktop, mas não anotou essa opção].
6. Desligue o HDR do Windows e feche programas que desenham por cima do jogo, como o RivaTuner.

## 2. Instalar o mod

Se ainda não tem este repositório, baixe em <https://github.com/Matheus-96/coc-2018-vr>, em **Code**, **Download ZIP**, e extraia.

Com o jogo fechado, abra o PowerShell na pasta deste repositório e rode:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install.ps1
```

Se o UEVR estiver em outro lugar, acrescente `-Uevr "D:\minha pasta\UEVR"`.

O comando compila o mod e o copia para `%APPDATA%\UnrealVRMod\CallOfCthulhu`, a pasta que o UEVR usa para este jogo. O que já estava lá é guardado antes. Nada muda na pasta do jogo, nem nos seus saves.

**Para atualizar**, rode o mesmo comando de novo. Se você mudou o arquivo de opções, ele continua como você deixou.

## 3. Abrir o jogo em VR

1. Ligue os controles, coloque o Quest 2 e conecte ao PC pelo Virtual Desktop. Não abra o SteamVR.
2. No PC, abra o Call of Cthulhu e espere a tela de título.
3. Abra o `UEVRInjector.exe`, na pasta do UEVR. Na primeira vez, ele avisa que encontrou o Virtual Desktop: clique em **OK**.
4. Na lista de programas, escolha **CallOfCthulhu**. Se ele não aparecer, clique em **Restart as Administrator**.
5. Marque **OpenXR** e clique em **Inject**. O jogo pode parar de responder por alguns segundos e volta sozinho.
6. O menu do UEVR aparece na frente do jogo. Para fechá-lo, aperte os dois analógicos ao mesmo tempo, como botões. O mesmo gesto o abre de novo.

## 4. Chegar à primeira cena

1. Aperte **A** na tela de título, escolha **New Game** e um lugar vazio para salvar.
2. A carga leva cerca de 30 segundos e espera um botão. Aperte **A**.
3. Passa um vídeo de uns 45 segundos, em um painel. Depois, o personagem abre uma grade, e você já pode andar: é a caverna do primeiro sonho.
4. Fique de pé, olhe para a frente e **segure o botão Menu do controle esquerdo por 1 segundo**. Isso acerta a sua altura e o centro.

| Controle | O que faz |
|---|---|
| Analógico esquerdo | Anda para onde você olha |
| Analógico direito, para os lados | Gira |
| Mão em um objeto e grip | Usa: abre, pega, lê, conversa. De longe, aponte a mão |
| Mão na cintura ou no peito e grip | Saca: lampião de um lado da cintura, arma do outro, isqueiro no peito. Segure o grip para não largar |
| Gatilho da mão com a arma | Atira para onde o cano aponta. Sem balas na arma, recarrega |
| Y, ou B com a mão esquerda | Acende e apaga a luz, mesmo a que está no chão |
| Soltar o grip | Larga o objeto, que cai. No lugar dele no corpo, guarda. O que ficar a 10 m volta sozinho |
| A | Usa e confirma, pelo olhar |
| B | Volta, pula falas e agacha |
| Agachar de verdade, uns 40 cm | Agacha o personagem. O B serve para trechos longos |
| Inclinar o corpo para o lado | Espia, e o personagem vai junto. O grip longe de objetos inclina só a visão |
| Mão na porta de um armário e grip | Esconde. Para olhar para fora, vire-se: a visão não gira sozinha. O mesmo gesto sai |
| Mão direita e gatilho, nos menus | Aponta e clica |
| Girar a mão direita, ao inspecionar | Gira o objeto. O grip o solta |
| Menu, um toque | Pausa |
| Menu, 1 segundo | Recentra |

Todos os botões, e como jogar com a mão esquerda, estão em [`controles.md`](controles.md).

## 5. Ajustar o conforto

Abra `%APPDATA%\UnrealVRMod\CallOfCthulhu\coc2018vr.ini` no Bloco de Notas. Pode ser com o jogo aberto: a mudança vale cerca de 1 segundo depois de salvar.

| Opção | Valores | O que faz |
|---|---|---|
| `turn` | `smooth` ou `snap` | Giro contínuo, que é o padrão, ou em passos |
| `turn_speed` | 30 a 360 | Velocidade do giro contínuo, em graus por segundo. Padrão: 150 |
| `turn_angle` | 10 a 90 | Tamanho de cada passo, em graus. Padrão: 45 |
| `vignette` | `on` ou `off` | Escurece as bordas enquanto você anda ou gira com o analógico. Padrão: `off` |
| `vignette_angle` | 30 a 100 | Quanto do meio fica limpo, em graus. Menor escurece mais. Padrão: 60 |
| `main_hand` | `right` ou `left` | Mão principal. `left` espelha todos os controles. Padrão: `right` |
| `inspect_by_hand` | `on` ou `off` | O objeto inspecionado gira com a mão. Padrão: `on` |
| `laser` | `on` ou `off` | Linha fraca que sai do cano da arma. Padrão: `on` |
| `laser_opacity` | 1 a 100 | Quanto ela aparece, em %. Padrão: 15 |
| `hands` | `on` ou `off` | As mãos do personagem nos controles. Padrão: `on` |
| `arms` | `on` ou `off` | Os braços, até os ombros. `off` deixa só as mãos. Padrão: `on` |
| `arm_size` | 50 a 150 | Tamanho dos braços, em %. Padrão: 100 |
| `hand_pitch`, `hand_forward` e outras | | Acertam a mão no controle. Ver [`maos.md`](maos.md) |
| `dialogue_3d` | `on` ou `off` | Diálogos em volta de você, e não no painel. Padrão: `off` |
| `scene_3d` | `on` ou `off` | O mesmo para as cenas em que o jogo toma a câmera. Padrão: `off` |
| `subtitle_size`, `subtitle_distance`, `subtitle_angle` | Ver [`legendas.md`](legendas.md) | Tamanho e lugar das legendas. Padrão: 100, 1.2 e 20 |

Se sentir enjoo, comece por `turn = snap` e `vignette = on`. As outras opções estão em [`build.md`](build.md).

## 6. Remover o mod

Com o jogo fechado:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\uninstall.ps1
```

Sai só o que o mod instalou, e volta o que estava lá antes. Suas mudanças no `coc2018vr.ini` se perdem. As opções do UEVR voltam a ser as de antes da instalação. Os saves não são tocados.

## Se algo der errado

| Problema | O que fazer |
|---|---|
| "The game is open" | Feche o jogo e rode de novo |
| "A test of the mod is running" | Um teste automático está usando a mesma pasta. Espere terminar. Se ele foi cortado no meio, rode `scripts\game.ps1 -Restore` |
| "UEVRInjector.exe is not in ..." | O UEVR não está na pasta esperada. Use `-Uevr` |
| O jogo aparece só na tela do PC | Confira se marcou OpenXR no injetor e se o Quest estava conectado antes de injetar |
| Dúvida se o mod carregou | Procure `[coc2018vr] version` em `%APPDATA%\UnrealVRMod\CallOfCthulhu\log.txt` |
