# Painel

Menu principal, pausa, carregamento, arquivo da investigação, inventário, árvore de habilidades, documentos e inspeção aparecem em um painel curvo à frente do jogador. Diálogos, cenas e vídeos também.

As marcas são as de [`mapa-do-jogo.md`](mapa-do-jogo.md): [obs] foi visto no jogo com o headset simulado, [hip] é suposição. Conforto, tamanho e nitidez dependem do teste no headset.

## O que o jogador vê

- O painel abre na direção em que a cabeça olha. Até 35° para cada lado, fica parado. Além disso, desliza até a frente da cabeça e para de novo [hip]. Só acompanha para os lados, não para cima e para baixo.
- Durante o jogo livre, o resto da interface do jogo (avisos, dicas, sanidade) usa o mesmo painel, sem fundo escuro, com a folga de `hud_follow`, e ele também acompanha quem anda. Ver [`legendas.md`](legendas.md).
- Segurar o botão Menu recentra e traz o painel de volta para a frente [obs].
- O jogo ao fundo escurece em 0,2 s e volta ao fechar [obs].
- Abrir, recentrar e fechar não giram o mundo [obs]. Ao recentrar, os olhos vão para cima do corpo, como em [`corpo.md`](corpo.md), e isso pode andar alguns centímetros.

## Diálogos, cenas e vídeos

Ainda não vistos no jogo com o código atual [hip].

| O que passa | Padrão | Com a opção em `on` |
|---|---|---|
| Diálogo | A imagem inteira do jogo, plana, no painel | `dialogue_3d`: em volta do jogador, com falas e respostas em um painel à frente |
| Cena em que o jogo toma a câmera | Igual ao diálogo | `scene_3d`: em volta do jogador, com a câmera nivelada |
| Vídeo | No painel, com o fundo preto | Não muda |

- A imagem plana é o `VR_2DScreenMode` do UEVR, que o mod liga e desliga. Fica no mesmo lugar do painel dos menus.
- Em 3D, a frente da câmera da cena fica onde a cabeça olhava quando ela começou. Dali, só a cabeça gira a visão.
- Ao sair, o jogador olha para a mesma direção de antes. A exceção é a cena que leva o personagem a outro lugar.
- Escolher uma resposta: analógico na direção dela e **A** segurado por cerca de 1 s. O ponteiro não funciona nos diálogos.

## Opções

No `coc2018vr.ini`, relido durante o jogo.

| Opção | Padrão | O que faz |
|---|---|---|
| `panel_distance` | `2` | Distância, em metros |
| `panel_height` | `1.5` | Altura, em metros. A largura acompanha a proporção da tela |
| `panel_curve` | `60` | Curvatura, em graus. `0` deixa plano. O mínimo do UEVR para um painel curvo é cerca de 57 |
| `panel_follow` | `35` | Quanto a cabeça vira, em graus, antes de o painel acompanhar. De 0 a 90. `0` deixa parado |
| `panel_background` | `85` | Quanto o fundo escurece, de 0 a 100 |
| `dialogue_3d`, `scene_3d` | `off` | Ver "Diálogos, cenas e vídeos" |

## Como funciona

- O UEVR desenha a interface do jogo em uma camada própria do OpenXR, sem passar por uma textura menor. Ela tem a resolução da janela do jogo: 1280 x 720 no teste, com a janela desse tamanho [obs]. O mod só ajusta forma e lugar.
- `PanelFollow`, em `plugin/src/panel.*`, decide quando o painel anda e a que velocidade: até 120° por segundo, mais devagar ao chegar.
- O UEVR prende o painel à origem do quarto. Ao abrir, o mod leva essa origem para a frente da cabeça e aplica o movimento contrário à câmera do jogo. Ao fechar, desfaz os dois. O cálculo é `seen_from`, em `plugin/src/panel.*`, com teste.

## Qual tela está aberta

`GameScreen` lê `StateManager.StateStack` a cada quadro, e `find_screen`, em `plugin/src/screen.*`, traduz a pilha. A troca só vale depois de 0,15 s estável. Cada uma escreve `[coc2018vr] screen: <nome>` no log do UEVR. Os nomes são `game`, `menu`, `inventory`, `document`, `dialogue`, `scene`, `video`, `inspection`, `sequence` e `loading`.

**Documento ou objeto.** O jogo usa o mesmo estado para os dois, e nenhum campo lido da ficha os separa: o dossiê de Hawkins e o quadro de Sarah são os dois `Clue`, e todos os itens vistos têm descrição longa [obs]. O mod decide pelo nome da ficha: carta, diário, livro, mapa, relatório e afins são documentos. A lista está em `kReading`, e foi conferida contra os nomes de todas as fichas do jogo, não abrindo cada item. Fotos e desenhos contam como objetos. Hoje os dois vão para o painel, e a diferença só aparece no log.

## Conferir no jogo

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\screens.txt -Explore runner\scripts\screens-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M02_S08 -Out out\game\telas
powershell -ExecutionPolicy Bypass -File scripts\check-screens.ps1 -Result out\game\telas
```

Leva cerca de 3 min. O segundo comando confere a ordem das telas e se o mundo ficou parado. As capturas dos dois olhos ficam na pasta do resultado. O arquivo da investigação abre em abas diferentes de uma vez para outra, então o documento sai em `page-1` ou em `page-3`.
