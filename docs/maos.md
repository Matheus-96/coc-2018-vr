# Mãos e uso de objetos

Como as mãos do personagem aparecem nos controles e como o grip usa as coisas do jogo. Visto em 2026-12-24, no jogo, na área oculta e com o [headset simulado](headset-simulado.md). **[obs]**: visto no jogo. **[hip]**: suposição.

O headset simulado não prova conforto, escala nem se a mão está no ângulo certo. Isso está em "Falta ver no headset".

## O que o mod faz

| Assunto | Comportamento |
|---|---|
| Mãos | As do próprio personagem, com a roupa e o sangue que ele tiver, onde estão os controles [obs] |
| Dedos | O gatilho fecha o indicador e o grip fecha os outros, em 0,1 s [obs] |
| Resto do corpo | Some, menos os braços: ver [`bracos.md`](bracos.md) |
| Item na mão | O que o jogo põe na mão, como o isqueiro e o lampião, segue a mão com a luz dele. Os dedos ficam como o jogo os põe em volta do item [obs] |
| Painel | As mãos somem com ele aberto e voltam ao fechar [obs] |
| Sequência especial | O jogo mostra os braços dele, com a animação |
| Controle desligado | O braço dele fica como o jogo o anima, ao lado do corpo [obs]. Com `arms = off`, a mão some [hip] |
| Abrir uma porta | As mãos continuam nos controles, e a animação do jogo não aparece [obs] |

## Usar com o grip

| Assunto | Comportamento |
|---|---|
| Alcance | 20 cm até a coisa, ou 30 cm se for um documento. Vale a menor distância até o ponto de uso ou até a forma de colisão dela |
| Aviso | Uma vibração de 30 ms quando a mão chega a algo novo [obs] |
| Duas coisas perto | Vence a mais perto da mão |
| Longe | A mão aponta: o grip usa o que estiver a até 12° da direção dela, dentro da distância que o jogo aceita, em geral 1 a 1,5 m dos olhos |
| Olhar | Não precisa olhar para o que a mão usa [obs] |
| O que faz | O mesmo que o botão do jogo: A, ou X se for a segunda ação. Quem pede para segurar o botão pede para segurar o grip |
| Nada perto nem apontado | O grip continua sendo o LB ou o RB do jogo, que espia para os lados |
| Botão original | Continua usando o que os olhos olham |

O grip só muda de alvo ao ser solto. Se a ação abre um documento ou uma conversa, ele não faz mais nada até ser solto.

## Opções

No `coc2018vr.ini`, relido durante o jogo.

| Opção | Padrão | O que faz |
|---|---|---|
| `hands` | `on` | `off` devolve o corpo do jogo. O grip deixa de usar objetos, porque precisa saber onde a mão está |
| `grip_uses` | `on` | `off` deixa o grip só como LB e RB |
| `hand_size` | 100 | Tamanho, em % |
| `hand_forward`, `hand_out`, `hand_up` | 0 | Move a mão no controle, em cm. "Out" é para longe da outra mão |
| `hand_pitch`, `hand_yaw`, `hand_roll` | 0 | Gira a mão no controle, em graus |

Os ajustes são os da mão direita, e a esquerda os espelha.

## Como funciona

- **A malha visível não tem pose própria.** `FirstPersonMesh` copia a de `CharacterMesh0`, o corpo escondido, por `MasterPoseComponent` [obs].
- A pose final são duas listas de 156 transformações de 48 bytes, no espaço da malha. Elas não são propriedades: vêm 16 bytes depois de `SkeletalMesh` no componente [obs]. O mod confere se batem com o que `GetSocketTransform` responde. Se não baterem, escreve uma linha no log e deixa o corpo do jogo.
- Quando o UEVR pede a câmera de cada olho, a animação do quadro já terminou e o desenho ainda não começou. É aí que o mod troca a pose. Antes do quadro seguinte, devolve a do jogo, porque a câmera dele lê o osso `Dummy_Camera`.
- As mãos ficam com o tamanho normal. Com `arms = off`, os outros ossos encolhem a zero dentro do pulso.
- A posição da mão no controle sai dos ossos dos dedos, não de números fixos, para valer em qualquer roupa e personagem.
- Os dedos dobram em torno do eixo -Z de cada osso, nas duas mãos [obs].
- O item preso ao encaixe só é recalculado quando se mexe. O mod o move 0,002 cm por quadro.
- O jogo escolhe o alvo pelo olhar a cada quadro e o guarda em `Focus`, do `InteractionManager`. Enquanto o grip está apertado, o mod põe ali o alvo da mão e aperta o botão. Funciona mesmo com a lista vazia [obs].
- O jogo recusa o alvo se ele estiver a mais de `InteractRadius` da câmera ou a mais de `InteractionConeHalfAngle` (45°) do olhar. Sem olhar para a gaveta, ela não abria [obs]. O mod amplia os dois limites só durante o quadro e os devolve em seguida [obs].
- O jogo também pede linha de visão, `bNeedLineOfSight`. O mod não mexe nela, para a mão não usar nada através de uma parede.
- Só entra o que está em `Interactions`, a lista do que o jogo deixa usar naquele momento. Dentro de um esconderijo a lista é `FooterInteractions`, que só tem a porta, e vale o ponto dela, não o móvel em volta do jogador [obs].

O cálculo está em `plugin/src/hands.*` e `reach.*`, com testes sem o jogo. `player_hands.*` e `using.*` falam com o jogo.

## Conferir

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\hands.txt -Explore runner\scripts\hands-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M02_S08 -Out out\game\maos
```

Leva cerca de 3 min e meio. A porta não está nele: a do bar começa uma cena, e a conversa termina em uma escolha. As linhas `[coc2018vr] using:` do `uevr-log.txt` dizem o que cada grip usou, e `[coc2018vr] pad:` o que o jogo recebeu. `haptics.csv` tem as vibrações.

"uses" no log quer dizer que o mod pediu, não que o jogo aceitou. Confira pelo `CurrentState` em `explore.txt` e pelas capturas.

## Falta ver no headset

1. A mão está no lugar e no ângulo da sua? Se não, acerte com `hand_*`.
2. O tamanho dela parece o seu?
3. Abra gavetas e portas, pegue itens e leia papéis só com o grip. O alcance de 20 e 30 cm está bom?
4. Dá para sentir a vibração sem incomodar?
5. Aponte para uma pessoa a cerca de 1 m e aperte o grip: a conversa começa?
6. Longe de tudo, o grip espia para os lados. Atrapalha?
