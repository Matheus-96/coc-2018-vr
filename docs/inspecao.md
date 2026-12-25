# Inspeção de objetos com a mão

Ao inspecionar um objeto, ele gira junto com a mão principal. O objeto continua no painel: não vai para a mão no mundo.

**[obs]**: visto no jogo com o [headset simulado](headset-simulado.md), em 2026-12-24. **[hip]**: suposição ou leitura dos arquivos, sem ver no jogo.

## Como se usa

| Ação | Efeito |
|---|---|
| Girar a mão principal | O objeto gira igual, nos três eixos [obs] |
| Segurar o grip da mão principal | Solta o objeto: a mão volta sem girá-lo [obs] |
| Analógico | Continua girando, como no jogo [obs] |
| Mexer a outra mão | Nada [obs] |

Só o movimento conta: ao abrir a inspeção, o objeto fica na posição que o jogo escolheu. Vale para objetos e para documentos.

Com `inspect_by_hand = off` no `coc2018vr.ini`, o objeto gira só com o analógico e a mão volta a apontar. Vale na hora.

Na inspeção e nos documentos a mão principal **não aponta**. Antes, girar a mão movia o ponteiro e o jogo trocava os ícones para os de mouse e teclado [obs].

## Por que no painel, e não na mão

A decisão previa a mão, e o painel como alternativa se a cena separada do jogo impedisse ([`decisoes.md`](decisoes.md)). Ela impede:

- O objeto é filmado por um `SceneCapture2D` em um mapa à parte (`ItemInspection`, perto de -20000), e a imagem vai para a interface [obs].
- O jogo reescreve a posição e a rotação do ator a cada quadro: mudá-las não tem efeito [obs].
- A interface cobre o mundo com um fundo escuro, então um objeto posto na mão ficaria atrás do painel [hip].

Levar o objeto para a mão não foi tentado.

## Como funciona

O `CyaItemInspector` tem a lista `Items`, e cada entrada tem `bEnabled` e `Rotation` [obs]. O jogo monta o ator a partir dela. O mod soma à `Rotation` da entrada ligada o quanto a mão girou desde o quadro anterior, no referencial da câmera que filma. É o mesmo valor que o analógico muda, só que nos três eixos.

O cálculo está em `plugin/src/inspect.*`, com testes sem o jogo. `inspecting.*` fala com o jogo. Ele procura o `CyaItemInspector` uma vez por inspeção, na lista de objetos da Unreal. O `get_first_object_matching` do UEVR não serve: na primeira chamada ele liga o `UObjectHook`, que parou a imagem por 0,45 s e passa a acompanhar todo objeto do jogo [obs]. O log diz `inspection: the object turns with the right hand` (ou `left`).

## Pistas e pontos do objeto

- A inspeção aberta pelo mundo (o sapato da Sarah, capítulo 3) mostra o texto de descrição à direita, legível na captura [obs].
- Ao sair dela, depois de girar o sapato com a mão, o objeto do mundo passa a `bInspected = true` [obs]. Ele tem `bAutoAddClue = true` [obs]. Depois, o sapato aparece na aba de pistas do arquivo da investigação, com o nome e a descrição [obs]. O aviso `New clue memorized` aparece ao sair [obs].
- Os pontos do sapato (`CyaInspectionPointComponent` `Dent` e `Blood`) giram junto com a mão: a posição deles no mundo muda [obs].
- **Nenhum ponto apareceu como descoberto**: não houve marca, texto novo nem aviso em 60 orientações, 30 delas capturadas, abrindo pelo inventário e pelo mundo [obs]. Com `inspect_by_hand = off` e só o analógico, também não, em uma volta inteira de 8 posições [obs]. O analógico só gira o sapato para os lados [obs].
- Nos arquivos do jogo, só o sapato tem componentes de ponto. O `InspectionPointManager`, que trata os pontos, é usado pelas fichas `*_Analyse`, que não têm pontos, e a ficha do sapato não o usa. Parece um recurso que não chegou ao jogo [hip].

## Para repetir

`runner\scripts\inspect.txt`, com `-Explore runner\scripts\inspect-requests.txt` e `-Saves` no save da chegada ao porto (`M02_S08`). Ele abre o arquivo da investigação, inspeciona com as duas mãos, aperta todos os botões nas duas configurações e abre o capítulo 3.

Para o sapato pelo mundo, é mais seguro partir do save `M03_S02` dos saves de teste, sem trocar de mapa. Aberto o mapa pelo roteiro, o jogo caiu três vezes: com o porto em diálogo, com o porto ainda na tela do capítulo e ao apertar A cerca de 60 s depois do pedido [obs].

Pelo mapa, com o jogo ainda aberto: A para passar da tela do capítulo e, nos pedidos, `goto @IO_Item_Simple_SarahShoes 80 front` e depois `call @IO_Item_Simple_SarahShoes InspectStart false`.
