# Agachar, espiar e se esconder

Estado em 2026-12-25: **o código do agachar está escrito e testado sem o jogo. Nada desta página foi conferido com o jogo aberto.** Falta tudo da parte de espiar e se esconder.

`[obs]` é o que foi observado; `[hip]` é suposição, a confirmar.

## Agachar com o corpo

- `crouch_depth`, em `coc2018vr.ini`, é quantos centímetros a cabeça desce, da altura em que estava ao recentrar, até o personagem agachar. O padrão é 40, e 0 desliga. Para levantar, a cabeça tem de voltar a menos de 75% disso, para não ficar oscilando no limite.
- O botão continua alternando. O personagem fica agachado se o corpo estiver baixo **ou** se o botão tiver pedido. Apertar o botão com o corpo baixo faz o personagem continuar agachado depois que o jogador levanta.
- Altura da visão: agachado com o corpo, o mod devolve o que o jogo baixou da câmera, porque a cabeça já desceu. Agachado com o botão, vale a câmera baixa do jogo, e a cabeça ainda desce até 15 cm antes de esperar o corpo chegar à mesma altura.
- Sob um teto baixo, os olhos param a 12 cm dele. Quem impede o personagem de levantar sem espaço deve ser o próprio jogo [hip].

As regras estão em `plugin/src/crouch.cpp`, com testes em `plugin/tests/crouch_test.cpp`. A ligação com o jogo está em `plugin/src/player.cpp`.

## O que o código supõe do jogo

| Nome | Uso | Estado |
| --- | --- | --- |
| `SetDesiredCrouch` | Pedir para agachar ou levantar, com um booleano | [hip] texto achado no executável |
| `bNeedCrouch` | O que foi pedido por último | [hip] texto achado no executável |
| `bIsCrouched` | Se está agachado | [hip] texto achado no executável |
| `KismetSystemLibrary.SphereTraceSingle` | Achar o teto | [hip] função da Unreal, não chamada neste jogo |

Se um dos três primeiros faltar, ou se `SetDesiredCrouch` não receber só um booleano, o mod escreve uma linha no log e só o botão agacha. Sem a última, não há limite de teto.

## A fazer

1. Rodar `runner/scripts/crouch.txt` com `crouch-requests.txt` no save `M03_S02`. O roteiro foi escrito para confirmar os nomes acima e ainda não foi rodado.
2. Inclinação do jogo pelos grips: ela desloca a câmera, e o limite de 15 cm dos olhos pode anulá-la ou arrastar o corpo [hip]. Comparar as vistas aos 103 s e aos 109 s do roteiro.
3. Inclinar o corpo no quarto: provar em um canto, com um inimigo, que a detecção segue o personagem.
4. Esconderijo: achar uma cena com um e guardar o save. Decidido: o mod não vira a visão ao entrar nem ao sair; o jogador vira com o corpo ou com o analógico. Falta ver como as mãos entram e saem.
