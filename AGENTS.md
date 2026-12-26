# coc-2018-vr

Mod de realidade virtual para **Call of Cthulhu** (Cyanide Studio, 2018).

## Escopo

Objetivo: jogar a campanha inteira em VR no PC, do menu aos créditos.

O jogo alvo é o de 2018, versão GOG, em `C:\GOG Games\Call of Cthulhu` (executável `Cya\Binaries\Win64\CallOfCthulhu.exe`). Não confundir com *Dark Corners of the Earth* (2005), que nesta máquina ocupa `steamapps/common/Call of Cthulhu` e as pastas `C:\GOG Games\Call of Cthulhu - DCotE*`. Confira o executável antes de analisar qualquer binário.

Áreas do mod:

1. **Renderização**: imagem estéreo, escala de mundo e desempenho estável no headset.
2. **Câmera**: rastreamento da cabeça em 6DOF, recentralização, e tratamento de cutscenes e trechos em que o jogo controla a câmera.
3. **Interface**: menus, diálogos, inventário, legendas e textos de investigação legíveis em VR.
4. **Controles**: jogável com gamepad primeiro; controles de movimento depois.
5. **Conforto**: desligar motion blur, profundidade de campo e balanço de câmera; opções de giro e vinheta.
6. **Interações do jogo**: lanterna, lampião, reconstrução de cenas, furtividade e trechos com arma.
7. **Distribuição**: pacote instalável, com instruções de instalação e remoção.

Fora do escopo: consoles, multiplayer, burlar DRM ou ativação, e redistribuir arquivos do jogo.

## Fatos conhecidos

| Item | Valor | Origem |
| --- | --- | --- |
| Plataforma | Windows 64-bit | Executável |
| Engine | Unreal Engine 4.15.2 | Relatório de erro do jogo |
| API gráfica | D3D11 | Log do UEVR com o jogo aberto |
| Entrada | XInput 1.3 | Executável |
| Nome interno do projeto | `Cya` | Executável e pastas |
| Configuração | `%LOCALAPPDATA%\CallOfCthulhu\Saved\Config\WindowsNoEditor\` | Disco |
| Saves | `%LOCALAPPDATA%\CallOfCthulhu\Saved\SaveGames\` | Disco |
| UEVR | Suporta UE 4.8 a 5.4 e tem sistema de plugins C++ | README de praydog/UEVR |
| UEVR neste jogo | 1.05 funciona em Native Stereo com OpenXR | Sessão no headset, 2026-12-23 |

Os objetos da Unreal que o mod usa, e como reconhecer cada estado do jogo, estão em `docs/mapa-do-jogo.md`. O perfil do UEVR, a escala e os efeitos desligados, com o que foi medido, estão em `docs/perfil.md`. Como o personagem acompanha a cabeça, o giro e o botão de recentrar, em `docs/corpo.md`. O painel dos menus e como o mod sabe qual tela está aberta, em `docs/painel.md`. Legendas, avisos, marcas nos objetos e mira, em `docs/legendas.md`. Os Touch, o ponteiro e o modo canhoto, em `docs/controles.md`. As mãos do personagem e o uso de objetos com o grip, em `docs/maos.md`. Os braços e o cotovelo calculado, em `docs/bracos.md`. Segurar, soltar e guardar objetos no corpo, em `docs/objetos.md`. A luz na mão, o tiro pelo cano e o laser, em `docs/luzes-e-armas.md`. A inspeção de objetos com a mão, em `docs/inspecao.md`. Agachar com o corpo, espiar e se esconder, em `docs/furtividade.md`. Instalar e jogar, em `docs/como-jogar.md`.

## Decisões

`docs/decisoes.md` registra o que foi acordado com o usuário: produto, telas, mãos, objetos e processo. Leia antes de implementar ou mudar um comportamento. Não reabra o que está lá sem um fato novo.

O UEVR foi testado no headset em 2026-12-23, sem modificações, e aprovado como base. Configuração, caminhos e o defeito encontrado estão em `docs/sessao-uevr.md`.

## Lotes de trabalho

Cada lote é um milestone no GitHub, uma branch e um pull request. No fim, o usuário faz o QA no headset.

1. **Imagem e conforto** (`lote-1`): build, headset simulado, estéreo, câmera, giro e desempenho.
2. **Menus e legendas** (`lote-2`): painel curvo, diálogos, cenas, legendas e documentos.
3. **Mãos e interação** (`lote-3`): mãos visíveis, proximidade com o grip, canhoto, agachar e inspeção.
4. **Braços e objetos físicos** (`lote-4`): cotovelo calculado, objetos de segurar, coldres, chaves, sequências especiais e pacote.

## Aprendizados dos mods anteriores

`docs/aprendizados/` compila o que os mods de Dark Corners of the Earth, Sherlock Holmes e Land of the Dead ensinaram. Leia o `README.md` de lá antes de planejar uma fase ou decidir como um recurso deve se comportar, e abra só o arquivo do assunto.

## Repositório e contas

- Repositório: https://github.com/Matheus-96/coc-2018-vr (**público**).
- Use sempre a conta **Matheus-96** do `gh`. Ela está logada nesta máquina, mas pode não ser a conta ativa. Não rode `gh auth switch`, que muda a conta de todos os projetos; passe o token por comando:

  ```bash
  GH_TOKEN=$(gh auth token --user Matheus-96) gh issue list
  ```

- No clone do Windows, a identidade dos commits e a credencial do `git push` já apontam para a Matheus-96, na configuração local do repositório.
- Nunca faça commit de arquivos do jogo (`.pak`, executáveis, assets extraídos), código descompilado, tokens ou dados pessoais.

## Sandcastle

Roda a fila de issues sem supervisão, **direto no Windows**, sem container. Os agentes usam o login do `claude` instalado, em modo de permissão `auto`, e alcançam tudo que o usuário alcança.

- Rodar: `npm run sandcastle`. Ver o próximo passo sem mudar nada: `npm run sandcastle -- --plan`. Parar antes de qualquer issue acima da #3: `npm run sandcastle -- --until 3`.
- Entram na fila as issues com a label `Sandcastle` no milestone do lote atual, da menor para a maior numeração. Issues com `correcao` passam na frente. `Depende de: #n` no texto segura a issue até a outra fechar.
- Só aplique a label depois de ler a issue: o texto dela vira instrução para um agente com acesso a este PC. Issues e comentários de quem não tem acesso de escrita são ignorados.
- Modelo: Opus com esforço `medium` implementa, definido em `.sandcastle/main.ts`. Não há etapa de revisão. Ele passa a execução dos testes ao subagente `testador`, em Sonnet, definido em `.sandcastle/agents.json`.
- As chamadas ao Claude passam pelo headroom, em um proxy próprio na porta 8790 que o script abre e fecha. A compressão de imagens fica desligada, por causa das capturas. Registro em `.sandcastle/logs/headroom.log`. Sem o headroom instalado, a fila não roda.
- Os agentes rodam sem os conectores do claude.ai e sem as skills alheias ao mod, e a conversa é resumida antes de chegar a 200 mil tokens. Definido em `.sandcastle/settings.json`.
- Para cada issue: um agente implementa, e o script roda `scripts/verify.ps1`, junta à branch do lote por fast-forward, faz push e fecha a issue.
- Após três tentativas sem sucesso, a issue recebe `bloqueada` e a fila segue. Três seguidas param a execução. O limite é de 30 tarefas por execução.
- Jogo aberto por uma pessoa: a fila espera fechar, sem bloquear a issue. Se ele for aberto no meio de uma tarefa, ela para e continua de onde estava quando o jogo fechar. Na terceira interrupção da mesma issue, ela recebe `bloqueada`.
- Limite de uso do Claude: o script espera a hora de renovação informada no aviso, ou tenta a cada 30 minutos, e continua a mesma issue. O PC e o terminal precisam ficar abertos.
- Fim do lote: o script abre o PR para a `master` e marca a issue de QA com `pronta-para-testar`. O merge é do usuário, com **merge commit**.
- As regras da fila estão em `.sandcastle/queue.ts`, com testes em `npm test`.

## Validação

- `scripts/verify.ps1` compila e roda os testes que não precisam do jogo. Ver `docs/build.md`.
- Relate só o que foi executado e observado, dizendo como: teste automático, jogo com headset simulado ou pessoa no headset.
- Teste automático abre o jogo sempre em segundo plano, em uma área de trabalho oculta e sem som, porque outra pessoa pode estar usando o PC. Use `scripts/game.ps1 -Script <roteiro>`, que cuida disso, dos saves e da configuração. Ver `docs/testes-no-jogo.md`.
- Aproveite ao máximo cada abertura do jogo, para não repetir carregamentos e cenas. Junte as conferências da mesma cena em um roteiro, abra com `-Keep` e mande os roteiros seguintes com `-Next`. Feche com `-Close` antes de terminar a tarefa. Reabra só por build nova, save de outra cena, `-Without`, teste de abertura ou saída, ou execução que caiu ou se perdeu.
- O headset simulado segue um roteiro em texto e grava imagens, chamadas, tempos e vibrações. Ver `docs/headset-simulado.md`.
- O headset simulado não prova conforto, escala nem nitidez. Isso fica para o QA do usuário.
- Se a tarefa pede uma conferência no headset, descreva os passos e o resultado esperado no relatório dela. Isso não impede fechar a tarefa.
