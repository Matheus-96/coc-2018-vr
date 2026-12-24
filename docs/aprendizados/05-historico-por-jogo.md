# Histórico por jogo

Estado registrado nas fontes em 2026-12-23.

## DCoTE: Dark Corners of the Earth

**Estado:** jogável e publicado (v0.8.1). Roda no PC e sozinho no Quest 2.

**Como funciona:** plugin `.asi`, duas passadas por quadro, D3D9On12 até o OpenXR do Virtual Desktop.

**Aprovado no headset:** estéreo, cabeça, controles, painel, braços, segunda mão, canhoto, interação pela mão, roda de armas, legendas no mundo, lanterna com sombras. O golpe por gesto só foi aprovado no Quest sem PC.

**Sem solução registrada:** avisos e dicas na borda da vista; processo que às vezes não fecha; mãos paradas durante a recarga.

**Lição principal:** o que parecia detalhe, como detectar menu e exibir legenda, custou mais que o estéreo.

## SH: Sherlock Holmes, The Awakened

**Estado:** 1ª pessoa em VR funcional e publicada (v0.1.0).

**Como funciona:** mesma base do DCoTE, com a cópia de imagem fora da thread do jogo.

**Aprovado no headset:** estéreo a 72 fps, andar para onde se olha, interação pela proximidade, só braços com cotovelo calculado, corpo que segue a cabeça, legenda no mundo e ícone sobre o item.

**Sem confirmação registrada:** ponteiro dos menus após o filtro de tremor; lanterna, por falta de save; espelhos, água e reflexos.

**Lição principal:** reaproveitar método acelera muito. Sessões curtas com o Frida substituíram horas de análise estática. É o jogo mais parecido com o nosso alvo: investigação, diálogos e objetos.

## LOTD: Land of the Dead

**Estado:** ainda em sondas, sem versão 1.0. A especificação está em andamento.

**Como funciona:** `d3d8.dll` própria, derivada do d3d8to9, com D3D9On12.

**Aprovado no headset:** estéreo, escala de 60 unidades por metro, braços do jogo a 50%, laser, arma como objeto físico (segurar, trocar de mão, cair, pegar do chão), armas brancas e golpe por movimento.

**Aberto:** resolução acima de 1280x960 por olho; 120 Hz; altura do chão; granada e molotov; compatibilidade com saves; reação às quedas e tremores de câmera. Os últimos ajustes do golpe esperam reteste.

**Lição principal:** um simulador de headset com roteiro evita muitas sessões, e um documento por sonda, com resultado e limites, facilita retomar o trabalho.
