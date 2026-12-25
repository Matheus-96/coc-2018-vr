# Headset simulado

Um runtime OpenXR falso, de 64 bits, para testar o mod no jogo sem headset e sem pessoa. Um roteiro em texto diz onde estão a cabeça e as mãos e o que está apertado. A imagem de cada olho, as chamadas, os erros, os tempos e as vibrações ficam em arquivos.

Ele não prova conforto, escala nem nitidez.

## Usar

Para um teste no jogo, use `scripts\game.ps1`, que cuida do que está nesta seção: ver [`testes-no-jogo.md`](testes-no-jogo.md).

`scripts\build.ps1` gera `build\coc2018vr_headset.dll` e `build\coc2018vr_headset.json`. Defina as variáveis só no processo que abre o jogo:

| Variável | Valor |
|---|---|
| `XR_RUNTIME_JSON` | Caminho completo de `coc2018vr_headset.json`. É o que ativa o simulador |
| `COC2018VR_SIM_SCRIPT` | Caminho do roteiro. Sem ela, nada se mexe |
| `COC2018VR_SIM_OUT` | Pasta de saída. Sem ela, `out\headset` do repositório |

`COC2018VR_SIM_NEXT` é o caminho de um arquivo que, ao aparecer depois do fim de um roteiro, dá o seguinte: uma linha com o roteiro, uma com a pasta de saída e uma com os pedidos do `-Explore`, ou vazia. O simulador o apaga e recomeça o relógio e os arquivos. É o que o `game.ps1 -Next` usa.

Nada é escrito no registro: o runtime OpenXR do sistema continua o mesmo, e os outros programas não são afetados.

**O processo não pode estar elevado.** O loader da Khronos ignora `XR_RUNTIME_JSON` em processo de integridade alta e usa o runtime do sistema. O agente desta máquina roda elevado e na sessão 0; a tarefa agendada com `LogonType Interactive` e `RunLevel Limited` resolve os dois problemas. Se `headset.log` não aparecer, é a primeira coisa a conferir.

## Roteiro

Uma instrução por linha. `#` começa um comentário. O tempo é em segundos e começa no primeiro `xrWaitFrame`, não na abertura do jogo.

```
size 1056 1152               # pixels por olho. Padrão: 2112 2304
rate 72                      # quadros por segundo. Padrão: 72
0        head pos 0 1.7 0    # muda na hora
2..3     head rot 90 0 0     # chega lá aos poucos, entre 2 e 3 s
4        right a 1
4.2      right a 0
5..5.5   left grip 1
6        left stick 0 -1
8        capture virado      # virado-left.png e virado-right.png
```

| Controle | Quem | Valores |
|---|---|---|
| `pos` | `head`, `left`, `right` | x, y e z em metros: direita, cima e **para trás**, a partir do chão |
| `rot` | `head`, `left`, `right` | Giro, inclinação e rolagem em graus: direita, cima e tombar para a direita |
| `trigger`, `grip` | `left`, `right` | 0 a 1 |
| `stick` | `left`, `right` | x e y, de -1 a 1 |
| `stickclick`, `thumbrest`, `triggertouch`, `sticktouch` | `left`, `right` | 0 ou 1 |
| `x`, `y`, `menu`, `xtouch`, `ytouch` | `left` | 0 ou 1 |
| `a`, `b`, `system`, `atouch`, `btouch` | `right` | 0 ou 1 |
| `active` | `left`, `right` | 0 desliga o controle |

- Um valor fica até a próxima instrução do mesmo controle. Quem aperta precisa soltar.
- Apertar já conta como tocar.
- As poses `grip` e `aim` de cada mão são a mesma. Nos Touch de verdade, a de mirar é inclinada em relação à outra.
- Um erro no roteiro impede a criação da instância, e o log diz a linha. Assim um teste não roda pela metade.

## Saída

Os arquivos são refeitos a cada roteiro, e as imagens que o roteiro pede são apagadas antes de começar: a que existir no fim é desta execução. Eles podem ser lidos com o jogo aberto. Encerrar o jogo à força perde no máximo o último segundo dos tempos e contagens.

| Arquivo | Conteúdo |
|---|---|
| `headset.log` | Chamadas, estados da sessão, capturas e erros. Chamada frequente aparece só na primeira vez; erro repetido, na 1ª, 10ª, 100ª... |
| `calls.csv` | Total de chamadas e de erros por função |
| `frames.csv` | Por quadro: momento, intervalo desde o anterior, espera em `xrWaitFrame`, atualizações perdidas e camadas |
| `haptics.csv` | Por vibração: momento, mão, força (0 a 1), duração em ms (`min` é a menor possível) e frequência. Força 0 e duração 0 é um pedido de parar |
| `<nome>-left.png`, `<nome>-right.png` | O que cada olho vê, com todas as camadas |

- Depois da última instrução, e com as imagens gravadas, sai no log a linha `script finished`. É o sinal de que o jogo pode ser fechado.
- A captura espera o primeiro quadro com imagem depois do momento pedido. O log diz o momento real.
- Capturas do jogo não vão para o repositório.
- A DLL exporta também `coc2018vr_move_hand`, que põe uma mão em um lugar a partir da cabeça, até o roteiro movê-la de novo. O pedido `touch` a usa.
- A DLL exporta `coc2018vr_script_time`, o momento atual do roteiro em segundos, e `coc2018vr_script_number`, que muda quando outro roteiro começa. A ferramenta de [`mapa-do-jogo.md`](mapa-do-jogo.md) a usa para seguir o mesmo relógio.
- Transparências saem um pouco mais escuras que no headset, porque a mistura é feita sobre as cores já codificadas.
- A captura copia a imagem da placa de vídeo e atrasa o quadro em que acontece. Descarte esse quadro ao medir tempo.

## O que o UEVR 1.05 pede

Observado no jogo em 2026-12-23, pelo log do simulador e o do UEVR:

- Extensões ativadas: `XR_KHR_D3D11_enable`, `XR_KHR_composition_layer_depth` e `XR_KHR_composition_layer_cylinder`. São as três que o simulador oferece.
- Uma imagem para os dois olhos, lado a lado (2112 × 1152 com 1056 × 1152 por olho), em B8G8R8A8 sRGB, mais uma de profundidade.
- Camadas: a projeção, um `quad` com a interface do jogo e outro com o menu do UEVR, quando aberto.
- Ele tenta cada caminho em cada controle e descarta os recusados. Os 14 erros `XR_ERROR_PATH_UNSUPPORTED` de `xrSuggestInteractionProfileBindings` são esperados, e aparecem também com o headset de verdade.
- Os erros de `xrGetInstanceProcAddr` em `calls.csv` são o loader perguntando por funções de extensões que não existem aqui.

## Testes

`verify.ps1` roda três, sem o jogo: `headset_script` (roteiro), `headset_image` (montagem da imagem) e `headset_runtime`. O último carrega a DLL pelo manifesto, usa o runtime como o UEVR usa, com D3D11 por software, e confere tudo pelos arquivos em `out\headset-test`.

Para passar pelo loader de verdade, rode em um processo não elevado:

```
build\runtime_test.exe build\coc2018vr_headset.json out\loader <pasta do UEVR>\openxr_loader.dll
```
