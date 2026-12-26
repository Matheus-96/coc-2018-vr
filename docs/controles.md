# Controles

Os Touch chegam ao jogo como um gamepad, pelo UEVR. O mod acerta as letras dos botões e dá um ponteiro à mão principal. Um gamepad comum continua funcionando ao mesmo tempo [hip].

**[obs]**: visto no jogo com o [headset simulado](headset-simulado.md), em 2026-12-24. **[hip]**: suposição.

## Tabela

O que o jogo recebe de cada botão foi lido no log, com as duas mãos principais [obs]. As exceções são o Back e as três direções do direcional que não são "para cima" [hip]. As ações são as do `Input.ini` do jogo; nem todas foram usadas em jogo.

| Touch, destro | Touch, canhoto | Gamepad | Ação |
|---|---|---|---|
| A (direito) | X (esquerdo) | A | Usa, confirma |
| B (direito) | Y (esquerdo) | B | Volta, pula falas, agacha |
| X (esquerdo) | A (direito) | X | Segunda ação de um objeto |
| Y (esquerdo) | B (direito) | Y | Luz, arma |
| Gatilho direito | Gatilho esquerdo | RT | Atira. Com a arma, vale o gatilho da mão que a segura. Com o lampião, abre a chama. Nos menus, clica |
| Gatilho esquerdo | Gatilho direito | LT | Corre |
| Grip esquerdo | Grip direito | LB | Espia para a esquerda, aba anterior. Com a mão em um objeto, usa: ver [`maos.md`](maos.md). Com a mão no que está no corpo, saca: ver [`objetos.md`](objetos.md) |
| Grip direito | Grip esquerdo | RB | Espia para a direita, próxima aba. Com a mão em um objeto, usa |
| Analógico esquerdo | Analógico direito | Esquerdo | Anda, navega nos menus |
| Analógico direito | Analógico esquerdo | Direito | Gira |
| Polegar no apoio direito e analógico esquerdo | Polegar no apoio esquerdo e analógico direito | Direcional | Cima: diário. Lados: troca de luz. Baixo: utilitário |
| Menu, um toque | O mesmo | Start | Pausa |
| Menu, 0,5 a 1 s | O mesmo | Back | Arquivo da investigação |
| Menu, 1 s | O mesmo | | Recentra |
| Os dois analógicos apertados | O mesmo | | Menu do UEVR |

O botão Menu só existe no Touch esquerdo, então não se espelha. Para canhotos, use `main_hand = left` no `coc2018vr.ini`. Vale na hora.

Com `main_hand = left`, o mod liga no UEVR a troca dos controles (`VR_SwapControllerInputs`) e passa o direcional para o polegar no apoio esquerdo (`VR_DPadShiftingMethod`). Ponteiro, mãos e inspeção seguem a mão principal. As duas configurações são comparadas em `plugin/tests/gamepad_test.cpp` e, no jogo, apertando cada botão e o seu espelho: o log mostrou a mesma sequência [obs].

Ligada a troca, o UEVR também troca as fontes dos analógicos: `get_left_joystick_source()` responde pelo Touch direito, e o mesmo vale para gatilho, grip, toque e vibração de cada lado. As poses não se trocam. Sem contar com isso, o gatilho do clique, o grip e a vibração iam para a outra mão [obs para o gatilho e o grip, no código do UEVR para o resto]. O mod pede sempre por `joystick_of`, em `plugin/src/joystick.hpp`.

Os objetos que o próprio jogo põe na mão do personagem, como o isqueiro e o lampião, continuam na mão em que o jogo os coloca [hip].

## Ícones

O UEVR sozinho entrega o B do Touch como X e o X como B. O mod desfaz a troca, para o ícone do jogo ser o botão da mesma letra. Diferenças que ficam:

- Com `main_hand = left`, os botões trocam de mão e as letras deixam de bater: o ícone A é o X, o B é o Y, o X é o A e o Y é o B.
- LB e RB são os grips, LT e RT são os gatilhos.
- Enquanto a mão aponta, o jogo mostra ícones de mouse e teclado. O gatilho principal é o botão esquerdo do mouse. Usar um botão ou o analógico traz de volta os do gamepad [obs para a ida, hip para a volta].

## Ponteiro

- Funciona no menu, na pausa e no inventário. Em documentos e na inspeção a mão gira o objeto e não aponta, a não ser com `inspect_by_hand = off`: ver [`inspecao.md`](inspecao.md).
- O jogo desenha o próprio cursor onde a mão aponta [obs]. Só o jogo vê esse mouse: o do PC não se mexe.
- O analógico continua navegando. Depois dele, o ponteiro só volta com um movimento largo da mão ou com o gatilho.
- O primeiro clique depois do gamepad era perdido, porque o jogo só trocava de entrada [obs]. Agora o mod aperta antes um botão lateral do mouse, que o jogo não usa, e só então clica [hip].
- Na tela de carga, que espera um botão, o gatilho principal vale como A [hip].

O cálculo está em `plugin/src/pointer.*` e `gamepad.*`, com testes sem o jogo. `mouse.*` e `controls.*` falam com o jogo.
