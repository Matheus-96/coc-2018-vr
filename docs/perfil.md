# Perfil do mod: imagem, escala e efeitos

O que o mod entrega para o UEVR e para o jogo, por quê, e o que foi medido. Medições de 2026-12-24, no jogo, na área oculta e com o headset simulado (72 Hz, 63 mm entre os olhos, 1056 × 1152 por olho). **[obs]**: visto no jogo. **[hip]**: suposição.

O headset simulado não prova conforto, escala nem nitidez. O que depende disso está em "Falta ver no headset".

## Opções do UEVR

Em `profile\config.txt`. O teste troca só estas linhas no `config.txt` do jogador; as outras ficam como estão.

| Opção | Valor | Motivo |
|---|---|---|
| `Frontend_RequestedRuntime` | `openxr_loader.dll` | OpenXR foi o que o usuário aprovou em [`sessao-uevr.md`](sessao-uevr.md) |
| `VR_RenderingMethod` | `0`, Native Stereo | Aprovado no headset em 2026-12-23. Desenha os dois olhos do mesmo instante do jogo, e os defeitos em um olho só foram corrigidos (abaixo). A reserva é o Synchronized Sequential, que não foi testado aqui |
| `VR_WorldScale` | `1.000000` | 100 unidades do jogo são 1 m. Ver "Escala" |
| `VR_AimMethod`, `VR_MovementOrientation` | `0` | O plugin cuida da direção. Ver [`corpo.md`](corpo.md) |
| `VR_RoomscaleMovement`, `VR_DecoupledPitch` | `false` | O mesmo, para os passos e o horizonte |
| `VR_SnapTurn` | `false` | O giro em passos é o do plugin, em torno da cabeça. Ver [`corpo.md`](corpo.md) |

## Escala

| Referência | Medida no jogo | Em metros, com escala 1,0 | Marca |
|---|---|---|---|
| `WorldToMeters` do mapa | 100 | 100 unidades por metro | [obs] |
| Distância entre as vistas dos olhos | 6,30 unidades | 0,063, a mesma do headset simulado | [obs] |
| Cápsula do personagem em pé | 176 unidades de altura | 1,76 | [obs] |
| Câmera em pé, acima do chão | 162,5 unidades | 1,63 | [obs] |
| Câmera agachada, acima do chão | cerca de 68 unidades | 0,68 | [obs] |
| Portas do hospital, do escritório e da mansão | cerca de 231 × 120 a 124 unidades | 2,31 × 1,20 a 1,24 | [obs] |

Pessoa, olhos e portas têm tamanho real com 100 unidades por metro, então a escala fica em 1,0. As medidas das portas são da caixa do objeto, que deve incluir o batente [hip]. Isso explicaria a largura.

## Efeitos desligados

Em `profile\coc2018vr.ini`. Cada um tem sua chave, e todos vêm em `off`. Mudar o arquivo com o jogo aberto vale em cerca de 1 s [obs]: com `on`, as três variáveis voltaram a 4, 2 e 1, e a câmera voltou a balançar.

| Chave | O que o plugin faz com `off` | Marca |
|---|---|---|
| `motion_blur` | `r.MotionBlurQuality` de 4 para 0 | [obs] |
| `depth_of_field` | `r.DepthOfFieldQuality` de 2 para 0 | [obs] |
| `chromatic_aberration` | `r.SceneColorFringeQuality` de 1 para 0 | [obs] |
| `camera_shake` | Desliga os tremores (`CameraModifier_CameraShake`) e tira o balanço ao andar | [obs] |

As variáveis são conferidas a cada quadro, porque o jogo as define de novo ao aplicar as opções gráficas [hip].

- **Aberração cromática**: com `on`, as bordas do menu e das pedras da caverna têm franjas coloridas. Com `off`, somem [obs].
- **Desfoque de movimento e profundidade de campo**: não apareceram nem com `on`, girando a cabeça de 120 a 180° por segundo e com a folha de profundidade de campo do jogo aplicada [obs]. A engine não deve desenhá-los com duas vistas [hip]. O que foi conferido com `off` é o valor das variáveis, não uma diferença na imagem.

### Balanço ao andar

A câmera do jogo segue um osso da animação. Correndo em linha reta, com o analógico até o fim [obs]:

| Variação | Câmera do jogo | Olhos, com o plugin |
|---|---|---|
| Para os lados | 3,8 cm | 0,0 |
| Para a frente e para trás | 1,1 cm | 0,0 |
| Para cima e para baixo | 0,9 a 1,0 cm | 0,0 |
| Inclinação, giro e rolagem | 0,44°, 0,7° e 0,05° | 0,0° |

O plugin prende a câmera ao personagem e só a move quando ela se afasta mais do que uma folga: 3 cm na horizontal, 1,5 cm na vertical e 1° por ângulo. Dentro da folga nada se mexe. Fora dela, a câmera vai junto, sem atraso.

- Custo: a vista pode ficar até 3 cm fora de onde o jogo a poria. Ao agachar, o desvio foi de 1,5 cm e não houve atraso [obs].
- Só vale quando a vista é a do personagem. Em cenas a câmera é outro objeto, e o plugin não mexe nela.

### Tremores

`Bp_CamShake_Nervous_C`, disparado pela ferramenta de exploração, balança a câmera em cerca de ±0,4°. Com o plugin, 0,0° [obs]. Tremores gravados dentro da animação de uma cena não passam por ali e continuam [hip].

## Medo e sanidade

`sanity_effects`, de 0 a 100, é quanto sobra dos efeitos de medo e de perda de sanidade. Vem em 50. Com 100, tudo fica como no jogo. Medido na mansão, ao lado de uma vela, com os efeitos provocados pela ferramenta de exploração [obs]:

| Efeito | 100 | 50 | 0 |
|---|---|---|---|
| Pânico máximo | Vista toda preta | Fumaça nas bordas, centro limpo | Some |
| Claustrofobia | Imagem torta e escura, **diferente em cada olho** | Some | Some |
| Escotofobia | Sem cor | Menos cor | Some |
| Perda de sanidade máxima | Clarão e distorção, **diferente em cada olho** | Só um clarão fraco | Some |

- As duas distorções giram em torno do meio da imagem dos dois olhos juntos [hip], então abaixo de 100 são desligadas em vez de reduzidas.
- O plugin reduz os valores que o jogo escreve, depois do quadro do jogo e antes do desenho. Reduzir o peso dos materiais não serve: aparece uma fumaça branca [obs].
- Os valores das fobias voltam ao que o jogo pôs quando o medo acaba: 0,5 durante, 1 depois e 0,5 no medo seguinte [obs].
- **Com o medo que o próprio jogo dispara**, nos túneis (`fear.txt`), a opção também vale [obs]. O jogo escreve os valores a cada quadro, e o que chega ao desenho em 100, 50 e 0 é:
  - Tanatofobia: `FADE` 1, 0,5 e 0. A fumaça das bordas e o escurecimento somem em 0.
  - Claustrofobia: `Claustrophobia` 1, 0 e 0. Em 100, a imagem fica dobrada no olho esquerdo e escura do lado de fora de cada olho. Em 50, os dois olhos ficam como sem medo.
- A vista branca ao entrar em uma reconstrução é do jogo, e esta opção não a muda.

## Vinheta

`vignette = on` escurece as bordas enquanto o jogador anda ou gira **com o analógico**. Passos no quarto e virar a cabeça não a mostram. Vem desligada.

- Dentro de `vignette_angle` (60° de lado a lado) nada muda. Dali, vai a preto em 15° para cada lado. Conta a partir de onde o olho aponta em frente, então a borda fica na mesma direção nos dois olhos.
- Aparece em 0,12 s, espera 0,2 s depois do movimento e some em 0,4 s. Por isso um passo do giro também a mostra.
- Em menus, diálogos e cenas não aparece.
- Medido na caverna, nos dois olhos [obs]: girando, andando e em um passo do giro, tudo a mais de 47° do centro ficou preto (0,00 de 255). Parado, depois de um passo de 30 cm no quarto e com a opção desligada, a luz ali foi de 9 a 29.

**Onde é desenhada.** O UEVR envia a imagem ao headset antes de avisar os plugins do `on_present`, então ali é tarde [obs, no código público do UEVR 1.05]. O plugin desenha antes, em `on_pre_slate_draw_window`, sobre a textura dos dois olhos, e devolve o estado do D3D11 com `SwapDeviceContextState`. A interface fica por cima, em sua própria camada. Só foi feito para o Native Stereo: no Synchronized Sequential, que desenha um olho por quadro, não foi testado.

## Comparação dos dois olhos

Como: capturas dos dois olhos do mesmo quadro, olhadas lado a lado e com brilho aumentado, e um script que procura cada bloco de um olho no outro. O que sobra sem par deve ser só o que um objeto próximo esconde de um dos olhos.

| Lugar | Mapa | Resultado |
|---|---|---|
| Caverna do sonho: grade, túnel, e andando com o lampião | S05 | Iguais. Sem par, só o que a grade, o lampião e o braço escondem |
| Porto, nas quatro direções | `Retake_M02_S08_P` | Iguais. Visto com o vídeo de abertura no painel |
| Hospital, nas quatro direções e no primeiro diálogo | `M04_S09_P` | Iguais. Sem par, só o brilho e as barras perto da janela |
| Reconstrução do incêndio, da entrada à saída | `M03_S02_P` | Iguais: anel, névoa, pistas e vídeo |
| Mansão, nas quatro direções | `M06_S13_P` | Um defeito no teto, **corrigido** |
| Menu principal | `MainMenu_P` | Névoa diferente em cada olho, **corrigida** |

Sombras, luzes, névoa e reflexos desses lugares aparecem nos dois olhos [obs]. Todos foram vistos com as correções abaixo.

### Corrigido: teto mais escuro no olho direito

Na mansão, com a cabeça a 90°, o teto do olho direito tinha uma linha reta, quase horizontal. Acima dela a imagem era mais escura, uns 5 níveis em 255. O olho esquerdo não tinha nada [obs].

É a oclusão de ambiente feita por *compute shader* (`r.AmbientOcclusion.Compute` em 3; 1 e 2 dão o mesmo). O plugin põe 0, que usa o *pixel shader*. A linha some, e a oclusão continua com a mesma força nos dois olhos: 0,34 e 0,33 níveis de escurecimento médio [obs]. Não tem chave, porque é correção.

Não servem: `r.AmbientOcclusionLevels 0` tira o efeito; `Levels 1` e `r.AmbientOcclusionMaxQuality 30` o tiram só do olho direito [obs].

### Corrigido: névoa do menu principal

Um facho de luz amarelo, vertical, no alto e no centro do olho esquerdo, e nenhum no direito. As nuvens verdes em volta também eram outras em cada olho, e nem elas nem o facho saíam do lugar ao virar a cabeça [obs].

Quem desenha é a esfera `Sphere_5` do mapa do menu, com o material `M_SphereFog_Background_Inst`. Ele se orienta pela tela [hip], e a tela é a imagem dos dois olhos lado a lado. Zerar o facho pelos parâmetros do material funciona, mas as nuvens seguem diferentes [obs]. O plugin esconde a esfera: o fundo fica preto nos dois olhos, e o painel do menu não muda.

### Sem solução

- **Coluna na emenda dos olhos**: de 1 a 5 pixels escuros ou tracejados, na borda direita do olho esquerdo e na borda esquerda do direito [obs]. Fica no canto interno da vista. Não se sabe se dá para ver no headset.

## Outras observações

- A câmera do jogo tem uma inclinação própria, de 1,6° na caverna e maior no porto. Com ela, virar a cabeça inclina o horizonte [obs]. Com `follow_head` ligado, o plugin nivela a câmera: ver [`corpo.md`](corpo.md).
- A mansão e o porto começam com um vídeo em um painel, com a cena em 3D em volta [obs].
- O intervalo entre quadros ficou em 13,9 ms, os 72 Hz do headset simulado, na caverna e na mansão com o plugin. Nesta resolução, isso não diz nada sobre o desempenho no headset.

## Repetir

O roteiro `scenes.txt`, em [`testes-no-jogo.md`](testes-no-jogo.md), refaz a caverna, a mansão, as medidas do balanço e a da porta. Para comparar com o jogo original, passe em `-Config` um arquivo com as quatro chaves em `on`.

## Falta ver no headset

- Se a escala parece certa: altura das portas e do próprio corpo.
- Se andar está confortável e se a parada da câmera não incomoda.
- Se a coluna na emenda aparece.
- Se 50 em `sanity_effects` conforta sem tirar a tensão, e se o branco ao entrar em uma reconstrução incomoda.
- Se a vinheta ajuda, e se 60° é um bom tamanho para o que fica limpo.
