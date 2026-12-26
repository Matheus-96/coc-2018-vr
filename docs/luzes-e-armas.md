# Luzes e armas na mão

A luz sai do objeto que a mão segura, e o tiro sai do cano. Estado em 2026-12-26: conferido no jogo com o [headset simulado](headset-simulado.md), na galeria (`M06_S13_P`) e no `M12_S15_P`. Falta o QA no headset.

`[obs]` é o que foi observado no jogo; `[hip]` é suposição, a confirmar. Pegar, soltar e guardar estão em [`objetos.md`](objetos.md).

## Luzes

| Assunto | Comportamento |
|---|---|
| De onde sai | Do objeto, e anda com a mão. É a luz do próprio jogo, igual para os dois olhos [obs] |
| Acender e apagar | Y do jogo [obs] |
| Abrir a chama | Gatilho principal, só no lampião que o jogo deixa (`bCanBurst`) [obs] |
| Combustível | O jogo cobra: 1 por segundo no lampião, 15 com a chama aberta, nada no isqueiro [obs] |
| Reabastecer | Sozinho, quando acaba, se houver óleo no inventário. Sem óleo, apaga [obs] |
| No chão | Continua acesa dali, e continua gastando. Y apaga e acende onde está [obs] |
| Outra luz | O jogo só aceita uma. Pegar o isqueiro apagou o lampião que estava na mesa [obs] |
| Longe | A 10 m do jogador, ela se apaga e volta para o corpo [obs] |
| Onde o jogo não deixa | Fica na mão sem acender, ou volta para o corpo [obs] |

- Para o jogo, a luz no chão continua na mão. Por isso o consumo e a reação dos inimigos são os dele: o mod não mexe em nenhum dos dois. A reação não foi medida [hip].
- Com uma arma na mão, o gatilho dela é do tiro. Para abrir a chama, guarde a arma.
- **O jogo recusa a luz em alguns lugares**, também pelo Y dele. No `M12_S15_P`, perto do aliado, o pedido não mudou nada; perto do inimigo, foi aceito, mas o objeto ficou com o motivo 64 em `Hidden` e não acendeu [obs]. Se o motivo some enquanto ela está no chão, ela acende [hip].
- **Lanterna** (`ItemSheet_Torchlight_C`): entrou no inventário pela ferramenta, no `M12_S15_P`, e iluminou à frente, com pilha `ItemSheet_Battery` [obs]. Nenhum trecho visitado a entrega.

## Armas

| Assunto | Comportamento |
|---|---|
| Mira | O cano aponta para onde o controle aponta, em qualquer mão [obs]. A mão desenhada gira junto, para a arma ficar bem segurada |
| Atirar | Gatilho da mão que segura a arma [obs]. O da outra não atira [obs] |
| Em quem | No primeiro na linha do cano, até 100 m, se nada do cenário estiver antes. Cada pessoa vale um cilindro de 20 cm de raio, dos pés à cabeça, mais o próprio corpo e o que ela segura |
| Dano | É o do jogo, pelo caminho dele [obs] |
| Aliado | O jogo nunca atira em um. O laser para nele, e o tiro não o fere nem gasta bala [obs] |
| Sem ninguém na linha | Clarão, fumaça e som, e a marca do jogo no que for atingido. Gasta bala só durante uma luta |
| Recarga | Sozinha ao sacar vazia, ou com o gatilho quando acaba, com a animação do jogo [obs]. Sem balas, só o clique |
| Vibração | 120 ms no disparo e 20 ms no clique, na mão da arma [obs] |

- **Decisão: fora de uma luta, tiro na parede não gasta bala.** O jogo não deixa atirar sem alvo, então nunca previu que o jogador ficasse sem munição assim. Luta, aqui, é o jogo ter um alvo.
- O alvo do jogo, o do meio da vista, é ignorado. A mira central e os punhos que marcam o alvo ficam escondidos. `crosshair = on` os devolve.

## Laser

Uma linha fina verde-clara, do cano até onde o tiro chegaria, com um ponto no fim. É desenhada uma vez no espaço e vista pelos dois olhos.

| Opção | Padrão | |
|---|---|---|
| `laser` | `on` | `off` tira a linha e o ponto |
| `laser_opacity` | `15` | Porcentagem, de 1 a 100 |

Ela é uma camada por cima da imagem, como os avisos: aparece também na frente de algo que esteja entre os olhos e a linha.

## Como funciona

- `plugin/src/aim.*` diz quem está na linha, vira a mão e desenha o laser, sem chamadas ao jogo e com testes. `shooting.*` liga isso ao jogo.
- O fim do cano é o componente `Fire` do ator da arma. Uma arma sem ele atira como no jogo, e o log diz.
- O giro da mão é calculado do cano medido na imagem anterior. O quatérnio é normalizado a cada vez: sem isso, o erro crescia e o cano parava de seguir o controle [obs].
- O mod escreve o escolhido em `GunComponent.GunTarget.Target` e chama `Inventory.Fire(1)`.
- `OnDoFire(true)` faz clarão, fumaça e som sem gastar bala nem ferir [obs]. `OnHit` faz a marca na parede.
- `CurrentState` da arma: 1 guardada, 2 na mão, 3 na mão em uso. O 3 pode durar enquanto ela estiver sacada, então não diz que está ocupada [obs]. Quem diz é `Inventory.IsAnimating(1)`.
- Time do personagem (`Team`): 0 é aliado, 2 é neutro. O jogo mirou só nos neutros vivos [obs].
- A vista não se moveu durante o tiro nem a recarga [obs].

## Não provado

- **Outros revólveres.** Foi testada só a Colt (`WeaponSheet_Colt_C`), posta no inventário pela ferramenta. `Item_Revolver` existe nos arquivos do jogo, mas sem uma ficha de arma que dê para pôr no inventário [obs]. O mod vale para qualquer arma com o componente `Fire`.
- **O trecho da campanha com arma.** Os tiros foram no `M12_S15_P`, aberto pelo nome, contra um inimigo que perde 1 de vida por tiro [obs]. Uma luta de verdade não foi jogada.
- **Um fechamento sem explicação.** Uma vez, o jogo terminou sozinho cerca de 1 s depois de um tiro a 2,5 m do aliado, sem relatório de erro. Repetido no mesmo lugar, com três tiros, não aconteceu [obs].
