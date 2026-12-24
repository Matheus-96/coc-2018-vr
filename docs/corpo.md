# Corpo, cabeça e recentrar

Como o personagem acompanha o jogador, e o que foi medido. Medições de 2026-12-24, no jogo, na área oculta e com o [headset simulado](headset-simulado.md). **[obs]**: visto no jogo. **[hip]**: suposição.

O headset simulado não prova conforto. O que depende disso está em "Falta ver no headset".

## O que o mod faz

| Assunto | Comportamento |
|---|---|
| Visão | Só a cabeça e o analógico que gira mudam a direção. O horizonte fica sempre nivelado |
| Olhar para cima e para baixo com o analógico | Não faz nada |
| Tronco | Fica parado até a cabeça passar de 30° para um lado; daí em diante vai junto |
| Andar | O tronco vira para onde a cabeça olha, a 360° por segundo, e o personagem anda nessa direção |
| Passos no quarto | O corpo vai para baixo do pescoço, a 8 cm para trás e 10 cm abaixo dos olhos |
| Parede | O corpo para nela ou escorrega ao longo. Os olhos vão até 15 cm além do centro do corpo; o resto do passo é esquecido, e voltar conta na hora |
| Porta, esconderijo e outras animações curtas | A visão não gira com a animação. Se no fim o jogo deixou o personagem virado mais de 30°, a visão passa de uma vez para a frente dele |
| Pausa, inventário e diálogo | O personagem não é movido. Se o jogo troca de câmera, a visão vai para a câmera nova, nivelada |
| Cena com outra câmera | O mod não mexe nela |

A chave `follow_head`, em `coc2018vr.ini`, desliga tudo isso e deixa a visão como o UEVR a faz. Recentrar funciona nos dois casos.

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

- A cada quadro, antes do jogo, o mod lê o `ControlRotation`, separa o que veio do analógico, e o escreve de novo com a direção do tronco e a inclinação da cabeça. Qualquer outro giro não chega à visão.
- O personagem é movido por `K2_AddActorWorldOffset`, com colisão, e a origem do UEVR recua o mesmo tanto. Os olhos não saem do lugar.
- O limite de 15 cm é conferido de novo na hora de desenhar, com a posição da cabeça daquele quadro.
- `profile\config.txt` desliga as opções do UEVR que fariam o mesmo: `VR_AimMethod`, `VR_MovementOrientation`, `VR_RoomscaleMovement` e `VR_DecoupledPitch`.

O cálculo está em `plugin/src/body.*` e `menu_button.*`, com testes sem o jogo. `player.*` fala com o jogo.

## O que se soube do jogo

- O personagem vira na hora com o `ControlRotation`. O analógico gira 150° por segundo [obs].
- A câmera não sai do lugar com a inclinação, e fica a 1 cm do centro do corpo [obs]. Inclinação: de 80° para cima a 60° para baixo [obs].
- A câmera tem 1,6° a mais que o `ControlRotation` na caverna [obs]. O mod não usa essa inclinação.
- O braço com o lampião acompanha a inclinação do `ControlRotation`, e agora a da cabeça [obs].
- Cápsula do personagem: raio de 34 e meia altura de 88 [obs].
- O UEVR transforma mais de 0,5 s de Menu em Back, repetido enquanto ele estiver apertado, e um toque em um Start de um só quadro, ao soltar [obs, no código público do UEVR 1.05].
