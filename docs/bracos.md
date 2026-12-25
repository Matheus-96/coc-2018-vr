# Braços e cotovelo calculado

Como os braços do personagem ligam as mãos ao corpo. **[obs]**: visto no jogo, na área oculta e com o [headset simulado](headset-simulado.md). **[hip]**: suposição.

As mãos, os dedos e o uso de objetos estão em [`maos.md`](maos.md).

## O que o mod faz

| Assunto | Comportamento |
|---|---|
| Mão | Fica sempre no controle. O braço se ajusta a ela |
| Ombro | Sai da cabeça: 8 cm atrás do pescoço, 17 cm para o lado e 13,5 cm abaixo dele |
| Peito | Vira com o corpo do personagem, até 30° da cabeça |
| Cotovelo | Para baixo e 20° para fora com a mão à frente. Gira junto com a direção da mão |
| Tamanho dos ossos | Fixo. Longe demais, o ombro vai atrás da mão, e só a pele do ombro estica. Perto demais, ele recua, para o cotovelo não fechar além de 25° |
| Giro do punho | A manga leva 80% dele no punho e vai a zero no cotovelo, a partir do polegar para cima |
| Resto do corpo | Encolhe a zero 25 cm atrás dos ombros, fora da vista. A pele do ombro vai até lá, e os braços parecem vir de trás do jogador, mesmo olhando para baixo [obs] |
| Controle desligado | O braço dele fica como o jogo o anima, em vez de sumir |
| Sequência especial | O jogo mostra os braços dele, com a animação |

## Opções

No `coc2018vr.ini`, relido durante o jogo.

| Opção | Padrão | O que faz |
|---|---|---|
| `arms` | `on` | `off` deixa só as mãos |
| `arm_size` | 100 | Tamanho do braço, em %, de 50 a 150. A mão tem o dela, `hand_size` |

## Os ossos

Medidos no jogo, em `SKM_private` [obs]. `SKM_private_coat` também tem 156 ossos.

| Osso | Pai | Onde fica |
|---|---|---|
| `Bip001-L-Clavicle` | `Spine2` | Perto do pescoço |
| `Bip001-L-UpperArm` | `Clavicle` | Ombro |
| `b_L_UpArmTwist`, `Bip001-LUpArmTwist` | `UpperArm`, `Clavicle` | Ombro |
| `Bip001-L-Forearm` | `UpperArm` | Cotovelo, a 26,0 cm do ombro |
| `b_L_ForeTwist`, `Bip001-L-ForeTwist` | `Forearm`, `UpperArm` | Cotovelo |
| `Bip001-L-Hand` | `Forearm` | Punho, a 25,9 cm do cotovelo |

- O X de cada osso aponta para o seguinte. O cotovelo dobra em torno do +Z, de X para Y, nos dois lados [obs].
- Com o polegar para cima, a mão está a +90° do antebraço em torno do X na esquerda, e a −90° na direita [obs].
- No jogo, o `ForeTwist` leva cerca de 50% do giro do punho [obs].
- A pele do punho da manga segue os `ForeTwist`, e a de perto do cotovelo o `Forearm`. Com os 80% também no `Forearm`, a manga amassa toda no cotovelo. Só nos `ForeTwist`, o punho não perde nada e o giro se espalha [obs].
- O ponto em que o corpo encolhe importa, porque a pele do ombro também depende dele. No meio do peito, a manga acabava em um corte à frente do jogador, com pontas viradas uma para a outra [obs].
- No espaço da malha, o personagem olha para +Y [obs].

O cálculo está em `plugin/src/arms.*`, com testes em `plugin/tests/arms_test.cpp`. `hands.*` o aplica aos ossos. Se a malha não tiver todos os ossos dos dois braços, o mod mostra só as mãos e escreve uma linha no log.

## Conferir

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\arms.txt -Explore runner\scripts\arms-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M02_S08 -Out out\game\bracos
```

Leva cerca de 3 min. Visto com o casaco do porto e com a camisa do sonho, de manga arregaçada (`M01_S05`) [obs]. Nas capturas, os dois braços vão da mão até sair da imagem, sem pontas soltas nem outra parte do corpo. `arms-off` mostra só as mãos, e `paused` não mostra nada.

## Limites

- Com a mão mais longe do que o braço alcança, o ombro sai do lugar. Bem acima da cabeça e à frente, a pele do ombro abre uma dobra visível [obs].
- O `arm_size` muda o comprimento e a grossura juntos.

## Falta ver no headset

1. O braço tem o tamanho do seu? Se não, mude `arm_size`.
2. O cotovelo fica perto de onde está o seu?
3. Com o braço todo esticado, o ombro parece sair do lugar?
