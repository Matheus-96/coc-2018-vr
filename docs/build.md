# Compilar o plugin

## O que instalar

Só o **Visual Studio Build Tools** (ou o Visual Studio), com:

- Desenvolvimento para desktop com C++: MSVC x64 e SDK do Windows;
- Ferramentas do CMake em C++ para Windows, que trazem o CMake e o Ninja.

Nada precisa estar no PATH: os scripts acham as ferramentas pelo `vswhere`. Testado com o Build Tools 2026 (18.10, MSVC 19.51), em português. O jogo e o UEVR não são necessários para compilar nem para os testes.

## Comandos

Na raiz do repositório:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1    # compila
powershell -ExecutionPolicy Bypass -File scripts\verify.ps1   # compila e roda os testes sem o jogo
```

O plugin sai em `build\coc2018vr.dll`. Os dois scripts terminam com código diferente de zero em qualquer falha. Para compilar do zero, apague a pasta `build` antes.

Compile sempre pelo script. O compilador traduz o texto que diz ao Ninja quais cabeçalhos cada arquivo usa, e os acentos mudam com a página de código do console. O script a mantém fixa; sem isso, mudar um cabeçalho pode não recompilar nada.

Não compile duas cópias do repositório ao mesmo tempo, uma dentro da outra (por exemplo, em `out\`). A cópia de dentro falhou sem o arquivo `rules.ninja` em todas as vezes em que isso foi feito. A causa não foi investigada.

`verify.ps1` não roda os testes do Sandcastle, que são do Node: `npm test`.

## Onde fica cada coisa

| Caminho | Conteúdo |
|---|---|
| `CMakeLists.txt` | Alvos, testes e a versão do plugin (`project(... VERSION ...)`) |
| `plugin/src/plugin.cpp` | Entrada do plugin. Só aqui, no `effects.cpp`, no `player.cpp`, no `game_screen.cpp`, no `room.cpp`, no `writing.cpp`, no `signs.cpp` e no `explorer.cpp` se fala com o UEVR |
| `plugin/src/effects.*` | Efeitos desligados e correções da imagem. Ver [`perfil.md`](perfil.md) |
| `plugin/src/screen.*`, `plugin/src/game_screen.*` | Qual tela do jogo está aberta. Ver [`painel.md`](painel.md) |
| `plugin/src/panel.*`, `plugin/src/room.*` | Lugar do painel, origem do quarto e fundo escuro. Ver [`painel.md`](painel.md) |
| `plugin/src/player.*` | Corpo sob a cabeça, câmera nivelada e botão Menu. Ver [`corpo.md`](corpo.md) |
| `plugin/src/body.*`, `menu_button.*` | O cálculo disso, sem o jogo |
| `plugin/src/writing.*`, `overlay.*`, `caption.*`, `signs.*` | Legendas, marcas nos objetos e mira. Ver [`legendas.md`](legendas.md) |
| `plugin/src/shooting.*`, `aim.*`, `trace.*` | Tiro pelo cano, laser e o que está no caminho. Ver [`luzes-e-armas.md`](luzes-e-armas.md) |
| `plugin/src/turning.*` | Quanto girar com o analógico, contínuo ou em passos |
| `plugin/src/vignette.*` | Vinheta: quando aparece, e o desenho em D3D11. O `vignette.hlsl` é compilado pelo `fxc` do SDK do Windows |
| `plugin/src/steady.*` | Cálculo que tira o balanço da câmera |
| `plugin/src/explorer.*` | Ferramenta que lista os objetos do jogo, desligada por padrão. Ver [`mapa-do-jogo.md`](mapa-do-jogo.md) |
| `plugin/src/requests.*` | Leitura dos pedidos dessa ferramenta |
| `plugin/src/math.*` | Posição, rotação, metros e unidades, eixos do OpenXR e da Unreal |
| `plugin/src/config.*` | Arquivo de configuração |
| `plugin/src/engine_memory.*` | Correção do erro ao sair. Ver [`saida-do-jogo.md`](saida-do-jogo.md) |
| `profile/` | Opções do UEVR e do plugin que o mod entrega |
| `plugin/tests/` | Testes. `plugin_test` carrega a DLL de verdade com um UEVR falso |
| `simulator/` | Headset simulado, só para testes. Ver [`headset-simulado.md`](headset-simulado.md) |
| `runner/` | Abre e fecha o jogo para os testes, e os roteiros. Ver [`testes-no-jogo.md`](testes-no-jogo.md) |
| `simulator/third_party/openxr/` | Cabeçalhos do OpenXR 1.1.65, da Khronos, sob a licença MIT |
| `plugin/third_party/uevr/` | Cabeçalhos do UEVR 1.05 (API de plugins 2.34.0), com a licença MIT deles |

Para um teste novo, crie o `.cpp` em `plugin/tests` e acrescente o `add_executable` e o `add_test` no `CMakeLists.txt`.

## Instalar para jogar

`scripts\install.ps1` compila e instala, e `scripts\uninstall.ps1` desfaz. O passo a passo para quem joga está em [`como-jogar.md`](como-jogar.md). Os testes no jogo não precisam disso: o `game.ps1` usa o que está compilado e devolve o perfil no fim.

| Arquivo | Como é instalado em `%APPDATA%\UnrealVRMod\CallOfCthulhu` |
|---|---|
| `coc2018vr.dll` | Em `plugins\`, sempre substituído |
| `profile\config.txt` | Só as opções que estão nele trocam de valor. As outras do jogador ficam |
| Qualquer outro arquivo de `profile\`, em qualquer subpasta | Copiado no mesmo lugar. Se o jogador o mudou depois de instalar, uma nova instalação o mantém |

- **Um arquivo novo em `profile\` é instalado sem mudar o script.**
- O que existia antes fica em `coc2018vr-backup\`, na mesma pasta, com um registro em `installed.json`. O registro é gravado antes de qualquer troca, então os dois scripts podem ser repetidos se forem interrompidos.
- Instalar de novo não refaz a cópia: ela continua sendo a de antes do mod.
- Os scripts se recusam a rodar com o jogo aberto ou durante um teste no jogo. Não abrem a pasta dos saves.
- O teste `install`, no `verify.ps1`, usa pastas próprias no lugar das do usuário.

Ao carregar, o plugin escreve em `log.txt`:

```
[Plugin] [coc2018vr] version 0.1.0 loaded
```

## Configuração

Arquivo opcional: `%APPDATA%\UnrealVRMod\CallOfCthulhu\coc2018vr.ini`, com uma opção por linha e comentários com `#` ou `;`.

| Opção | Valores | Padrão | Efeito |
|---|---|---|---|
| `main_hand` | `left`, `right` | `right` | Mão principal. `left` troca os dois Touch. Ver [`controles.md`](controles.md) |
| `inspect_by_hand` | `on`, `off` | `on` | O objeto inspecionado gira com a mão principal. Ver [`inspecao.md`](inspecao.md) |
| `dialogue_3d`, `scene_3d` | `on`, `off` | `off` | Diálogos e cenas em 3D, e não no painel. Ver [`painel.md`](painel.md) |
| `follow_head` | `on`, `off` | `on` | O personagem acompanha a cabeça e os passos. Ver [`corpo.md`](corpo.md) |
| `panel_distance`, `panel_height`, `panel_curve`, `panel_background`, `panel_follow` | | `2`, `1.5`, `60`, `85`, `35` | Forma do painel, fundo escuro e folga antes de ele acompanhar a cabeça. Ver [`painel.md`](painel.md) |
| `subtitles`, `subtitle_distance`, `subtitle_angle`, `subtitle_size`, `subtitle_follow`, `crosshair`, `prompts`, `hud_follow` | | `on`, `1.2`, `20`, `100`, `30`, `off`, `on`, `30` | Legendas, mira, marcas e painel durante o jogo. Ver [`legendas.md`](legendas.md) |
| `laser`, `laser_opacity` | `on`, `off`; 1 a 100 | `on`, `15` | Linha do cano da arma. Ver [`luzes-e-armas.md`](luzes-e-armas.md) |
| `turn` | `smooth`, `snap` | `smooth` | Giro contínuo ou em passos. Ver [`corpo.md`](corpo.md) |
| `turn_speed` | 30 a 360 | `150` | Velocidade do giro contínuo, em graus por segundo |
| `turn_angle` | 10 a 90 | `45` | Ângulo de cada passo, em graus |
| `vignette` | `on`, `off` | `off` | Bordas escuras ao andar e girar com o analógico. Ver [`perfil.md`](perfil.md) |
| `vignette_angle` | 30 a 100 | `60` | O que fica limpo, em graus de lado a lado |
| `motion_blur` | `on`, `off` | `off` | Desfoque de movimento |
| `depth_of_field` | `on`, `off` | `off` | Profundidade de campo |
| `chromatic_aberration` | `on`, `off` | `off` | Aberração cromática |
| `camera_shake` | `on`, `off` | `off` | Tremores de câmera e balanço ao andar |

Nas quatro últimas, `on` devolve o que o jogo faz. O arquivo entregue com o mod é `profile\coc2018vr.ini`. O que foi medido de cada um está em [`perfil.md`](perfil.md).

O plugin confere a data e o tamanho do arquivo uma vez por segundo e relê quando mudam. O que faltar ou for inválido fica no padrão, com um aviso no log. Se o arquivo não puder ser lido, por estar preso em um editor, valem as opções atuais até ele ser liberado.

A conferência depende do tick da engine, que o UEVR só intercepta com um runtime OpenXR funcionando. Ver [`sessao-uevr.md`](sessao-uevr.md).
