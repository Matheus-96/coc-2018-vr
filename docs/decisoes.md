# Decisões do projeto

Acordadas com o usuário em 2026-12-23. Se um teste mostrar que uma delas não funciona, registre o que foi visto e siga a alternativa descrita. Se não houver alternativa, a tarefa fica bloqueada: não invente outra direção.

Marca **[hipótese]**: ainda não observado no jogo.

## Produto

| Tema | Decisão |
|---|---|
| Versão 1.0 | Campanha inteira em VR, sem tirar o headset, com braços e objetos físicos |
| Primeiro marco | Primeiro capítulo do início ao fim, sem tirar o headset |
| Postura | De pé, com recentrar no controle. Nada exige andar no quarto |
| Hardware de referência | Quest 2, Virtual Desktop (OpenXR), RX 9060 XT |
| Desempenho | 72 fps reais com o headset a 72 Hz. Baixar qualidade gráfica antes de recorrer a reprojeção. Reserva: 60 fps com 120 Hz |
| Jogo suportado | Versão GOG. Outras lojas, sem garantia |
| Publicação | Release pública no GitHub, só com o nosso perfil e plugin. O jogador baixa o UEVR por conta própria: a licença dele não permite redistribuir |
| Licença | MIT, só para o nosso código |

## Base técnica

UEVR 1.05 com perfil e plugin nossos, em C++. Injetor próprio só entra em discussão, com o usuário, se o UEVR não der imagem aceitável em nenhum modo.

Os cabeçalhos em `include/` do UEVR têm licença MIT própria e podem ficar no repositório. As DLLs e o injetor, não.

## Telas

- Menus, inventário, documentos, diálogos e cenas em que o jogo toma a câmera: **painel curvo**. Diálogos e cenas têm chave para ver em 3D.
- O painel acompanha a cabeça para os lados, só depois de uma folga. Pedido pelo usuário em 2026-12-24, depois de testar o painel parado no headset.
- Legendas soltas no mundo, fora do painel.
- Sem mira central.

## Movimento e conforto

- Anda para onde a cabeça olha. O corpo acompanha os passos no quarto.
- Giro suave por padrão; em passos, opcional.
- Agachar de verdade agacha o personagem. O botão também funciona, para trechos longos.
- Motion blur, profundidade de campo e balanço de câmera desligados. Tudo que reduz qualidade tem chave.

## Mãos e braços

- Canhoto é requisito: tudo que é de um lado do corpo se espelha.
- Braços do Pierce, com cotovelo calculado, sempre visíveis, mesmo de mãos vazias. Sem o resto do corpo. Alternativa: só as mãos dele.
- Interação por proximidade: aproximar a mão e apertar o grip dispara a ação normal do jogo.
- Os Touch também funcionam como gamepad, e o gamepad continua jogável.

## Objetos

- **Isqueiro, lampião, lanterna e armas são físicos**: segurar com o grip, trocar de mão e soltar. No chão, dá para pegar de volta; a 10 m do jogador, voltam sozinhos para o lugar.
- **Guardados no corpo**: lampião e lanterna na cintura de um lado, arma na do outro, isqueiro no peito. Só aparece o que o jogo já entregou. O botão original continua funcionando.
- **Armas**: mira pelo cano, sem mira central. O laser é **super discreto, verde-claro, quase apagado**, com chave para desligar. Recarga por botão.
- **Inspeção**: o objeto aparece na mão e é girado por ela. Alternativa, se a cena separada do jogo (`ItemInspection`) impedir: no painel, girando conforme a mão.

### Usar um item no lugar certo

1. O jogador escolhe o item no inventário, no painel. Ao fechar, o item aparece na mão.
2. Perto de um lugar que aceita algum item do jogador, uma vibração leve avisa, sem dizer qual item é.
3. Aproximar e soltar o grip usa o item. Encostar sozinho não faz nada.
4. Item errado vibra e continua na mão. Solto longe do lugar, volta para o inventário.
5. A ação normal do jogo continua como alternativa.

### Chave na fechadura

1. A chave encaixa sozinha ao chegar perto, com uma vibração curta.
2. Girar o punho cerca de 70°, com resistência simulada por vibração, destranca no fim do giro.
3. Soltar antes do fim deixa a chave na fechadura. Puxar tira a chave.
4. Chave errada encaixa, mas trava no começo do giro.
5. Destrancada, a porta abre com o grip ou andando contra ela. A porta **não** segue a mão.
6. A gazua usa o mesmo gesto, e o jogo decide se dá certo.
7. Sem fechadura localizável na porta, usar o ponto de interação dela.

## Luta corporal, escada e crises de pânico

Continuam em 3D. Os braços passam para a animação do jogo e voltam para o jogador no fim. A cabeça nunca perde o controle da visão. Se a sequência girar a câmera à força, ela vai para o painel.

## Processo

- As tarefas rodam no Sandcastle, sem supervisão, direto no Windows e na instalação atual do jogo. Só rodam quando o usuário dá o comando.
- **Outra pessoa pode estar usando o PC.** Todo teste automático abre o jogo em segundo plano: área de trabalho oculta, sem som, sem tomar o foco, com cópia e restauração de saves e configuração. O jogo nunca abre na tela do usuário sem ele pedir. A forma testada está em [`sessao-uevr.md`](sessao-uevr.md). Medições de fps precisam do PC livre.
- Não há autorização por fase, nem teste no headset por tarefa. Cada lote termina em uma issue de QA, feita pelo usuário no headset, e o trabalho segue para o próximo lote sem esperar.
- Falha de QA vira issue com as labels `Sandcastle` e `correcao`. Ela passa na frente da fila e é corrigida na branch do lote em andamento.
- Falha grave, como travamento ou enjoo, segura o merge do lote testado. As outras não.
- A `master` só recebe um lote depois do QA dele.

## Fora da 1.0

Recarga manual, corpo inteiro visível, porta que segue a mão, versão sem PC.
