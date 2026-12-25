# Agachar, espiar e se esconder

Estado em 2026-12-25: **agachar com o corpo, espiar com o corpo e o esconderijo funcionam no jogo**, conferidos com o [headset simulado](headset-simulado.md) na galeria (`M06_S13_P`). Faltam a reação de um inimigo de verdade e o QA no headset.

`[obs]` é o que foi observado no jogo; `[hip]` é suposição, a confirmar.

## Agachar com o corpo

- `crouch_depth`, em `coc2018vr.ini`, é quantos centímetros a cabeça desce, da altura em que estava ao recentrar, até o personagem agachar. O padrão é 40, e 0 desliga. Para levantar, a cabeça tem de voltar a menos de 75% disso, para não ficar oscilando no limite. Com a cabeça 35 cm mais baixa ele ficou em pé, e com 60 cm agachou [obs].
- O botão continua alternando. O personagem fica agachado se o corpo estiver baixo **ou** se o botão tiver pedido. Apertar o botão com o corpo baixo faz o personagem continuar agachado depois que o jogador levanta; apertar de novo o levanta [obs].
- O jogo só responde ao botão alguns quadros depois. O mod lembra o aperto por 0,5 s, para não o confundir com o próprio pedido.
- Altura da visão: agachado com o corpo, o mod devolve o que o jogo baixou da câmera, porque a cabeça já desceu. Agachado com o botão, vale a câmera baixa do jogo, e a cabeça ainda desce até 15 cm antes de esperar o corpo chegar à mesma altura.

| Situação | Cabeça | Olhos acima do chão [obs] |
| --- | --- | --- |
| Em pé | 0 | 173 cm |
| Agachado com o corpo | 60 cm abaixo | 113 cm, exatamente 60 a menos |
| Agachado com o botão | 0 | 82 cm |
| Os dois | 60 cm ou 110 cm abaixo | 57 cm |

- Sem espaço para levantar, o personagem continua agachado, e levanta sozinho quando o espaço abre. Quem o segura é o jogo: `bWantsToCrouch` fica falso e `bIsCrouched` continua verdadeiro [obs]. Os olhos param a 12 cm do teto: 129 cm, com uma porta deitada a cerca de 1,4 m do chão [obs].
- Em alguns lugares o jogo não deixa agachar, como na mansão de `M03_S02`, nem pelo botão [obs]. O mod pede de novo em silêncio.

## Espiar

- **Com o corpo**: ao inclinar 40 cm no quarto, a cápsula do personagem foi 38 cm junto, e voltou [obs]. É ela que o jogo usa para saber se o personagem é visto.
- **Com o grip**, que é o espiar do jogo: só a câmera sai, 44 cm, e o corpo fica atrás da quina, como sem o mod [obs]. O mod desconta essa inclinação (`LeanWeight`) antes de levar o corpo para baixo da cabeça; sem isso, o grip expunha o personagem [obs].
- Medido com `IsVisibleFromLocation`, a função do próprio jogo, a partir de um ponto atrás de uma porta [obs]:

| Situação | Visível |
| --- | --- |
| Sem a porta | sim |
| Atrás da porta | não |
| Espiando com o grip | não |
| Inclinando o corpo 40 cm | sim |
| De volta | não |

- **Não provado: um inimigo reagindo.** Um Shambler foi trazido por comando para o outro lado da porta. Ele não mudou de estado (`AI_DS_State_Normal_C`) nem sem porta nenhuma na frente, então o teste não diz nada sobre a detecção [obs]. O mod não mexe nos inimigos nem na detecção; falta ver em um trecho normal de furtividade.

## Esconderijo

- **Entrar**: grip com a mão na porta do armário. **Sair**: grip com a mão na porta, por dentro. O A do jogo também serve [obs]. Um grip longe da porta não faz nada lá dentro [obs].
- **A visão não vira sozinha**, nem ao entrar nem ao sair, embora o jogo vire o personagem mais de 200° [obs]. É uma decisão: quem está de frente para a porta entra de costas para as frestas, e o jogador se vira com o corpo ou com o analógico, que funciona lá dentro [obs].
- **Olhar**: a cabeça olha livre, sem o limite de giro do jogo [obs]. A câmera fica a cerca de 90 cm do personagem, que o jogo deixa ao lado do armário [obs], e os olhos vão até 15 cm dela.
- **Agachado**: dá para entrar agachado. Lá dentro os olhos ficam na altura do jogo, 184 cm, e o personagem sai ainda agachado [obs]. Dentro do esconderijo o mod não pede para agachar nem procura teto, porque o próprio armário contaria como um.
- Depois de sair, o mesmo armário aceita entrar de novo [obs].

## O que se soube do jogo

| Nome | Uso | Estado |
| --- | --- | --- |
| `CharacterMovement.SetDesiredCrouch(bValue, bImmediate)` | Pedir para agachar ou levantar | [obs] |
| `CharacterMovement.bWantsToCrouch` | O que foi pedido por último, pelo botão ou pelo mod | [obs] |
| `bIsCrouched`, no personagem | Se está agachado. A meia altura da cápsula vai de 88 a 40 | [obs] |
| `LeanWeight`, no personagem | Quanto o jogo inclina a câmera, de 0 a 1 | [obs] |
| `KismetSystemLibrary.SphereTraceSingle` | Achar o teto | [obs] |
| `IsInHideout()`, no personagem | Verdadeiro do começo da entrada ao fim da saída | [obs] |
| `InteractionManager.FooterInteractions` | Onde está a ação de sair. Ela não aparece em `Interactions` | [obs] |

Se um dos três primeiros faltar, o mod escreve uma linha no log e só o botão agacha.

As regras estão em `plugin/src/crouch.cpp` e na classe `Lean`, de `body.cpp`, com testes em `plugin/tests/`. A ligação com o jogo está em `player.cpp` e `using.cpp`.

## Conferir

Os roteiros `crouch.txt`, `peek.txt` e `hide.txt` rodam no mesmo jogo aberto. Ver [`testes-no-jogo.md`](testes-no-jogo.md).

## Falta ver no headset

- Se 40 cm é um bom limite, e se a altura agachado parece natural.
- Se um inimigo vê o jogador que se inclina para fora de uma quina, e não vê o que volta.
- Se entrar no armário de costas para as frestas incomoda ou desorienta.
