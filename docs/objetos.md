# Objetos nas mãos, no corpo e no chão

Como lampião, isqueiro e revólver são segurados, soltos e guardados no corpo. Estado em 2026-12-26: funciona no jogo, conferido com o [headset simulado](headset-simulado.md) na galeria (`M06_S13_P`) e nos túneis (`Retake_M03_S03_P`). Falta o QA no headset.

`[obs]` é o que foi observado no jogo; `[hip]` é suposição, a confirmar.

## O que o mod faz

| Assunto | Comportamento |
|---|---|
| Sacar | A mão chega ao lugar no corpo, o controle vibra de leve (30 ms) e o grip pega [obs] |
| Segurar | Enquanto o grip estiver apertado [obs] |
| Trocar de mão | O grip da outra mão, a até 20 cm, toma o objeto [obs] |
| Soltar | Cai com peso, bate no cenário e fica deitado. O lampião parou em cima da mesa da galeria e no chão dos túneis [obs] |
| Pegar do chão | Grip com a mão a até 25 cm [obs] |
| Guardar | Soltar o grip a até 20 cm do lugar dele [obs] |
| Ir embora | A 10 m do jogador, o objeto volta sozinho para o corpo. A 5,7 m ficou no chão; a 10,2 m voltou [obs] |
| Botão do jogo (Y) | Continua sacando e guardando a luz. O que ele saca fica na mão sem precisar do grip. Um grip segura, e soltar larga [obs] |
| Grip em um objeto do corpo | Não espia nem usa nada do jogo até ser solto |

## Lugares no corpo

| Objeto | Lugar, destro | Canhoto |
|---|---|---|
| Lampião e lanterna | Cintura, à esquerda | À direita [obs] |
| Revólver | Cintura, à direita | À esquerda [obs] |
| Isqueiro | Peito, um pouco à esquerda | Um pouco à direita [obs] |

- Seguem o tronco, não a cabeça. Olhar 40° para o lado moveu os lugares cerca de 4 cm [obs]. Olhar 65° para baixo os subiu 13 cm [obs], porque o headset simulado gira a cabeça sem baixar os olhos, e o mod calcula o pescoço a partir deles; em uma pessoa, os olhos descem junto [hip]. Com a cabeça parada por 1,5 s, o peito a acompanha devagar, porque o jogo não sabe para onde o jogador está virado.
- `holster_height` sobe ou desce os lugares, em centímetros, de -40 a 40. Com 15, subiram 15 cm [obs].
- `physical_items = off` deixa os objetos só com os botões.
- Só aparece o que está no inventário do jogo. Dois objetos do mesmo lugar ficam um atrás do outro.

## Nada se perde nem se duplica

O mod nunca muda o inventário. Ele só pede ao jogo que saque ou guarde, como o botão faz, e escolhe onde o ator do objeto é desenhado. Soltar uma arma é, para o jogo, guardar. Uma luz solta acesa continua na mão, para o jogo: é assim que ela ilumina e gasta combustível do chão. Ver [`luzes-e-armas.md`](luzes-e-armas.md).

| Situação, com lampião e Colt no chão | Depois [obs] |
|---|---|
| Troca de mapa | Os três objetos, um de cada, 7 balas e o mesmo combustível |
| Morte e volta ao último ponto salvo | Os três, um de cada, 7 balas e o combustível do ponto salvo |
| Pegar e soltar várias vezes | Um de cada, 7 balas |

- **Depois de carregar, lampião e revólver aparecem nas mãos**, mesmo que estivessem guardados: é o jogo que começa o mapa com eles sacados (`Hidden` em 0 já no primeiro quadro) [obs]. O mod o acompanha.
- **A luz solta acesa continua acesa**, e continua gastando combustível [obs]. Ver [`luzes-e-armas.md`](luzes-e-armas.md).
- O jogo só aceita uma luz por vez. Sacar o isqueiro guarda o lampião, ou apaga o que estiver no chão [obs].
- `Request_QuickSave` e `Request_QuickLoad`, chamados pela ferramenta, não carregaram nada na galeria [obs]. O carregamento foi provado pela morte.

## Como funciona

- As regras estão em `belongings.*` e a queda em `fall.*`, sem chamadas ao jogo e com testes. `carrying.*` liga as duas ao jogo.
- **A queda é do mod.** O lampião não tem corpo físico que a engine possa mover, e o revólver era atirado para longe do que tocava [obs]. O objeto é uma bola para o cenário, com `SphereTraceSingle`.
- `Request_Item <classe>`, no controlador, **alterna**: saca o que está guardado e guarda o que está sacado [obs]. A transição leva de 0,5 a 0,8 s. O mod só repete o pedido se o jogo não responder em 2,5 s, no máximo três vezes, e depois aceita o que o jogo diz.
- `CyaInventory.Slots` é um **vetor fixo de duas estruturas dentro do inventário**, e não um `TArray` [obs]. Lido como `TArray`, o objeto parece sempre guardado, e cada pedido repetido o guarda de novo. Se os campos não forem achados, o mod escreve uma linha no log.
- `Hidden.Value`: 0 é sacado; qualquer outro valor é guardado, e é uma soma de motivos. 128 é o pedido do jogador, e 64 é o jogo que esconde a luz em alguns lugares. Na morte, foi visto 384 [obs].

## Não provado

- **Lanterna** (`ItemSheet_Torchlight_C`): só existe carregada no `M12_S15_P`. Lá, posta no inventário pela ferramenta, ela acendeu e iluminou à frente [obs]. Nenhum trecho visitado a entrega ao jogador.
- **Salvar e carregar pelo menu**: visto só o carregamento do último ponto salvo, depois da morte.

## Ver no headset

Se os lugares do corpo são alcançáveis de pé e sentado, se o objeto fica no ângulo certo na mão e se a queda parece natural. Roteiros e comandos em [`testes-no-jogo.md`](testes-no-jogo.md).
