# Legendas, avisos, dicas e mira

O que o jogo escreve sobre a tela durante a ação.

As marcas são as de [`mapa-do-jogo.md`](mapa-do-jogo.md): [obs] foi visto no jogo com o headset simulado, [hip] é suposição. Conforto, tamanho e nitidez dependem do teste no headset.

## O que o jogador vê

### Legendas

- A legenda é desenhada pelo mod, solta no mundo, em branco sobre fundo escuro translúcido. A do jogo é escondida.
- Aparece a 1,2 m, 20° abaixo do horizonte [obs]. Não inclina com a cabeça.
- Fica parada até a cabeça virar 30°. Depois desliza até a frente e para de novo [obs: parada a 20°, movida a 60°].
- Vale em vídeo, cena plana no painel, cena em 3D e diálogo [obs]. Não foi vista legenda repetida.
- Depois de 1 s sem fala, a próxima abre direto à frente.
- Não aparece em menu, inventário, documento nem carregamento.

### Avisos, dicas e mira

- A mira central fica escondida [obs]. Com uma arma na mão, somem também as marcas de alvo do jogo. A mira é o laser do cano: ver [`luzes-e-armas.md`](luzes-e-armas.md).
- O que pode ser usado é marcado no próprio objeto: um ponto, e **Ⓐ** (com a descrição, quando o jogo tem uma) no que está em foco [obs]. O tamanho é um ângulo fixo, então cresce em metros com a distância. Os ícones do jogo são escondidos. Com `main_hand = left`, o Ⓐ é o X do Touch, como nos ícones do jogo: ver [`controles.md`](controles.md).
- Item recebido, lugar descoberto, tutorial, sanidade e objetivo continuam sendo os do jogo, no painel curvo [obs]. O painel acompanha depois de 30° e quando o jogador anda mais de 0,5 m. Nada fica preso ao rosto.
- O aviso de objetivo só foi visto forçado pela ferramenta, com o texto de exemplo (`Obj_title`), no alto à esquerda. Nenhum objetivo novo aconteceu nos testes.

## Opções

No `coc2018vr.ini`, relido durante o jogo.

| Opção | Padrão | O que faz |
|---|---|---|
| `subtitles` | `on` | `off` deixa a legenda do jogo |
| `subtitle_distance` | `1.2` | Metros, de 0,5 a 5 |
| `subtitle_angle` | `20` | Graus abaixo do horizonte, de 0 a 45 |
| `subtitle_size` | `100` | Porcentagem, de 50 a 200 |
| `subtitle_follow` | `30` | Quanto a cabeça vira antes de ela acompanhar, até 90. `0` deixa parada |
| `crosshair` | `off` | A mira do jogo |
| `prompts` | `on` | Marcas nos objetos. `off` não desenha as do mod, mas os ícones do jogo já escondidos só voltam quando ele os recria [hip] |
| `hud_follow` | `30` | Como `panel_follow`, para o resto da interface durante o jogo. `0` não usa o painel |

## Idioma

O mod escreve o texto que o jogo tem, no idioma em que ele está. Os acentos do português saem certos [obs].

Nos testes, o jogo abre em inglês. O português só veio com o argumento `-culture=pt-BR` na abertura do executável. O comando `run culture=pt-BR` e uma seção `[Internationalization]` no `Engine.ini` ou no `GameUserSettings.ini` não mudaram nada [obs]. Para jogar em português, use o idioma do jogo no GOG ou esse argumento [hip].

## Como funciona

- `GameWriting`, em `plugin/src/writing.*`, é o único que lê e esconde textos do jogo.
  - Fala: `Subtitle_C`, propriedade `Subtitle-formater.FinalText`. Vídeo: `Cinematic_C`, o mesmo caminho ou o bloco `SubTitle`.
  - A cor do widget inteiro não esconde nada. Escondem-se o `Container` do formatador e o `SubTitle` de `Subtitle-text`, que deixava uma sombra preta [obs].
  - No vídeo, o widget também mostra o vídeo, então só o texto é escondido.
  - Os widgets são procurados aos poucos, um vigésimo dos objetos do jogo por quadro. Todos de uma vez atrasariam o quadro; mais devagar, a primeira legenda da cena se perde.
- `SubtitlePlace`, em `plugin/src/overlay.*`, decide onde a legenda fica, com teste (`overlay`). `stage_from_world` leva um ponto do mundo para o espaço do headset.
- `plugin/src/caption.*` desenha o texto com a fonte Segoe UI do Windows.
- `plugin/src/signs.*` entrega essas imagens ao OpenXR como camadas planas, por cima das do UEVR.
  - O UEVR 1.05 usa um carregador do OpenXR embutido nele. Interceptar o `openxr_loader.dll` não funciona [obs]. O mod intercepta o `xrEndFrame` do próprio runtime.
  - No máximo 8 imagens do mod por quadro, duas delas do laser quando há uma arma na mão. A legenda e o que está em foco vêm primeiro.
  - Se o OpenXR recusar uma imagem, o mod para de desenhar e a legenda do jogo volta [hip].

## Limites

- Nas cenas planas do painel, traços finos de algumas letras falham nas capturas do headset simulado (o "H" e o "F"). Nas cenas em 3D, saem inteiros [obs]. Falta ver no headset.
- A nota de citação do vídeo de abertura é parte do vídeo, não legenda: continua no painel, e a legenda do mod repete a frase falada embaixo [obs].
