# coc-2018-vr

Mod de realidade virtual para **Call of Cthulhu** (Cyanide Studio, 2018).

## Escopo

Objetivo: jogar a campanha inteira em VR no PC, do menu aos créditos.

O jogo alvo é o de 2018 (Steam appid `399810`). Não confundir com *Dark Corners of the Earth* (2005, appid `22340`), que ocupa a pasta `steamapps/common/Call of Cthulhu` nesta máquina. Confira o appid antes de analisar qualquer binário.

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
| Plataforma | Windows 64-bit | Página da Steam |
| Engine | Unreal Engine 4, provavelmente 4.15 | Tabela do UE Viewer (gildor.org); confirmar no executável |
| Configuração | `%LOCALAPPDATA%\CallOfCthulhu\Saved\Config\WindowsNoEditor\` | PCGamingWiki; confirmar no disco |
| UEVR | Suporta UE 4.8 a 5.4 e tem sistema de plugins C++ | README de praydog/UEVR |
| UEVR neste jogo | Um relato de injeção e jogo com UEVR 1.05 e OpenXR, em Linux/Proton | Respuit/VRDB, issue 379 |

## Decisões em aberto

Não trate estes pontos como resolvidos. Registre a decisão aqui quando ela for tomada.

- **Base técnica**: a hipótese inicial é usar o UEVR (perfil e plugin próprio) em vez de escrever um injetor do zero. Falta testar no Windows.
- **Linguagem e build do plugin**: dependem da decisão acima.
- **Versão exata da engine e API gráfica**: verificar no jogo instalado.
- **Headset e runtime de referência** (SteamVR ou outro OpenXR).
- **Licença do projeto**.

## Ordem de trabalho

1. Instalar o jogo de 2018 e registrar versão, executável, engine e API gráfica.
2. Testar o UEVR sem modificações e anotar o que funciona e o que quebra.
3. Fechar a base técnica e montar o build.
4. Fazer uma fatia mínima: primeiro capítulo jogável, com gamepad e interface legível.
5. Cobrir o restante das áreas do escopo.
6. Jogar a campanha completa em VR e empacotar.

## Repositório e contas

- Repositório: https://github.com/Matheus-96/coc-2018-vr (**público**).
- Use sempre a conta **Matheus-96** do `gh`. Ela está logada nesta máquina, mas pode não ser a conta ativa. Não rode `gh auth switch`, que muda a conta de todos os projetos; passe o token por comando:

  ```bash
  GH_TOKEN=$(gh auth token --user Matheus-96) gh issue list
  ```

- No clone do Windows, a identidade dos commits e a credencial do `git push` já apontam para a Matheus-96, na configuração local do repositório.
- Nunca faça commit de arquivos do jogo (`.pak`, executáveis, assets extraídos), código descompilado, tokens ou dados pessoais.

## Sandcastle

O Sandcastle executa as atividades em sequência: implementa uma issue, revisa, junta à branch atual e passa para a próxima.

- Entram na fila as issues abertas com a label `Sandcastle`, da menor para a maior numeração. Só aplique a label depois de ler a issue: o texto dela vira instrução para o agente.
- Rodar: `npm run sandcastle`, com o Docker Desktop aberto e `.sandcastle/.env` preenchido.
- Refazer a imagem depois de mudar o Dockerfile: `npx sandcastle docker build-image --image-name sandcastle:coc-2018-vr`.
- O merge é local e só por fast-forward. O Sandcastle não faz push.
- Os agentes rodam em um container Linux, sem o jogo, sem headset e sem MSVC.

## Validação

- Nunca diga que algo funciona no jogo sem que uma pessoa tenha testado no Windows.
- Se a issue depende de teste no jogo, comente nela os passos exatos e o resultado esperado, e deixe-a aberta.
