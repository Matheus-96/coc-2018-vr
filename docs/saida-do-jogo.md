# Saída do jogo com o UEVR

Com o UEVR ativo, sair pelo menu dava erro de memória e o processo ficava preso por cerca de um minuto. O plugin corrige isso.

## Medições

2026-12-24, no jogo, na área oculta e com o headset simulado, saindo pelo menu principal. As três primeiras linhas usaram `runner/scripts/quit.txt`. O tempo vai do último A até o processo acabar.

| Situação | Saídas | Tempo | Relatório de erro novo |
|---|---|---|---|
| Sem o UEVR, pelo teclado | 1 | 2,3 s | Não |
| UEVR sem o nosso plugin | 1 | 60,5 s | Sim, o mesmo erro |
| UEVR com o plugin, antes da correção | 1 | 60,6 s | Sim, o mesmo erro |
| **UEVR com o plugin corrigido**, depois de um jogo novo (`save-quit.txt`) | 1 | 2,5 s | Não |
| Idem, depois de carregar esse save (`load-quit.txt`) | 1 | 1,2 s | Não |
| Idem, direto do título (`quit.txt`) | 3 | 2,1 a 2,3 s | Não |

As cinco últimas foram seguidas. O save criado na primeira delas foi carregado na segunda e abriu na caverna do primeiro sonho.

O erro é sempre `FMallocBinned2 Attempt to realloc an unrecognized block`, o mesmo da primeira sessão no headset.

## Causa

**Observado**

- No minidump da primeira sessão, a thread principal está encerrando o motor. Ela esvazia uma lista em `UEngine + 0x978` e devolve a memória ao alocador do jogo, que não a reconhece.
- O log do UEVR diz `Allocating new view extensions array...` ao se instalar.
- Trocar só a memória dessa lista acaba com o erro.

**Deduzido**

- A lista é a `ViewExtensions` da Unreal, onde o UEVR se registra. Ela costuma estar vazia neste jogo, e o UEVR a cria com memória própria.
- Os 60 s são o jogo esperando algo depois do erro [hipótese]. Sem o erro, a espera some.

## Correção

O plugin copia a lista para memória pedida ao alocador do jogo, pela API do UEVR, e aponta o motor para a cópia. O bloco antigo fica com o UEVR. O processo não é encerrado à força.

- Roda no tick da engine, na primeira vez em que a lista aparece, e de novo se o UEVR a refizer. Fora disso, só lê um ponteiro por quadro.
- O log mostra `[coc2018vr] exit fix: view extensions moved to memory of the game`, cerca de 2 s depois de o plugin carregar.
- A posição `0x978` vale para o executável da GOG. Se o que estiver lá não parecer a lista, o plugin avisa no log (`exit fix: off`) e não mexe em nada. Nesse caso, o erro ao sair volta.

O código está em `plugin/src/engine_memory.*`, com o teste `engine_memory`.
