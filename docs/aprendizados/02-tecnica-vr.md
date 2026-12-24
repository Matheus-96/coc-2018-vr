# Lições técnicas de VR

O "Aqui" de cada seção diz o que muda com Unreal 4 e UEVR. Detalhes em [04](04-aplicacao-no-jogo-de-2018.md).

## Imagem no headset

- A thread do jogo não pode esperar o headset. Separar a cópia do envio baixou o custo de 15–27 ms para menos de 1 ms por quadro. As duas medições foram a taxas diferentes, então a causa exata não ficou provada (SH).
- Imagem cinza costuma ser gama aplicada em dobro ou na hora errada (DCoTE, LOTD).
- A taxa segue o ajuste do Virtual Desktop. O pedido feito pelo mod, sozinho, não mudou a taxa.
- **Resolução pode quebrar só no headset**: no LOTD, acima de 1280x960 por olho a imagem se partia, sem erro no log e com a janela do PC perfeita. Causa não encontrada. Teste resoluções cedo, no headset.
- Trate o encerramento desde o início: no DCoTE o processo às vezes ficava preso ao fechar.

**Aqui:** o UEVR cuida dessa parte [web].

## Estéreo

- Desenhar a cena duas vezes no mesmo quadro funcionou nos três jogos. Alternar um olho por quadro foi descartado: metade da taxa e enjoo.
- A segunda passada não pode avançar o tempo do jogo: animação, partículas e balanço da arma.
- Defeito em um olho só: compare o estado do primeiro desenho entre as passadas. Céu, sombra e reflexo foram os casos vistos.
- O recorte de objetos fora da tela precisa cobrir os dois olhos, ou coisas somem nas bordas.
- Desfoque de movimento, profundidade de campo e granulado: desligar.
- **A escala se acerta no headset, não na conta.** No LOTD a altura do personagem sugeria 78 unidades por metro; a aprovada foi 60.
- Com a escala aprovada, a altura do chão pode não bater com o chão real, e a mão não alcança o que caiu. Meça as duas alturas (LOTD, em aberto).

**Aqui:** Native Stereo usa o estéreo da própria Unreal; Synchronized Sequential é a reserva e causa fantasma com TAA [web].

## Câmera e corpo

- Olhar, mirar e andar costumam ser a mesma rotação. Separar cabeça, mão e corpo é o centro do trabalho.
- Girar só a câmera faz o personagem andar na diagonal. A correção mais limpa girou o passo, sem tocar no corpo (SH).
- Girar corpo **e** câmera pelo mesmo ângulo soma o giro duas vezes.
- Andar no quarto exige levar o corpo junto. Sem isso, colisão e interação ficam no lugar antigo e os braços esticam.
- Tronco com zona morta de 30° ficou natural (SH).
- Abrir menu ou cena move só o painel. Se mudar a referência da cabeça, o mundo gira ao fechar.
- Cena em que o jogo vira o corpo: zere o giro da cabeça enquanto ela durar, ou a pessoa olha para o lado errado (DCoTE).
- Ações escondidas também usam a direção do corpo. No DCoTE, usar item do inventário falhava com o jogador virado fisicamente.
- Meça o balanço antes de filtrar: no DCoTE era de 1 a 2 cm e não incomodou.

## Menus, cenas e textos

- Menus, inventário, documentos, vídeos e diálogos com câmera própria vão para um **painel curvo**. Foi aprovado no DCoTE e no SH.
- **Interface no centro da tela não fica no centro da vista.** O campo de visão de cada olho é assimétrico; a mesma posição nos dois dá cerca de 8,6° de divergência e parece desfocada (SH). Desenhe-a como um plano à frente da cabeça.
- Elemento de tela cheia, como escurecimento, não pode ir para esse plano: vira um retângulo no meio da vista.
- **Legendas**: na borda da tela são ilegíveis. O que funcionou foi ler o texto do jogo e redesenhá-lo solto no mundo.
- Ícone de ação fica sobre o objeto, não no centro.
- **Detectar menu é a armadilha mais cara.** O sinal pisca um ou dois quadros durante o jogo e gera toque duplo. Solução: só trocar de modo após 0,15 s estável e manter o destino de cada botão até soltar.
- Ponteiro apontado pelo controle treme. O filtro "1 euro" foi a correção aplicada no SH; falta registro de aprovação.
- Carregamento pode parar o jogo por segundos. O headset precisa continuar recebendo imagem.

**Aqui:** o UEVR projeta a interface no espaço [web]. Falta ver se legendas e ícones ficam bons.

## Controles

- Ligue botões às **ações** do jogo, não a teclas fixas.
- Um toque curto não pode se perder entre o headset e o jogo: conte apertos.
- Recentrar tem de estar no controle. Tecla do PC é inútil com o headset no rosto.
- Se o mod precisa da janela em foco, perder o foco solta tudo.
- Reserve atalhos cedo: o grip acumulou funções e entrou em conflito com pegar objetos (DCoTE).

**Aqui:** o jogo importa XInput. Começar com gamepad é o caminho mais curto.

## Mãos, braços e interação

- **A proximidade da mão escolhe o objeto e o grip confirma.** Aprovado no DCoTE e no SH.
- O ponto de interação pode não estar na maçaneta. No DCoTE ficava 31 cm à frente da porta. Meça e dê folga.
- Porta que segue a mão funcionou, mas foi rejeitada. Ficou abrir com o grip ou andando contra ela.
- Braços do próprio jogo com cotovelo calculado funcionaram nos três. Escreva os ossos depois da animação e antes do desenho, com a mesma pose para os dois olhos.
- O antebraço precisa acompanhar o giro do pulso (80% no LOTD), ou o punho torce.
- **Se algo some conforme o olhar, suspeite do recorte.** Encolher a pélvis para esconder o corpo zerou o volume de recorte, e os braços sumiam (SH).
- A malha dos braços pode acabar no cotovelo. Confira antes de prometer braço inteiro.
- Segunda mão na arma: prenda por proximidade e solte com folga maior. Sem isso ela fica prendendo e soltando.
- Canhoto por espelhamento funciona. Trate-o desde o início, porque atinge gatilhos, botões e mão livre.

## Armas e golpes

- O tiro pode ter origem e direção em lugares separados. Corrija os dois.
- Laser do cano até o ponto de impacto agradou mais que a mira central.
- Golpe por movimento funciona com velocidade mínima, um acerto por alvo em cada golpe e intervalo entre acertos.
- Chamar o dano direto pula efeitos do caminho normal, como o ruído que alerta inimigos.

## Luz

- Lanterna na mão agradou bastante no DCoTE, mas exigiu vários passes próprios de luz e sombra.

**Aqui:** a Unreal 4 já tem luz dinâmica. Prender a luz do jogo à mão deve bastar [hipótese].

## Desempenho

- Meça tempo por passada antes de cortar qualidade.
- Em D3D9 e D3D8 o gargalo foi a CPU, pelo número de desenhos. Em Unreal 4 pode ser a GPU [hipótese].
- Limite o jogo a uma taxa que combine com o headset: 60 com 120 Hz, ou 72 com 72 Hz.

## Versão sem PC

O DCoTE roda sozinho no Quest 2, por um fork do Winlator, a cerca de 36 fps. Era um jogo de 2005, 32-bit e D3D9. Um jogo Unreal 4 de 64-bit, que pede GTX 660 no PC, é outro patamar: **não planejar isso aqui** sem medir antes o jogo original em 2D no headset.
