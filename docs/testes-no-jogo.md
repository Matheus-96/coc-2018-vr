# Testes no jogo

Um comando abre o jogo com UEVR, o nosso plugin e o [headset simulado](headset-simulado.md), segue um roteiro, junta capturas e logs e fecha. Nada aparece na tela, o som fica mudo e os arquivos do jogador voltam ao que eram.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\new-game.txt
```

O script compila antes, mostra o andamento e termina com código diferente de zero em qualquer falha. **`result: ok` quer dizer que o roteiro foi até o fim, não que o jogo fez o esperado.** Isso se vê nas capturas.

## Vários roteiros no mesmo jogo

Abrir o jogo, carregar e passar pelas cenas custa mais que a maioria dos roteiros. Para testar várias coisas na mesma build e na mesma cena, deixe o jogo aberto:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script <primeiro> -Keep
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Next -Script <outro> -Explore <pedidos>
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Close
```

- **Quem abriu fecha**, com `-Close`, antes de terminar a tarefa. É o `-Close` que devolve os arquivos do jogador e o som. Se ninguém mandar um roteiro por 15 min (`-Idle <minutos>`), ou depois de 2 h e meia de jogo aberto, ele fecha e restaura sozinho.
- O roteiro seguinte começa na cena em que o anterior parou, com o tempo do zero. A cabeça e as mãos voltam à posição inicial do simulador e os botões ficam soltos, a não ser que o roteiro diga outra coisa. Não inclua a abertura do jogo nele.
- `coc2018vr.ini` volta ao de `profile\`, ou ao de `-Config`, a cada roteiro.
- Cada roteiro tem a sua pasta, com capturas, logs, `explore.txt` e a parte dele do `uevr-log.txt`.
- Um erro no roteiro ou nos pedidos é acusado sem perder a cena. Se o roteiro travar ou o jogo cair, tudo fecha e é restaurado.
- **Build nova pede para reabrir.** O `-Next` não compila, e se recusa se o código do plugin ou do simulador mudou. Com o jogo aberto, compilar uma mudança no simulador ou no runner falha, porque os arquivos estão em uso.
- `size` e `rate` não mudam com o jogo aberto. Outro save, `-UevrOptions` e `-Without` também pedem para reabrir. `-Keep` não funciona com `-Quit` nem com `-Without uevr`.
- Enquanto o jogo está aberto, nenhum outro teste começa.

## O que precisa

- O jogo, em `C:\GOG Games\Call of Cthulhu`, e o UEVR 1.05 extraído em `%USERPROFILE%\Tools\UEVR-1.05\app`. Outros lugares: `-Game <executável>` e `-Uevr <pasta>`.
- O jogo fechado. Se ele já estiver aberto, o teste se recusa a começar e não toca nele. Também se recusa se outro teste estiver em andamento.
- O usuário com a sessão do Windows aberta.

| Opção | Efeito |
|---|---|
| `-Script` | Roteiro do headset simulado. Um erro nele é acusado antes de abrir o jogo |
| `-Keep`, `-Idle`, `-Next`, `-Close` | Vários roteiros no mesmo jogo. Ver acima |
| `-Out` | Pasta do resultado. Padrão: `out\game\<data>-<roteiro>` |
| `-Settle` | Segundos entre a janela do jogo e a injeção do UEVR. Padrão: 15. Com `-Without uevr`, 40, porque o roteiro começa logo depois da espera e o jogo precisa chegar ao título |
| `-Quit <segundos>` | Para um roteiro que sai pelo menu: espera o jogo fechar sozinho e mede o tempo, a partir do fim do roteiro. Falha se passar do limite, se o código de saída não for zero ou se houver relatório de erro novo |
| `-Visible` | Abre o jogo em uma janela na tela do usuário, ainda sem som. **Só quando ele pedir.** A fila nunca usa |
| `-Without plugin` | Roda sem o nosso plugin, para saber de onde vem um defeito |
| `-Without uevr` | Roda sem o UEVR. O roteiro vai pelo teclado e serve só para menus: A é Enter, B é Esc e o analógico esquerdo são as setas. Não há capturas |
| `-Saves <pasta>` | Usa estes saves no lugar dos do jogador, como a pasta `saves\` de outro resultado |
| `-Config <arquivo>` | Configuração do plugin no lugar de `profile\coc2018vr.ini` |
| `-UevrOptions <arquivo>` | Opções do UEVR no lugar de `profile\config.txt` |
| `-Explore <arquivo>` | Lista classes, objetos e valores do jogo em `explore.txt`. Ver [`mapa-do-jogo.md`](mapa-do-jogo.md). Não funciona com `-Without` |
| `-Restore` | Só desfaz o que um teste interrompido deixou. Ver abaixo |

## Resultado

| Arquivo | Conteúdo |
|---|---|
| `runner.log` | Cada passo, com hora, e o resultado na última linha. Com `-Keep`, o que acontecer durante a espera vem depois do resultado |
| `after\` | O que o jogo deixou se fechou durante a espera, sem `-Close` |
| `<nome>-left.png`, `<nome>-right.png` | As capturas do roteiro |
| `headset.log`, `frames.csv`, `calls.csv`, `haptics.csv` | Ver [`headset-simulado.md`](headset-simulado.md) |
| `uevr-log.txt`, `uevr-config.txt` | Log e configuração do UEVR nesta execução. As mensagens do plugin estão no log |
| `coc2018vr.ini` | A configuração do plugin nesta execução |
| `explore.txt` | A resposta aos pedidos do `-Explore` |
| `saves\` | Os saves como o jogo os deixou, antes da restauração |
| `crash\` | Relatórios de erro que o jogo gravou durante o teste, se houver |

As capturas do menu mostram o nome do usuário do Windows. Nada disso vai para o repositório.

## Arquivos do jogador

| O quê | Onde |
|---|---|
| Saves | `%LOCALAPPDATA%\CallOfCthulhu\Saved\SaveGames` |
| Configuração do jogo | `%LOCALAPPDATA%\CallOfCthulhu\Saved\Config` |
| Perfil do UEVR | `%APPDATA%\UnrealVRMod\CallOfCthulhu` |
| Cópia, durante o teste | `%LOCALAPPDATA%\CallOfCthulhu\coc2018vr-backup` |
| Comandos para o jogo aberto com `-Keep` | `%LOCALAPPDATA%\CallOfCthulhu\coc2018vr-session` |
| Aviso de que o som foi mudo por nós | `%LOCALAPPDATA%\CallOfCthulhu\coc2018vr-muted` |

Os três são copiados e conferidos byte a byte antes de o jogo abrir. No fim, o que mudou volta, com a data original, o que o teste criou é apagado, tudo é conferido de novo e a cópia some. Isso acontece também se o jogo cair, se o tempo acabar ou se o `game.ps1` for interrompido.

O teste usa os saves e o perfil do jogador como estão. No perfil, só durante o teste, ele instala o plugin compilado e aplica o que está em `profile\`: troca as opções do `config.txt` do UEVR que o mod define e o `coc2018vr.ini` inteiro.

**Se a pasta da cópia existir sem um teste rodando**, o teste foi cortado no meio, por queda de energia, por exemplo. O próximo se recusa a começar, porque alguém pode ter jogado depois. O jogo também pode ter ficado mudo no mixer do Windows, que guarda o volume de cada programa. Para devolver os arquivos e o som:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Restore
```

Os arquivos que estavam no lugar vão para `replaced\`, na pasta do resultado. Se o som precisar voltar, o jogo abre por uns 10 s, na área oculta, porque o Windows só muda o volume de um programa aberto.

## Como funciona

1. `game.ps1` cria a tarefa agendada `coc2018vr-game`, na sessão do usuário e sem elevação, e a apaga no fim. Os motivos estão em [`sessao-uevr.md`](sessao-uevr.md) e [`headset-simulado.md`](headset-simulado.md). Se ele for morto, sobra a definição da tarefa, sem efeito, e a próxima execução a substitui.
2. A tarefa roda `build\coc2018vr_runner.exe`, que faz o teste inteiro sozinho e não tem janela.
3. O jogo abre na área de trabalho oculta `coc2018vr-game`, em janela de 1280 × 720 e prioridade abaixo do normal, preso a um *job* do Windows: se o runner morrer, o jogo fecha junto.
4. A cada 0,1 s, o runner silencia o som novo do jogo e confere se ele continua aberto e sem janela na área de trabalho do usuário. Se aparecer uma, encerra.
5. Com a janela aberta, espera, carrega `openxr_loader.dll` e `UEVRBackend.dll` no jogo e aguarda `script finished` no `headset.log`. O limite é a duração do roteiro mais 60 s.
6. Com `-Keep`, espera um comando na pasta da sessão, com a mesma vigia do passo 4, e passa o roteiro ao simulador, que recomeça o relógio e avisa o plugin.
7. Fecha suspendendo o processo, devolvendo o som e encerrando. Com `-Quit`, antes espera o jogo sair sozinho: ver [`saida-do-jogo.md`](saida-do-jogo.md).

O runtime OpenXR do sistema não é tocado: `XR_RUNTIME_JSON` vale só para o processo do jogo. O `game.ps1` compara o registro antes e depois.

O código está em `runner/`. Os testes `runner_backup` e `runner`, no `verify.ps1`, usam um jogo e um UEVR falsos.

## Roteiro `new-game.txt`

Do início do programa a uma cena em que se anda: a caverna do primeiro sonho. Leva cerca de 3 min e meio. Tempos do roteiro, observados em 2026-12-24:

| Quando | O que acontece |
|---|---|
| 0 s | O menu do UEVR abre sozinho. L3 + R3 o fecha |
| 10 s | Tela de título. A passa para o menu, com New Game selecionado |
| New Game | Quatro lugares para salvar. Em um ocupado, o jogo pergunta se pode sobrescrever. Para cima, a partir do primeiro, vai ao último |
| Lugar vazio | Carrega em 20 a 30 s e espera um botão ("Enter madness") |
| Depois do botão | Vídeo de cerca de 45 s. Apertar A de novo não faz nada |
| Depois do vídeo | Cerca de 10 s de mãos abrindo uma grade, em 3D e com a câmera do jogo. Depois, o jogador anda |

O roteiro usa o último lugar, e o save do jogador não é escolhido. **Se um dia os quatro estiverem ocupados**, o A seguinte confirma a pergunta e o jogo grava por cima, até a restauração no fim do teste.

Os tempos têm folga porque o roteiro não sabe em que tela o jogo está. Em um PC ocupado, confira nas capturas se ele se perdeu.

## Roteiro `scenes.txt`

Olha em volta em dois lugares, para comparar os olhos: a caverna do sonho e a mansão. Leva cerca de 2 min.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\scenes.txt -Explore runner\scripts\scenes-requests.txt
```

Carrega o primeiro lugar, que precisa ter um save de um trecho em que o jogador esteja livre. Os nomes das capturas da caverna só valem para um save do início do jogo. O número do lugar fica dentro do arquivo: renomear `SaveSlot_00.sav` não muda o lugar.

## Roteiro `body.txt`

Prova que o personagem acompanha o jogador: uma porta, direção, passos no quarto, parede, recentrar e pausa. Leva cerca de 2 min e meio com a abertura do jogo. O primeiro lugar precisa de um save da caverna do sonho, diante da grade.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\body.txt -Explore runner\scripts\body-requests.txt -Out out\game\corpo
powershell -ExecutionPolicy Bypass -File scripts\check-body.ps1 -Result out\game\corpo
```

O segundo comando lê as posições em `explore.txt`, mostra cada conferência com o valor medido e o aceito, e falha se alguma não bater. O que se mede está em [`corpo.md`](corpo.md).

## Roteiro `turn.txt`

Prova o giro contínuo, em passos e a vinheta, mudando as opções no meio. Leva cerca de 2 min com a abertura do jogo. O primeiro lugar precisa de um save da caverna do sonho, de costas para a grade, como o de `M01_S05` nos saves de teste. O `body.txt` não funciona com ele, porque precisa da grade à frente [obs].

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\turn.txt -Explore runner\scripts\turn-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M01_S05 -Out out\game\giro
powershell -ExecutionPolicy Bypass -File scripts\check-turn.ps1 -Result out\game\giro
```

O segundo comando confere os ângulos, quanto os olhos saíram do lugar e a luz nas bordas das capturas.

## Roteiro `screens.txt`

Passa por menu, cena, diálogo, jogo, inventário, documento e pausa, e confere a ordem das telas e o painel. Leva cerca de 3 min. O primeiro lugar precisa de um save da chegada ao porto, como o de `M02_S08` nos saves de teste. Comandos e conferências em [`painel.md`](painel.md).

## Roteiro `touch.txt`

Todos os botões dos Touch, o ponteiro no menu, vídeo, diálogos no painel e em 3D, e a mão esquerda. Usa o mesmo save de `screens.txt` e `-Explore runner\scripts\touch-requests.txt`. Com `-Explore`, o plugin escreve no log cada mudança do que o jogo recebe, em linhas `[coc2018vr] pad:`. **A versão atual ainda não rodou no jogo**: ver [`controles.md`](controles.md).

## Roteiro `hands.txt`

As mãos nos controles e o grip em gaveta, tábua, alavanca, cartaz e pessoa. Usa o mesmo save de `screens.txt`. Comando e conferências em [`maos.md`](maos.md).

## Roteiro `arms.txt`

Os braços em várias posições, os tamanhos, um controle desligado, a pausa e o isqueiro na mão. Usa o mesmo save de `screens.txt`. Comando e conferências em [`bracos.md`](bracos.md).

## Roteiro `reconstruction.txt`

Entra na reconstrução do incêndio, usa as seis pistas e sai. Leva cerca de 3 min. O primeiro lugar precisa de um save da mansão, como o de `M03_S02` nos saves de teste.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\reconstruction.txt -Explore runner\scripts\reconstruction-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M03_S02 -Out out\game\reconstrucao
```

Em `explore.txt`, `IsOnRecon` deve ser `true` depois de entrar e depois das pistas, e `false` no fim. O que se vê está em [`mapa-do-jogo.md`](mapa-do-jogo.md).

Para escolher a primeira resposta do diálogo que vem depois, abra com `-Keep` e mande `runner\scripts\reconstruction-choice.txt` com `-Next`. A resposta fica verde, e no fim aparecem as seis opções das pistas.

## Roteiro `fear.txt`

Dispara dois medos pelo código do jogo, com `sanity_effects` em 100, 50 e 0: o da morte e o de lugar fechado. Leva cerca de 3 min. O primeiro lugar precisa de um save dos túneis, como o de `M03_S03` nos saves de teste.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\fear.txt -Explore runner\scripts\fear-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M03_S03 -Out out\game\medo
```

Em `explore.txt`, `Thanatophobia` deve ser 1, 0,5 e 0 no primeiro medo, e `Claustrophobia` 1, 0 e 0 no segundo. `FADE` e `PANIC` ficam de fora: o número do material da folha muda de uma abertura para outra. O lugar é muito escuro: aumente o brilho das capturas para comparar.

## Roteiros `crouch.txt`, `peek.txt` e `hide.txt`

Agachar com o botão, com o corpo e sem espaço para levantar; espiar atrás de uma porta; entrar e sair de um armário. O primeiro abre o jogo e leva cerca de 4 min. Os outros dois continuam no mesmo jogo, nesta ordem, e levam 1 min cada um. O primeiro lugar precisa de um save da galeria, como o de `M06_S13_galeria` nos saves de teste.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Keep -Script runner\scripts\crouch.txt -Explore runner\scripts\crouch-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M06_S13_galeria -Out out\game\agachar
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Next -Script runner\scripts\peek.txt -Explore runner\scripts\peek-requests.txt -Out out\game\espiar
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Next -Script runner\scripts\hide.txt -Explore runner\scripts\hide-requests.txt -Out out\game\esconder
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Close
```

O que se espera em `explore.txt`, com os valores medidos, está em [`furtividade.md`](furtividade.md). `hide.txt` só vale uma vez por abertura do jogo: a ação de entrar muda de número, de `_C_0` para `_C_4`, depois da primeira saída.

## Roteiros `objects.txt`, `objects-more.txt` e `objects-keep.txt`

Sacar, trocar de mão, soltar, pegar do chão e guardar; depois o botão, o canhoto, a altura e os 10 m; por fim, troca de mapa e morte com objetos no chão. Continuam no mesmo jogo, nesta ordem, e levam cerca de 3 min, 1 min e 4 min. Usam o save da galeria, `M06_S13_galeria`.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Keep -Script runner\scripts\objects.txt -Explore runner\scripts\objects-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M06_S13_galeria -Out out\game\objetos
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Next -Script runner\scripts\objects-more.txt -Explore runner\scripts\objects-more-requests.txt -Out out\game\objetos-mais
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Next -Script runner\scripts\objects-keep.txt -Explore runner\scripts\objects-keep-requests.txt -Out out\game\objetos-guardados
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Close
```

Em `explore.txt`, `Hidden` do objeto deve ser 0 só quando o log do mod diz que ele está em uma mão, e a quantidade de cada um deve continuar 1. As linhas do mod são `[coc2018vr] objects:`. Os pedidos do `-Explore` têm de estar em ordem de tempo: um fora de ordem atrasa os seguintes. O que se espera está em [`objetos.md`](objetos.md).

## Roteiros `lights.txt`, `shots-map.txt` e `shots.txt`

A luz na mão, na mesa, no chão e a 10 m; depois, a troca para um mapa com inimigos; por fim, os tiros, o laser, a recarga e a outra mão. Continuam no mesmo jogo, nesta ordem, e levam cerca de 2 min, 1 min e 1 min. Usam o save da galeria, `M06_S13_galeria`.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Keep -Script runner\scripts\lights.txt -Explore runner\scripts\lights-requests.txt -Saves $env:LOCALAPPDATA\coc2018vr-saves\M06_S13_galeria -Out out\game\luzes
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Next -Script runner\scripts\shots-map.txt -Explore runner\scripts\shots-map-requests.txt -Out out\game\tiros-mapa
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Next -Script runner\scripts\shots.txt -Explore runner\scripts\shots-requests.txt -Out out\game\tiros
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Close
```

- As linhas do mod são `[coc2018vr] shot:` e dizem em quem foi cada tiro, a distância e as balas. A vida do inimigo está em `explore.txt`. As vibrações, em `haptics.csv`.
- A abertura do `M12_S15_P` dura um tempo variável, uma vez mais de 90 s [obs]. Se `shots.txt` começar antes do fim dela, mande-o de novo com `-Next`.
- `goto` nem sempre vira a vista para o personagem [obs]. Por isso o roteiro aponta a mão com `touch`. Ele dura até o próximo `pos` daquela mão; um `rot` sozinho é ignorado.
- O que se espera está em [`luzes-e-armas.md`](luzes-e-armas.md).

## Roteiros que saem pelo menu

Use os três com `-Quit 10`. O que eles mostraram está em [`saida-do-jogo.md`](saida-do-jogo.md).

| Roteiro | O que faz |
|---|---|
| `quit.txt` | Do título à área de trabalho, sem carregar nada |
| `save-quit.txt` | Jogo novo no último lugar, pausa, menu principal e saída |
| `load-quit.txt` | Carrega o save do último lugar, pausa, menu principal e saída. Use com `-Saves <resultado do save-quit>\saves` |

- Quit é a última opção do menu principal. Para cima, a partir de New Game, vai direto a ela. O jogo pergunta antes de sair.
- O botão de menu do Touch esquerdo abre a pausa. "Return to Main Menu" é a última opção e leva à tela de título, não ao menu.
