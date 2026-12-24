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
| `plugin/src/plugin.cpp` | Entrada do plugin. Só aqui, no `effects.cpp`, no `player.cpp` e no `explorer.cpp` se fala com o UEVR |
| `plugin/src/effects.*` | Efeitos desligados e correções da imagem. Ver [`perfil.md`](perfil.md) |
| `plugin/src/player.*` | Corpo sob a cabeça, câmera nivelada e botão Menu. Ver [`corpo.md`](corpo.md) |
| `plugin/src/body.*`, `menu_button.*` | O cálculo disso, sem o jogo |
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

## Instalar para testar

Com o jogo fechado, copie `coc2018vr.dll` para `%APPDATA%\UnrealVRMod\CallOfCthulhu\plugins`. Ao carregar, o plugin escreve em `log.txt`, na pasta acima dessa:

```
[Plugin] [coc2018vr] version 0.1.0 loaded
```

## Configuração

Arquivo opcional: `%APPDATA%\UnrealVRMod\CallOfCthulhu\coc2018vr.ini`, com uma opção por linha e comentários com `#` ou `;`.

| Opção | Valores | Padrão | Efeito |
|---|---|---|---|
| `main_hand` | `left`, `right` | `right` | Mão principal. Ainda sem efeito no jogo |
| `follow_head` | `on`, `off` | `on` | O personagem acompanha a cabeça e os passos. Ver [`corpo.md`](corpo.md) |
| `motion_blur` | `on`, `off` | `off` | Desfoque de movimento |
| `depth_of_field` | `on`, `off` | `off` | Profundidade de campo |
| `chromatic_aberration` | `on`, `off` | `off` | Aberração cromática |
| `camera_shake` | `on`, `off` | `off` | Tremores de câmera e balanço ao andar |

Nas quatro últimas, `on` devolve o que o jogo faz. O arquivo entregue com o mod é `profile\coc2018vr.ini`. O que foi medido de cada um está em [`perfil.md`](perfil.md).

O plugin confere a data e o tamanho do arquivo uma vez por segundo e relê quando mudam. O que faltar ou for inválido fica no padrão, com um aviso no log. Se o arquivo não puder ser lido, por estar preso em um editor, valem as opções atuais até ele ser liberado.

A conferência depende do tick da engine, que o UEVR só intercepta com um runtime OpenXR funcionando. Ver [`sessao-uevr.md`](sessao-uevr.md).
