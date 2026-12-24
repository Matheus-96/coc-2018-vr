# Método de trabalho

## Ordem que funcionou

1. **Conhecer o alvo sem programar**: executável, hash, engine, API gráfica, entrada, limite de fps.
2. **Fechar o escopo** em uma conversa de decisões, antes do código.
3. **Provar o headset sozinho**, com um programa que pinta cada olho de uma cor e registra a pose.
4. **Provar o maior risco técnico** com uma sonda. Nos três jogos era levar a imagem ao headset.
5. **Cabeça na câmera, estéreo, corpo seguindo o olhar.**
6. **Controles, painel de menus, legendas.**
7. **Só então os extras**: braços, armas, lanterna, golpes.

## Sondas

- Uma sonda responde a **uma** pergunta e é descartável. Primeiro só registra em log; depois se implementa.
- Quase toda premissa de engenharia reversa esteve errada pelo menos uma vez. Medir antes de teorizar.
- Exercite a sonda no menu antes de gastar uma sessão de quem testa. Uma sonda que atribuiu ao jogo uma cópia feita pelo próprio mod custou uma sessão inteira (SH).
- **Meça em gameplay.** "Zero chamadas por segundo" no menu não prova que uma função é inútil (DCoTE).
- Um timer que lê flags pega estados do meio do quadro. Para afirmar que algo não roda, conte chamadas (SH).
- Quando a análise estática não converge, uma sessão curta com o Frida no jogo aberto rende mais. Duas delas resolveram o que horas de leitura não resolveram (SH).

## Testes

- **Quem define "pronto" é a pessoa no headset.** Até lá, escreva "não testado no headset". Neste projeto, isso acontece no QA de cada lote, não em cada tarefa.
- O jogo é testado pelo usuário. O agente não dirige o gameplay com mouse e teclado sintéticos na máquina dele.
- **Poucas sessões, bem aproveitadas**: junte todas as perguntas abertas em um roteiro curto. Cinco pedidos de teste seguidos geraram reclamação (SH).
- Cole o roteiro na conversa, diga se precisa do headset e pergunte se há save com o que será testado. Não insista em testar algo para o qual não há save.
- Sessão curta com log vale mais que descrição de memória. Use uma tecla que marca o log (`MARK n`) e um atalho de captura no controle.
- Uma mudança por teste, com cópia do estado anterior e uma tecla para comparar A e B no mesmo lugar.
- Copie o log antes de reabrir o jogo e confira a data dele: se o mod não carregou, o arquivo é da sessão anterior.
- Um simulador de headset com poses roteirizadas pegou muita coisa antes do teste humano (LOTD). Ele não prova conforto, escala nem o defeito de resolução visto só no Quest.
- Dê um atalho de teste para receber armas e itens, **e retire-o antes da release**. O do DCoTE estragava o jogo quando apertado sem querer.

## Mudanças no jogo

- Nunca altere o executável em disco. Guarde cópia antes de cada instalação.
- Mostre qualquer script que rode dentro do jogo e espere aprovação antes de carregá-lo.
- Cada recurso é opcional: se algo não confere, registre no log e siga sem ele, sem derrubar o jogo.
- A atualização não pode sobrescrever a configuração do usuário.
- Só instale com o jogo fechado. Confirme que a versão instalada é a nova: já houve teste feito com a antiga.

## Registro

- Fatos duráveis vão para um `.md`, com a marca de confiança. Anotações dentro do Ghidra se perderam.
- Registre medidas e resultados, inclusive o que foi reprovado e por quê.
- Uma issue por tarefa, com o ponto exato de retomada quando o trabalho para no meio.
- Nos mods anteriores, fase nova e push só com autorização. **Neste projeto mudou:** ver "Processo" em [`../decisoes.md`](../decisoes.md). Release continua só com o OK do usuário.
