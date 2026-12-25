# Corpo, cabeça e recentrar

Como o personagem acompanha o jogador, e o que foi medido. Medições de 2026-12-24, no jogo, na área oculta e com o [headset simulado](headset-simulado.md). **[obs]**: visto no jogo. **[hip]**: suposição.

O headset simulado não prova conforto. O que depende disso está em "Falta ver no headset".

## O que o mod faz

| Assunto | Comportamento |
|---|---|
| Visão | Só a cabeça e o analógico que gira mudam a direção. O horizonte fica sempre nivelado |
| Girar com o analógico | Contínuo, a 150° por segundo, ou em passos de 45°, em torno da cabeça. Ver "Giro" |
| Olhar para cima e para baixo com o analógico | Não faz nada |
| Tronco | Fica parado até a cabeça passar de 30° para um lado; daí em diante vai junto |
| Andar | O tronco vira para onde a cabeça olha, a 360° por segundo, e o personagem anda nessa direção |
| Passos no quarto | O corpo vai para baixo do pescoço, a 8 cm para trás e 10 cm abaixo dos olhos |
| Espiar com o grip | O jogo inclina só a câmera, e o corpo fica onde está, atrás da quina. Inclinar o corpo no quarto leva o personagem junto [obs] |
| Parede | O corpo para nela ou escorrega ao longo. Os olhos vão até 15 cm além do centro do corpo; o resto do passo é esquecido, e voltar conta na hora |
| Porta e outras animações curtas | A visão não gira com a animação, e o corpo não é movido pelo mod. Se no fim o jogo virou o personagem para trás de onde a cabeça olha (mais de 90°), a visão passa de uma vez para a frente dele |
| Esconderijo, e onde mais não dá para andar | O corpo não é movido. Os olhos vão até 15 cm de onde o jogo põe a câmera, e não do corpo, porque ela está a cerca de 90 cm dele. A visão não gira ao entrar nem ao sair [obs]. Ver [`furtividade.md`](furtividade.md) |
| Pausa, inventário e diálogo | O personagem não é movido. Diálogos e cenas não viram o jogador, a menos que o levem a outro lugar. Ver [`painel.md`](painel.md) [hip] |
| Cena com outra câmera | Vai para o painel. Com `scene_3d = on`, o mod nivela a câmera e só a cabeça a gira [hip] |

A chave `follow_head`, em `coc2018vr.ini`, desliga tudo isso, inclusive as opções de giro, e deixa a visão como o UEVR a faz. Recentrar funciona nos dois casos.

## Giro

| Opção | Padrão | Efeito |
|---|---|---|
| `turn` | `smooth` | `smooth` gira enquanto o analógico está para o lado. `snap` gira um passo por empurrão, e ele precisa voltar ao centro para o próximo |
| `turn_speed` | 150 | Graus por segundo com o analógico até o fim. É a velocidade do próprio jogo, usada na sessão aprovada. Menos analógico, mais devagar |
| `turn_angle` | 45 | Graus de cada passo |

- **O jogo não recebe mais o analógico direito para os lados enquanto o jogador anda livre.** O mod gira o quarto, o personagem vai junto, e a origem do UEVR se ajusta para os olhos ficarem no mesmo ponto do mundo. Em menus, diálogos e cenas, o jogo recebe o analógico como antes.
- Os primeiros 25% do analógico não fazem nada, por causa da folga dos gamepads.
- Um analógico que já estava empurrado ao sair de um menu não dá um passo.
- Em um esconderijo, o limite de giro do jogo não segura a visão, como já não segurava a cabeça [obs].

## Botão Menu

Vale para o Menu do Touch esquerdo e para o Start do gamepad.

| Quanto tempo | Efeito |
|---|---|
| Toque | Start: pausa. O jogo só recebe o botão quando ele é solto |
| 0,5 a 1 s, só no Touch | Back, como o UEVR já fazia |
| 1 s | Recentra, sem esperar soltar |

Recentrar põe os olhos na altura da câmera do jogo, 1,62 m acima do chão com o personagem em pé, o pescoço sobre o corpo e o corpo virado para onde a cabeça olha. O mundo não gira. O painel dos menus passa a ficar à frente. Quem joga de pé recentra de pé: a altura vale até a próxima vez.

O mod também acerta a posição sozinho cada vez que um personagem aparece, e a altura só na primeira.

## Como funciona

O UEVR soma a cabeça à câmera que recebe. O mod entrega a ele uma câmera nivelada, com uma direção que é do mod e não do jogo.

- A cada quadro, antes do jogo, o mod lê o `ControlRotation` e o escreve de novo com a direção do tronco, o giro pedido no analógico e a inclinação da cabeça. Qualquer outro giro não chega à visão.
- O personagem é movido por `K2_AddActorWorldOffset`, com colisão, e a origem do UEVR recua o mesmo tanto. Os olhos não saem do lugar.
- O limite de 15 cm é conferido de novo na hora de desenhar, com a posição da cabeça daquele quadro.
- `profile\config.txt` desliga as opções do UEVR que fariam o mesmo: `VR_AimMethod`, `VR_MovementOrientation`, `VR_RoomscaleMovement` e `VR_DecoupledPitch`.

O cálculo está em `plugin/src/body.*`, `turning.*` e `menu_button.*`, com testes sem o jogo. `player.*` fala com o jogo.

## O que foi medido

Roteiro `body.txt`, na caverna do sonho, conferido por `scripts\check-body.ps1`: ver [`testes-no-jogo.md`](testes-no-jogo.md). As posições são as lidas no jogo [obs].

| Conferência | Resultado |
|---|---|
| Abrir a grade: a câmera do jogo se inclina 43,8° | A visão ficou em 0,0°, sem girar |
| Andar com a cabeça a 153° de onde o jogo começou | Desvio de 0,5° entre a direção do passo e a da cabeça |
| Virar a cabeça 20° | O corpo não se mexeu |
| Virar a cabeça 153° | O corpo ficou 30,0° atrás |
| Analógico direito para cima e para baixo | A visão ficou em 0,0° |
| Passo de 50 cm no quarto | O corpo andou 50,0 cm, na mesma direção |
| 300 cm na direção da parede | O corpo parou. Os olhos nunca passaram de 15,00 cm dele |
| 50 cm de volta | Os olhos voltaram 50,0 cm na hora |
| Cabeça 15 cm mais alta, e Menu por 1,3 s | Os olhos voltaram à altura inicial, com 0,3 cm de diferença. O corpo virou para a cabeça, e a pausa não abriu |
| Toque em Menu | A pausa abriu |

Roteiro `turn.txt`, na mesma caverna, conferido por `scripts\check-turn.ps1`, com o jogador 40 cm para o lado, contra a grade [obs]:

| Conferência | Resultado |
|---|---|
| 1 s de analógico para a direita, com as opções de fábrica | Girou 150,0° |
| Olhos durante esse giro | Saíram 0,00 cm do lugar. O corpo andou 15,5 cm em volta deles |
| 1 s para a esquerda, com `turn_speed = 60` | Girou 60,0°, com os olhos parados |
| `turn = snap`, analógico segurado por 1 s | Um só passo, de 45,0°, com os olhos parados |
| Dois empurrões para a esquerda | 45,0° cada |
| Analógico empurrado durante a pausa e solto depois dela | Não girou |
| `turn_angle = 30` | 30,0° |

Medido à parte, na mesma caverna e fora do roteiro [obs]:

| Conferência | Resultado |
|---|---|
| Andar com a cabeça 60° para baixo | O corpo foi para onde a cabeça aponta, na mesma velocidade. A visão não girou, e os olhos ficaram a menos de 13 cm do corpo |
| Agachar pelo botão (X do Touch esquerdo na época, hoje B do direito) e levantar | Os olhos desceram 94 cm e voltaram, com 1 cm de diferença. A visão ficou nivelada e não girou |
| Agachado, virar a cabeça para os dois lados e andar | Como em pé: 30° de folga, e o passo na direção da cabeça |

No despertar do começo do jogo, a câmera do jogo vai do chão até em pé, com 56° de inclinação e 24° de rolagem. A visão ficou nivelada e na direção da cabeça, virada 70° para o lado [obs]. Para repetir, use `new-game.txt` com `-Explore runner\scripts\opening-requests.txt`.

Com `follow_head = off`, a visão voltou a ser a do UEVR, com a inclinação do jogo, e recentrar funcionou [obs].

## Limites conhecidos

- O jogo escolhe o objeto do botão A pela direção do corpo, que pode estar até 30° ao lado da cabeça quando o jogador está parado. Andar alinha os dois [hip].
- Um degrau para o corpo no passo físico, como uma parede. Com o analógico, o personagem sobe [hip].
- Só o analógico gira a visão. O mouse não gira mais, com `follow_head` ligado [hip].
- Durante uma animação ou na pausa, a cabeça não é contida pelas paredes.
- O Start do gamepad só tem teste sem o jogo. No jogo foi usado o Menu do Touch.
- Não foram testados: escada, luta e diálogo.

## Falta ver no headset

- Se o corpo parado até 30° parece natural, e se o giro ao começar a andar incomoda.
- Se a parada dos olhos na parede incomoda.
- Se a altura depois de recentrar parece certa.
- Se 150° por segundo é uma boa velocidade de giro, e se os passos de 45° orientam bem.

## O que se soube do jogo

- O personagem vira na hora com o `ControlRotation`. O analógico gira 150° por segundo [obs].
- A câmera não sai do lugar com a inclinação, e fica a 1 cm do centro do corpo [obs]. Inclinação: de 80° para cima a 60° para baixo [obs].
- A câmera tem 1,6° a mais que o `ControlRotation` na caverna [obs]. O mod não usa essa inclinação.
- O braço com o lampião acompanha a inclinação do `ControlRotation`, e agora a da cabeça [obs].
- Cápsula do personagem: raio de 34 e meia altura de 88 [obs].
- O UEVR transforma mais de 0,5 s de Menu em Back, repetido enquanto ele estiver apertado, e um toque em um Start de um só quadro, ao soltar [obs, no código público do UEVR 1.05].
