# Mapa do jogo

Que objetos da Unreal o mod vai usar, e como chegar a cada um. Só nomes: nada aqui é código do jogo.

Visto em 2026-12-24, na versão GOG, com o jogo aberto em segundo plano, UEVR 1.05 e o [headset simulado](headset-simulado.md). Os trechos foram a caverna do sonho (`M01_S05`), o porto (`M02_S08`), o hospital (`M04_S09`) e a galeria (`M06_S13`).

- **[obs]**: visto no jogo, pela ferramenta abaixo ou nas capturas.
- **[hip]**: deduzido de nomes ou de um caso parecido. Confirme antes de usar.

## A ferramenta

O plugin lista classes, propriedades e funções do jogo. **Vem desligada**: só funciona com a variável de ambiente `COC2018VR_EXPLORE`, que o `game.ps1` define com `-Explore`:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\game.ps1 -Script runner\scripts\new-game.txt -Explore runner\scripts\explore-requests.txt
```

A resposta sai em `explore.txt`, na pasta do resultado, dentro de `out\`. Cada linha do pedido é `<segundos> <verbo> <assunto> [filtro]`, no relógio do roteiro. `#` começa um comentário.

| Verbo | O que lista |
|---|---|
| `classes Cya*Player*` | Classes carregadas com esse nome, e de quem herdam |
| `class CyaInventory [filtro]` | Propriedades e funções da classe e das que ela herda |
| `objects CyaInteraction [filtro]` | Objetos vivos da classe |
| `values pawn [filtro]` | Valores das propriedades |
| `components pawn *Mesh*` | Componentes do ator: a quem estão presos, visibilidade, malha, intensidade da luz |
| `cvars r.*Blur*` | Variáveis do console da Unreal e seus valores |
| `view` | De onde a imagem de cada olho foi feita, depois do UEVR e do plugin |
| `call pawn IsInHideout [argumentos]` | Chama a função e mostra o que ela devolve |
| `bones pawn.CharacterMesh0 [filtro]` | Ossos da malha, com o pai e a pose, e em que listas do componente a pose está |
| `goto @IO_Paper 80 45` | Leva o personagem a 80 cm do objeto, do lado de quem o olha na direção 45°. `front` no lugar do ângulo usa a frente do objeto, que nem sempre é a certa. A visão nem sempre vira junto [obs] |
| `set @IO_Paper bHidden on` | Muda uma propriedade: número, `on` ou `off` |
| `touch @IO_Paper left 0` | Põe a mão do headset simulado no objeto, ou a tantos centímetros dele, na linha dos olhos, apontada para ele. Vale até o roteiro mover a mão |
| `run <comando>` | Comando do console da Unreal |
| `config turn = snap` | Acrescenta a linha ao `coc2018vr.ini` do perfil, que o plugin relê em cerca de 1 s. Serve para testar várias opções na mesma execução |

- O assunto é `pawn`, `controller`, `engine`, uma classe (o primeiro objeto vivo dela) ou `Classe[2]`. Dá para seguir propriedades e funções sem argumento: `pawn.GetInventory().Items[0]`.
- `@Nome` é um ator pelo nome dele, como `@IO_Actor_Door_Bar`.
- `%Dono/Nome` é qualquer objeto, pelo nome dele e de quem o contém, com `*`: `%PP_Sanity_C_*/MaterialInstanceDynamic*`. O número em `Classe[2]` muda enquanto o jogo cria objetos.
- O filtro aceita `*` e ignora maiúsculas.
- Um erro no arquivo impede todos os pedidos, e a resposta diz a linha.
- Um argumento de `call` que seja uma estrutura pode ser `zero`, ou `x,y,z` para `Vector` e `Rotator`. Um que seja enumeração vai pelo número: `call Classe SetVisibility 2`.
- Um parâmetro por referência é tratado como resposta e fica de fora dos argumentos. Para dar um valor a ele, comece com `&`: `call pawn IsVisibleFromLocation &10,20,160 true true 0 false 0 null false`.
- `call` e `run` mudam o jogo. Use só em teste, com os saves protegidos pelo `game.ps1`.
- Só aparece o que está carregado. Uma classe de outro capítulo não existe para a ferramenta.

## Jogador

| Item | Nome | Como achar | |
|---|---|---|---|
| Personagem | `Character_Player_Base_C`, de `CyaPlayerCharacter` < `CyaCharacter` | `get_local_pawn(0)` do UEVR | [obs] |
| Outro personagem | `Character_Player_Nurse_C`, no hospital | O mesmo caminho | [obs] |
| Outros | `Character_Player_Artist`, `Character_Player_Thief` | Só o nome nos pacotes | [hip] |
| Controlador | `PlayerController_C`, de `CyaPlayerController` | `get_player_controller(0)` | [obs] |
| Inventário | `Inventory_Player_C`, de `CyaInventory` | Função `GetInventory()` do personagem | [obs] |

- **Compare com `CyaPlayerCharacter`, nunca com `Character_Player_Base_C`.** O jogador troca de personagem.
- **Pergunte de novo a cada carga.** Objetos da carga anterior continuam vivos por um tempo, e "o primeiro da classe" pode ser um deles. Parta sempre do personagem ou do controlador.
- A propriedade `Inventory` do personagem é nula. Só a função serve.
- O controlador tem uma função para cada ação: `Request_Lights`, `Request_Item(classe)`, `Request_Crouch`, `Request_Run`, `Request_Fire`, `Request_Aim`, `Request_Skip`, `Request_Pause`, `Request_InvestigationFile`. Vistas funcionando: `Request_Lights`, `Request_Item` e `Request_InvestigationFile`. `Request_Diary` não fez nada no porto.
- O personagem diz o que está preso: `IsMoveLocked()`, `IsLookLocked()`, `IsInputLocked()`.

## Corpo e braços

| Item | Nome | Como achar | |
|---|---|---|---|
| Corpo visível, com os braços | `FirstPersonMesh` (`SkeletalMeshComponent`) | Componente do personagem, preso a `BodyAwareness`; também em `BodyAwarenessMeshes[0]` | [obs] |
| Corpo escondido | `CharacterMesh0` (`Character.Mesh`) | `bVisible=false` em jogo | [obs] |
| Encaixe da mão esquerda | `Bip001-PropL` | Em `FirstPersonMesh` | [obs] |
| Encaixe da mão direita | `Bip001-PropR` | Em `FirstPersonMesh` | [obs] |

- **Os braços não são uma malha separada.** Fazem parte do corpo, com um material próprio para as mãos.
- A malha muda com a roupa: `SKM_private` no sonho (156 ossos), `SKM_private_coat` no porto e na galeria. Não guarde o nome dela.
- A referência do corpo à câmera é o osso `Dummy_Camera`.
- `FirstPersonMesh` não tem pose própria: copia a de `CharacterMesh0`, por `MasterPoseComponent` [obs].
- O mod escreve a pose dos braços e das mãos. Ver [`bracos.md`](bracos.md) e [`maos.md`](maos.md).

## Câmera

| Item | Nome | Como achar | |
|---|---|---|---|
| Gerente | `PlayerCameraManager_C`, de `CyaPlayerCameraManager` | `PlayerCameraManager` do controlador | [obs] |
| Componente de câmera | **Não existe** no personagem | | [obs] |
| Folha em uso | Uma `CyaCameraSheet`: osso, deslocamento, FOV e limites de giro | `TargetCamera` do gerente | [obs] |
| De quem é a vista | `ViewTarget.Target` | Do gerente | [obs] |
| Tremores | `CameraModifier_CameraShake` | Modificador do gerente, em `CachedCameraShakeMod` | [obs] |
| Balanço ao andar | O osso `Dummy_Camera`, que segue a animação | Diferença entre a câmera e o personagem. Medidas em [`perfil.md`](perfil.md) | [obs] |

O gerente calcula a vista a partir da folha, do osso e do personagem. Quem quiser mudar a câmera mexe no resultado dele, não em um componente.

| Folha | Quando | FOV |
|---|---|---|
| `Camera_Idle_C`, `Camera_Walk_C` | Em jogo | 80 |
| `Camera_Hideout_C` | Dentro de um esconderijo | 85 |
| `Camera_MediumShot_C` | Diálogo no hospital | não anotado |

## Item na mão

`GetInventory()` tem `Slots`: **0 é a mão esquerda, 1 é a direita** [obs]. Cada um traz a ficha (`ID`), o ator (`Item`) e se está escondido (`Hidden`). Vazio, os dois primeiros são nulos. `Slots` é um vetor fixo dentro do inventário, não um `TArray`. `Request_Item` alterna entre sacar e guardar, e o combustível é `Energy`, na ficha: até 420, gasta 1 por segundo só com a luz sacada [obs]. Ver [`objetos.md`](objetos.md).

| Item | Ficha | Ator | Mão | |
|---|---|---|---|---|
| Lampião | `ItemSheet_Lamp_C`, `ItemSheet_Lamp_Infinite_C` | `Item_Lamp_C` | Esquerda | [obs] |
| Isqueiro | `ItemSheet_Lighter_C` | `Item_Lighter_C` | Esquerda | [obs] |
| Colt | `WeaponSheet_Colt_C` | `Item_Colt_C`, de `CyaItem_Gun` | Direita | [obs] |
| Lampião de outro tipo | `ItemSheet_LampHuman_C` | `Item_LampHuman_C` | Esquerda | [hip] |
| Lanterna | `ItemSheet_Torchlight_C` | `Item_Torchlight_C` | Esquerda | [obs], em `M12_S15_P` |
| Gancho, adaga, remédio | | `Item_Hook_C`, `Item_Dagger_Base_C`, `Item_Pills_C` | | [hip] |

- Todos os atores são `CyaItem`. A raiz fica presa ao encaixe da mão em `FirstPersonMesh`, e `CurrentState` vai de `Hidden` a `Equipped`.
- As duas mãos podem estar ocupadas ao mesmo tempo, como lampião e Colt.
- Para testar sem achar o item: `call pawn AddItem ItemSheet_Lighter_C 1 true` e `call controller Request_Item ItemSheet_Lighter_C`.

## Luzes

São luzes dinâmicas, componentes do ator do item. Seguem a mão com ele, não o personagem [obs]. As duas são `CyaItem_Light`.

| Luz | Componentes | Presos a |
|---|---|---|
| Lampião | `PointLight` (0,5) e `SpotLight` (10) | `PointLight` no encaixe `FX` da malha, `SpotLight` no `PointLight` |
| Isqueiro | `PointLight` (0,5) e `SpotLight` (1) | `PointLight` na malha da chama, `SpotLight` na malha do isqueiro |
| Personagem | `CloseRangeLight`, um `PointLight` (10) | Ao próprio personagem, com ou sem item |

A **lanterna** se chama `Torchlight` nos pacotes. A classe só estava carregada no `M12_S15_P`, onde a ferramenta conseguiu pô-la no inventário: ilumina à frente e usa `ItemSheet_Battery` [obs]. Nada garante que o jogo a entregue ao jogador [hip].

## Objeto interagível

`InteractionManager` do controlador (`CyaInteractionManager`) faz a busca [obs]:

| Propriedade | Conteúdo |
|---|---|
| `Focus[0]` | A interação em foco (`CyaInteraction`), que o botão A usa. Lista vazia sem alvo |
| `Interactions` | As que estão ao alcance |
| `Progressing` | As que pedem segurar o botão [hip] |

- Cada `CyaInteraction` tem seus limites: `InteractRadius` (100), `VisibleDistance` (200), `NearDistance` (300), `InteractHalfAngle` (75). `InteractionConeHalfAngle` (45) é quanto o olhar pode se afastar dela. Distâncias em cm, da câmera [obs]. Variam: a gaveta tem raio 120, e uma pessoa, 150.
- Uma `CyaInteraction` é um ator, no ponto de uso. `GetAttachParentActor` dá o objeto dela, e `Interaction` diz a ação: 0 é o botão A, 1 é o X [obs para o A, hip para o X].
- Nada no gerente é função: para usar algo por fora, escreve-se em `Focus` e aperta-se o botão [obs].
- Os objetos são `CyaIO_Actor_Base`: portas, esconderijos, escadas, cofres e itens (`IO_Item_Simple_C`).
- O objeto em uso fica em `InteractiveObjectComponent.InteractiveObject` do personagem: a porta durante a animação de abrir, o esconderijo enquanto se está nele. Fora disso é nulo. **É o único sinal de uma porta**: `IsInputLocked()` fica falso enquanto ela abre [obs].
- A grade do começo da caverna é uma porta comum, `IO_Actor_Door_C`, e serve para testar uma sem trocar de mapa [obs].

## Textos sobre a tela

| Item | Nome | |
|---|---|---|
| Legenda de fala | `Subtitle_C`: texto em `Subtitle-formater.FinalText`, desenhado no `Container` do formatador e em `Subtitle-text.SubTitle` | [obs] |
| Legenda de vídeo | `Cinematic_C`: `Subtitle-formater` e `SubTitle` | [obs] |
| Mira | `PlayerHud_C.Center`. `SetCursorVisibility true` a mostra | [obs] |
| Ícone de interação | `CyaInteraction.UI`, com `Interaction-icon`, `Interaction-input` e `Interaction-image` | [obs] |
| Avisos | `Notifications_C`, um widget por tipo. `Notification-objective_C` tem os estados `Hidden`, `Main`, `MainSuccess` e `Secondary` | [obs] |

- Mudar a cor de um `UserWidget` (`SetColorAndOpacity`) não o esconde. `SetVisibility` de um filho esconde [obs].
- Para provocar avisos: `call pawn AddItem M02S08_HawkinsDocument_C 1 true` (item e pista), `call PlayerHud_C UpdateSanity true` (sanidade) e `call Notification-objective_C[1] GotoState Main true` (objetivo, com texto de exemplo) [obs].
- O texto vem no idioma do jogo, que o argumento `-culture=pt-BR` muda. Ver [`legendas.md`](legendas.md).
- O `M02_S08` abre com um vídeo sem legenda e uma conversa com Fitzroy, depois o porto livre. O vídeo de abertura do `M01_S05` tem legenda [obs].

## Em que estado o jogo está

O jogo mantém uma pilha de estados: `StateManager` da `GameInstance` (`CyaStateGame`), propriedade `StateStack`. O último da lista é o que está por cima.

| Situação | Como reconhecer | |
|---|---|---|
| Título | `CyaStatePreGame`, `CyaStatePressStart` | [obs] |
| Menu principal | `CyaStatePreGame`, `CyaStateMainMenu` | [obs] |
| Lugares para salvar | `CyaStatePreGame`, `CyaStateMainMenu`, `CyaStateNewGame`. Ao carregar, `CyaStateLoad` [hip] | [obs] |
| Carga | Só `CyaStateLoading`. O tick da engine para por segundos | [obs] |
| Jogo livre | Só `CyaStateInGame`, e `IsInputLocked()` falso | [obs] |
| Pausa | `CyaStatePause` por cima | [obs] |
| Inventário | `CyaStateDB`, `CyaStateDB_Inventory`, `CyaStateDB_Inventory_Base` | [obs] |
| Diário e investigação | `CyaStateDB`, `CyaStateDB_Case`, `CyaStateDB_Case_Diary` | [obs] |
| Inspeção | `CyaStateInspect_Default` por cima | [obs] |
| Documento | O mesmo `CyaStateInspect_Default` | [obs] |
| Diálogo | `CyaStateDialogue`, mais `CyaStateDialogueChoice` quando há escolha | [obs] |
| Cena em vídeo | `CyaStateCinematic`, com um ator `CyaCinematic` | [obs] |
| Cena em 3D | `CyaStateCutscene`, e `ViewTarget.Target` é um `CameraActor` | [obs] |
| Esconderijo | A pilha não muda. `IsInHideout()` verdadeiro | [obs] |
| Sequência especial com um inimigo | A pilha não muda. `AnimSyncComponent.Playing` não nulo | [obs] |
| Sequência especial sozinho | A pilha não muda e `Playing` é nulo. Só `IsInputLocked()` verdadeiro denuncia | [obs] |

Detalhes que mudam a implementação:

- **Menu**: a base é `CyaStatePreGame`, ou há por cima de `CyaStateInGame` algo que não é cena nem diálogo. Os estados não vistos precisam de conferência.
- **Documento e inspeção são o mesmo estado.** A ficha em `ItemSheetClass` diz qual item é. O `Type` não separa os dois: um dossiê e um quadro são `Clue` (0), e as pastas de casos são `Bonus` (3) [obs]. O mod decide pelo nome da ficha, ver [`painel.md`](painel.md). `bFromInventory` diz se foi aberto pelo inventário.
- **O item inspecionado não está na cena.** Um `CyaItemInspector` o filma com `SceneCapture2D`, e a tela mostra a imagem plana. O jogo refaz o ator a cada quadro a partir de `CyaItemInspector.Items` (`Offset`, `Radius`, `Rotation`, `Move`, `Zoom`): para girar o objeto, muda-se `Rotation`. Ver [`inspecao.md`](inspecao.md) [obs].
- **Diálogo**: `ViewTarget.Target` continua sendo o personagem e o que muda é a folha da câmera. `ActiveDialogue`, no personagem, diz qual é a conversa, e fica nulo fora dela.
- **Cena em 3D**: o melhor sinal é `ViewTarget.Target` não ser o personagem. Um diálogo pode correr junto.
- **Esconderijo**: `HidingComponent.HideoutInteractiveObject` diz qual é. Andar fica preso, olhar não. A ação de sair está em `FooterInteractions`, e não em `Interactions`. A cada saída o jogo cria outra ação de entrar, com outro número no nome [obs]. Ver [`furtividade.md`](furtividade.md).
- **Sequência especial**: o sinal comum às duas é só `CyaStateInGame` na pilha com `IsInputLocked()` verdadeiro. No esconderijo ele é falso. Se vale para as outras sequências, e se fica verdadeiro em animações curtas, como abrir uma porta, falta ver [hip].
- **Entre o vídeo inicial e a sequência** que vem depois, o estado parece jogo livre por mais de 0,15 s [obs]. O que se fizer com o personagem ali, o jogo desfaz.
- **Sozinho**: vista no despertar do personagem, logo depois do vídeo inicial, em que a câmera sai do chão. Andar, olhar e botões ficam presos, `ViewTarget.Target` continua sendo o personagem e a folha é `Camera_Idle_C`, como em jogo livre. A câmera se move com a animação.
- **Com um inimigo**: `Playing` é um `CyaSynchroAnim`, como `SA_FPS_Struggle_DS_C`. Só começou quando chamada pelo inimigo, não pelo jogador. Andar, olhar e botões ficam presos, e o jogo inclina e gira muito a câmera (chegou a 86° para baixo com 116° de rolagem). É o caso que mais pede cuidado com conforto. A luta foi provocada pela ferramenta, chamando a função do inimigo.
- A pilha tem estados que não foram vistos: `CyaStateGameOver`, `CyaStateSafe`, `CyaStateGlobe`, `CyaStatePhonograph`, `CyaStateBoat`, `CyaStateTutorial`, `CyaStatePopup`.

## API gráfica, fps e saves

- **D3D11** [obs]: o UEVR pede ao headset `XR_KHR_D3D11_enable` e cria a sessão com ele.
- **Sem limite de fps que atrapalhe** [obs]: `FrameRateLimit` é 0 e `bUseFixedFrameRate` é falso. A engine suaviza entre 22 e 200 (`bSmoothFrameRate`). VSync ligado. Com o headset simulado a 72 Hz, o intervalo entre quadros ficou em 13,9 ms na mediana, que é a taxa dele. Acima de 72 Hz não foi testado, e o que quebraria, também não.
- **Saves** [obs]: `%LOCALAPPDATA%\CallOfCthulhu\Saved\SaveGames`. Um `SaveSlot_0N.sav` por lugar, e as opções em `Configuration.sav`.

## Botões vistos

Com o mapeamento padrão do UEVR, **antes de o mod trocar B e X** [obs]. Os de hoje estão em [`controles.md`](controles.md):

- O B do jogo, que volta e pula falas, é o **X** do Touch esquerdo. O B do direito não volta.
- O mesmo X agacha e levanta. `Request_Crouch`, chamado pela ferramenta, não fez nada. O que funciona é `SetDesiredCrouch`, do `CharacterMovement` [obs].
- O botão de menu do esquerdo abre a pausa. O grip direito troca a aba do inventário.
- Escolher no diálogo: segurar o analógico esquerdo na direção da opção e segurar A por cerca de 1 s.

## Para chegar a um trecho

`call CyaLevelLoader LoadMap M06_S13_P` carrega outro capítulo. Funcionou com o jogador andando pela caverna. De lá também funcionou `Retake_M03_S03_P`, os túneis, sem vídeo e já livre para andar [obs]. De dentro de um diálogo, o pedido derrubou o jogo [obs]. Ele também caiu em quatro outras situações [obs]: a partir do menu principal, a partir do porto com o vídeo de abertura na tela, ao apertar A 36 a 42 s depois de carregar o hospital, e ao segurar o B do jogo para pular o vídeo da mansão, 32 s depois de pedir o mapa. A primeira e a terceira se repetem com o plugin de antes do perfil, na mesma instrução do jogo. A quarta se repete com o plugin de antes do corpo; pular um vídeo em uma partida normal não foi testado. **O vídeo da mansão também derruba o jogo quando termina sozinho**, 60 s depois do pedido, com e sem o código do corpo [obs]: por este caminho não se chega a andar na mansão. Pedido a partir dos túneis de `M03_S03`, o mesmo mapa chegou à galeria com o jogador livre, e daí saiu o save de teste `M06_S13_galeria` [obs]. O vídeo de um jogo novo termina bem. Para pular a abertura, aperte A só 24 e 30 s depois do pedido. Pedido a partir da galeria, `M12_S15_P` chegou ao jogador livre, com inimigos e um aliado por perto; ver os roteiros de tiro em [`testes-no-jogo.md`](testes-no-jogo.md) [obs]. Um nome que não existe devolve `false`: o porto é `Retake_M02_S08_P` [obs]. `call controller.CheatManager BugItGo x y z inclinação giro rolagem` move o personagem, e não faz nada se o lugar estiver ocupado. Trocar de personagem por `SwitchToCharacter` acessou memória inválida: não use.

## Reconstrução de cena

Vista na mansão, com o save de teste `M03_S02`, em 2026-12-25. É a cena do incêndio.

- **Aviso**: perto de `CyaReconstitution_Firescene_Enter`, a folha `PP_Reconstitution_C` põe um anel de luz nas bordas, e o jogo mostra o tutorial [obs].
- **Entrar**: os dois gatilhos, segurados por cerca de 3 s. `State` de `Reconstitution_Enter_C` passa por 2 e 3 e volta a 0. A vista fica toda branca por um instante [obs]. O personagem vai para uma cópia da sala, abaixo do mapa, em Z ≈ -1957 [obs].
- **Estado**: `IsOnRecon`, em `BP_ReconstitutionMasterFireScene`, é `true` lá dentro [obs].
- **Pistas**: seis, usadas com a mão e o grip. Cada uma tem sua fala, com legenda [obs]. Depois da sexta, o anel e o tutorial de saída aparecem.
- **Sair**: os dois gatilhos de novo. Vêm um vídeo no painel (`CyaStateCinematic`) e um diálogo com o policial Bradley, que ganha opções com as pistas [obs].
- **Diálogo**: primeiro três opções. Escolhida a primeira, aparecem outras seis, tiradas das pistas. Todas aparecem no painel, iguais nos dois olhos [obs]. A roda é a do jogo, sem fundo: uma palavra sobre o lampião aceso ficou difícil de ler na resolução do simulador [obs]. A sem o analógico não escolhe nada [obs].
- **Dois olhos**: a luz das bordas é quase a mesma nos dois. A névoa fixa muda de lugar entre eles tanto quanto o cenário, como um objeto da sala [obs]. O material `SHD_PP_Recon` também destaca as pistas [obs], então não dá para desligá-lo.

O roteiro `reconstruction.txt` refaz a entrada, as pistas e a saída. Ver [`testes-no-jogo.md`](testes-no-jogo.md).

## Medo e sanidade

Os efeitos foram vistos de dois jeitos: provocados um a um pela ferramenta de exploração, na mansão, e pelo código do jogo, nos túneis. Ninguém chegou a um deles andando [obs].

- **Medo**: a folha `PP_Sanity_C`, em `Entries` do `PostProcessManager` da câmera. `call PostProcessManager_C AddPostProcess pawn PP_Sanity_C` a põe, e `RemovePostProcess` a tira [obs]. No jogo, quem a põe é `PhobiaEffect_Sanity_C`, que escreve os valores a cada quadro [hip].
- **Quem dispara o medo**: entrar em um `CyaAnxietyVolume` ou perto de um `CyaAnxietyActor`, ou se esconder em um móvel [hip]. `PhobiaSheetClass` diz qual fobia é [obs]. A tanatofobia o personagem tem desde o início, e foi ela que veio de `CyaAnxietyVolume_GutsPit` [obs]. Nasce um `PhobiaEffect_<fobia>_C`, `Anxiety` vai a 100 e a folha aparece [obs]. Que os esconderijos dão claustrofobia só se leu nos nomes dos arquivos [hip].
- **Onde há**: a mansão do capítulo 3 não tem volumes nem esconderijos. Os túneis têm `CyaAnxietyVolume_GutsPit` e `CyaAnxietyVolume_1`, este de claustrofobia [obs].
- **Como disparar sem ir até lá**: `call @CyaAnxietyVolume_1 BeginOverlapActor null pawn`, e `EndOverlapActor` para acabar. A claustrofobia pede antes `call pawn.GetSanityManager() AddPhobiaSheetClass Phobia_Claustrophobia_C` [obs]. Levar o personagem até o volume não serve: ele cai no vazio [obs], talvez porque essa parte do mapa ainda não foi carregada [hip]. Mover o volume não funciona [obs].
- **`FADE` e `PANIC`**, nos dois materiais da folha: o primeiro escurece e esverdeia. O segundo põe fumaça nas bordas e, em 1, deixa a vista toda preta [obs].
- **Fobias**: `Claustrophobia`, `Scotophobia` e `Thanatophobia`, em `MPC_Psychosis`. Valem para o mapa todo e continuam depois que a folha sai [obs]. A primeira entorta e escurece a imagem, diferente em cada olho; a segunda tira a cor [obs].
- **Perda de sanidade máxima**: `call pawn.GetSanityManager() ChangeSanityMax -500 Feedback_MaxSanityChange_C`. Cria `BP_SanMax_C`, com um clarão (`PP_Ef`) e uma distorção (`PP_Mat`) de cerca de 1 s [obs].
- Não vistos: `BP_Dizzy_C`, `MPC_LowSan` e os efeitos do Leviatã e do Shambler [hip].

O que o mod faz com eles está em [`perfil.md`](perfil.md).

## O que não foi alcançado

- Revólver, adaga, gancho e `ItemSheet_LampHuman_C` na mão. `Item_Revolver` existe nos pacotes, sem ficha de arma [obs].
- Sequências especiais além de uma luta e da grade do início: fobias, mergulho, escavação e válvulas.
- Uma luta começada pelo próprio jogo, e a que acontece dentro de um esconderijo.
- Cofre, globo, fonógrafo, escada e gazua.
- `Character_Player_Artist` e `Character_Player_Thief`.
- Fim de jogo e créditos.
- fps acima de 72.
