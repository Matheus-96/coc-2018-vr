# O que isso muda no Call of Cthulhu de 2018

## O alvo, observado em 2026-12-23

Leitura estática, feita antes da primeira sessão. O que se viu com o jogo aberto está em [`../sessao-uevr.md`](../sessao-uevr.md).

| Item | Valor |
|---|---|
| Instalação | `C:\GOG Games\Call of Cthulhu`, versão GOG (id `1522289470`, build `52747483317180359`) |
| Executável | `Cya\Binaries\Win64\CallOfCthulhu.exe`, x64, 54.551.552 bytes |
| SHA-1 | `0c0173d07c6bd649d7079cf641f34450f365fada` |
| Nome interno do projeto | `Cya` |
| Engine | **Unreal Engine 4.15** (`++UE4+Release-4.15`) |
| API gráfica | Importa D3D11; D3D12 e Vulkan só com carga tardia. A que roda é D3D11 |
| Entrada | XInput 1.3 |
| Áudio | Wwise |
| Pacotes | 27 `.pak`, formato versão 3; índice do `pakchunk0` legível, sem criptografia |
| Código estéreo da engine | Presente: `emulatestereo` e `vr.InstancedStereo` aparecem no executável |
| Plugins de VR | Nenhuma DLL de OpenVR, OpenXR ou Oculus na pasta `Engine` |

## A grande diferença

Nos outros três jogos, a maior parte do esforço foi construir o que o UEVR oferece pronto: imagem no headset, estéreo, cabeça em 6DoF e interface no espaço [web]. Ele declara suporte de UE 4.8 a 5.4, e a 4.15 está dentro da faixa.

Há [um relato](https://github.com/Respuit/VRDB/issues/379) de alguém jogando este título com o UEVR 1.05, em Linux. No Windows, o teste no headset foi aprovado: ver [`../sessao-uevr.md`](../sessao-uevr.md).

| Lição dos outros mods | Vale aqui? |
|---|---|
| Método, sondas, testes, registro | **Sim, inteira** |
| Preferências e valores | **Sim**, como ponto de partida |
| Painel para cenas e menus, legendas no mundo, detecção de menu | **Sim.** Provável foco do mod |
| Direção de andar, corpo no quarto, cena que vira o corpo | **Sim**, primeiro pelas opções do UEVR |
| Interação pela mão, canhoto, braços | **Sim**, por plugin do UEVR |
| Estéreo em duas passadas, segunda passada sem avançar o tempo | Só para **diagnosticar** defeitos dos modos do UEVR |
| D3D9On12, `d3d8.dll` própria, OpenXR 32-bit | **Não.** O jogo é D3D11 e 64-bit |
| Injeção por DirectInput | **Não.** O jogo usa XInput |
| Passes próprios de luz e sombra | **Não**, em princípio |
| Armas | **Sim**, físicas e com laser. Recarga manual fica fora da 1.0 |
| Versão sem PC | **Não planejar** |

O LOTD também é Unreal e adianta algumas buscas: a câmera e os efeitos sobre ela passam pelo controlador do jogador, e a interação passa por uma busca de alvo e uma chamada de "usar". Os nomes mudaram muito da Unreal 2 para a 4.

## Primeiro teste: UEVR sem modificações

Feito em 2026-12-23. O roteiro fica como referência.

Preparação, conforme o README do UEVR [web]: .NET 6 instalado, HDR desligado, sobreposições fechadas (RivaTuner e semelhantes). Antes, copie os saves e a pasta de configuração.

Em uma sessão, no headset:

1. O jogo abre, aceita a injeção e chega ao menu?
2. **Native Stereo**: há profundidade? Algo aparece em um olho só (céu, sombra, reflexo, névoa)?
3. Se houver defeito, **Synchronized Sequential** no mesmo lugar.
4. A escala parece certa? Usar porta e mesa como referência.
5. Andar, girar a cabeça, dar um passo no quarto: o personagem anda para onde se olha?
6. Menu, inventário, documento e legenda: dá para ler?
7. Um diálogo: quem controla a câmera? Incomoda?
8. Uma investigação, com reconstrução de cena: funciona nos dois olhos?
9. Fechar pelo menu: o processo termina?

Anotar modo de renderização, resolução por olho, fps e taxa do headset, e guardar o log do UEVR.

## Como decidir depois

| Resultado | Próximo passo |
|---|---|
| Imagem boa, câmera estável | Perfil do UEVR; depois plugin para interface, conforto e mãos |
| Defeitos pontuais | Ajustar opções e variáveis da engine; plugin só para o que sobrar |
| Trava ou não dá imagem aceitável em nenhum modo | Rever a base técnica com o usuário antes de escrever código |

## O que os nomes dos arquivos mostram

Lidos do índice dos 27 `.pak` (25.266 arquivos, nenhum criptografado). Nada foi extraído, então tudo abaixo é indício, não comportamento observado.

| Assunto | Indício |
|---|---|
| Braços | Material e texturas próprios para os braços do Pierce, com relógio (`SHD_Pierce_Arms`, `Pierce_Watch_*`) |
| Primeira pessoa | Animações em `Characters/Human/Male/AnimSet/Fps`, com poses separadas de braço para isqueiro, lampião, Colt, revólver, adaga e isca |
| Objetos de mão | `Lighter`, `LampHurricane`, `Flashlight`, `Colt_1911`, `Revolver` |
| Jogador e câmera | `Character_Player_Base`, `PlayerCameraManager`, folhas `Camera_FirstPerson_Base`, `Camera_IdleDialogue`, `Camera_Interaction`, `Camera_Hideout` |
| Diálogos | Câmeras de cinema próprias (`AmericanShot`, `ItalianShot`, `MediumShot`, `CloseUp`): devem alternar ângulos [hipótese] |
| Inspeção de itens | Mapa separado, `ItemInspection`, e interface em `UI/Common/ItemInspection` |
| Portas e fechaduras | `IO_Actor_Door`, `IO_Actor_Lockpick`, `DoorKeyhole_001`, animações de destrancar com cada mão |
| Outras interações | Gavetas, cofre, globo com chave, escada, fonógrafo, rádio, telefone |
| Sequências especiais | Lutas (`Struggle`), esconderijos, fobias, mergulho, escavação, válvulas |

## Perguntas em aberto

Respondidas em [`../mapa-do-jogo.md`](../mapa-do-jogo.md): os braços fazem parte do corpo, as luzes são dinâmicas e presas ao item na mão, e não há limite de fps até 72.

- O que quebra acima de 72 fps?
