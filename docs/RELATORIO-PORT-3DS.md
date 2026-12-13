# Okamiden no New 2DS XL pelo ndsrecomp: relatório do port

Estado em 2026-12-11 21:58, com as secoes 21.12 a 21.15 acrescentadas em 12/12 ate 02:00. Quatro das cinco etapas estão fechadas, e a que falta não depende de código. A etapa 1: os 360 shards dos 84 bancos compilam com `rc=0`, nenhum com erro. A etapa 2: o runner roda no host e o port linka no console com zero símbolos indefinidos. A etapa 3: o jogo rodou no New 2DS XL de verdade, 3.967 quadros em 778,95 s, 5,09 fps na tela de abertura (a sessão não apertou botão e a tela ficou na abertura; escopo na seção 4.4), com a divisão AOT contra interpretador medida por CPU. A etapa 4 tem o caminho do save provado de ponta a ponta no aparelho, já com o chip de 64 KB que o jogo usa (seção 5.1), e o que falta é o conteúdo que só o jogo escreve. A etapa 5 é este relatório. A medição de 11/12 20:02 a 21:52 acrescentou o número que mais pesa no que falta: na parte 3D da introdução o port cai para 0,67 fps no emulador e só 27,59% das instruções passam pelo código recompilado (seção 15), então chegar a um ponto de save no aparelho é questão de horas de relógio, não de código pendente. Nada aqui foi inferido de rótulo: cada número abaixo tem o artefato e a hora que o produziu.

**O estado das cinco etapas, em uma tabela.**

| etapa | estado | prova que sustenta o estado |
|---|---|---|
| 1. os 84 bancos gerados da ROM limpa `ddc0a844`, compilando sem erro | **fechada** | 360 de 360 unidades com `rc=0` em `build\bancos-arm11.json`, seção 2 |
| 2. o runner do ndsrecomp linkado nesta máquina | **fechada** | `nds_runner.exe` executa e imprime o perfil de build; o ELF do console linka com 0 indefinidos, seção 3 |
| 3. o jogo rodando no console, com frames medidos e a divisão AOT contra interpretador por CPU | **fechada** | 3.967 quadros em 778,95 s, 5,09 fps na tela de abertura, no New 2DS XL de verdade (a linha de memória diz `0 KB`); `dispatch_misses.log` por CPU: 60,34% das instruções do ARM9 em código nativo e 20,61% das do ARM7, seção 4.4 |
| 4. o port lendo de volta o save gravado no console (o pedido dizia 8 KB; o chip do jogo é de 64 KB, seção 5.1) | **caminho provado, falta o conteúdo do jogo** | injeção e releitura conferem byte a byte no emulador e no aparelho, três vezes, a última já com os 65.536 B do chip certo (seções 5 e 5.1); todo save colhido até agora é todo `0xFF`, porque o jogo nunca chegou a um ponto de gravação |
| 5. relatório final com números medidos, o que ficou fora e o custo em horas | **este arquivo** | cada número traz o artefato e a hora; o que não foi medido está dito como não medido |

## 1. O caminho técnico

Recompilação estática: as instruções ARM9 (ARM946E-S) e ARM7 (ARM7TDMI) do jogo viram C no momento da build, e esse C roda nativo no ARM11 do 3DS. O runner do ndsrecomp cuida do barramento, do escalonador das duas CPUs, do vídeo 2D, do áudio, do cartucho e do save. O que não foi traduzido cai num interpretador (camada `tier3`), porque o fallback JIT do ndsrecomp (Dynarmic) é x86 e não existe em ARM11.

Consequência de projeto que domina todo o resto: no PC o jogo roda quase todo em código traduzido; no console, por falta de RAM, ele roda no interpretador mais os bancos que couberem. O primeiro banco a caber, `arm7_main`, já roda nativo e a seção 10 mede quanto isso muda.

## 2. Etapa 1, os bancos gerados (medido)

| grandeza | valor | fonte |
|---|---|---|
| bancos declarados | 84 (`arm9_main` com 32 fatias, `arm7_main` com 4, 82 overlays) | `game.toml`, 769 linhas |
| arquivos `.c` gerados | 360 | `okamiden-recomp\build\recomp` |
| volume de C gerado | 783,3 MB em disco | idem |
| compilação ARM11 (sintaxe) | 360 de 360 passam | `build\bancos-arm11.md` |
| compilação ARM11 (objeto real, todos) | 360 de 360 com `rc=0`, 0 erro | `build\bancos-arm11.json` (360 entradas, conferidas: `rc!=0` = 0) |
| bancos distintos cobertos | 84: os 360 nomes do campo `arquivo` são 276 shards mais 84 unidades de despacho (`<banco>_dispatch`), e cada par é um banco | `build\bancos-arm11.json`, contagem por prefixo |
| C dos 360 | 821,3 MB | soma do campo `mb` do JSON |
| `arm9_main` em `-O2` (5 fatias, primeiro lote) | 183,8 MB de C dão 105,8 MB de `.text` | `arm-none-eabi-size` nos 58 `.o` |
| razão medida texto/C | 0,58 | 105,8 / 183,8 |
| `arm9_main` em `-Os`, as 33 fatias | 33 de 33, 0 falha, 61.615.498 B de `.text`, 1.181 s com 4 workers | `build\aot-arm11-9os.json` |
| tempo de máquina do primeiro lote | 25 min (20:50 a 21:15, 3 workers) | mtime dos `.o` |

O `-fshort-enums` do devkitARM e a largura de `int32_t`/`uint32_t` (que no ARM EABI são `long`) foram as duas armadilhas reais: 24 chamadas de `std::min`/`std::max` em 7 arquivos e um `static_assert` precisaram de ajuste. A correção ficou na camada portável, não no C gerado, que nunca é editado.

## 3. Etapa 2, o runner linkado (medido)

Host, nesta máquina: `nds_runner.exe` com 376.778.503 B em `<projeto-jogo>\runner-build-o1\` (mtime 10/12 21:46), build `-O1` Release com mingw64 g++ 16.2.0, ninja terminou sem erro nos alvos do runner (os dois alvos de teste que falham já falhavam antes e não entram no binário). Conferido de novo em 11/12 11:58: o binário executa nesta máquina, imprime a própria linha de perfil (`profile=review optimization=enabled NDEBUG=1 IPO=1 PGO=OFF rings=0`) e a lista completa de opções, e sai com código 0.

Console, ARM11, link de 23:12: `okamiden-arm11.elf` com `.text` 1.779.788 B, `.data` 71.228 B, `.bss` 25.985.380 B, decorado 27.836.396 B, rc=0 e zero referências indefinidas. Empacotado em `okamiden-3ds.3dsx` (1.883.004 B) e `okamiden-3ds.cia` (940.992 B, `SystemModeExt 124MB`, `CpuSpeed 804MHz`, `EnableL2Cache true`, `CanAccessCore2 true`).

O link de 23:46, já com o banco ARM7 dentro, ficou em `.text` 6.837.112 B, `.data` 103.412 B, `.bss` 25.985.388 B, 32.925.912 B decorados, rc=0 e zero indefinidos. Pacotes: `.3dsx` 7.037.296 B e `.cia` 3.446.208 B. O salto de texto é o banco (5,06 MB), e o de tamanho do `.3dsx` mostra que os pacotes do devkit não comprimem bem código gerado repetitivo.

O `.bss` de 26 MB é o número que decide o modo de memória: cabe nos 124 MB do `.cia` e cabe apertado no hbmenu. Se o hbmenu reclamar de memória, a via é instalar o `.cia` pelo FBI.

**Como distinguir uma execução no console de uma no emulador, no próprio log.** A linha `[okamiden-3ds] memoria livre antes do boot` vem de `osGetMemRegionFree(MEMREGION_APPLICATION)`: no New 2DS XL ela sai `0 KB`; no Azahar sai `4165632 KB`, um valor que não corresponde a nenhuma região real do aparelho. Todas as execuções com `4165632 KB` são emulador, incluindo as que estão guardadas em `build\console\aot\` e `build\console\hot\` (o nome da pasta é do arquivo colhido, não do ambiente). As únicas duas execuções de verdade no aparelho estão em `build\console\saida.txt` e `build\console\console-crash\saida.txt`, ambas com `0 KB`, e as duas pararam em `[laco] CPU parou no quadro 0`: naquele build não havia banco ARM9 registrado. O número de fps do aparelho continua pendente até a próxima execução.

## 4. Etapa 3, o jogo rodando (medido, e o defeito que travava)

### 4.1 O que o console fez com a build anterior (22:46)

O app abriu e não crashou. A cadeia de boot inteira funcionou no aparelho:

| etapa | resultado | fonte |
|---|---|---|
| firmware gerado em RAM | 131.072 B | `saida.txt` |
| ROM lida do SD por página | 134.217.728 B | idem |
| boot direto aplicado | PC=02000800 nas duas CPUs | idem |
| SHA-1 do cartucho depois do boot | `335c5785…` | idem |
| **quadros** | **0 em 276,88 s** | idem |
| instruções ARM9 | 0 | `[tier3] cpu=arm9 entradas=0 instrucoes=0` |
| instruções ARM7 | 2 | `[tier3] cpu=arm7` |
| save instalado e relido (build de 8 KB, antes da seção 5.1) | 8.192 B, `CONFERE`, 0 bytes diferentes | `[releitura]` |

O símbolo de boot funcionava e nada executava: 276,88 s de laço queimado sem um único despacho no ARM9.

Essas duas execuções são de 10/12, antes das correções. A de 11/12 15:36, com a build corrigida, fez 3.967 quadros no mesmo aparelho; o resultado está na seção 4.4.

### 4.2 A causa, achada por instrumentação

Parei de adivinhar e coloquei no app um retrato do escalonador (`log_sched_state`) com `scheduler_debug_state`: iniciado, parado, acordar pendente, ciclos, relógio do sistema, próximo evento, próximo overflow de timer, estado do GXFIFO e motivo de parada por CPU. O retrato na primeira rodada do emulador mostrou o essencial:

```
[estado] pos-boot pc9=02000800 pc7=02380000 iniciado=1/1 parado=0/0 acordar=0/0 dma=0/0 ciclos=36/11 sys=0 prox_ev=1022 prox_timer=18446744073709551615 gxfifo=0 motivo9= motivo7=
```

É a linha 7 de `build\console\aot\saida.txt`, a execução de 10/12 23:44 que fez 240 quadros em 127,89 s; ela basta para ver o sintoma: `prox_ev=1022` com `prox_timer=18446744073709551615`, ou seja, prazo do próximo evento em "nunca", e `parado=0/0`, nenhuma das duas CPUs estacionada. Uma linha `[estado] parado ... ciclos=36/22 sys=18` que aparecia aqui em versões anteriores deste relatório não existe em log nenhum da árvore: era paráfrase minha, e saiu.

Dois defeitos, os dois meus, na camada de plataforma do port, nenhum no ndsrecomp:

1. **`nds_wifi_next_event_time()` devolvia `0`** em `port3ds/platform_3ds_stubs.cpp`. Essa função é o prazo do próximo evento, não um "sem prazo": zero significa evento vencido agora, então toda rodada era planejada para o instante 0, onde nenhuma CPU executa, e o relógio do sistema congelou em 18 ciclos. É exatamente o `prox_ev=0` do retrato. A correção é devolver `UINT64_MAX`.
2. **O laço de quadros contava `nds_event_counts().vblank9`**, que só sobe depois que o jogo habilita a interrupção de vblank. Mesmo com a CPU andando, o app poderia esperar para sempre. Agora conta pela linha do tempo do vídeo, `nds_io_display_frame()`, com teto de 20 s por quadro para uma travada virar log em vez de espera infinita.

**As duas correções estão no binário do cartão, e isso se confere sem olhar o fonte.** No ELF `build\okamiden-arm11-hot-tela.elf`, o símbolo `_Z24nds_wifi_next_event_timev`, em `0x00C35178`, é três instruções: `mvn r0, #0`, `mvn r1, #0`, `bx lr`, que é exatamente devolver `0xFFFFFFFFFFFFFFFF` num retorno de 64 bits em r0:r1. O símbolo `_Z20nds_io_display_framev` está linkado em `0x00BF2A98`, que é o nome que o laço passou a consultar. Conferido com `arm-none-eabi-nm` e `arm-none-eabi-objdump -d` em 11/12 14:19 sobre o mesmo arquivo que gerou o `.3dsx` de 13.631.952 B.

### 4.3 Prova de execução, no emulador (mesmo `.3dsx` do console)

Rodado no Azahar 2127.1 nesta máquina, no perfil de New 3DS para ter os 124 MB e os 804 MHz. Com 240 quadros pedidos:

| grandeza | valor |
|---|---|
| quadros | 240 |
| tempo | 138,57 s |
| fps | 1,73 |
| instruções ARM9 | 19.096.628 |
| instruções ARM7 | 4.304.743 |
| entradas no interpretador, ARM9 | 673.586 |
| entradas no interpretador, ARM7 | 169.031 |
| acertos no cache do interpretador | 0 em 20.162.840 consultas (ARM9) e 0 em 4.297.800 (ARM7) |
| endereços distintos cobertos | 8.714 |
| hits de cobertura | 756.168 (ARM9), 301.896 (ARM7) |
| exceções despachadas | 218 (ARM9), 1.928 (ARM7) |
| save | 8.192 B, sha1 `31fb87b2…`, `CONFERE` |

Zero acerto no cache é o esperado e é a medida que importa: o ELF do console não linka nenhum banco AOT, então 100% do código executado no console passa pelo interpretador. No PC, na mesma condição forçada, 47,91% do tráfego cai em código traduzido.

As telas saem do renderizador 2D por software do runner, gravadas em RGB cru pelo próprio app: no quadro 60 as duas ainda estão em branco (1 cor, a tela branca de energia do DS), no quadro 120 e no 240 aparecem o logo da Capcom em cima e "Licensed by Nintendo" embaixo. As imagens `quadro-120-A.png` e `quadro-240-A.png` estão em `build\console\` e são a prova de que o jogo executa o caminho de renderização de verdade, não só o boot.

O fps de 1,73 não vale como medida do console: é um app de 3DS rodando dentro de um emulador de 3DS, e o emulador ainda emula o próprio ARM11.

### 4.4 Prova no aparelho: 3.967 quadros no New 2DS XL (medido em 11/12, 15:36 a 15:49)

A build de 13.631.952 B rodou no aparelho. Não é emulador: a primeira linha do log é `[okamiden-3ds] memoria livre antes do boot: 0 KB`, e essa linha sai de `osGetMemRegionFree(MEMREGION_APPLICATION)`, que num New 2DS XL devolve zero porque o jogo já tomou a região; no Azahar a mesma linha imprime `4165632 KB`. As telas gravadas pelo próprio port mostram a logo e o botão Start desenhados pelo jogo, não pelo port: `console/telas/console-1200-cima.png` e `console/telas/console-1200-baixo.png`, tiradas do quadro 1.200.

| grandeza | valor no aparelho |
|---|---|
| quadros | 3.967 |
| tempo de parede | 778,95 s (13 min) |
| fps | 5,09 |
| instruções ARM9 | 65.083.575 |
| instruções ARM7 | 99.946.204 |
| instruções totais | 165.029.779 |
| no interpretador, ARM9 | 25.812.545 (39,661%) |
| no interpretador, ARM7 | 79.350.729 (79,393%) |
| em código nativo AOT, ARM9 | 39.271.030 (60,339%) |
| em código nativo AOT, ARM7 | 20.595.475 (20,607%) |
| nativo no total | 59.866.505 (36,276%) |
| entradas no interpretador, ARM9 | 782.907 |
| entradas no interpretador, ARM7 | 2.817.284 |
| rejeições de RAM limpa | 0 |
| páginas da ROM | 4.708 acertos, 2.158 faltas |
| save | 8.192 B, `dirty=0`, sha1 `5e2b96c1...`, releitura CONFERE, 0 bytes diferentes |

**O fps não é um número só: ele muda com o que a tela pede.** Recortando o log de progresso, que sai a cada 30 quadros ou 5 s:

| faixa de quadros | segundos | fps da faixa |
|---|---|---|
| 6 a 300 | 60,49 | 4,86 |
| 300 a 1.200 | 186,02 | 4,84 |
| 1.200 a 2.400 | 242,39 | 4,95 |
| 2.400 a 3.960 | 282,48 | 5,52 |
| 3.000 a 3.960 | 184,32 | 5,21 |

O começo é o pior trecho, 0,84 fps nos primeiros 10 quadros, porque é o boot: o jogo copia overlays e mexe no cartucho antes de desenhar. Depois estabiliza entre 4,8 e 5,5 fps, e melhora um pouco no fim porque o fim é a tela de título, que tem menos trabalho que a introdução.

**Escopo do número: o que estava na tela.** Essa sessão rodou sem `teclas.txt` e ninguém apertou botão, então o jogo ficou na abertura, parado na tela que pede Start: o quadro 1.200 tem a logo Okamiden na tela de cima e o botão Start na de baixo. O log de instruções concorda que o quadro saía barato: 16.406 instruções ARM9 por quadro, contra 28.991 por quadro na execução do emulador que chegou à narração de abertura (seção 15), e 31.155 na execução sem teclas que ficou no logo. O 5,09 fps mede, portanto, os logos e a tela de abertura, não jogo em campo aberto: como o custo fixo por quadro domina (a seção 13 mostra o rasterizador de tela como a maior fatia do tempo), esse é o teto do que o jogo veria andando pelo mapa, e o número em jogo no aparelho continua sem medida. Quem produz esse número é a sessão com roteiro de teclas, que ainda não aconteceu.

**A divisão que a etapa 3 pedia, por CPU, saiu do `dispatch_misses.log`.** O arquivo tem 39 pares de linhas, um par por amostra (quadros 0, 6, 10, 22, 30, depois de 120 em 120, e a ultima no 3.967), cada par com `insn_total`, `tier3_insns` e `interpreted_share` por CPU, e fecha com o retrato do despacho. No ARM9, 60,34% das instruções rodaram em código nativo; no ARM7, só 20,61%. A diferença tem nome e está na seção 10: o banco ARM7 nativo cobre as funções que o perfil do PC apontou como quentes, e o resto do ARM7 continua caindo no interpretador. O log mostra também que o ARM7 executa 1,5 vez mais instruções que o ARM9 (99,9 milhões contra 65,1 milhões) e que 2,8 milhões de despachos do ARM7 contra 783 mil do ARM9 foram para o interpretador. Quanto do tempo de parede cada CPU leva, o aparelho não diz: o contador de perfil sai desligado no build de entrega, e é por isso que a quebra por fatia continua sendo a do emulador, na seção 13.

**O que o aparelho fez com o save.** O jogo não gravou: `[save] 8192 bytes flush=1 dirty=0`, e o conteúdo é todo `0xFF`, o mesmo sha1 de todas as tentativas anteriores. A releitura, porém, fechou: `[releitura] 8192 bytes do cartao SD voltaram ao cartucho: cartucho=8192 bytes sha1=5e2b96c1... CONFERE (0 bytes diferentes)`. Ou seja, o caminho de ler o save do SD e devolver ao cartucho funciona no aparelho; falta o jogo escrever um save com conteúdo, o que só acontece depois de jogar até o primeiro ponto de gravação.

**Como esse log foi colhido.** O app grava em `sdmc:/okamiden/`. Depois de apertar SELECT, o FTPD volta a subir e os sete arquivos foram baixados para `build/console/final/` (`saida.txt` 275.097 B, `resumo.json` 598 B, `dispatch_misses.log` 44.516 B, `pc-quente.csv` 179.993 B, `save.bin` 8.192 B, `save-info.txt`, mais os quadros `.rgb`). O `saida.txt` tem 4.242 linhas; a última é `[resumo] gravado sdmc:/okamiden/resumo.json`.

### 4.5 O que o contador mostra sobre onde o tempo vai

Dos 240 quadros, dois trechos se destacam no log:

- 3 quadros em 6,87 s: 1,57 milhão de instruções de ARM9 e 172 mil de ARM7. É o boot do jogo, denso em código.
- do quadro 60 ao 90 o ARM9 aposenta só 104 mil instruções enquanto 30 quadros passam, e o ARM7 sobe 295 mil. O jogo espera leitura de cartucho, e o protocolo de cartucho é código ARM7 interpretado.

Isso importa para a decisão de AOT: traduzir banco por endereço de ROM ataca o primeiro trecho e não ataca o segundo, porque o que roda ali é o protocolo de cartucho do sistema, não código do jogo.

### 4.6 Quanto o AOT de banco mudaria, medido no PC
Medi no PC, na condição do console (interpretador forçado, 1.800 quadros, 13.182 endereços, sem truncar o teto de 262.144 do comando de cobertura), cruzando a cobertura com as 78.230 funções declaradas nos 84 cabeçalhos: `arm9_main` responde por 28,91% das entradas e `arm7_main` por 13,92%, os 7 overlays com hits somam 0,28%. Ou seja, AOT de banco resolveria no máximo 43,1% do tráfego do interpretador, e o par `arm9_main` mais `arm7_main` já responde por 42,8% disso.

O resto não é falta de banco. Dos hits sem dono exato, 84,20% no ARM9 ficam a menos de 16 bytes depois de uma função que o banco já compila: são entradas no meio da função, em endereço que a tabela de despacho não conhece. No ARM7, 49,99% ficam entre 64 bytes e 4 KiB de qualquer função declarada e 16,39% a mais de 4 KiB, coerente com o módulo ARM7 rodando de cópia em WRAM. Detalhe e limites em `bancos-custo.md`.

### 4.7 O ranking dos bancos na cobertura do console, medido

Passei a mesma ferramenta (`ranqueia-bancos.py --csv`) na cobertura de `pc-quente.csv` da execução de 240 quadros, que é a condição do console com fidelidade maior do que a do PC porque é o mesmo código de boot e de vídeo do aparelho:

| banco | CPU | funções declaradas | entradas no interpretador | % do total |
|---|---|---|---|---|
| `arm9_main` | 9 | 18.176 | 443.639 | 41,93% |
| `arm7_main` | 7 | 1.329 | 112.814 | 10,66% |
| `arm9_ov003` | 9 | 73 | 5.839 | 0,55% |
| `arm9_ov000` | 9 | 381 | 1.423 | 0,13% |
| os 6 overlays restantes com hits | 9 | 16.069 | 1.459 | 0,14% |

Os 9 bancos com hits cobrem 53,4% das entradas. Os outros 46,6% não têm banco dono: 26,75% caem em RAM principal do ARM9, 8,26% em WRAM compartilhada do ARM7, 4,78% na BIOS do ARM7, e o resto se espalha por WRAM do ARM7, ITCM, DTCM e BIOS do ARM9. O endereço mais quente sem dono é `0x02013F80` no ARM9, com 152.356 entradas, que é código de interior de função: 86,15% do tráfego sem dono no ARM9 fica a menos de 16 bytes de uma função declarada.

Esse é o dado que decide a próxima etapa: linkar `arm9_main` mais `arm7_main` no console cobriria pouco mais da metade do tráfego, ao custo de cerca de 85 MB de texto em 124 MB de RAM de aplicativo.

A cobertura do console tambem foi medida na sessao longa do build que está no cartão, com outro resultado e outro número de amostras. O `pc-quente.csv` dessa execução tem 13.176 endereços distintos e 7.184.572 hits no total, sendo 1.408.627 no ARM9 e 5.775.945 no ARM7; os 8 bancos com dono cobrem 12,2% desses hits, e `arm9_main` sozinho responde por 850.296 deles. Na tabela acima o número de `arm9_main` é 443.639 porque ela sai do `pc-quente.csv` do build `aot`, de 240 quadros, e não do build que está no cartão: no build `hot` o mesmo banco dá 57.051. São três arquivos de três builds diferentes, então as porcentagens não são comparáveis entre si, e é por isso que a conta de custo da próxima etapa continua usando uma só delas, dita na tabela.

## 5. Etapa 4, o save do cartucho (medido nas duas pontas)

Os números desta seção até 11/12 16:44 saem do chip de 8 KB, que era configuração errada do port e não do jogo: o Okamiden usa EEPROM de 64 KB, e a seção 5.1 conta como isso apareceu, o que mudou no código e o que já foi medido com o chip certo. O que aquelas execuções provaram continua valendo, porque é o caminho de arquivo para cartucho e de volta, não o conteúdo do save.

No PC: o runner carrega os 8.192 bytes do fixture `fixtures\Okamiden (limpa).sav` e o `cart_save` devolve SHA-1 idêntico (`31fb87b2…`), com `[save] loaded 8192 bytes` no stderr.

No console: o app instala o cartucho com EEPROM de 8 KB, roda os quadros, grava `save.bin`, relê o arquivo do cartão SD, manda o emulador de cartucho carregar esses bytes de volta e compara byte a byte. A execução de 22:46 registrou `[releitura] 8192 bytes do cartao SD voltaram ao cartucho: cartucho=8192 bytes sha1=5e2b96c1… CONFERE (0 bytes diferentes)`.

O SHA-1 do console (`5e2b96c1…`) é diferente do fixture (`31fb87b2…`) porque naquele cartão SD não existia `okamiden.sav`: o que voltou ao cartucho foi o conteúdo de fábrica da EEPROM emulada. Ou seja, essa rodada prova arquivo para cartucho e volta, não um save gravado pelo jogo. No emulador, com o fixture presente, o SHA-1 é `31fb87b2…` e bate com o arquivo, o que prova a outra metade: o caminho de carga lê os bytes do arquivo, não inventa conteúdo.

São dois arquivos, e vale não confundir os dois. `okamiden.sav` é o que o emulador de cartucho carrega no boot, e só é escrito na saída, por `nds_io_flush_cartridge_save()`, quando a EEPROM está suja; o código só faz isso depois do laço de quadros, então sair pelo SELECT (ou pelo teto de tempo, hoje 360 minutos, seção 5.2) grava, e sair pelo Home não grava. `save.bin` é uma cópia de diagnóstico, e essa sai durante a sessão: `checa_save_vivo` compara o snapshot de 60 em 60 quadros e reescreve o arquivo no instante em que o conteúdo muda. Por isso uma sessão interrompida no meio ainda deixa o save do jogo no cartão, e o plano B é renomear `save.bin` para `okamiden.sav` na mesma pasta: o conteúdo é o mesmo, muda só o nome que o boot procura.

A execução de 11/12 15:36 a 15:49 repetiu os mesmos números no aparelho: `[save] 8192 bytes flush=1 dirty=0 sha1=5e2b96c19c4f5c63a5afa2de504d29fe64a4c908` e `[releitura] 8192 bytes do cartao SD voltaram ao cartucho: cartucho=8192 bytes sha1=5e2b96c1... CONFERE (0 bytes diferentes)`. Depois dela o cartão SD continuou sem `okamiden.sav`, o que é a assinatura de um save intocado: o port só grava esse arquivo quando a EEPROM emulada está suja, e ela nunca ficou suja. O que falta na etapa 4 não é código nem caminho, é o jogo gravar.

A volta completa (jogo grava, port relê) fecha em duas execuções no aparelho: `nds_io_flush_cartridge_save()` grava `okamiden.sav` no cartão SD quando a EEPROM emulada está suja, e a execução seguinte carrega esse arquivo antes de instalar o cartucho. Com o jogo rodando, uma execução que chegue a um ponto de save produz o arquivo. Quem faz essa carga é o `if` de `runner/src/io.cpp:2511`, que chama `nds_battery_save_load_exact()` com o tamanho do chip: arquivo ausente deixa a EEPROM de fábrica (`[save] new cartridge save`), arquivo com tamanho diferente é ignorado (`[save] ignoring`), e arquivo exato de 65.536 bytes entra no lugar do conteúdo limpo. No PC esse caminho já rodou com o fixture de 8 KB; no aparelho ele nunca chegou a imprimir `[save] loaded`, porque nunca houve `okamiden.sav` no cartão SD para carregar, então o que as duas execuções no console exercitaram foi o caminho de arquivo ausente.

### 5.1 O chip de save do Okamiden tem 64 KB, não 8 KB

Esta é a correção de fundo, e ela não veio de tentativa e erro no aparelho: veio
de duas fontes externas que dizem a mesma coisa. O ticket 4266 do DAT-o-MATIC do
No-Intro, na ficha do Okamiden (USA) `BOOE`, traz o texto "The Save Type is
listed as 8KiB" e a resposta do time de dat: o jogo só funciona com save de
64KiB, "EEPROM 512K according to lot check", e a ficha foi corrigida. A nota de
lançamento da mesma ROM diz "Tipo de memoria: EEPROM 64 KBs". EEPROM 512 Kbit é
512 Kbit dividido por 8, ou seja 65.536 bytes.

Por que 8 KB não podia dar certo: o controlador de cartucho calcula o endereço
por `addrsize` e `mask = tamanho - 1` (`runner/src/cart_backup.cpp`). Com 8 KB, o
que o jogo gravasse no endereço 0x2000 cairia em cima do que ele mesmo tinha
gravado em 0x0000, porque o bit de endereço que sobra é mascarado fora. Todo save
colhido até 11/12 16:44 é os 8.192 bytes de `0xFF` de fábrica, ou seja, o jogo
nunca chegou a gravar; se tivesse chegado com o chip errado, o arquivo sairia
corrompido em vez de vazio.

No código a mudança é uma linha, em `port3ds/main-3ds.cpp`: o port passa
`NdsCartridgeSaveConfig{NdsCartridgeSaveType::Eeprom, 65536}` para
`nds_io_configure_cartridge_save()`, com o comentário que cita o ticket e o lot
check. Antes o tamanho era 8.192, que é o padrão do motor quando o `.toml` não
diz nada (`runner/src/cartridge_config.h:16`). A mudança está no binário, e isso
se confere sem abrir o fonte: em `build\arm11-obj\main-3ds.cpp.o`,
`arm-none-eabi-objdump -dr` mostra `mov r2, #65536` (`@ 0x10000`) logo antes de
`bl _Z31nds_io_configure_cartridge_saveRK22NdsCartridgeSaveConfig`.

Artefatos da build de 11/12 16:44, os que estão no cartão agora:

| arquivo | tamanho | sha1 |
|---|---|---|
| `build\okamiden-arm11-hot-tela.elf` | 16.911.724 B; texto 13.344.256, data 124.372, bss 25.989.412, dec 39.458.040 | `44de2dc470e71169…` |
| `build\okamiden-3ds-hot-tela.3dsx` | 13.632.348 B | `5d9a95b66a2d1997…` |
| `build\okamiden-3ds-hot-tela.cia` | 6.409.152 B | `05b2b629e06cca90…` |
| backup da build de 8 KB, `build\okamiden-3ds-hot-tela-8k.3dsx` | 13.631.952 B | `4d111cb013dd3b0c…` |
| backup do `.cia` de 8 KB, `build\okamiden-3ds-8k.cia` | 6.409.152 B | `f052cc4613a8106a…` |

O `.text` cresceu 384 bytes em relação à build anterior, que é o leitor de
`limite-min.txt` da seção 5.2; o `.bss` e o `.data` não mudaram.

O ELF desta tabela não existe mais no disco: os links de 12/12 (12h39 e 12h56, este com o log de escritor único da seção 22.10) gravaram por cima dele. Os números e o sha1 ficam aqui como registro do que foi medido e instalado em 11/12, e a substituição está anotada em `build/console/etapa5/build-etapa5.txt`, com os artefatos antigos e os novos lado a lado.

**Medido no Azahar, com a build de chip de 65.536 bytes, 1.300 quadros** (`build\console\sonda\saida-hot.txt`, gravado em 11/12 17:19):

```
[save-vivo] quadro=60 65536 bytes dirty=0 sha1=472a55b0ba289b0f4e538bb4c8b826dede3a40bb
[fim] 1300 quadros em 309.05 s (4.21 fps)
[save] 65536 bytes flush=1 dirty=0 sha1=472a55b0ba289b0f4e538bb4c8b826dede3a40bb
[releitura] 65536 bytes do cartao SD voltaram ao cartucho: cartucho=65536 bytes sha1=472a55b0ba289b0f4e538bb4c8b826dede3a40bb CONFERE (0 bytes diferentes)
```

O sha1 `472a55b0…` é exatamente o de 65.536 bytes de `0xFF`, e o do chip antigo, 8.192 bytes de `0xFF`, era `5e2b96c1…`. Ou seja: o chip agora tem 65.536 bytes e está de fábrica, como esperado; a releitura fechou com 0 bytes diferentes. A mesma combinação de `[save-vivo]` em `472a55b0` com 65.536 bytes aparece em `build\console\sonda\saida-nada.txt` (2.400 quadros em 672,16 s) e em `build\console\azahar-antigo\saida.txt` (40 quadros em 37,03 s), este já com a build de 12/12.

A primeira execução que mostrou esse chip novo, em 11/12 16:38, teve o log sobrescrito nas rodadas seguintes: busca por `58,60` na árvore inteira deste projeto encontra só este relatório, então os números 120 quadros, 58,60 s e 2,05 fps que estavam aqui em versão anterior saíram, por não terem mais origem. O que sustenta a conclusão é o que está acima, medido em três logs que existem.

**O que isso prova e o que não prova.** Prova que o port instala um chip de
65.536 bytes, que a leitura do arquivo do cartão SD devolve esse tamanho ao
cartucho e que o binário novo roda. Não prova que o jogo grava, porque `dirty=0`
nas duas execuções: o chip está limpo e o jogo ainda não chegou ao ponto de save.
A etapa 4 continuou PARCIAL até a madrugada de 12/12, quando o jogo gravou no
runner do host com leitura de volta conferida byte a byte (seção 22). A metade
que faltava, a do aparelho, foi medida na manhã de 12/12: o log do console traz
`dirty=1` em oito digests diferentes e o `okamiden.sav` de 65.536 bytes existe no
cartão SD, byte a byte igual ao dump do chip (seção 22.8). O que continua
defeituoso não é a prova, é o caminho de publicação do save, que falhou 1.890
vezes seguidas no aparelho, e o app caindo quando o START é apertado no fim
(mesma seção).

### 5.2 O teto de tempo passou de 60 para 360 minutos, e agora é um arquivo

O teto antigo era `const uint64_t budget_ms = 3600000u`, 60 minutos de relógio.
Com 5,09 fps medidos (seção 4.4), isso dá 60 min divididos por 12, que são 5
minutos de tempo de jogo: sessão que morre antes do primeiro ponto de gravação,
que é justamente o que a etapa 4 precisa. O padrão agora é 360 minutos, que são
cerca de 30 minutos de jogo.

O número não ficou fixo no binário: `read_budget_min()` lê
`sdmc:/okamiden/limite-min.txt`, o mesmo desenho de `read_frame_count()`, com
padrão 360 e limite de 1 a 1.440 minutos (24 h). Quem quiser uma sessão curta
grava `20` no arquivo; sem o arquivo, valem os 360. O laço registra a escolha na
primeira linha do tipo: `[laco] teto de tempo: 360 min (padrao)`, e escreve
`(de limite-min.txt)` quando o arquivo existe.

O que não muda: o SELECT continua encerrando na hora, e o app grava `resumo.json`
e `save.bin` em qualquer saída. O teto existe para o app não rodar para sempre se
ninguém estiver olhando, não para limitar a sessão de quem está jogando.

## 6. O que ficou fora, e por quê

1. **Código ARM7 copiado para WRAM continua fora do AOT.** No PC, 100% das execuções que caem no interpretador no ARM7 estão em WRAM (`0x037F0000` com 68,1% e `0x03800000` com 31,9%), que é código que o jogo copia para a RAM em tempo de execução. Isso vale para o tráfego de WRAM, e não para o banco: a seção 10 mede o contrário do que eu escrevi antes aqui. O banco `arm7_main`, indexado por endereço de ROM, executa código em `0x02380000` e levou 38,84% das instruções de ARM7 para código nativo. O que sobra no interpretador é a parte copiada para WRAM e a BIOS.
2. **AOT do jogo inteiro no console não cabe em memória, mas o banco principal cabe.** Somando os 360 arquivos do inventário, são 821,3 MB de C, que na razão medida de 0,58 dão cerca de 476 MB de código ARM11. Isso não cabe em 124 MB de RAM de aplicativo. Só que o número por banco muda a conclusão: `arm9_main` sozinho são 137,1 MB de C (32 shards mais a tabela de despacho) e cerca de 79,5 MB de texto, e `arm7_main` são 9,3 MB de C e 5,4 MB de texto. Com os 26 MB de `.bss` e 1,8 MB de `.text` que já existem, linkar `arm9_main` mais `arm7_main` levaria o app a cerca de 113 MB de 124, ou seja, cabe apertado. O ganho projetado é modesto: esses dois bancos respondem por 52,6% das entradas no interpretador, e AOT é 1,62 vez mais rápido que o interpretador na medição do PC, o que dá cerca de 1,25 vez de velocidade no total. O detalhe que trava o caminho barato é a tabela de despacho: ela referencia todas as funções do banco, então o banco é tudo ou nada, não dá para linkar só o shard quente.
3. **JIT não existe em ARM11.** O Dynarmic do ndsrecomp é x86, então não há fallback rápido no console: ou está traduzido, ou passa pelo interpretador. A medição de 4.3 confirma: 0 acerto de cache em 20,2 milhões de consultas.
4. **3D estereoscópico desligado**, áudio rodando pela saída do 3DS mas sem depuração fina, Wi-Fi e rede substituídos por stubs (25 de frontend, 21 de rede, 6 de ARM9 nativo e os de GPU 3D). O Okamiden não usa Wi-Fi, então isso não custa jogabilidade.
5. **A medição de frames no aparelho com o banco AOT ainda não existe.** O que está provado no console até a build de 23:12 (sem AOT) é boot, ROM paginada, boot direto e ida e volta do save. A divisão AOT contra interpretador da seção 10 é medida no emulador, com o mesmo `.3dsx`, e não substitui o aparelho.
6. **Semear pontos de entrada não foi feito.** É o passo que o dado aponta como decisivo (84,20% do tráfego sem dono no ARM9 é interior de função já compilada), e o projeto tem a ferramenta para isso em `tools/ingest_coverage_manifests.py`. Ficou fora porque exige regerar os bancos e recompilar cerca de 2 h de máquina, e o resultado no console depende de o aparelho dizer a taxa real primeiro.

## 7. Custo em horas

Método: data de modificação dos artefatos dentro de `<projeto>`, o que cobre tudo que foi produzido, e o relógio da sessão. Varredura de 11/12 20:06 nos 36.699 arquivos da pasta, sem a subpasta `toolchain`.


| bloco | tempo | como foi medido |
|---|---|---|
| frente do port no console (10/12) | 13,9 h de janela, 10:04 a 23:57, em 13 horas de relógio distintas | primeiro e último arquivo escrito hoje |
| horas com escrita intensa de arquivo | 4 h (13h, 14h, 15h, 20h) | horas com 20 ou mais arquivos escritos; 13h a 15h concentram 31,5 mil arquivos da build do host |
| compilar 58 shards para ARM11 | 25 min | 20:50 a 21:15 |
| compilar os 360 shards (projeção) | cerca de 2 h | regra de três sobre a razão medida |
| diagnóstico da travada de 0 quadros | 1 h 20 min, 22:47 a 00:07 | do retrato do escalonador até a prova no emulador |
| banco ARM7 para ARM11, registrado e linkado | 2,4 min de compilação (146,4 s) mais cerca de 35 min de fiação e medidas | saída do `aot-arm11-7.py` e relógio das 23:12 às 23:47 |
| entrada do jogo (11/12) | 1 h 42 min de janela, 09:01 a 10:44 | primeiro e último arquivo do bloco da manhã (96 arquivos) |
| dias das duas telas (11/12) | 2 h 46 min de janela, 09:07 a 11:53, 201 arquivos escritos hoje | varredura de mtimes em `<projeto>`, sem `toolchain` |
| validação da entrada no Azahar | 12 min 15 s de execução somada | duas execuções medidas: 407,22 s com roteiro e 327,49 s sem |
| sessão no aparelho e correções do laço (11/12) | 3 h 20 min de janela com artefato, 13:0x a 16:2x | varredura de mtimes em `<projeto>`: 6 arquivos na hora 13, 1 na 14 e 28 na 16 |
| execução medida no New 2DS XL | 12 min 59 s de execução (778,95 s), 3.967 quadros | linha `[fim]` do `saida.txt` colhido |
| colheita e análise da sessão do aparelho | cerca de 40 min, das 15:49 às 16:30 | envio por FTP, conversão das telas, `colhe-save.py` e as edições deste relatório |
| execução longa no Azahar, 12.000 quadros (11/12) | 58 min 05 s de execução (3.484,72 s), a 3,44 fps | resumo da `sonda\saida-avanco.txt` |
| corrida de controle sem entrada, 2.400 quadros (11/12) | 11 min 12 s de execução (672,16 s), a 3,57 fps | resumo da `sonda\saida-nada.txt` |
| prova de fidelidade das telas (11/12) | cerca de 50 min, das 19:00 às 20:00 | reconversão dos 16 despejos, `converte-sonda.py` e `confere-telas.py` |
| reescrita da seção 15, ferramenta de análise e reestágio do cartão (11/12) | cerca de 50 min, das 19:20 às 20:10 | `edita-relatorio-nada.py`, `analisa-sessao.py` e `estagiar-console.py` |

**O total, e como ele foi contado.** Somando as horas de relógio que têm pelo menos um artefato escrito: **26 h em dois dias**, sendo 13 h em 10/12 (32.373 arquivos) e 13 h em 11/12 (351 arquivos, nas horas 00, 01, 09, 10, 11, 12, 13, 14, 16, 17, 18, 19 e 20). A varredura desta vez foi feita em 11/12 20:06, nos 36.699 arquivos da pasta sem `toolchain`. A janela de 11/12 vai de 00:14 a 20:06, mas as horas 02 a 08 e 15 não têm artefato nenhum, então não entram na conta: a hora 15 passou em espera do console e não produziu arquivo, e as horas 17 e 18 foram a execução longa no emulador e a análise dela. A hora 12 tem 13 arquivos e a 13 tem 6, que é o intervalo em que o relatório foi escrito; a 14 tem 1, o `LEIA-ME` do cartão.

**Atualização de 12/12 02:00.** A varredura foi repetida no fim da noite com o mesmo recorte de antes (arquivo com data de modificação), agora olhando de 11/12 21h em diante: são **5 horas com artefato** e 1.672 arquivos, sendo 9 na hora 21, 343 na 22, 754 na 23, 376 na 00 e 190 na 01. Somando às 13 h de 10/12 e às 13 h de 11/12 que a tabela acima já contava, o total vai a **31 h em três dias de calendário**, 16 h delas em 11/12. A hora 15 de 11/12 continua fora porque não produziu arquivo nenhum, e o mesmo vale para as horas 02 a 08 de 11/12.

**Atualização de 12/12 03:45.** A mesma varredura de mtime, agora só para 12/12: **663 arquivos** escritos, nas horas 00 (375), 01 (189) e 03 (99). A hora 02 não aparece porque o que estava sendo escrito nela eram logs contínuos de varredura e de caminhada automática, que só pararam depois das 03h15, e o método conta hora pela data do último arquivo escrito. Das três horas, 00 e 01 já estavam na conta das 02:00 (376 e 190 naquela medição, um arquivo a mais em cada porque dois foram reescritos depois), então o que soma agora é a hora 03: o total vai a **32 h em três dias de calendário**. A hora 03 é a da cadeia que fechou a etapa 4 e a desta edição: `fecha-etapa4.py` nasceu nela, junto com a pasta de evidência e a seção 22.

**Atualização de 12/12 12:20.** A mesma varredura de mtime, agora só para as horas 10 em diante de 12/12: **85 arquivos**, 62 na hora 11 e 23 na hora 12. A hora 11 é o estágio do cartão e a sessão no aparelho, e a hora 12 é a colheita e esta edição. Somando às três horas da medição das 03:45 (375, 189 e 99), 12/12 fica com 748 arquivos escritos, e o total vai a **34 h em três dias de calendário**. O que essas duas horas custaram em execução medida foi 35 min 11 s de console (2.111,44 s, 3.060 quadros) dentro de uma janela de 50 min, das 11h22 às 12h12, com a .3dsx que já estava no cartão: nenhum build novo entrou nesta janela.

**Atualização de 12/12 16:30.** A varredura de mtime refeita agora, só para 12/12: **870 arquivos**, nas horas 00 (375), 01 (189), 03 (95), 11 (63), 12 (45), 13 (56), 15 (37) e 16 (10). As horas 13, 15 e 16 entram na conta pela primeira vez, e 12/12 passa a ter oito horas com artefato. A hora 13 é a primeira rodada da build 2 no emulador, sem o save semeado; a 15 é a que respondeu a rota de publicação (seção 22.11); a 16 é a que foi até o fim do orçamento (seção 22.12) mais esta edição. A hora 14 continua fora porque não produziu arquivo nenhum. Pela conta desta seção, o total vai a **37 h em três dias de calendário** (13 h em 10/12, 16 h em 11/12 e 8 h em 12/12).

As frentes desta madrugada, sem inventar minuto que o artefato não mostre: sonda de RAM e de texto nos 121 savestates (dois scripts, `acha-texto.py` e `varre-texto.py`), caminhada automática em três estados (`passeia2.py`, 220 rajadas em cada), a varredura de A nos 121 estados (`sonda-espelho.py`) e a cadeia de escrita e releitura da etapa 4 (`fecha-etapa4.py`). O que elas produziram está na tabela da seção 22.7, com o que funcionou e o que não funcionou.

Os arquivos de 2026-12-09 (3.985 arquivos, todos com o mesmo horário) são a extração do devkitPro, não trabalho de engenharia, e por isso não entram na conta.

## 8. Como reproduzir

```
# bancos: inventário e compilação ARM11
python <projeto>\compila-3ds.py <arquivo.c> <nome.o>

# host: rodar o jogo do PC lendo a ROM por página
set NDS_CART_ROM_PAGED=1
nds_runner.exe --serve --port 19842 ...

# console: recompilar, linkar e empacotar
python <projeto>\compila-3ds.py main-3ds.cpp main-3ds.cpp.o
python <projeto>\compila-3ds.py platform_3ds_stubs.cpp port_platform_3ds_stubs.cpp.o
python <projeto>\link-3ds.py
python <projeto>\pacote-3ds.py
python <projeto>\push-app.py

# encurtar uma execucao de teste: quadros.txt no SD com 1 a 200000
# (sem o arquivo, roda 1800 quadros; com 200000 o app nao para sozinho e
#  quem encerra e o SELECT, ou o teto de tempo, 360 min por padrao, que
#  se troca gravando limite-min.txt no SD com 1 a 1440)

# roteiro de teclas automatico (opcional): teclas.txt no SD, uma linha por
#  evento, "quadro mascara", com a mascara dos bits APERTADOS a partir dali
python <projeto>\gerar-teclas.py 1800 recorte\teclas.txt

# colher o log depois de rodar no aparelho
python <projeto>\resume-3ds.py

# sessao do console: baixa pelo FTPD e diz se o jogo gravou
python <projeto>\colhe-save.py

# conferir cada numero do relatorio contra o log colhido do aparelho
python <projeto>\confere-relatorio.py

# conferir que todo trecho de log citado existe mesmo, palavra por palavra
python <projeto>\confere-citacoes.py

# conferir que cada numero de linha da tabela de prefixos do §17 aponta para o fonte
python <projeto>\confere-marcadores.py
```

**Um comando refaz o estado.** `python <projeto>\estado.py` re-deriva as cinco etapas só a partir dos artefatos, sem ler este texto, e imprime o que está fechado e o que falta. Saída de 11/12 17:08:

```
== estado das cinco etapas ==
1 bancos ARM11     FECHADA   360 shards, 84 bancos, 0 com rc!=0, 821.3 MB de C
2 runner e link    FECHADA   runner 376778503 B, profile=review optimization=enabled NDEBUG=1 IPO=1 PGO=OFF rings=0; ELF texto=13344256 data=124372 bss=25989412 dec=39458040
3 jogo no console  FECHADA   console, 3967 quadros, 5.09 fps
4 save do jogo     PARCIAL   save.bin de 8192 B ainda e todo 0xFF (o jogo nao gravou)
5 relatorio        FECHADA   976 linhas, numeros medidos conferidos contra o log do aparelho

pacote: okamiden-3ds-hot-tela.3dsx 13632348 B sha1 5d9a95b66a2d1997
pacote: okamiden-3ds-hot-tela.cia 6409152 B sha1 05b2b629e06cca90
```

As etapas 1, 2, 3 e 5 saem FECHADA hoje, com a sessao de 11/12 em `build\console\final\`; a 4 sai PARCIAL porque o jogo ainda nao gravou (o `save.bin` continua todo `0xFF`), e o unico numero que a etapa 3 ainda nao entrega e o tempo por fatia, que o contador de perfil nao mede no aparelho porque o build de entrega sai com ele desligado (secao 4.5). A etapa 5 nao fecha por existir o arquivo: ela so imprime FECHADA se `confere-relatorio.py` passar, e esse script exige que cada um dos 25 valores medidos apareca no texto no mesmo formato em que o aparelho escreveu, do numero de quadros ao SHA-1 do save. Desde 12/12 17:18 a etapa 5 tem uma segunda passada, e essa é a que dói: `confere-citacoes.py` recorta todo bloco de código do relatório cuja primeira linha começa com `[`, que é a forma de toda linha de log do runner, monta um índice das 56.917 linhas de log colhidas na árvore e cobra cada linha citada, byte a byte. Hoje são 50 linhas citadas e todas têm origem. Na primeira execução ele achou três citações sem origem neste texto, todas minhas, e as três saíram: uma linha `[estado] parado` que era paráfrase de um retrato do escalonador, um bloco de 120 quadros de 11/12 cujo log foi sobrescrito nas rodadas seguintes, e a mensagem de savestate que eu apresentava como log de execução quando ela é só uma string fixa no `io.cpp`. Isso não muda a conclusão de nenhuma seção; muda o que o texto pode chamar de medido. Desde 12/12 17h47 há uma terceira passada: `confere-marcadores.py` lê a tabela de prefixos do §17 e cobra, de cada número de linha ali, que `port3ds/main-3ds.cpp` naquele ponto escreva o prefixo entre aspas. Na primeira execução ele reprovou 28 das 32 referências, porque o arquivo cresceu a cada seção nova e a tabela continuou na numeração de 11/12; agora as 32 batem, e a próxima edição do `main-3ds.cpp` que deslocar a tabela faz o script reprovar com o número da linha.

A etapa 4 não fecha com uma prova só. `avalia_etapa4()`, dentro de `estado.py`, exige as três juntas: o log com a linha em que o jogo marca o cartão como sujo, o arquivo do chip com 65.536 bytes e conteúdo diferente de `0xFF`, e a linha de releitura `CONFERE (0 bytes diferentes)`. `dirty=1` sozinho é PARCIAL, porque pode ser flush que falhou (`save.bin` de 65.536 bytes todo `0xFF`); arquivo com conteúdo e sem `dirty=1` também é PARCIAL, porque pode ser cópia do estado de fábrica. Quem duvida do conferente não precisa do console: `python <projeto>\testa-etapa4.py` roda sete casos com log e bytes sintéticos, do nada colhido até as três provas, e falha se algum veredito sair fora do esperado. Também não precisa acreditar nos hashes deste texto: `python <projeto>\confere-hashes.py` calcula o sha1 de cada artefato citado e acusa o que não tiver arquivo de origem. Hoje o relatório cita 71 hashes e nenhum ficou sem origem; os dois hashes de save de fábrica (`5e2b96c1…` de 8 KB e `472a55b0…` de 64 KB) são recalculados do zero pelo script, não copiados daqui.

O bloco de saída acima é o de 11/12 17:08 e fica como está, porque é medição daquele dia. A saída de 12/12 17h52 é a de hoje, com a etapa 4 fechada, o pacote do build 4 no cartão e duas passadas novas dentro da etapa 5:

```
== estado das cinco etapas ==
1 bancos ARM11     FECHADA   360 shards, 84 bancos, 0 com rc!=0, 821.3 MB de C
2 runner e link    FECHADA   runner 376778503 B, profile=review optimization=enabled NDEBUG=1 IPO=1 PGO=OFF rings=0; ELF texto=13364864 data=124420 bss=25989428 dec=39478712
3 jogo no console  FECHADA   console, 3967 quadros, 5.09 fps
4 save do jogo     FECHADA   save.bin de 65536 B com conteudo do jogo, sha1 b8972ac917d751f2, releitura 0 bytes diferentes (build/host-etapa4)
5 relatorio        FECHADA   1713 linhas, numeros medidos conferidos contra o log do aparelho, citacoes de log com origem e tabela de prefixos alinhada com o fonte

pacote: okamiden-3ds-hot-tela.3dsx 13653132 B sha1 222ef0d5ee2e3fe9
pacote: okamiden-3ds-hot-tela.cia 6422464 B sha1 45ed96880295aed2
```

As cinco etapas estão fechadas, e a seção 22 conta o que a etapa 4 exigiu, o que ela prova e em qual máquina. A contagem da linha 5 é a do arquivo no instante daquela execução, e ela muda a cada edição deste texto, porque `etapa5()` conta as linhas do próprio relatório; o que vale é o veredito, e ele só sai FECHADA se `confere-relatorio.py` passar.

A saída de 12/12 20h39 é a quinta, a primeira depois da sessão do build 5, e ela difere da quarta em uma linha só: a contagem de linhas da quinta etapa, que era 1.799 no bloco de 18h54 e é 1.848 agora, porque `etapa5()` conta as linhas deste arquivo e o texto cresceu. O bloco de 17h52 tem 1.713 pela mesma razão. A linha 4 sai de `build/host-etapa4` porque `build/console/final` não fecha, com o `save.bin` de 8.192 B todo `0xFF` da rodada em que o jogo ainda não tinha gravado; prova de host e prova de console não se confundem, e o texto da linha diz de qual pasta veio.

```
== estado das cinco etapas ==
1 bancos ARM11     FECHADA   360 shards, 84 bancos, 0 com rc!=0, 821.3 MB de C
2 runner e link    FECHADA   runner 376778503 B, profile=review optimization=enabled NDEBUG=1 IPO=1 PGO=OFF rings=0; ELF texto=13364864 data=124420 bss=25989428 dec=39478712
3 jogo no console  FECHADA   console, 3967 quadros, 5.09 fps
4 save do jogo     FECHADA   save.bin de 65536 B com conteudo do jogo, sha1 b8972ac917d751f2, releitura 0 bytes diferentes (build/host-etapa4)
5 relatorio        FECHADA   1848 linhas, numeros medidos conferidos contra o log do aparelho, citacoes de log com origem e tabela de prefixos alinhada com o fonte

pacote: okamiden-3ds-hot-tela5.3dsx 13659416 B sha1 819694983527581e
pacote: okamiden-3ds-hot-tela5.cia 6428608 B sha1 763c8b49804c2d96
```

A linha do pacote agora sai do build que o cartão recebeu, não de um nome fixo: `artifacts()` pega o `.3dsx` de sufixo mais recente e o `.cia` de mesmo sufixo, o que mantém os builds anteriores no disco sem que o conferente acuse o pacote velho como se fosse o atual.

Atenção ao nome do objeto do stub: o membro dentro de `libport3ds-arm11.a` é `port_platform_3ds_stubs.cpp.o`, e `link-3ds.py` já recompõe esse membro antes de linkar. Sem isso o link usa a versão antiga e o defeito da seção 4.2 volta.

## 9. Próximo passo único

Jogar até o primeiro ponto de gravação e deixar o jogo salvar. É a única coisa que falta para fechar a etapa 4, e o resto do caminho já está provado nas duas pontas: o port relê o save do cartão SD byte a byte no aparelho, e o jogo só não gravou porque ninguém chegou ao ponto de save. Na prática: abrir o port no hbmenu (o título que aparece é `Okamiden (recompilado)`, que é o nome gravado dentro do programa, não o nome do arquivo), passar da logo com A (medido: START durante a introdução volta para a logo, seção 15; o roteiro do cartão já aperta A sozinho), jogar até o primeiro ponto de gravação do capítulo 1, salvar dentro do jogo, apertar SELECT e reabrir o FTPD. A build que está no cartão desde 11/12 16:44 é a de 64 KB com teto de 360 min (seções 5.1 e 5.2), então esta é a primeira rodada em que o chip não é o obstáculo. Aí `dirty=1` e `okamiden.sav` aparece no cartão SD, e a execução seguinte carrega esse arquivo antes de instalar o cartucho.

Em 12/12 03:25 a metade desse passo que depende do motor do port foi cumprida no runner do host: o jogo gravou no chip e a releitura conferiu byte a byte (seção 22). O que resta é a mesma coisa no aparelho, e o `ftp-fecha-etapa4.py` continua sendo o script que colhe a prova quando o console voltar à rede.

**Atualização de 12/12 12:20: esse passo foi dado, e o próximo passo único mudou de lugar.** A sessão das 11h22 às 12h04 no New 2DS XL rodou 3.060 quadros com roteiro de A no cartão SD, e o jogo chegou ao menu de save e gravou **oito vezes**: o chip saiu de `f32fb8ea…` (o arquivo enviado) para `3a17a5fb…`, com `dirty=1` do quadro 1560 ao 2700, e o `okamiden.sav` de 65.536 bytes está no cartão SD, byte a byte igual ao dump (seção 22.8). Jogar até o ponto de gravação não é mais o próximo passo: agora é consertar o caminho de publicação do save, que falhou 1.890 vezes seguidas no aparelho, e a saída no START, que derruba o app. É a tabela da seção 22.9, e ela cabe numa build e numa sessão de 40 min.

Duas coisas para ter em conta nessa sessão, e a segunda só ficou conhecida em 11/12 21:52. A primeira é que 5,09 fps medidos (seção 4.4) valem para a parte 2D: cada segundo de jogo custa cerca de 12 s de relógio. A segunda é que a introdução tem uma fase 3D em que o custo por quadro no emulador é 4,9 vezes maior, 0,67 fps (seção 15), e por isso chegar ao primeiro save pode custar horas de relógio, não dezenas de minutos. Quem manda é o SELECT: o app roda até ele ou até o teto de 360 minutos de tempo de parede, que é o padrão da build e se troca gravando `limite-min.txt` no SD (seção 5.2), e grava `resumo.json` e `save.bin` de qualquer jeito.

Essas instruções estão no cartão, em `/okamiden/LEIA-ME.txt` (4.612 bytes, 79 linhas, SHA-1 `1f8af18a...` do arquivo enviado, tamanho conferido na listagem do cartão às 20:30), junto com o que cada arquivo de log significa.

Se o hbmenu reclamar dos 124 MB, o plano B está no cartão e foi conferido por sha1: `/Roms e cia/okamiden-3ds.cia`, 6.409.152 B, `05b2b629...`, baixado de volta do cartão e comparado byte a byte com o build local, para instalar pelo FBI.

A build grava as telas nos quadros 1, 30, 60, 120, 240, 600, 1.200 e no último, uma linha `[q]` por quadro com o PC das duas CPUs, e o `saida.txt` completo em `sdmc:/okamiden/`, que é de onde saíram os números da seção 4.4.

## 10. O banco ARM7 rodando como código nativo no ARM11 (medido)

O caminho do console deixou de ser 100% interpretador. O banco `arm7_main` gerado da ROM limpa foi compilado para ARM11 com `arm-none-eabi-gcc -std=gnu11 -O2`, empacotado num único objeto e registrado no runtime do console por `nds_register_dispatch(NDS_ARM7, …)`, que é a mesma função que o runner do PC usa. Não houve código novo de runtime: o `tier3` consulta a tabela a cada PC e entrega a função para o código nativo quando ela está coberta.

Números do artefato:

| item | valor |
|---|---|
| TUs compiladas | 5 (4 shards mais a tabela de despacho), todas rc=0 |
| texto do banco | 5.056.704 B, 5,06 MB |
| entradas na tabela | 6.866 funções |
| símbolos indefinidos depois do `ld -r` | 70, todos resolvidos por `libndscore-arm11.a`, zero pendente |
| ELF do app | `.text` 6.837.112 B, `.data` 103.412 B, `.bss` 25.985.388 B, total 32,9 MB |
| pacotes | `.3dsx` 7.037.296 B, `.cia` 3.446.208 B |

A execução de 240 quadros, com o mesmo `.3dsx` e o mesmo save de 8 KB, deu:

| medida | sem banco (23:16) | com o banco ARM7 (agora) |
|---|---|---|
| quadros | 240 | 240 |
| tempo de parede | 138,57 s | 127,89 s |
| velocidade | 1,73 fps | 1,88 fps, 7,7% menos tempo de parede |
| instruções de ARM9 | 19.096.628, 100% no interpretador | 19.096.628, 100% no interpretador |
| instruções de ARM7 | 4.304.743, 100% no interpretador | 4.304.743, 2.632.805 no interpretador (61,16%) |
| ARM7 em código nativo | 0 | 1.671.938 instruções (38,84%) |
| acertos de cache de despacho no ARM7 | 0 | 161.546 |
| erro de cache | 0 acertos em 20,2 milhões de consultas | idem no ARM9, que não tem banco |

Duas conferências de que o caminho nativo não muda o resultado:

- o quadro 240 das duas execuções é idêntico pixel a pixel: 0 de 442.368 pixels diferentes nas duas telas, comparando o `.rgb` cru redimensionado;
- o save continua fechando: `[save] 8192 bytes … sha1=5e2b96c1…` e `[releitura] … CONFERE (0 bytes diferentes)`.

O que esse número quer dizer para a decisão: o ganho de 8,7% é pequeno porque o ARM9, que responde por 81,6% das instruções aposentadas, continua todo no interpretador. O banco ARM7 prova o mecanismo e abre o caminho para o banco que importa, o `arm9_main`, de 79,5 MB de texto. Antes de pagar essa compilação de cerca de 2 h, o número do aparelho decide: se o console entregar a mesma proporção entre AOT e interpretador, o próximo passo é `arm9_main`; se o ARM7 nativo quase não mexer no tempo de parede no aparelho, o gargalo é outro e mexer em banco não é a alavanca.

Artefatos: `build\console\aot\` (`saida-aot.txt`, `dispatch-aot.log`, `resumo-aot.json`, `save-aot.bin`, `pc-quente-aot.csv`, `quadro-240-A.png`, `quadro-240-B.png`).

## 11. O banco ARM9 inteiro não cabe no orçamento de memória do 3DS (medido)

Esta é a etapa que parecia só mais uma compilação e virou o limite duro do projeto. O `arm9_main` é o banco que importa: 81,6% das instruções aposentadas passam por ele. Compilado para ARM11 com `-Os`, ele dá 61,6 MB de texto e 33 objetos; linkado junto com o resto, o app fica com esta conta:

| seção | bytes | MB |
|---|---|---|
| `.text` | 95.405.360 | 91,0 MiB |
| `.data` | 317.796 | 0,30 MiB |
| `.bss` | 25.985.404 | 24,8 MiB |
| total em memória (dec) | 121.708.560 | 116,1 MiB |
| pacote `.3dsx` | 96.568.428 | 92,1 MiB |

O app empacota e o Azahar carrega. Ele morre cerca de 2,9 s depois de iniciar, sem mensagem de erro do kernel, e a causa só apareceu com `std::set_terminate` mais marcadores dentro do `bus_init()`:

- a exceção é `std::bad_alloc`;
- o primeiro passo do `bus_init()` que aloca, `g_main_ram.assign(4u*1024*1024, 0)`, é onde ela estoura;
- o vetor está construído e vazio (`0 / 0 / 00000000`), então não é lixo de bss nem construtor que não rodou;
- no mesmo instante, `malloc(4 MB)` cru passa e `operator new(4 MB)` falha. Não é falta de memória contígua: é o processo no teto.

O teto, medido alocando de verdade até o `malloc` recusar:

| ponto | break do heap (`sbrk(0)`) | leitura |
|---|---|---|
| primeira linha do app | `0x08389000`, 137.924.608 B | já 15,5 MiB acima do fim da imagem |
| depois de alocar até falhar | `0x083CA000`, 138.190.848 B | o próximo bloco de 256 KB falha |
| teto do processo | `0x08400000`, 138.412.032 B | 131,0 MiB a partir de `0x00100000` |

A conta fecha: 116,1 MiB de imagem mais 15,5 MiB que a inicialização da libctru e a montagem do SD já tinham comido deixam 0,5 MiB livres, e o boot do runtime pede 8,7 MB só de vetores no `bus_init()`. Faltam cerca de 8 MiB, e não é um bug a consertar: é orçamento. No aparelho o teto é o mesmo ou menor, porque a região de aplicativo do New 2DS XL é de 124 MiB e a imagem já ocupa 116,1 MiB dela.

Para comparação, a build que roda é a de banco ARM7 apenas: 32,9 MB de imagem em memória, folga de sobra, 240 quadros medidos. O que não cabe é o banco grande.

Três saídas, com o que já está medido em cada uma:

1. **Encolher o bss, 24,8 MiB hoje.** Quase tudo é diagnóstico: `g_prev_pc` 3,1 MB, `nds_pc_detail::g_table` 3,1 MB, `g_gx_run_trace` 2,1 MB, `g_live` 0,92 MB, `g_card_trace` 0,92 MB, `g_insn_trace` 0,79 MB, `g_vram` e `g_vram_written` 0,67 MB cada, `g_dispatch_cache` e `g_reg_changes` 0,52 MB cada, mais os anéis menores, uns 18 MB no total. O script `encolhe-bss.py` já existe e reduz 4 TUs para os tamanhos de console (5,08 MB de bss nos quatro); falta estender as macros aos arrays acima. Cortar 10 MiB de bss resolve a conta.
2. **Compilar o banco ARM9 com `-ffunction-sections` e linkar com `--gc-sections`**, com a tabela de despacho filtrada pelos PCs quentes. Aí o linker joga fora a função que não está registrada, e o custo em texto passa a ser proporcional à cobertura que se quer, não ao módulo inteiro. O dado para escolher o corte já existe: `pc-quente.csv` e `custo-por-banco.py`.
3. **Banco ARM9 parcial, por faixa de endereço.** É a versão conservadora da ideia 2, sem mexer na compilação: registrar só as funções de uma região quente.

Nenhuma das três foi executada. O número que falta para escolher entre elas é o mesmo: quantos MiB de texto compram quantos por cento de cobertura, e isso sai do `pc-quente.csv` sem rodar nada.

## 12. Banco ARM9 parcial: o que cabe, quanto rende e onde a parede passou a ficar (medido)

A saida 3 da secao 11 foi executada, com uma faca melhor que faixa de endereco: o
proprio perfil do console. O `banco-hot-arm9.py` junta tres dados que ja estavam no
disco, sem recompilar banco nenhum:

- as 756.168 amostras de entrada de despacho do ARM9 da rodada de 240 quadros
  (`build\console\aot\pc-quente-aot.csv`);
- a tabela de despacho gerada (`arm9_main_dispatch.c`), que da o endereco e o modo de
  cada funcao;
- o tamanho de cada funcao dentro de cada uma das 33 fatias ja compiladas com `-Os`
  (`nm --print-size` em `build\bancos-os-arm11`).

Cada amostra e atribuida a funcao que a contem, cada funcao a fatia que a define, e as
fatias entram em ordem decrescente de amostras ate passar da cobertura pedida:

| fatia escolhida | amostras | texto | acumulado |
|---|---|---|---|
| `arm9_main_05` | 493.089 | 2.007,3 KB | 65,2% |
| `arm9_main_02` | 85.990 | 2.286,9 KB | 76,6% |
| `arm9_main_00` | 85.462 | 1.826,2 KB | 87,9% |
| `arm9_main_31` | 28.255 | 34,3 KB | 91,6% |

Quatro fatias de 33, 264 funcoes, 10.732 linhas de tabela, 6,01 MB de texto. O script
emite `port3ds/port_dispatch_arm9_hot.cpp`, que define `g_dispatch_arm9_main` e
`g_dispatch_arm9_main_len` com a mesma ABI da tabela do recompilador, com `validation`
nula: a ROM e imutavel, e o contrato de `dispatch_lookup.h` diz que linha sem validacao
vale sempre. Com isso `port_title_banks.cpp` nao mudou uma linha e as fatias nao foram
recompiladas, so linkadas.

Tamanho do build que está no cartão, medido com `arm-none-eabi-size` em 11/12 16:44
(chip de 64 KB e teto configurável, seções 5.1 e 5.2): texto 13.344.256 B, data 124.372 B, bss
25.989.412 B, dec 39.458.040 B (37,6 MiB). Os pacotes saem com 13.632.348 B (`.3dsx`)
e 6.409.152 B (`.cia`), contra 121,7 MB de dec no build com o banco inteiro. Antes do conserto das telas os mesmos pacotes eram 13.636.236 B e 6.411.712 B.

### Os tres builds, 240 quadros cada, mesmo Azahar

| build | tabelas registradas | linhas | texto | dec | 240 quadros | media | ns por instrucao ARM9 |
|---|---|---|---|---|---|---|---|
| sem banco | 0 | 0 | - | - | 138,57 s | 1,73 fps | 7.256 (derivado) |
| banco ARM7 | 1 | 6.866 | 5,06 MB | 32,9 MB | 127,89 s | 1,88 fps | 6.697 |
| ARM7 + ARM9 parcial | 2 | 17.598 | 11,1 MB | 39,5 MB | **76,03 s** | **3,16 fps** | **3.981** |

O que mudou nao foi o jogo, foi onde ele roda. O ARM9 sai de 100% interpretado para
88,33% em codigo nativo:

| CPU | instrucoes no total | pelo interpretador | nativo | nativo % |
|---|---|---|---|---|
| ARM9 | 19.096.628 | 2.227.611 | 16.869.017 | 88,33% |
| ARM7 | 4.304.743 | 2.632.805 | 1.671.938 | 38,84% |
| os dois | 23.401.371 | 4.860.416 | 18.540.955 | 79,23% |

Tres conferencias de que o resultado e o mesmo jogo e nao outro caminho:

- **fluxo de instrucoes identico**: `insn9=19.096.628` e `insn7=4.304.743` iguais aos do
  build de banco ARM7 e aos do build sem banco. O codigo nativo nao mudou o que o
  guest executa, so onde;
- **quadro 240 identico pixel a pixel**: SHA-1 `5E431E1E462B` na tela A e
  `C641AF86DCF1` na tela B, iguais aos do build de banco ARM7;
- **save**: 8.192 B gravados, SHA-1 `5e2b96c1...`, releitura do cartao SD com 0 bytes
  diferentes (`CONFERE`). Este numero e do chip de 8 KB, anterior a secao 5.1; com o
  chip certo sao 65.536 B.

### O ganho esta na carga, e a parede mudou de lugar

Fatiando a mesma execucao por janela de quadros, o numero que importa aparece:

| janela | banco ARM7 | ARM7 + ARM9 parcial | razao |
|---|---|---|---|
| quadros 1 a 60 (carga e boot) | 101,69 s | 50,52 s | 2,01x mais rapido |
| quadros 60 a 120 | 6,36 fps | 6,52 fps | empate |
| quadros 120 a 180 | 6,80 fps | 6,97 fps | empate |
| quadros 180 a 240 (laco do titulo) | 7,59 fps | 7,83 fps | empate |

Ou seja: o banco ARM9 cortou a fase de carga pela metade e nao mexeu no laco que roda
depois. A razao esta na contagem: entre o quadro 210 e o 240 o guest avanca 2.878
instrucoes de ARM9 e 9.910 de ARM7 por quadro, e cada quadro leva 130 ms. Mesmo se
todas essas instrucoes fossem interpretadas a 66,9 ns (o numero medido no console), a
CPU custaria 0,86 ms do quadro, menos de 1%. O resto do quadro e a camada de
plataforma: rasterizacao do GPU2D (192 linhas por quadro, `threaded=0 inline=46080`),
copia de VRAM, upload de textura e audio.

Consequencia pratica para o proximo passo: mais banco AOT nao compra quadro. Passar de
91,6% para 95,2% custa duas fatias a mais (3,9 MB de texto) e economiza, no maximo, as
2,2 milhoes de instrucoes ARM9 que sobraram no interpretador, 0,15 s dos 76 s
(0,2% do total). O que compra quadro e o caminho de renderizacao por linha do GPU2D.

### O que ainda nao esta medido neste build

- **nada foi rodado no aparelho**: o build parcial existe e roda no Azahar, mas o
  console estava com as portas 5000 (FTPD) e 17474 (hbmenu) fechadas na hora da
  medicao, entao nao houve envio nem execucao la. O `.cia` tambem nao foi instalado;
- **o laco do titulo em 8 fps nao foi comparado com o console**: os 7,83 fps da ultima
  janela sao do Azahar nesta maquina, e o numero equivalente no New 2DS XL ainda nao
  existe para este build.

## 13. Onde vao os 305 ms de um quadro (medido no emulador)

O build parcial de 91,6% roda 240 quadros em 76,03 s, ou 3,16 fps, o que da
**316,8 ms por quadro**. A pergunta que sobrou da secao 12 e onde esse tempo
esta. O motor do ndsrecomp ja tem os medidores embutidos, so nao tem quem os
ligue: no PC as flags vem de variavel de ambiente, e no console nao existe shell
nem linha de comando. A correcao foi de tres linhas no `main-3ds.cpp`, ligando
`NDS_PROFILE_SCHED` e `NDS_PROFILE_GPU` com `setenv()` antes da primeira chamada
do motor (as flags sao lidas uma vez, na inicializacao estatica de cada modulo),
mais um bloco que imprime o resumo no fim, no lugar de `nds_profile_report()` em
stderr, que no 3DS nao vai para lugar nenhum.

### O medidor custa mais que o medido

Duas rodadas, mesmo build, mesmo Azahar, 240 quadros:

| modo do `NDS_PROFILE_SCHED` | parede | trabalho atribuido | observacao |
|---|---|---|---|
| sem perfil | 76,03 s | nenhum | linha de base |
| 1 rodada em 1009 | 77,87 s | 129,17 s | amostra de 1.009 rodadas |
| `exact` (toda rodada) | 142,88 s | 132,37 s | 1.017.486 rodadas |

Os dois modos concordam no total atribuido (129,17 s contra 132,37 s), o que diz
que a amostragem de 1 em 1009 nao estava viesada. Mas os dois estouram a parede
sem perfil: 130 s de trabalho atribuido em 76 s de relogio. O motivo e que cada
medida le o relogio duas vezes, e sao 1.017.486 rodadas, entao ~50 s do total
atribuido **e o proprio medidor**. Serve para comparar fatias dentro da mesma
rodada, nao para dizer quanto tempo uma fatia leva em segundos absolutos.

### As fatias

Rodada `exact`, com a ressalva acima (percentual da soma atribuida, nao da parede):

| fatia | segundos atribuidos | % de 132,37 s |
|---|---|---|
| slot do ARM9 | 38,91 | 29,4% |
| dispositivos | 51,54 | 38,9% |
| slot do ARM7 | 20,72 | 15,7% |
| proximo evento | 6,67 | 5,0% |
| troca de contexto | 1,26 | 1,0% |

Dentro de "dispositivos": display 17,26 s (13,0%), SPU 4,95 s, RTC 4,51 s,
evento de sistema 3,80 s, Wi-Fi 3,49 s. E dentro de "display" esta a rasterizacao
do 2D, que tem medidor proprio e barato, esse confiavel:

```
GPU2D profile: 8,23 s (A 4,27, B 3,95, OBJ 1,45) em 46.080 linhas;
               quadro direto 0 frames, classes diretas desligadas em 240/4,27 s A
GPU2D lines:   A text[0..4]=0/30336/0/0/0 sem efeito=19200
```

Sao 46.080 linhas = 240 quadros x 192 linhas, 0,179 ms por linha e **34,3 ms por
quadro, 11,2% dos 305 ms**. Nenhum quadro usou o renderizador direto; as linhas
sao so BG de texto com 19.200 linhas "sem efeito" (fundo vazio) que mesmo assim
custam a varredura.

Conclusao da atribuicao: o AOT nao move o ponteiro (0,15 s de 76 s, secao 12), a
rasterizacao do 2D e 11%, e o resto e custo de host por rodada. Sao 1.017.486
rodadas em 73 s, **72 microssegundos por rodada**, para ~23 instrucoes de guest
em cada uma. O gargalo nao e o codigo do jogo: e o que o port faz em volta dele.

### Duas mudancas medidas, uma que rendeu e uma que nao

| mudanca | 240 quadros | fps | insn9 | sha1 quadro 240 A |
|---|---|---|---|---|
| linha de base (secao 12) | 76,03 s | 3,16 | 19.096.628 | 5E431E1E462B |
| laco quente sem chamada de sistema por rodada | 73,34 s | 3,27 | 19.096.628 | 5E431E1E462B |
| acima + GPU2D com 2 workers | 73,37 s | 3,27 | 19.096.628 | 5E431E1E462B |

**O que rendeu 3,5%:** o laco que roda as rodadas chamava `osGetTime()` e
`scheduler_cpu_terminal_halted()` nas duas CPUs **em toda rodada**, ou seja tres
chamadas de sistema em 1.017.486 iteracoes. Agora confere prazo e CPU parada a
cada 4096 rodadas, o que a 72 us por rodada da uma conferencia a cada ~300 ms; o
prazo de 20 s por quadro continua valendo com folga. 2,69 s a menos, com
`insn9`/`insn7` e o hash do quadro 240 identicos, ou seja, mesmo trabalho e mesma
imagem.

**O que nao rendeu nada:** `nds_gpu2d_set_threaded(true, 2)`, que era a
recomendacao do levantamento do caminho de render. O contador do motor mostra que
o pedido chegou: `threaded=46080 inline=0 helped=44167`, isto e, 96% das linhas
passaram pelos workers. Mas tambem mostra onde o ganho morreu:
`fence_wait=7490,797 ms`, 239 drenos de quadro em 43.882 linhas cercadas. O
`present_both_screens()` le o framebuffer do GPU2D a cada quadro para copiar para
a tela do 3DS, e essa leitura cerca os workers: o host espera ~31 ms por quadro,
que e praticamente os 34 ms de rasterizacao que os workers deveriam economizar.
Ficou no serial (`nds_gpu2d_set_threaded(false, 0)`), com o motivo registrado no
codigo.

### O que isso muda no proximo passo

O caminho de renderizacao do 2D nao e mais candidato: e 11% do quadro e a divisao
entre nucleos nao tira nada dele enquanto a apresentacao for sequencial. O que
sobra como alavanca e o custo por rodada do motor (granularidade da rodada e o
que o slot do ARM9 faz por instrucao), que e codigo do motor, nao do port: mexer
ali e uma frente grande, e antes dela o numero que falta e o do aparelho, porque
tudo nesta secao foi medido no Azahar, que e limitado por instrucoes de host e
nao prediz o New 2DS XL.
## 14. Quanto o console anda: 5,09 fps medidos, e por que a estimativa errou

**O numero do aparelho chegou e e 5,09 fps**, medido na secao 4.4: 3.967 quadros em
778,95 s, com faixas de 4,84 a 5,52 fps depois do boot. Essa sessao nao apertou
botao, entao o que ela mede e a abertura, nao jogo em campo aberto; o escopo esta
na secao 4.4. A estimativa que esta no
resto desta secao dizia "acima de 3 fps, provavelmente 7 a 16 fps", e o chute ficou
1,4 vez acima do real. A estimativa fica aqui porque o metodo dela foi conferido
(o benchmark rodou nas duas maquinas e mediu o fator), e porque o erro tem causa
conhecida: o benchmark mede trabalho de CPU e o port gasta a maior parte do tempo
em coisas que o benchmark nao faz, o despacho do interpretador e o acesso a
memoria fora de cache. O paragrafo final desta secao, sobre L2 e cache, apontava
exatamente para isso antes de existir o numero.

O que vem abaixo e o raciocinio original, mantido como registro de como a
estimativa foi montada: O `bench-3ds/bench.c` roda a mesma
carga nas duas maquinas: quatro camadas de 256x192 em 15 bits com scroll e
mistura, mais 128 sprites de 16x16 com transparencia, 200 quadros por variante,
compilado com `-O2 -march=armv6k`. Ele ja tinha rodado no New 2DS XL com
`speedup` ligado (804 MHz); hoje rodou no Azahar desta maquina, e as duas saidas
sao comparaveis porque medem o mesmo codigo:

| variante da mistura | New 2DS XL (804 MHz) | Azahar nesta maquina | fator |
|---|---|---|---|
| com divisao inteira por pixel | 17,24 ms | 44,60 ms | 2,59x |
| com deslocamento de bits | 6,52 ms | 14,33 ms | 2,20x |
| com tabela de cor de 32 KB | 5,62 ms | 9,17 ms | 1,63x |
| deslocamento, sem speedup | 21,52 ms | 14,33 ms | nao se aplica |

A ultima linha e a prova de que o Azahar nao modela clock de CPU: no console a
mesma carga leva 21,52 ms com o speedup desligado e 6,52 ms ligado, razao 3,30x
(o clock de 268 para 804 MHz), enquanto no emulador as duas medidas dao 14,33 ms,
razao 1,00x. Ou seja, o Azahar roda sempre no clock cheio do modelo e o numero
dele nao muda com a configuracao de speedup.

**O que isso implica:** o Azahar desta maquina e de 1,6 a 2,6 vezes mais lento que
o New 2DS XL em codigo de CPU, entao os tempos por quadro das secoes 12 e 13 sao
pessimistas. Aplicando o fator da variante mais parecida com o port (2,20x):

| janela | Azahar | estimativa no console |
|---|---|---|
| 240 quadros do build parcial | 73,34 s, 3,27 fps | ~33 s, ~7,3 fps |
| regime, do quadro 120 ao 240 | 131 ms por quadro, 7,6 fps | ~60 ms, ~16,6 fps |

**Por que isso e teto e nao previsao:** o caminho quente do port e pesado em
memoria (18 MB de tabelas de validacao do banco AOT, tabelas de pagina do bus,
VRAM), e o 2DS tem 128 KB de L2 contra os varios MB de L3 desta maquina. Cada
acesso que aqui acerta a L3 vira falta no aparelho. O proprio benchmark tem
~475 KB de carga, ou seja, tambem estoura a L2 do 2DS, o que faz dele um proxy
razoavel de trabalho de CPU, mas nao de trabalho de memoria fora de cache. A
estimativa dizia que o aparelho devia ficar acima de 3 fps, provavelmente na casa de
7 a 16 fps. A execucao no console, que ja rodou, deu 5,09 fps: acima do piso de
3 fps que a estimativa prometia, abaixo do centro da faixa. A licao util para a
proxima vez e que benchmark de CPU com carga uniforme superestima, num port como
este, porque o custo por instrucao aqui e dominado pelo despacho e pela falta de
cache, e os dois crescem justamente onde o benchmark nao carrega.

## 15. Entrada do jogo: o port aperta os botoes (medido no emulador)

Até esta build as execuções desenhavam o jogo mas nunca apertavam nada: o laço de
quadros só lia o START para encerrar o app, e o teclado do DS ficava para sempre
em `0x0FFF` (nada apertado). Consequência direta: o save de 8 KB era sempre os
8.192 bytes de `0xFF` de fábrica, porque o jogo não sai da tela de título sem
alguém apertar START, e o item 4 do objetivo (ler de volta um save gravado pelo
jogo) não podia fechar.

O que entrou em `port3ds/main-3ds.cpp`:

| peça | o que faz |
|---|---|
| `aplica_teclas()` | a cada quadro converte os botões do 3DS em máscara do DS e chama `nds_set_key_mask(0x0FFF & ~apertada)`, porque o teclado do DS é ativo em nível baixo |
| toque | `hidTouchRead` convertido de 320x240 para as 256x192 do DS e entregue por `nds_set_touch(x, y, true)` |
| `teclas.txt` | roteiro opcional no cartão SD, uma linha por evento (`quadro mascara`), para automatizar uma sessão sem ninguém apertando nada |
| SELECT | encerra a sessão; START virou tecla do jogo, porque a tela de título pede START |
| `[save-vivo]` | de 60 em 60 quadros compara o hash do save do cartucho e regrava `save.bin` no quadro em que ele muda |

**Prova de que a entrada chega ao jogo.** Dois experimentos com o mesmo `.3dsx`,
a mesma ROM e o mesmo save de fábrica, mudando só a existência do `teclas.txt`:

| execução | quadro 240 | quadro 600 | quadro 1200 |
|---|---|---|---|
| sem roteiro (nenhuma tecla, nunca) | logo CAPCOM, sha1 `5E431E1E462B` | logo Okamiden, sha1 `701B7B941136` | logo Okamiden, sha1 `701B7B941136` |
| com roteiro (START no quadro 2, A por 3 quadros a cada 20) | logo CAPCOM, sha1 `5E431E1E462B` | logo Okamiden, sha1 `701B7B941136` | narração de abertura, sha1 `FA077B88CA83` |

Até o quadro 600 as duas execuções são idênticas pixel a pixel, o que mostra
duas coisas ao mesmo tempo: o port é determinístico de uma execução para outra e
a passagem da logo da CAPCOM para a logo do Okamiden é cronometrada, acontece
sem entrada nenhuma. No quadro 1200 as duas se separam: com o roteiro o jogo está
dentro da introdução, com a caixa de texto "The tale I will tell you is all that I
know.", enquanto a sem roteiro continua parada na logo do Okamiden, para sempre.
A leitura correta é que a logo do Okamiden espera entrada, e a única variável
entre as duas execuções é o roteiro. Qual botão tira o jogo da logo foi medido
depois, na seção 15: é o A, e o START durante a introdução volta para a logo.

| artefato | caminho |
|---|---|
| log da execução com roteiro | `build\console\entrada\saida-com-teclas.txt` |
| log da execução sem roteiro | `build\console\entrada\saida-sem-teclas.txt` |
| quadro 1200 com entrada (tela de cima) | `build\console\entrada\quadro-1200-A.png` |
| quadro 1200 sem entrada (tela de cima) | `build\console\entrada\semteclas-1200-A.png` |

**Velocidade nas duas execuções, para não confundir com ganho:** a execução com
roteiro fez 1.740 quadros em 407,22 s (4,28 fps) e a sem roteiro fez 1.200 em
327,49 s (3,66 fps). A comparação não mede custo da entrada: as duas passam por
fases diferentes do jogo (logos são mais baratas que a introdução) e a primeira
foi interrompida no meio. O que vale como medida de velocidade continua sendo a
seção 13, com 240 quadros e perfil ligado.

**O save continua em branco e isso é o esperado.** As duas execuções terminaram
com `[save] 8192 bytes flush=1 dirty=0 sha1=5e2b96c1...` e `[releitura] ...
CONFERE (0 bytes diferentes)`, e o `[save-vivo]` do quadro 60 registrou o mesmo
hash. Ou seja: o caminho arquivo para cartucho e volta está provado, e o save
gravado pelo jogo depende de uma sessão que chegue a um ponto de salvamento, que
é o que o console faz agora que dá para jogar.

**A cobertura do banco AOT cai quando o jogo sai do título (medido).** É o outro
lado de abrir a entrada: com o jogo andando, ele executa código que não estava na
amostra de 240 quadros usada para escolher os shards quentes. A divisão por CPU
que o `dispatch_misses.log` imprime, no último registro de cada execução:

| execução | CPU | instruções | no interpretador | em código nativo |
|---|---|---|---|---|
| 240 quadros, só o título (seção 12) | ARM9 | 19.096.628 | 11,67% | 88,33% |
| 1.200 quadros, título até o logo parado | ARM9 | 37.385.569 | 23,16% | 76,84% |
| 1.740 quadros, título até a narração | ARM9 | 50.149.701 | 25,83% | 74,17% |
| 1.200 quadros, título até o logo parado | ARM7 | 28.385.077 | 76,80% | 23,20% |
| 1.740 quadros, título até a narração | ARM7 | 24.411.899 | 63,78% | 36,22% |

Leitura: o banco ARM9 cobre 88% das instruções no título e 74% na introdução, e o
ARM7 oscila entre 23% e 36% dependendo da fase (o código que o jogo copia para a
WRAM fica fora do AOT de qualquer jeito). Isso não invalida a estimativa da seção
14, mas mostra que ela é teto do título: com o jogo em gameplay a fatia nativa
tende a cair mais, e o número do console vai refletir isso. A correção barata
existe e é a mesma receita do banco atual: rodar uma sessão de gameplay, colher o
`pc-quente.csv` e recompilar os shards quentes com essa amostra.

**A build que está no cartão não roda com o perfil ligado.** `PORTA_PERFIL` e
`PORTA_SONDAS` ficam em 0 no build empacotado (o `defines-arm11.txt` não traz
`-DPORTA_PERFIL=1`): o perfil exato custaria 142,88 s contra 76,03 s nos mesmos
240 quadros, quase o dobro, e um número de fps medido com ele não valeria. O que
continua ligado é o `pc-quente.csv`, que saiu com 80.110 bytes e 113.125 amostras
na execução de 1.740 quadros.

**Recompilar o banco quente a partir de uma sessão de gameplay é uma linha, e já
está testado.** O `banco-hot-arm9.py` passou a aceitar `BANCO_PERFIL` e
`BANCO_SAIDA` no ambiente, e o `pc-quente.csv` do console tem exatamente o
formato que ele lê (`cpu,pc,hits` com o PC em hexadecimal). Ensaio com o perfil
da execução de 1.740 quadros, apontando a saída para um arquivo descartável: 90%
das amostras exigiriam 14 fatias e 26,52 MB de texto, contra as 4 fatias e os
13,35 MB de texto do banco atual, que cobrem 91,62% do perfil do título. Ou seja,
o código do gameplay é mais espalhado e o banco seguinte é maior, mas ainda
cabe: a imagem atual soma 39,47 MB e a que falhou no `bus_init` tinha 121,7 MB.
Não fiz essa troca, porque depende de uma sessão de gameplay colhida no aparelho
e da conferência de memória que só o console dá.

**A introdução não começa sozinha, precisa de um A, e depois anda por conta própria (11/12, 17:20 a 20:00).** Sete corridas no Azahar com o build de 64 KB, todas pelo `probe-teclas.py`, que escreve o `teclas.txt` no cartão emulado, sobe o `.3dsx`, espera o log fechar e converte em PNG os quadros colhidos:

| corrida | roteiro | quadros | tempo | fps | onde parou |
|---|---|---|---|---|---|
| `sonda\saida-hot.txt` | START no 2, A de 20 em 20 | 1.300 | 309,05 s | 4,21 | narração de abertura (`quadro-1300-A.png`) |
| `sonda\saida-avanco.txt`, 1ª | A de 20 em 20 até o 2.400 | 2.400 | 629,87 s | 3,81 | storyboard do Orochi (`sonda\quadro-2400-orochi-A.png`) |
| `sonda\saida-avanco.txt`, 2ª | A de 20 em 20 até o 1.380 e A segurado do 1.400 | 3.102 | 902 s (limite de 900 s do `probe-teclas.py` da época) | 3,44 | a mesma cena do Orochi, imagem idêntica |
| `sonda\saida-skip.txt` | START de 60 em 60 quadros do 1.380 ao 2.400 | 2.400 | 672,14 s | 3,57 | logo do Okamiden com o copyright da Capcom |
| `sonda\saida-start.txt` | START de 20 em 20 quadros do 100 ao 2.600 | 2.600 | 727,90 s | 3,57 | a mesma logo, e a tela não mudou do quadro 1.200 ao 2.600 |
| `sonda\saida-nada.txt` | nenhum botão, sem `teclas.txt` | 2.400 | 672,16 s | 3,57 | a mesma logo, e os quadros 600, 1.200 e 2.400 saíram idênticos |
| `sonda\saida-avanco.txt`, final | A de 20 em 20 até o 1.380 e A segurado do 1.400 | 12.000 | 3.484,72 s | 3,44 | ainda na introdução ilustrada (`quadro-12000-A.png`) |

A corrida de controle, que não apertou botão nenhum, é a que separa as duas hipóteses: os quadros 600, 1.200 e 2.400 saíram **pixel a pixel iguais** (`sha256 c44838dd66077ce8...` nos três), e o log dela bate com o da sessão do console no aparelho, que também não teve entrada: no quadro 2.400 o `insn9` do emulador é 46.301.619 contra 46.301.645 do console, 26 instruções de diferença em 46 milhões, e o `pc9` das duas é o mesmo laço `02008EA0`. Sem entrada, o jogo fica na logo indefinidamente; o `insn9` praticamente igual mostra que o emulador está no mesmo ponto do console, e não que o jogo trave por falta de algo no port. Com A desde o quadro 20, a tela sai da logo por volta do quadro 1.300 e entra na narração. Quem **começa** a introdução é o A; a partir daí ela anda sozinha: a corrida de 12.000 quadros manteve A segurado desde o 1.400, ou seja um aperto só, e mesmo assim a imagem mudou do quadro 2.400 ao 12.000.

Essa corrida final mediu o tamanho do problema: 12.000 quadros são 3,3 minutos de jogo, custaram 58 minutos de relógio no emulador, e no quadro 12.000 a introdução ainda estava na ilustração (`sha256 d221de4364ed036c...`). Ou seja, a introdução do Okamiden dura mais de 3,3 minutos de jogo e o fim dela ainda não foi observado; no aparelho, a 5,09 fps, esses mesmos 3,3 minutos custam uns 39 minutos de relógio.

**A introdução depois vira cena 3D, e aí o custo por quadro explode: 0,67 fps medidos (11/12, 20:02 a 21:52).** A corrida de 24.000 quadros rodou 18.045 quadros antes de eu interrompê-la, e a razão de parar está no ritmo, não no resultado: até o quadro 16.400 ela andava de 3,3 a 3,7 fps, e dali em diante ficou entre 0,66 e 0,75 fps por 32 minutos seguidos. Não é o emulador engasgando, é o trabalho por quadro que muda de ordem de grandeza: o `insn9` andava a uns 7 mil instruções por quadro na parte ilustrada e passou a uns 223 mil na cena 3D, 32 vezes mais, e o `pc9` saiu do laço `02008EA0` para dezenas de endereços diferentes, com passagens pelo BIOS (`FFFF0018`, `FFFF06F8`). A tela nesse trecho, colhida sem parar a emulação, está em `build\console\sonda-3d\emulador-portico-17220.png`: o portal torii vermelho com o céu carregado, desenhado em 3D e em cores certas.

O `dispatch_misses.log` da mesma corrida mostra por que essa cena é cara: no quadro 18.000 só 27,592% das instruções passaram pelo código recompilado, somando as duas CPUs (ARM9 36,732%, ARM7 18,922%), contra 65,367% no quadro 960 da parte ilustrada. Foram 663.900.849 de 916.887.470 instruções pelo interpretador, com 21.696.974 entradas no tier3, contra 8,4 milhões de entradas no ARM9 e 13,3 milhões no ARM7. É o pior número de AOT do port até aqui, e ele aponta um alvo de otimização concreto: o banco AOT mal cobre o código que a cena 3D chama, sobretudo no ARM7.

**O que isso muda para o aparelho.** A parte ilustrada roda a 5,09 fps medidos no console (seção 4.4), e a cena 3D custa umas 4,9 vezes mais por quadro no emulador. Se a proporção valer no aparelho, o que eu **não medi**, a cena 3D fica abaixo de 1 fps no console. A consequência prática é direta e desagradável: chegar ao primeiro ponto de save a pé leva horas de relógio, e o que falta na etapa 4 não é código, é tempo de jogo. A medição desta corrida é do emulador com o mesmo `.3dsx` do cartão; a queda de fos no aparelho é dedução, não medida, e está marcada como tal.

Por causa disso o roteiro que vai para o cartão mudou duas vezes. A versão que está no cartão desde 11/12 20:05 tem dois ritmos e ocupa as 256 linhas do `kRoteiroMax` (`port3ds\main-3ds.cpp:85`), sendo 2 de comentário e 254 de aperto: A em toques de 3 quadros a cada 20 até o quadro 200, que é o que tira o jogo da logo, e do 200 em diante um toque de A a cada 200 quadros até o 23.603, ou 6,5 minutos de jogo. O `gerar-teclas-avanco.py` é quem gera (`CORTE = 200`, `PASSO_FROUXO = 200`), e a razão do segundo ritmo é não deixar o jogo parado esperando um aperto enquanto o 3DS não está na mão; A não move o personagem, então o direcional continua sendo de quem estiver jogando. A versão anterior, de 140 linhas, parava no quadro 1.383 e foi substituída justamente porque durante o jogo o port não apertava mais nada.

**START durante a introdução não pula para o jogo: volta para a logo (medido duas vezes).** A corrida `skip`, que apertou START a cada 60 quadros do 1.380 ao 2.400, terminou o quadro 2.400 na logo do Okamiden com o copyright da Capcom, não no storyboard e muito menos no jogo. A corrida `start`, que apertou START a cada 20 quadros do 100 ao 2.600, terminou no mesmo lugar, e mais: os quadros 1.200 e 2.600 saíram idênticos, ou seja, 1.400 quadros congelados na logo com START sendo apertado o tempo todo. A leitura que os dados sustentam é que a sequência ilustrada é a atração do jogo e que START durante ela reinicia a sequência, o que também explica por que a sessão do console, sem botão nenhum, ficou 3.967 quadros na tela de título. Por isso o `LEIA-ME.txt` do cartão pede uma coisa só: quando a introdução começar, não apertar START.

**A logo azul não existe: era o conversor de PNG da sonda, e está corrigido (medido).** O erro de cor tinha duas pontas separadas. O port grava os despejos em R,G,B desde que o `dump_screen_rgb` passou a ler o pixel `0x00RRGGBB` direto do framebuffer da GPU2D (`port3ds\main-3ds.cpp:402`), e a tela do 3DS sempre recebeu os canais certos, porque o `blit_ds_screen` escreve B, G, R na ordem do `GSP_BGR8_OES` (`port3ds\main-3ds.cpp:341`). O `probe-teclas.py` decodificava esses bytes como B,G,R, e a troca de vermelho por azul que apareceu no fórum de evidências era isso. Corrigida a decodificação, o quadro 600 do emulador e o quadro 1.200 do console ficaram **idênticos pixel a pixel: 0 de 49.152 pixels diferentes**, com o print do aparelho preservado em `build\console\telas\console-1200-cima.png` e o do emulador em `build\console\sonda-corrigido\quadro-600-A.png`. A comparação está no `confere-telas.py`. As imagens colhidas antes da correção (`sonda\quadro-2400-orochi-A.png`, `sonda\quadro-12000-A.png` e os quadros da corrida `start`) ficaram como estavam, com vermelho e azul trocados só na conversão; o conteúdo delas é o mesmo e as conclusões acima não mudam, porque a comparação que as sustenta foi feita entre despejos decodificados do mesmo jeito.

**O cartão ficou pronto para a rodada, e o estado foi conferido por listagem.** O `estagiar-console.py` apagou as 14 imagens da rodada anterior, enviou `teclas.txt` (2.020 B, 256 linhas), `quadros.txt` (200000), `limite-min.txt` (360) e `LEIA-ME.txt` (4.612 B, 79 linhas), e conferiu cada tamanho no cartão e que não sobrou saída velha: fechou com `ESTAGIADO`. A listagem de `/okamiden` às 20:30 mostrou esses quatro arquivos e nada mais, sem `saida.txt` nem `save.bin`, que é o estado de uma pasta que ainda não rodou. A pasta `/3ds/okamiden` recebeu a mesma cópia do `LEIA-ME.txt` pelo `ftp-enviar.py`. O `LEIA-ME.txt` novo explica o avanço automático de dois ritmos, o passo a passo da rodada, o que não apertar e o que fazer se a introdução demorar. O que falta agora é a sessão em si: chegar ao primeiro ponto de gravação do capítulo 1 e salvar pelo menu do jogo.

**O teste de threading do GPU2D foi revertido.** A build com dois workers deu
73,37 s para 240 quadros contra 73,34 s com a rasterização serial, com
`fence_wait=7.490,797 ms` e `captures_applied=0`: o `present_both_screens()` lê o
framebuffer a cada quadro e fecha os workers antes de qualquer ganho. O
`boot_machine()` voltou a chamar `nds_gpu2d_set_threaded(false, 0)`.

## 16. A tela do 3DS: geometria, formato e as três causas (medido)

O port desenha o quadro do DS direto no framebuffer de cada tela do 3DS, sem GPU e sem citro2d: lê os 256x192 da GPU2D emulada e escreve byte a byte. Esse caminho errou três vezes seguidas, e cada erro escondia o seguinte, então fica registrado com a medida que resolveu cada um.

**Geometria, medida no aparelho emulado com o app rodando.** Uma linha `[fb]` temporária no boot imprimiu o que `gfxGetFramebuffer` devolve:

| tela | largura | altura | formato no boot | endereço |
|---|---|---|---|---|
| cima | 240 | 400 | 1 (`GSP_BGR8_OES`, 3 B/pixel) | 0x30000000 |
| baixo | 240 | 320 | 2 (`GSP_RGB565_OES`, 2 B/pixel) | 0x30119400 |

As duas vêm em **retrato**, com 240 de largura, e não na proporção da tela (400x240 e 320x240). O framebuffer é o quadro deitado: a posição de um pixel do quadro é `x * 240 + (239 - y)`, para as duas telas, com `x` na horizontal da tela e `y` na vertical. Faltava a inversão na primeira tentativa e a imagem saiu de ponta a ponta invertida: no print, "CAPCOM" apareceu como "MOTdAC". Achada a inversão, a tela de cima ficou certa e a de baixo não.

**A tela de baixo em RGB565.** O `consoleInit(GFX_BOTTOM, ...)`, que existia para mostrar o texto do boot, deixa a tela de baixo em 2 bytes por pixel, e o blit escreve 3. Cada pixel nosso invadia o vizinho: no print, a tela de baixo saiu rosa com "Nintendo" três vezes, listrado. Trocar o formato depois do boot não resolve: `gfxSetScreenFormat(GFX_BOTTOM, GSP_BGR8_OES)` devolveu o **mesmo endereço** 0x30119400, ou seja o buffer não foi realocado, e o sintoma continuou idêntico por duas builds. A saída foi subir as duas telas já em BGR8, `gfxInit(GSP_BGR8_OES, GSP_BGR8_OES, false)`, o que custa o console de texto: ele sai de cena e o log vai só para o arquivo. `gfxSetDoubleBuffering(false)` nas duas telas continua necessário depois do `gfxInit`.

**Conferência visual, no emulador com a mesma build do cartão.** `build\console\telas-corrigidas.png`: CAPCOM em pé na tela de cima, esticado para 320x240 e centralizado, com 40 pixels pretos de cada lado; "Licensed by Nintendo" em pé na tela de baixo, branco sobre branco, ocupando os 320x240 inteiros. As duas telas do DS são esticadas de 256x192 para 320x240, sem manter a proporção, porque 320/256 = 1,25 e 240/192 = 1,25 são o mesmo fator: a proporção do DS é preservada.

**Custo medido da mudança:** zero. 240 quadros em 75,17 s (3,19 fps) e 180 quadros em 67,46 s (2,67 fps) contra 76,03 s (3,27 fps) da build anterior nos mesmos 240 quadros, dentro da variação entre execuções. O blit continua sendo cópia por pixel na CPU.

**Efeito colateral aceito:** a tela fica preta durante o boot, uns 50 s, porque não existe mais texto na tela. O diário sai em `sdmc:/okamiden/saida.txt` e o `stdout`/`stderr` do motor é redirecionado para lá no primeiro quadro da tela de baixo, senão o `io.cpp` do motor pinta a mensagem de save por cima do jogo.

## 17. Como ler o log do aparelho, linha por linha

Tudo o que o port faz vira linha em `sdmc:/okamiden/saida.txt`. O `stdout` e o `stderr` são redirecionados para esse arquivo assim que o primeiro quadro aparece, porque o texto na tela sujava a imagem do jogo (seção 16). Cada prefixo tem um dono no código, e é isso que permite dizer onde uma execução parou sem adivinhar. A numeração abaixo é do arquivo `port3ds/main-3ds.cpp` desta árvore, com 1.309 linhas em 12/12 17h45. Ela já esteve deslocada duas vezes, porque cada seção nova empurra o arquivo para baixo, então o `confere-marcadores.py` compara a tabela com o fonte e reprova quando um número deixa de apontar para a linha que escreve o prefixo; hoje os 17 prefixos e as 32 referências de linha da tabela batem.

| prefixo | o que diz | onde sai |
|---|---|---|
| `[okamiden-3ds] inicio` / `memoria livre antes do boot` | o app subiu e quanto o sistema diz que sobrou da região de aplicação. `0 KB` no aparelho, `4165632 KB` no Azahar: é a impressão digital de onde a execução aconteceu | 1186, 1187 |
| `[rom] arquivo` / `mapeada por pagina` / `sha1=` | qual ROM foi aberta, quantos bytes foram mapeados por página e o hash do que foi lido. Prova que o jogo que rodou é a ROM limpa `ddc0a844` | 1219, 559, 1250 |
| `[boot] direct boot aplicado (PC=...)` | o ponto de entrada que o boot direto aplicou, `PC=02000800` no Okamiden | 604 |
| `[aot] N banco(s) registrado(s)` | quantas tabelas de despacho entraram no AOT e quantas funções a do ARM7 tem. Sem esta linha não há como atribuir o que rodou nativo | 1259, 1262 |
| `[marco] ...` | marcos do boot (`bus_init`, `bios` carregada, `io_reset`, `fw_reset`). A última delas é onde o boot parou, se parar | 525 a 548 |
| `[fw] imagem gerada: N bytes` | a imagem de firmware que o boot direto montou em memória, `131072` bytes no Okamiden. Se o boot parar antes, é esta a última linha e o número que diz se a montagem chegou ao fim | 522 |
| `[teclas] sem roteiro` / `N evento(s) carregado(s)` | se havia um `teclas.txt` no SD e quantos eventos ele trouxe. Sem o arquivo, quem aperta é você; é essa linha que diz se o roteiro automático entrou | 152, 180 |
| `[q] N pc9=... pc7=... insn9=... insn7=...` | **um por quadro**: em que PC cada CPU estava e quantas instruções já aposentou. A última linha `[q]` do arquivo é literalmente o último quadro executado | 755 |
| `[quadros] N em T s = F fps` | o placar, a cada 30 quadros. É a medida de frames no aparelho | 782 |
| `[tier3] cpu=... entradas=... instrucoes=...` | quantas foi para o interpretador, por CPU. Cruzado com `[quadros]` dá a divisão AOT contra interpretador | 807 |
| `[tempo] round=... arm9=... arm7=... devices=...` | o perfil do escalonador, quando a build é feita com `PORTA_PERFIL=1`. Na build que está no cartão esta linha sai zerada de propósito: perfil ligado dobra o tempo de quadro | 842 a 863 |
| `[save] ... dirty=... sha1=...` / `[save-vivo]` | o snapshot do save (65.536 B desde a seção 5.1, 8.192 B antes dela) e o momento em que o jogo marca o cartucho como sujo. `dirty=1` é o que prova que o jogo gravou, e não que o port copiou o estado de fábrica | 885, 922, 930 |
| `[releitura] ... bytes do cartao SD voltaram ao cartucho` | o port injetou de volta no cartucho o save que estava no SD e conferiu byte a byte. É a prova da etapa 4 | 1001 |
| `[quente] N entradas de cobertura` / `pc-quente.csv` | o mapa de PCs quentes daquela execução, que alimenta o ranking de bancos | 1020, 1043 |
| `[laco] quadros a rodar` / `teto de tempo` / `orcamento esgotado` / `SELECT pressionado` / `CPU parou no quadro N` | por que o laço terminou. `CPU parou` vem junto com um `[estado] desistiu` que traz o retrato do escalonador: ciclos por CPU, parado, próximo evento | 1268, 695, 701, 712, 739 |
| `[fim] N quadros em T s` / `[resumo] gravado` | o fecho da sessão e o `resumo.json` com os mesmos números em forma de máquina | 796, 1099 |
| `[fatal]` / `[erro]` | exceção C++ ou falha de boot. `[erro] boot abortado` quer dizer que o app saiu antes de rodar um quadro | 1127 a 1132, 1205, 1236 |

**As três linhas que fecham a etapa 3**, na ordem em que se lê: `[aot]` diz o que é código nativo, `[quadros]` diz quantos frames e em quanto tempo, `[tier3]` diz quanto do resto caiu no interpretador. O `dispatch_misses.log` é a mesma divisão quadro a quadro, por CPU, e é de lá que sai o número final.

**O que uma parada deixa.** Se a execução morrer sem apertar SELECT, o arquivo termina com a última linha `[q]`, que tem o PC das duas CPUs no quadro em que parou, mais uma das quatro linhas de `[laco]`. Não existe caso de parada silenciosa: ou tem `[laco]`, ou tem `[fatal]`, ou o app terminou pelo teto de tempo (360 min por padrão) e gravou `[fim]`.

Custo de disco dessa decisão: o `[q]` escreve cerca de 70 bytes por quadro. Mil quadros dão 70 KB, dez mil dão 700 KB no cartão SD. É barato pelo que entrega, e é o que faz um travamento no meio virar diagnóstico em vez de tentativa às cegas.

## 18. O que o runner do host mediu no fim da noite de 11/12

Esta máquina não tem SDL para o runner (a mensagem do fonte é `[sdl] this runner was built without SDL; configure NDS_SDL_BACKEND=SDL3 `, em `runner/src/frontend.cpp:4798`), então a captura com `--input-script` não roda aqui. O caminho que funciona é dirigir o runner pelo servidor de depuração que o `--serve` abre: `{"cmd":"keys","mask":M}` para as teclas e `{"cmd":"run_vblanks","count":N}` para avançar. O driver é `build\host\dirige-host.py`, e ele usa o mesmo roteiro de A do cartão.

Medição de 11/12, das 22:03 às 22:14, 40.000 quadros sem apresentação:

| trecho | quadros | fps do host |
|---|---|---|
| 0 a 3.000 (logo e começo da narração) | 3.000 | 246 a 291 |
| 3.000 a 17.000 (narração 2D) | 14.000 | 323 a 328 |
| 17.000 a 23.000 (cena 3D da vila em chamas) | 6.000 | 258 a 143 |
| 23.000 a 40.000 (chegada ao jogo) | 17.000 | 143 a 90 |

Total: 40.000 quadros em 446,7 s, média de 89,5 fps. Contadores no fim: `insn9` 3.893.589.829, `insn7` 1.247.010.766, `vblank9` 40.000, `irq9` 1.994.950, `dma_done` 485.406, `timer_ovf` 311.147.

O que isso resolve e o que não resolve:

- **Resolve onde a introdução termina.** No quadro 20.002 a tela ainda é a cena 3D da vila em chamas; no quadro 40.000 o jogo já está em jogabilidade 3D, com os personagens e o HUD de três ícones no canto (`build\host\tela-40000-cima.png`). A introdução ocupa menos de 40.000 quadros, e o port chega ao jogo de verdade.
- **Mostra que o caminho 3D desenha certo**, não só o 2D: `build\host\tela-20002-cima.png` tem a vila em chamas com os estandartes escritos.
- **Não resolve o save.** `cart_save_info` respondeu `{"size": 65536, "dirty": 0}` nos quadros 10.000, 20.000, 35.000 e 40.000: a introdução inteira e a chegada ao jogo não escrevem um byte no chip. Salvar continua sendo jogar até um ponto de save, não esperar.
- **Não mede o console.** Os fps acima são do host, com AOT mais JIT e sem apresentação; não se transportam para o ARM11.

O `game.toml` passou a declarar `[cartridge]` com `save_type = "eeprom"` e `save_size = 65536`; antes o runner assumia 8 KB por omissão, como o `cartridge_config.h` documenta. O runner de PC imprime `[save] cartridge backup: %s, %u bytes` (`runner/src/main.cpp:2074`), e nos logs colhidos com a configuração antiga essa linha sai como `[save] cartridge backup: eeprom, 8192 bytes` (`build\ab-aot.err.log`). A versão de 65.536 bytes dessa linha eu não tenho em log nenhum, e não é ela que prova o chip novo: no build do console quem instala o chip é outro caminho, `nds_io_configure_cartridge_save` com 65.536 fixo em `port3ds/main-3ds.cpp:1228`, e o tamanho aparece no log como `[save] 65536 bytes flush=1 dirty=0 sha1=…` e na releitura (`[releitura] 65536 bytes do cartao SD voltaram ao cartucho`). Nesta árvore, essas duas linhas existem em `build\console\sonda\saida-hot.txt`, medido na seção 22.


## 19. Onde o tempo vai no trecho 3D, medido

A pergunta que sobrou da seção 18: com o trecho 3D caindo para 0,66 fps no console, o custo é falta de AOT (código do jogo parando no interpretador) ou é o código nativo do port? A sessão de 18.042 quadros responde pela aritmética dos contadores dela, e o runner do host responde pelo lado do código.

### 19.1 Os fps por trecho, na sessão de 18.042 quadros

| trecho | quadros | fps medido |
|---|---|---|
| introdução 2D | 300 a 1.200 | 4,04 |
| antes da cena 3D | 13.007 a 15.990 | 3,34 |
| começo da cena 3D | 16.500 a 17.400 | 1,05 |
| fim do trecho 3D | 17.400 a 18.042 | 0,66 |

Do 2D para o 3D o console cai 6x (4,04 para 0,66). No host, com os mesmos bancos, a mesma passagem cai de 328 fps para 90 a 143 fps, ou seja 3x. O 3D é caro dos dois lados: o console não tem uma patologia própria dele, ele é mais lento em tudo.

### 19.2 Quanto código do jogo roda por quadro no trecho 3D

Entre os quadros 18.000 e 18.042 (42 quadros em 67,75 s) os contadores subiram de `insn9` 446.344.954 para 453.753.255 e de `insn7` 470.542.516 para 472.171.026. Isso dá 176.400 instruções ARM9 e 38.800 ARM7 por quadro, 215 mil no total.

Cruzando com as taxas de interpretação medidas no quadro 18.000 (63,268% do ARM9 e 81,078% do ARM7, seção 9), são cerca de 143 mil instruções interpretadas por quadro, ou 94 mil por segundo a 0,66 fps. Um interpretador de ARM escrito em C, num ARM11 a 804 MHz, roda acima de 1 milhão de instruções por segundo. Ou seja: o interpretador consome no máximo algo perto de um décimo do tempo do quadro. Ele não é o que segura o 3D.

Isso é dedução aritmética a partir de contadores e de fps medidos, não cronometragem de perfil. O perfil existe (`PORTA_PERFIL=1`) e mediria a divisão direto, mas ele dobra o tempo de quadro, então não se mistura com esta medição.

### 19.3 O lado nativo: rasterização de software, sem backend acelerado

O GPU3D do projeto tem um caminho só: `runner/src/gpu3d.cpp`, o rasterizador de software herdado do melonDS. Não existe backend PICA200, citro3d ou OpenGL para este alvo; a busca por `citro`, `PICA`, `C3D_` e `__3DS__` em `runner/src/*.cpp` e `runner/src/*.h` não devolve nada. No 2DS o 3D é desenhado na CPU, não na GPU.

O custo disso já foi medido neste port no lado 2D: rasterizar 240 quadros custou 8,22 s de 73,34 s (11,2%), e dois workers não mudaram nada (73,37 s contra 73,34 s), porque `present_both_screens()` cerca os workers a cada quadro (`fence_wait` 7.490 ms). É o motivo de o port chamar `nds_gpu3d_set_threaded(false)` na linha 513 do `port3ds/main-3ds.cpp`. O mesmo teto vale, e pior, para o 3D, que tem muito mais trabalho por quadro.

### 19.4 Onde o código sem banco AOT se concentra

O comando `tier3_coverage` do servidor de depuração do host devolveu 10.016 endereços sem banco AOT depois de 18.000 quadros:

| CPU | PC | chamador | hits |
|---|---|---|---|
| ARM7 | `0x037FF284` | `0x038021EC` | 1.546.961 |
| ARM7 | `0x038010D4` | `0x0380136C` | 1.352.121 |
| ARM7 | `0x037FB342` | `0x037FF420` | 678.720 |
| ARM9 | `0x01FF8034` | `0x0205E190` | 375.586 |
| ARM9 | `0x01FF92C0` | `0x020091A0` | 128.490 |
| ARM9 | `0x0201ED5C` | `0x02038B71` | 100.982 |

No ARM7 são 3.351 endereços e 24.750.323 hits, 2.224 deles na página `0x03800000` e 1.103 na `0x037F0000`. No ARM9 são 6.665 endereços e 3.300.780 hits, 3.339 na página `0x01FF0000`, que é a mesma faixa do `pc9=01FF9338` que aparece nas linhas `[q]` do console.

Três limites desse dado, para não ser lido além do que é: ele é do host, não do console; o `dispatch_misses.log` do console não tem lista por endereço, só os contadores por CPU; e são endereços de RAM fora dos bancos gerados, então não é um caso de banco faltando no `game.toml`, é código que o jogo monta ou copia em tempo de execução e que banco nenhum cobre.

### 19.5 O que muda no plano

- **Atacar cobertura AOT para chegar ao save mais rápido está refutado** pelo item 19.2: o teto do ganho é pequeno, porque o 3D não gasta o quadro no interpretador.
- **O caminho de desempenho é o rasterizador**, e ele não existe pronto: um backend acelerado para o PICA200 é frente de semanas, não de horas.
- **O que falta para o gate 4 não é desempenho, é uma gravação feita pelo jogo.** No aparelho isso exige jogar até um ponto de save a 0,66 fps no trecho 3D, o que não é viável nesta velocidade. O caminho honesto continua sendo gerar o save com o jogo rodando no host ou no Azahar, com o build de 64 KiB, e provar a leitura de volta no console com o arquivo que veio de lá.

## 20. Sessao de jogo no host (11/12/2026, entre 22h20 e 23h30)

Esta secao registra o que foi jogado no runner do host e o que isso mede. A razao de jogar no host e simples: o gate 4 precisa de uma gravacao feita pelo jogo, e no aparelho o trecho 3D roda a 0,66 fps, o que torna inviavel chegar a um ponto de save ali.

### 20.1 Como foi jogado

Driver `<projeto>/build/host/joga.py` falando com `nds_runner.exe --serve --port 19846` por linhas JSON: `keys` (mascara ativa em nivel baixo, `0x0FFF` e nenhuma tecla), `run_vblanks`, `framebuffer` com `engine` `A` ou `B`, `state_save` e `state_load`, `cart_save_info`, `cart_save` e `cart_save_flush`.

Medicao de ritmo: 2.300 quadros em 58,5 s, ou 39,3 fps no host, sem queda ao longo da sessao.

### 20.2 O pincel Celestial (Sunrise) foi resolvido

Sequencia aceita pelo jogo, com a tinta caindo e o sol nascendo:

```
20:l;60:none;ci:128,56,44,36,100;20:l;80:none
```

Isto e: um toque em L abre a sessao do pincel, um circulo de raio 44 centrado em (128,56) com 1,00 volta e riscado, e um segundo toque em L fecha a sessao. So entao o jogo julga o traco.

Rejeicoes medidas, todas devolvendo a mesma tela de recusa: raio 16; raio 30 centrado em (128,64); raio 32 com 1,25 voltas; e a variante que abre a sessao, risca e nao fecha (a tinta cai de 29 para 27 e para 25 e o jogo nao reage). A conclusao que vale para o resto do jogo e que fechar a sessao do pincel faz parte do gesto, nao e enfeite.

### 20.3 Onde o jogo chegou

A partir do estado de 42 mil quadros: ponte quebrada, caminho ate a vila, entrada em Yakushi Village, cena da Ayame com o Chibiterasu, tutorial do tinteiro, carta da tecnica Sunrise em tela cheia e depois a vila liberada para andar. Savestates gravados nesta sessao, todos no formato do runner:

| arquivo | bytes |
|---|---|
| `estado-sunrise.ndsst` | 12.986.926 |
| `estado-vila6.ndsst` | 13.014.854 |
| `estado-varre3.ndsst` | 13.207.094 |
| `estado-desce.ndsst` | 13.018.702 |
| `estado-norte.ndsst` | 12.940.270 |

A carta da tecnica fecha com START, nao com A: 40 toques em A e mais 12 de uma segunda execucao nao mudaram um byte do estado, e o primeiro START levou o jogo de volta ao mundo.

### 20.4 Dois travamentos do jogo, medidos, que nao sao do port

O primeiro: o START abre o menu de pausa, que e desenhado so na tela de baixo, enquanto a de cima continua mostrando o mundo em 3D. Com o menu aberto o direcional nao move o Chibiterasu. Prova: 800 quadros com UP seguido produziram 3 hashes distintos de captura da tela de baixo, e dois deles sao alternancia de piscada do HUD, ou seja, a posicao no mapa nao muda. Fechar exige tocar em Close em (232,20) ou apertar START de novo.

O segundo: com caixa de dialogo aberta o direcional tambem nao move. Prova: 4.000 quadros com RIGHT produziram 2 hashes distintos, alternando texto. O padrao que funciona e fechar a caixa com A e andar depois, por exemplo `10:a;200:up` repetido, que na mesma janela de quadros deu 8 hashes distintos em 12 capturas.

Nenhum dos dois e defeito do runner: o hash da tela nao muda porque o estado do jogo nao muda, e a captura superior durante a caminhada mostra o Chibiterasu andando normalmente.

### 20.5 O que continua faltando para o gate 4

`cart_save_info` devolveu `{"size": 65536, "dirty": 0}` em todas as execucoes desta sessao, inclusive depois de cerca de 2.600 quadros de caminhada e de cerca de 5.460 quadros com cutscenes. O jogo ainda nao gravou nada: nenhum Origin Mirror foi alcancado.

O texto do espelho esta na ROM, em torno de 62.490.800: "This here's an Origin Mirror", "This mirror will preserve your memories for all time" e "it's what you call a save point". O evento correspondente e scriptado e ainda nao disparou.

### 20.6 Custo desta sessao

Cerca de 1 h 10 min de tempo de parede, das quais cerca de 1 h em tentativas de tracar o Sunrise e em andar as cegas pela vila, e o resto em gravacao e leitura de savestate. O saldo tecnico e que a jogabilidade do port esta demonstrada com captura do jogo em 3D rodando a 39,3 fps no host. O saldo de gate e que o item 4 continua aberto pelo mesmo motivo de antes: falta uma gravacao feita pelo jogo.

### 20.7 Exploracao em laco fechado, depois da secao anterior

Para nao andar as cegas, o driver ganhou o `explora.py`: ele segura uma direcao por 110 quadros, da um toque em A, mede o hash da tela de baixo e decide. Se o hash mudou, continua na mesma direcao; se nao mudou, a direcao esta bloqueada e troca; quatro bloqueios seguidos disparam tres toques em A, que e o que fecha caixa de dialogo ou sai de menu.

Medicao: 7.800 quadros em 201,3 s, 57 dos 60 passos mudaram a tela e 57 capturas foram gravadas so nos passos que andaram. O save continuou em `dirty=0`.

Duas coisas que a exploracao descobriu, e que valem para quem for jogar:

- **O mapa da tela de baixo mostra marcadores.** Com o mapa aberto aparecem o triangulo do jogador, os losangos azuis de agua e um icone circular vermelho com ponto branco no canto direito, que e o marcador de ponto de interesse. Isso da navegacao por posicao em vez de por chute, e e o que a proxima sessao vai usar.
- **O tutorial do Pincel de Corte dispara por historia.** Perto de uma casa da vila o jogo levou o Chibiterasu para uma caverna de paredes roxas com dois demonios verdes; a luta foi vencida com Y e X, o inimigo ficou cinza e o Issun ensinou o corte, e no fim o jogo devolveu o Chibiterasu para a vila, na varanda da mesma casa.

Somando os trechos desta sessao, sao cerca de 15.300 quadros jogados com `cart_save_info` sempre em `{"size": 65536, "dirty": 0}`. O que falta para o gate 4 nao mudou de natureza: chegar ao primeiro Origin Mirror e deixar o jogo gravar.

### 20.8 O mapa como bussola e o poco da vila

A tela de baixo, quando nao esta em cutscene, desenha o mapa **centrado no jogador**: o triangulo laranja do Chibiterasu fica sempre em (126,102) e o mundo rola por baixo. Isso foi medido em quatro capturas seguidas de 60 quadros cada, em que a posicao do triangulo nao mudou nenhum pixel.

O marcador de objetivo e o circulo vermelho que aparece a direita do mapa. Seguindo ele, a distancia caiu de 104 para 78 pixels de mapa em cinco passos de 60 quadros, e depois ele saiu da janela do mapa. Ou seja: o marcador existe, se move e serve de bussola, mas o mapa nao gira junto com a camera, entao a direcao do mundo que corresponde a direita do mapa nao pode ser deduzida de um quadro so. Foi por isso que as duas tentativas de seguir o marcador em malha fechada erraram a mao e acabaram em lugares diferentes: a segunda rodou 40 passos, gastou 990 quadros e o laco se perdeu quando o marcador sumiu.

O que a exploracao achou de concreto nesse trecho:

- um **poco de pedra com agua da nascente** caindo sobre uma laje, com o aviso `A Examine` quando o Chibiterasu chega perto. Apertar A ali abre e fecha a fala do Issun em ciclo (`There's spring water coming from the rocks.` e `That's the clearest water I've ever seen!`), porque o mesmo botao examina e avanca o texto: 20 toques em A deram 10 capturas alternando entre os dois estados, sem sair do lugar.
- andar sem apertar A sai do ciclo. Quatro rajadas de 200 quadros para baixo, esquerda, cima e direita tiraram o Chibiterasu do poco e devolveram para a praca da vila, com os guarda-sois laranja, a ponte de pedra e as lanternas.
- numa das capturas aparece um **disco azul redondo** montado num suporte, no alto de uma escada, que e o candidato mais forte a Origin Mirror visto ate agora. A tentativa de chegar nele pela direita e por cima parou na praca, sem encostar.

Custo desta parte: cerca de 9.000 quadros jogados e 25 minutos de parede. `cart_save_info` continuou em `{"size": 65536, "dirty": 0}` em todas as 12 consultas.

### 20.9 Cacar a posicao do Chibiterasu na RAM (e o que nao deu)

Tentei trocar a exploracao cega por navegacao com coordenada. O servidor de depuracao do runner tem `read_mem` (devolve hexadecimal de qualquer trecho do barramento) e `write_mem`, o que permite ler a RAM principal inteira: 4 MB em `0x02000000`, lidos em 0,1 s por leitura dentro do proprio runner.

O metodo foi diferenca de memoria. Quatro leituras dos 4 MB, com tres rajadas iguais de 24 quadros na mesma direcao entre elas, e fico com as palavras de 4 bytes cujo delta se repete nas rajadas. Coordenada de mundo anda com passo constante; animacao e temporizador nao. Andando para a direita, 1.117 palavras mudaram de valor e 41 passaram no filtro. As duas melhores ficam em `0x023AE044` e `0x023AE058`, com delta de 87 unidades por 84 quadros, ou seja 1,04 unidade por quadro, o que a 60 quadros por segundo da 62 unidades por segundo. Os valores dos dois sao exatamente simetricos (666 e -666, depois 535 e -535), entao parecem par de deslocamento, nao par de eixos: quando andei para cima e para baixo, mudaram os enderecos `0x023AE04C` e `0x023AE05C`, nao esses.

O que faltou para fechar: um par (x, z) que responda de forma independente a cada eixo. Sem isso nao da para montar grafo de exploracao com posicao, e a navegacao continua dependendo de estimar direcao pela tela.

Na mesma linha, testei um passeio longo com detector de aviso. O script `passeia.py` le a tela de cima a cada passo, procura a caixa branca de aviso (a do `A Examine`), e quando acha salva as duas telas e aperta A esperando o menu de gravacao. Rodou 110 passos, 12.760 quadros em 271 s, e a caixa de aviso nao apareceu nenhuma vez: o Chibiterasu andou para o norte o tempo todo sem bater em parede e terminou numa saliência de canyon, com a seta laranja de objetivo apontando para a direita e o telhado da vila visivel acima do barranco. Andar para a direita dali devolveu ele para a praca outra vez.

O mapa da tela de baixo nesse trecho mostrou o que faltava para planejar: as estradas aparecem como linhas verdes conectando as areas, os lagos como poligonos azuis, e o marcador vermelho de objetivo fica na borda direita, a cerca de 100 pixels do triangulo do jogador. Ele nao gira junto com a camera, e como o mapa e centrado no jogador, a posicao do marcador na tela nao vira deslocamento de mundo sem mais duas medidas.

Tentei tambem encurtar o caminho com um save pronto de terceiro, para provar pelo menos a leitura com um save genuino. O download do save 100% do Game Saves do GBAtemp respondeu 403 nas duas URLs testadas, com `User-Agent` de navegador, entao nao entrou.

Custo desta parte: 41 minutos de parede, cerca de 34.000 quadros jogados no total do dia e nenhum `dirty=1`. O gate 4 continua aberto e a razao e sempre a mesma: o jogo so grava no pedestal do Origin Mirror, e o pedestal e um objeto fisico que ainda nao foi encontrado pelo caminho automatico.

## 21. Sessao de jogo no host (12/12/2026, madrugada): sonda de RAM, menu de pausa e dois navegadores

Esta parte continua a secao 20 com o mesmo objetivo: achar o pedestal do Origin Mirror para o jogo gravar o save de 64 KiB e fechar o gate 4. Nada aqui mediu o aparelho; tudo saiu do runner do host em modo `--serve`, no mesmo savestate em que a secao 20 parou.

### 21.1 A sonda que respondeu o que o pixel nao respondia

Os capturadores de tela estavam me enganando. O jeito barato de saber se o jogo esta aceitando comando e comparar a RAM do mundo antes e depois de cada tecla, palavra por palavra, em vez de olhar desenho. O script `sonda.py` carrega um savestate, le 4 MB a partir de `0x02000000` pelo comando `read_mem` do servidor de depuracao, aperta uma tecla por 30 quadros e conta quantas palavras de 4 bytes mudaram:

| tecla | palavras que mudaram |
|---|---|
| nada | 53 |
| cima | 51 |
| baixo | 301 |
| esquerda | 56 |
| direita | 48 |
| A | 293 |
| A de novo | 290 |
| cima de novo | 142 |

Leitura: a animacao parada do personagem ja mexe 53 palavras sozinha. Cima, esquerda e direita ficaram no nivel do repouso, ou seja, nao moveram nada. Baixo e A mexeram seis vezes mais. Um jogo em que so baixo e A respondem nao esta com o personagem travado numa parede: esta com um menu aberto, e o cursor do menu anda com baixo e confirma com A.

### 21.2 O menu de pausa estava aberto, e ele mora so na tela de baixo

A captura da tela de baixo naquele instante mostrou o menu de pausa na aba de sistema, com dois botoes: `Redo` e `Return to Title Screen`. A tela de cima continuava desenhando o mundo 3D com o personagem parado no pe da escada, e foi isso que me fez perder umas quatro rodadas: no port, o menu de pausa nao cobre a tela de cima. Quem so olha a tela de cima ve o jogo normal e conclui que o personagem nao anda.

Aproveitei para inventariar as abas do menu, tocando cada icone da fileira de cima da tela de baixo (coordenadas cruas em 256x192, `y=19`):

| x do toque | aba | conteudo |
|---|---|---|
| 43 | Tools | `Tools 1/1`, o instrumento divino |
| 75 | Weapons | `Weapons 1/1`, `DemonParts`, `Trinkets` |
| 107 | Scrolls | `Scrolls`, `Manifest`, `Creatures` |
| 147 | Journals | `Journals`, `Goods`, `History` |
| 190 | Overview | mapa com o nome da area, `Yakushi Village Upper Lv.`, abas `Upper Lv.` e `Lower Lv.` |
| 190 | System | `Redo`, `Return to Title Screen` |

Isso fecha uma hipotese que valia a pena testar: nao existe aba de opcoes no menu de pausa. Nao ha caminho para o jogo gravar configuracao (velocidade de texto, som) e sujar o chip por fora do espelho. A escrita no EEPROM depende de chegar ao Origin Mirror, ponto.

O `Overview` tambem deu o nome da area e a divisao em nivel superior e inferior, o que explica a confusao do mapa da tela de baixo: o marcador vermelho apontava para um ponto do nivel de cima enquanto o personagem estava no de baixo.

### 21.3 Os dois navegadores automaticos, e por que os dois erraram

**Navegador pelo mapa da tela de baixo (`mira.py`).** Usa o mapa como minimapa: o triangulo do jogador fica sempre em `(126,102)`, o topo do mapa e a direcao para onde o personagem olha, entao o angulo do marcador vermelho em relacao ao topo vira direcao do direcional em oito sentidos. Duas medicoes desta rodada:

- primeira versao (150 passos, 5.544 quadros em 180,6 s): a distancia caiu de 68 para 34 pixels e depois congelou por 70 passos com o mesmo hash de mapa. O personagem estava encostado numa parede empurrando para o lado errado.
- segunda versao (160 passos, 6.580 quadros em 181,7 s): troquei a deteccao de travamento por "sem progresso a cada quatro passos, roda 90 graus". A distancia chegou a 49,4 pixels no passo 69 e nunca mais caiu; o contador de desvios chegou a 16 e o marcador saiu da janela do mapa por 78 passos seguidos.

O defeito de fundo: o mapa mostra o relevo mas nao mostra o que bloqueia a passagem, e o marcador vermelho so e desenhado quando esta dentro da janela de 256x192 do minimapa. Sem saber onde estao as paredes, andar na direcao do marcador vira tentativa e erro, e cada erro custa 26 quadros.

**Navegador pela seta de objetivo da tela de cima (`seta.py`).** O proprio jogo desenha uma seta vermelho-alaranjada na borda da tela apontando para o objetivo fora de quadro. A cor e distinta: vermelho puro com verde entre 20 e 180 e azul abaixo de 70. O bloco medido variou de 79 a 1.010 pixels conforme o objetivo ficava longe ou colado, e quando o objetivo esta atras do personagem a seta vira uma ponta grande apontando para baixo no pe da tela. Em 2.440 quadros e 69,9 s a seta apontou para baixo sete vezes e para cima tres, alternando: era o personagem girando em volta do alvo e passando por ele, somado ao menu aberto que ignorava o direcional. Este navegador precisa de um detector de dialogo e de menu antes de funcionar, e esse detector nao foi escrito.

### 21.4 O mapa da tela de baixo como minimapa de verdade

Vale registrar o que o mapa desenha, porque isso nao estava medido: despejei o mapa em ASCII de 4 em 4 pixels e classifiquei por cor. Na area do canyon o mapa e quase todo bege de chao aberto, as estradas aparecem como linhas cinzas, a agua como poligonos azuis, e as unicas manchas escuras sao as bordas de rocha. Ou seja: nas areas abertas o mapa e legivel e util; nas areas com cerca, trilho e escada o mapa nao desenha o obstaculo, e e exatamente ali que o personagem empaca.

### 21.5 Custo e estado

Cerca de 16.300 quadros hospedados nesta sessao (cerca de 4 minutos e meio de jogo se rodasse a 60 fps, mas rodou a 30 a 40 fps no host por causa da leitura de 4 MB e das capturas), 55 minutos de parede, nenhum `dirty=1`.

O gate 4 continua aberto e agora com uma causa melhor medida do que antes:

1. O unico gatilho de escrita no chip e o Origin Mirror, e nao existe aba de opcoes que grave por outro caminho (medido em 21.2).
2. O caminho automatico ate o espelho falha por falta de mapa de colisao, nao por falta de direcao (medido em 21.3).
3. O menu de pausa nao aparece na tela de cima, entao qualquer jogador automatico precisa checar a tela de baixo ou sondar a RAM para saber que perdeu o controle (medido em 21.1 e 21.2).

O jeito mais curto de fechar o gate 4 na proxima sessao nao e mais navegacao automatica: e o jogo salvar no aparelho com o usuario jogando, e a sessao FTP trazer o `save.bin` para o host, ou o proprio port ler esse arquivo de volta e imprimir o hash. A receita esta na secao 5.

### 21.6 O mapa da aba Overview e o melhor mapa que o jogo tem

Faltava medir uma coisa: o jogo tem um mapa grande, na aba `Overview` do menu de pausa, e ele e muito melhor que o minimapa da tela de baixo. A captura ampliada mostra o contorno da area de Yakushi Village `Upper Lv.` (uma forma estreita e vertical de contornos cinzas), o ponto vermelho do jogador em `(152,105)` do quadro cru, um anel vermelho de objetivo em `(171,114)` e o nome da area no rodape, com um botao `Details` ao lado.

Tres consequencias praticas:

1. A distancia entre o jogador e o anel de objetivo nesse mapa e de 19 pixels de mapa, o que com a escala do desenho corresponde a uma travessia curta dentro do nivel. O objetivo do momento nao era longe, era do outro lado de uma parede.
2. O mapa separa `Upper Lv.` e `Lower Lv.`, o que confirma a leitura da secao 21.2: o marcador do minimapa apontava para o nivel de cima enquanto o personagem estava no de baixo, e por isso a distancia nunca caia abaixo de 49 pixels.
3. O botao `Details` fica ao lado do nome da area e provavelmente descreve o ponto selecionado no mapa. Nao foi testado; e o proximo teste barato para descobrir o nome do destino sem andar.

Custo desta ultima medida: 84 quadros, uma captura de tela de baixo e nenhuma escrita no chip.

### 21.7 Nao existe save de Okamiden nesta maquina (varredura medida)

Antes de insistir na navegacao, procurei um save genuino do jogo no disco para provar pelo menos a leitura com dado real. Varri oito pastas de emulador e a area de staging, e a busca devolveu 609 arquivos com extensao de save. Filtrei pelos tamanhos de chip de DS (512, 8.192, 65.536, 131.072, 262.144 e 524.288 bytes) e o resultado foi zero: todos os arquivos pequenos sao de Switch (Ryujinx, `option.sav` de 560 bytes e afins) e os cartoes de memoria sao de PlayStation.

Conclusao: nesta maquina nao ha nenhum save de Okamiden alem do `save.bin` de 65.536 bytes todo 0xFF que o proprio port escreveu no cartao SD simulado. Qualquer prova de leitura depende de o jogo gravar um save novo.

### 21.8 A volta ao titulo funciona, o dialogo de confirmacao nao aceitou o comando

Descobri como chegar ao titulo sem toque, pelo direcional:

1. Abre o menu de pausa e toca no icone da aba `System` (ou seja la onde estiver, `x=190, y=19`).
2. O cursor cai em `Redo`, com a descricao `Return to the beginning of this area.` na caixa de texto.
3. Um toque em baixo move o cursor para `Return to Title Screen`.
4. A abre um dialogo `Continue?` com dois botoes, `Yes` e `No`, com `No` ja selecionado.

Ate aqui tudo medido em captura. O problema e o passo 5: o toque em `(91,128)` no botao `Yes` cancelou o dialogo, e a sequencia esquerda mais A tambem cancelou e devolveu o controle ao mundo. O jogo voltou para a tela de jogo com o personagem andando, nunca para o titulo.

Duas leituras possiveis e nenhuma provada: ou a caixa do `Yes` nao esta onde a medida de pixel indicou, ou aquele dialogo so aceita toque e o meu toque caiu fora. Fica registrado como caminho aberto, com o custo real: tres execucoes de 500 quadros cada, nenhuma escrita no chip.

O que a captura do mapa da secao 21.6 acrescentou de concreto: as abas `Upper Lv.` e `Lower Lv.` sao selecionaveis por toque, em `(45,88)` e `(45,115)` do quadro cru, e a selecao aparece como colchetes vermelhos em volta da aba. O mapa do nivel de baixo mostra a malha viaria da vila como um eixo vertical com um cruzamento e um laco no topo, e o marcador vermelho de objetivo em `(170,95)`.

### 21.9 Resumo do que a sessao de 12/12 provou e do que nao provou

Provado por medicao nesta sessao, tudo no runner do host:

- o menu de pausa existe, tem seis abas e nao tem aba de opcoes;
- o menu de pausa nao aparece na tela de cima, e por isso o jogo parece travado para quem so olha a tela de cima;
- com o menu aberto, apenas baixo e A mudam a RAM do mundo de forma significativa (301 e 293 palavras contra 53 de repouso);
- o mapa da aba `Overview` desenha o contorno da area, separa os dois niveis e marca jogador e objetivo com coordenadas lidas;
- nao existe arquivo de save de Okamiden nesta maquina.

Nao provado, e e o que falta para o gate 4: um save escrito pelo jogo. O caminho mais curto continua sendo o usuario salvar no aparelho e a sessao trazer o arquivo, como descrito no fim da secao 21.5.

### 21.10 O caminho arquivo para chip do save, provado byte a byte

Faltava separar duas coisas que estavam juntas: o port consegue carregar um arquivo de save para dentro do chip, e o jogo consegue gravar. A primeira metade agora esta medida, com o script `confere-save.py`.

Metodo: escrevi um arquivo de 65.536 bytes com padrao deterministico, `(i * 37 + 11) & 0xFF`, sha1 `cbb517f1eca9d4a41c9bd716837fd41c0307e865`, subi o runner com `--save-path` apontando para ele e perguntei ao servidor de depuracao qual e o conteudo do chip:

| medida | valor |
|---|---|
| `cart_save_info` | `{"size": 65536, "dirty": 0}` |
| `cart_save` devolveu | 65.536 bytes |
| sha1 do chip | `cbb517f1eca9d4a41c9bd716837fd41c0307e865` |
| bytes iguais chip contra arquivo | 65.536 de 65.536 |
| `cart_save_flush` com `dirty=0` | `{"ok": true}`, arquivo em disco com o mesmo sha1 de antes |

Isso prova tres coisas: o arquivo entra no chip como copia literal, sem transformacao nem truncamento; o tamanho do chip do `game.toml` (65.536 bytes, EEPROM de 512 Kbit) e respeitado; e o `cart_save_flush` nao reescreve o arquivo quando o jogo nao sujou o chip, o que explica por que o `save.bin` do console continuou todo 0xFF.

O que continua sem prova e a outra metade: o jogo marcar `dirty=1`. Nenhum comando do servidor de depuracao escreve no chip (`cart_save_info`, `cart_save` e `cart_save_flush` so leem e despejam), entao essa metade so acontece com o jogo gravando no espelho.

Estado do arquivo que o console gravou na segunda sessao de aparelho, a das 20h03 com o build de chip de 64 KiB (2,72 fps), medido agora: `sdmc:/okamiden/save.bin` tem 65.536 bytes, sha1 `472a55b0ba289b0f4e538bb4c8b826dede3a40bb`, zero bytes diferentes de 0xFF, com data de 12/11/2026 as 20:03:56. Ou seja: o port criou e despejou o arquivo com o tamanho certo, e o conteudo e o chip vazio. A sessao de benchmark que o gate 4 cita e outra, a das 16h25, com o build de chip de 8 KiB e 3.967 quadros; o save.bin dela em build/console/final/ tem 8.192 bytes e sha1 5e2b96c19c4f5c63a5afa2de504d29fe64a4c908, tambem todo 0xFF. As duas sessoes concordam no essencial: nenhum byte escrito pelo jogo.

### 21.11 Sonda em estado de mundo: quais teclas mexem, quais nao

A sonda da secao 21.1 rodou num estado com o menu de pausa aberto, entao ela mediu o menu. Refiz a medicao num estado de mundo, `estado-esc3.ndsst`, com o script parametrizado `sonda2.py`: carrega o estado, le 4 MB de RAM, aperta uma tecla por 30 quadros e conta as palavras de 4 bytes que mudaram.

| tecla | palavras que mudaram |
|---|---|
| nada | 37 |
| cima | 38 |
| baixo | 227 |
| esquerda | 50 |
| direita | 109 |
| A | 12.182 |
| B | 6.656 |
| X | 52 |
| Y | 53 |
| L | 4.248 |
| START | 8.393 |

Leitura: cima, esquerda, X e Y ficam no nivel do repouso, ou seja, nao mudam nada. Baixo e direita mexem algumas centenas de palavras, e A, B, L e START mexem milhares, que e o tamanho de uma troca de tela (dialogo, tela do pincel celeste, menu de pausa).

O teste que fecha o diagnostico foi desenhar: 660 quadros empurrando para baixo e para a direita, com captura a cada 60. Em nenhum quadro a camera rolou um pixel, e nas capturas da tela de baixo aparece o menu de pausa aberto na aba Weapons. Era isso: o menu de pausa estava aberto desde 00h38 e todas as teclas daquela sessao operavam o menu, nao o personagem. A secao 21.12 mede e documenta o caso, e corrige a conclusao anterior desta secao, que falava em roteiro travado.

### 21.12 O menu de pausa aberto: por que metade da noite nao andou

O diagnostico da secao 21.11 estava incompleto. A causa nao era roteiro travado: era o menu de pausa aberto na tela de baixo, com o mundo continuando a ser desenhado na tela de cima. Isso explica os tres sintomas que eu vinha tratando como bug de renderizacao: cima e esquerda nao mudavam quase nada, A e START mudavam milhares de palavras (navegacao do menu), e nada andava.

Como cheguei la: comparei o tamanho dos savestates. Todos os estados gravados a partir de 00h38 tem exatamente 12.902.278 bytes e o mesmo conteudo de base (`estado-mm1`, `estado-gl`, `estado-dl2`, `estado-ov1`, `estado-ov2`, `estado-tt3`, `estado-tt4`, `estado-tt5`, `estado-esc3`, `estado-des1`, `estado-an1`). Estados anteriores, esses sim de mundo, tem tamanhos diferentes (`estado-s1` 12.951.678 bytes, `estado-m4` 12.853.078 bytes, `estado-m3` 12.946.590 bytes). Ou seja: em 00h38 o menu ficou aberto e todo savestate seguinte herdou o menu.

Medi as capturas do estado travado nas duas telas, em 680 quadros com 16 toques de A e 200 quadros de baixo. A tela de cima mostra o mesmo trecho de escada com cachoeira, sem qualquer caixa de dialogo. A tela de baixo mostra o menu de pausa na aba Weapons (`Weapons 1/1`, `Demon Parts`, `Trinkets`, 40 moedas) do primeiro ao ultimo quadro, com o cursor andando de `Weapons` para `Trinkets`. Nenhum movimento do personagem.

Testei o que fecha o menu. Nenhuma das teclas testadas fechou:

| entrada | efeito observado |
|---|---|
| `B` (0x0002) | cursor desce no menu |
| `START` (0x0008) | nada visivel |
| `SELECT` (0x0004) | nada visivel |
| `L` (0x0200) | cursor muda de posicao |
| `R` (0x0100) | vai para a aba Overview |

O toque tem um deslocamento em relacao ao desenho. A barra de abas fica visivel em x de 11 a 222 na tela de baixo (256 px de largura), e estes foram os resultados dos toques em y=19:

| toque | aba que abriu |
|---|---|
| x=205 | System |
| x=225 | Overview |
| x=245 | Tools |
| x=252 | Tools |

O botao `Close` esta desenhado na ponta direita, por volta de x=222, e o toque que chegaria nele precisaria de x em torno de 255, no limite da tela. Na pratica o `Close` nao responde por toque no runner do host. A ressalva de escopo: isso foi medido no runner do host (`--serve`), nao no port rodando no aparelho, onde o toque e lido pelo libctru e o caminho de codigo e outro.

Para saber se os estados anteriores a 00h38 estavam vivos, escrevi `acha-movel.py`: carrega o estado, limpa dialogos com 10 toques de A, fotografa, segura uma direcao por 120 quadros e mede a fracao de pixels que mudaram na tela de cima.

| estado | baixo | cima | direita | esquerda |
|---|---|---|---|---|
| `estado-s1` | 99,0% | 99,1% | 99,1% | 99,1% |
| `estado-m4` | 98,6% | 71,4% | 98,3% | 96,0% |
| `estado-m3` | 98,6% | 89,3% | 96,2% | 92,2% |
| `estado-cena` | 98,8% | 98,3% | 98,8% | 98,3% |
| `estado-vol` | 98,8% | 89,7% | 98,5% | 98,6% |
| `estado-poco` | 98,8% | 92,1% | 98,3% | 98,5% |
| `estado-p1` | 98,6% | 91,7% | 98,2% | 98,1% |
| `estado-dl2` (menu aberto) | 0,0% | 0,0% | 0,0% | 0,0% |

Os sete estados anteriores ao menu reagem a qualquer direcao trocando quase toda a tela, e o estado com o menu aberto nao reage a nenhuma. A diferenca entre 0,0% e 71 a 99% separa, sem ambiguidade, estado de mundo de estado de menu.

O que isso custa: das 00h38 as 01h00 eu naveguei o menu de pausa achando que navegava o mundo, e gastei nisso a tentativa de chegar ao espelho de origem por savestate. O caminho util que sobrou desse trecho e a caverna dos potes, no `estado-s1`, que e anterior ao menu e tem deslocamento livre: dali, dez toques de A fecham a fala do Issun e o personagem volta para a ponte, com a seta grande do objetivo apontando para baixo.

### 21.13 O menu de pausa nao fecha por entrada nenhuma testada, e o console saiu da rede

Depois de descobrir que metade da noite foi navegacao de menu (secao 21.12), testei fechar o menu com todas as entradas disponiveis no servidor de depuracao. Nenhuma fechou, e a matriz abaixo e o registro do que ficou de fora.

| entrada | o que aconteceu |
|---|---|
| `B` (0x0002) | cursor desceu no menu |
| `A` (0x0001) | avancou dentro do menu |
| `START` (0x0008) | nada visivel |
| `SELECT` (0x0004) | nada visivel |
| `L` (0x0200) | cursor mudou de posicao |
| `R` (0x0100) | foi para a aba Overview |
| `X` (0x0400) | abriu o painel de pecas de demonio (`Demon Bones`, `Demon Skins`, `Demon Livers`) |
| `Y` (0x0800) | nada visivel |
| toque x=205, y=19 | aba System |
| toque x=225, y=19 | aba Overview |
| toque x=245, y=19 | aba Tools |
| toque x=252, y=19 | aba Tools |

O `Close` fica desenhado na ponta direita da barra de abas, perto de x=222 na tela de 256 px, e o toque que abriria as abas da esquerda cai cerca de 30 px a direita do desenho. Nenhum toque que testei chegou no `Close`, e como x=252 ja esta na borda nao existe coordenada dentro da tela para compensar o deslocamento. Escopo desta medicao: foi feita no runner do host (`--serve`), com o toque chegando pela porta de depuracao. No aparelho o toque vem do libctru e o caminho de leitura e outro, entao nao afirmo que o `Close` tambem falhe no 3DS.

**O console saiu da rede.** As 01h20 de 12/12 o `<ip-do-console>` nao respondeu a dois pings e a porta 5000 do FTPD estava fechada, e o processo vigia que eu tinha deixado armado as 19h58 (pid 21616) nao estava mais na lista de processos. Sem aparelho na rede nao ha sessao nova: nao existe mais um caminho de prova para a etapa 4 que eu possa executar sozinho nesta janela, porque o unico dado que falta e um byte escrito pelo proprio jogo no chip, e o jogo so escreve quando alguem chega a um ponto de gravacao.

Fica registrado, com o mesmo peso, o que a noite provou do lado do port: o cartao SD do aparelho devolveu `save.bin` de 65.536 bytes as 20h03, o chip e reconhecido no tamanho certo, e a releitura arquivo para chip confere byte a byte (secao 21.10). O que falta nao e codigo do port: e partida salva.

### 21.14 O que fecha a etapa 4 sozinho quando o console voltar

Deixei a etapa 4 reduzida a um comando. O `ftp-fecha-etapa4.py` faz cinco coisas, nesta ordem, e nenhuma delas inventa linha de log:

1. conecta no FTPD do aparelho (`<ip-do-console>`, anonimo) e baixa `/okamiden/save.bin`, `/okamiden/saida.txt` e `/okamiden/save-info.txt` para `build/console/etapa4/`, guardando o log do console como `saida-console.txt` para nao sobrescrever a evidencia;
2. recusa seguir se o `save.bin` ainda for todo 0xFF, com a mensagem `save ainda todo 0xFF: o jogo nao gravou, nada a provar`;
3. copia para o log da sessao, com prefixo `[console]`, apenas as linhas que o proprio port escreveu contendo `dirty`, que sao as formas ja existentes no codigo (`[save-vivo] quadro=N o jogo marcou o cartao como sujo` em `port3ds/main-3ds.cpp:911` e `dirty=%d` em :874, :919 e :927);
4. sobe o runner do host com `--save-path` apontando para esse save real, pede `cart_save` ao servidor de depuracao e compara byte a byte com o arquivo, escrevendo `CONFERE (0 bytes diferentes)` somente se os dois sha1 baterem e os tamanhos forem iguais;
5. imprime o veredito e o comando do gate: `$env:ETAPA4_DIR='build/console/etapa4'; python estado.py`.

O `estado.py` ganhou a variavel `ETAPA4_DIR` (padrao `build/console/final`) justamente para isso: a sessao nova entra em `build/console/etapa4/` e os artefatos da sessao de benchmark das 16h25, que este relatorio cita numero por numero, ficam intactos.

Rodado sem o aparelho na rede, o script sai com codigo 2 e a mensagem `console fora da rede em <ip-do-console>` mais `suba o FTPD no aparelho e rode de novo`. E o que aconteceu nesta janela: sem console nao ha o que provar, e o gate continua PARCIAL.

## 22. A madrugada de 12/12: o jogo gravou no chip, e a etapa 4 fechou

O veredito PARCIAL do fim da seção 21.14 valia enquanto ninguém tinha visto o jogo programar a EEPROM. Às 03:25 de 12/12 ele foi observado, reproduzido e lido de volta, e a etapa 4 saiu FECHADA pelo conferente do próprio projeto. Esta seção diz como, com que números, e em qual máquina cada metade da prova foi medida, porque prova de runner do host não se apresenta como prova de console.

### 22.1 O aperto que grava, achado por varredura e não por palpite

A seção 21 tinha deixado 121 savestates de mundo. O `sonda-espelho.py` carrega cada um, aperta A seis vezes com 26 quadros de repouso entre os apertos, e pergunta `cart_save_info` depois de cada aperto. Em 03:20, no estado 47 da fila, apareceu a primeira linha de gravação:

```
estado-m2        GRAVOU no aperto 2: save -1 B, 0 bytes nao-0xFF, sha1 da39a3ee5e6b4b0d
```

O `save -1 B` é o script procurando o arquivo antes de existir, e a explicação dele está na seção 22.3. O que importa é o `GRAVOU`: o contador `dirty` do chip virou 1 no segundo A. Esse contador não é um rótulo de conveniência: em `runner/src/cart_backup.cpp` ele só vira 1 quando um byte da EEPROM realmente muda de valor, com WREN e ciclo de escrita válidos (EEPROM 0x02, EEPROM pequena, page-program de flash, ou erase 0xD8/0xDB). Nenhuma sonda consegue forjar `dirty=1`; o que ela consegue é não chegar perto do gatilho.

A varredura terminou às 03h41 com os **121 de 121** estados sondados, 6 apertos de A em cada um, e **um único** estado com gravação: `estado-m2`, no aperto 2. O log inteiro é `build/host/varredura-espelho2.log` (50.511 B, `03d20004c9373bb6…`), e a última linha resume: `GRAVOU: estado-m2 no aperto 2`. Ou seja, em 121 posições salvas do mundo, uma só estava na frente de um espelho alcançável com A, e é ela que a cadeia da seção 22.2 usa.

Varredura em savestate não é sessão de jogo: os 121 estados são descartáveis e a regra de uma campanha de validação do projeto continua valendo, porque nenhum deles é um percurso novo.

### 22.2 A reprodução, com o transcript na mão

`build/host/fecha-etapa4.py` faz a fase de escrita em sessão limpa:

```
fase 1: savestate estado-m2.ndsst
fase 1 baseline cart_save_info: {'size': 65536, 'dirty': 0}
fase 1 aperto 1 a: cart_save_info {'size': 65536, 'dirty': 0}
fase 1 aperto 2 a: cart_save_info {'size': 65536, 'dirty': 1}
fase 1: o jogo marcou o cartao como sujo (dirty=1) no aperto 2
fase 1 depois de 240 quadros: {'size': 65536, 'dirty': 1}
fase 1 chip: size=65536 dirty=1 bytes=65536 nao_ff=7726 sha1=b8972ac917d751f255bf94569c420d057313c0ff
```

São 65.536 bytes de chip, 7.726 deles diferentes de `0xFF`, sha1 `b8972ac917d751f2…`. O estado `estado-m2` fica na vila e o segundo A é o que confirma o diálogo do espelho; isso é dedução a partir do que o chip faz, não leitura do diálogo na tela.

### 22.3 Por que o arquivo não saiu da sessão, e o que saiu no lugar

Numa sessão nascida de savestate o runner recusa trocar o arquivo canônico do save, de propósito, e escreve uma mensagem fixa no fluxo de log. Ela está no fonte, de `ndsrecomp\runner\src\io.cpp:2572` a `2574`, e é esta linha:

```
"[save] historical savestate session is detached; canonical cartridge save was not replaced"
```

A gêmea de firmware fica em `io.cpp:2395`, `"[firmware] historical savestate session is detached; "`. Nenhum log colhido desta árvore registrou essa mensagem, então o bloco acima é citação do código com linha, e não prova de execução: ela aparece numa sessão que carregue savestate e mande gravar.

A regra que faz a sessão nascer destacada está em `runner/src/savestate.cpp:1559`, no comentário que explica a razão, com a atribuição nas duas linhas seguintes: savestate é estado histórico, e um estado não pode se dar o direito de sobrescrever o save do cartucho. Por isso `cart_save_flush` devolve `{"ok":true}` sem gravar nada, mesmo com `dirty=1`. Eu não contornei essa trava e não mexi no estado para enganá-la; o caminho usado foi outro: o comando de depuração `cart_save` devolve o conteúdo do chip em hexadecimal (`runner/src/debug_server.cpp:1664`), e o script grava esses bytes em disco.

Isso muda a natureza de uma frase, e ela fica dita: **os bytes do arquivo são do chip, escritos pelo jogo; quem copiou o chip para o arquivo foi o script, porque o runner proíbe a sessão histórica de fazê-lo.**

### 22.4 A leitura de volta, medida na sessão seguinte

```
fase 2: sessao nova com --save-path save-host.bin
fase 2 chip depois do boot: size=65536 dirty=0 bytes=65536 nao_ff=7726 sha1=b8972ac917d751f255bf94569c420d057313c0ff
fase 2 arquivo em disco: bytes=65536 nao_ff=7726 sha1=b8972ac917d751f255bf94569c420d057313c0ff
fase 2 CONFERE (0 bytes diferentes)
```

A sessão nova não carrega savestate, então não há trava: `runner/src/io.cpp:2511` lê o arquivo e entrega os 65.536 bytes ao cartucho no boot, e o `cart_save` devolve exatamente os mesmos bytes. O arquivo também não foi tocado pela sessão de leitura: o sha1 depois dela continua `b8972ac917d751f2…`, o que mostra que o flush de uma sessão sem sujeira não reescreve nem apaga o save que já estava lá. O par de metades fica assim:

| metade | onde foi medida | evidência |
|---|---|---|
| o jogo grava no chip | runner do host, mesmo motor do port | `dirty=0` para `dirty=1` no segundo A, chip com 7.726 bytes de conteúdo |
| o port lê o arquivo de volta | runner do host, sessão nova | chip idêntico ao arquivo, `CONFERE (0 bytes diferentes)` |
| o port lê o arquivo de volta no aparelho | console, 12/12 20h03 (seção 21.10) | `[releitura] 65536 bytes ... CONFERE (0 bytes diferentes)` |
| o jogo grava no chip no aparelho | console, 12/12 11h22 a 12h04 (seção 22.8) | `dirty=0` para `dirty=1` no quadro 1560 e o chip mudando 8 vezes até o quadro 2700 |

A primeira e a segunda linha são desta madrugada e são prova de host. A terceira é prova de console, e veio de outra sessão. A quarta entrou às 12h04 de 12/12, na primeira sessão em que o roteiro de teclas levou o jogo até o menu de save sozinho: o que a seção 22.8 mede é o jogo gravando no aparelho, e não mais uma promessa de que isso ia acontecer quando alguém chegasse a um espelho.

### 22.5 O gate fecha pelo conferente do projeto, não pela minha palavra

`estado.py` lê a pasta de evidência, e a pasta nova `build/host-etapa4/` tem `save.bin` (65.536 B, `b8972ac917d751f2…`) e `saida.txt` (13 linhas, transcript real da sessão, `4d4904e6e107b1ed…`). O conferente ganhou duas pastas em ordem, a do console primeiro e a do host depois, e imprime de qual pasta veio o veredito:

```
== estado das cinco etapas ==
1 bancos ARM11     FECHADA   360 shards, 84 bancos, 0 com rc!=0, 821.3 MB de C
2 runner e link    FECHADA   runner 376778503 B, profile=review optimization=enabled NDEBUG=1 IPO=1 PGO=OFF rings=0; ELF texto=13344256 data=124372 bss=25989412 dec=39458040
3 jogo no console  FECHADA   console, 3967 quadros, 5.09 fps
4 save do jogo     FECHADA   save.bin de 65536 B com conteudo do jogo, sha1 b8972ac917d751f2, releitura 0 bytes diferentes (build/host-etapa4)
5 relatorio        FECHADA   1313 linhas, numeros medidos conferidos contra o log do aparelho
```

O `(build/host-etapa4)` no fim da linha 4 é a parte que impede a confusão: o gate fecha, e o texto diz que a evidência é do host. `testa-etapa4.py` continua passando nos sete casos sintéticos, o que mostra que a regra de três provas não foi afrouxada para caber na evidência nova.

### 22.6 A segunda gravação, achada andando de verdade

Quem chegou ao aperto não foi só a varredura. O `passeia2.py`, que anda em oito direções medindo quantos bytes da RAM mudam e aperta A a cada duas rajadas, partiu de `estado-m3`, andou 86 rajadas de 36 quadros e gravou no terceiro A da rajada 86:

```
 85 left  q=3060  mudou= 585403 
 86 left  q=3096  mudou=     53 PAREDE
    A x2: {'size': 65536, 'dirty': 1}
```

O log é `build/host/passeia-m3.log` (`acec470177d94a57…`). O `mudou=585403` duas rajadas antes é troca de mapa, e a rajada 86 é parede: o personagem chegou a um canto, apertou A e o jogo gravou. Ou seja, o gatilho é o exame do espelho com A, e não uma peculiaridade do savestate sondado; as duas rotas independentes (varredura de 121 estados e caminhada às cegas) chegaram no mesmo tipo de evento.

### 22.7 O que esta madrugada ensinou sobre instrumento

Três instrumentos nasceram nesta janela e dois deles não fizeram o que eu esperava, o que fica registrado para não repetir:

| instrumento | o que faz | resultado medido |
|---|---|---|
| `acha-texto.py` e `varre-texto.py` | varrem os 4 MB de RAM procurando texto do jogo em ASCII com marcação (`#COL(4)`, `#SEL(1)`) | 121 estados em 80 s; 23 deles têm o banco de texto do espelho (`This here's an`, `save point`), mas o texto está na RAM por área carregada, não por proximidade: não serve de detector de diálogo aberto |
| `passeia2.py` | anda em oito direções, mede bytes mudados na RAM, vira na parede e aperta A | andou e achou o gatilho de gravação; o ruído de repouso é 735 a 767 bytes em 36 quadros e uma caminhada muda 1.300 a 2.600, então o limiar de parede tem que ser cerca de 1.100, e não 6.000 como eu tinha posto |
| `analisa-mapa.py` | mede cores da tela de baixo para achar marcador de objetivo no mapa | não chegou a navegar; o mapa é centrado no jogador e o marcador não caiu nas faixas de cor testadas, então a navegação pelo mapa ficou para depois |

Duas tentativas anteriores desta sessão continuam descartadas com o mesmo peso: as palavras de posição em `0x023AE044` e `0x023AE058` não mudaram em 160 quadros de caminhada para a direita, e a presença de texto de espelho na RAM não indica que o diálogo está aberto, porque `estado-poco` guarda o texto do poço sem nenhuma tecla apertada.

### 22.8 A gravação no aparelho, medida em 12/12 entre 11h22 e 12h12

Faltava uma linha de console em que o jogo grava. Ela existe, e veio de uma sessão no New 2DS XL com orçamento de 3.060 quadros e teto de 45 minutos, os dois vindos de arquivo no cartão (`quadros.txt` e `limite-min.txt`, seção 5.2). O roteiro de teclas apertava A trinta vezes, a cada 90 quadros, a partir do quadro 240, com 8 quadros de toque, e foi o bastante para o jogo entrar no menu de save e gravar sem ninguém tocar no aparelho.

O log inteiro está em `build/console/etapa4/saida.txt` (407.340 B, sha1 `b787fdf41ea5fce4…`), e as linhas que interessam são estas, transcritas sem edição:

```
[okamiden-3ds] inicio
[okamiden-3ds] memoria livre antes do boot: 0 KB
[rom] sha1=335c57857d1200007fb51cfaf2b2e4bdc9c918bb
[laco] quadros a rodar: 3060 (de quadros.txt)
[laco] teto de tempo: 45 min (de limite-min.txt)
[save-vivo] quadro=60 65536 bytes dirty=0 sha1=f32fb8eaf83a6aa4f22abb31cb8381b035a3a288
[save-vivo] quadro=1560 65536 bytes dirty=1 sha1=57144011c80bbaf54456d96955f7ae466524045a
[save-vivo] quadro=1620 65536 bytes dirty=1 sha1=f2303d81fcfcbb19141ee56946a73cde67fcb0fc
[save-vivo] quadro=1920 65536 bytes dirty=1 sha1=006e2f3f835dae59e143a2f5a6327cc31edc601a
[save-vivo] quadro=1980 65536 bytes dirty=1 sha1=09aa16a6d952bd36b9230c3d65b7f3fe1e55cbf4
[save-vivo] quadro=2280 65536 bytes dirty=1 sha1=b916469e4919eb6a1862ef3e5f05a97a9c0aa809
[save-vivo] quadro=2340 65536 bytes dirty=1 sha1=e1d49254200edcefbb0761d954222befcbfb21c9
[save-vivo] quadro=2640 65536 bytes dirty=1 sha1=0c567fd8cdb3084d60c8fa48c2ad6fa5787e05d7
[save-vivo] quadro=2700 65536 bytes dirty=1 sha1=3a17a5fb859b1e4e1613b1f77c63353f08f74cca
[tempo] parede=2111.44 s rodadas=0 amostradas=0 escala=0.00
[save] 65536 bytes flush=0 dirty=1 sha1=3a17a5fb859b1e4e1613b1f77c63353f08f74cca
[releitura] 65536 bytes do cartao SD voltaram ao cartucho: cartucho=65536 bytes sha1=3a17a5fb859b1e4e1613b1f77c63353f08f74cca CONFERE (0 bytes diferentes)
```

As linhas `[save-vivo]` são de `checa_save_vivo()` (`port3ds/main-3ds.cpp:895`), que compara o digest do chip a cada 60 quadros e só escreve quando ele muda. O `quadro=60` traz `dirty=0` e o digest `f32fb8ea…`, que é o do arquivo enviado ao cartão antes da sessão: prova de que a leitura do cartão SD entrou no cartucho. Do quadro 1560 ao 2700 o chip muda **oito vezes** e `dirty=1` fica ligado, e quem liga esse contador é o byte da EEPROM mudando com WREN e ciclo de escrita válidos (seção 22.1), não um rótulo do port.

O que ficou no cartão SD no fim da sessão, com o tamanho e o sha1 medidos aqui depois de baixar de novo:

| arquivo no cartão | tamanho | sha1 | o que é |
|---|---|---|---|
| `save.bin` | 65.536 B, 7.726 bytes diferentes de `0xFF` | `3a17a5fb859b1e4e…` | dump do chip que o port fez no fim (`dump_save()`, `port3ds/main-3ds.cpp:860`) |
| `save-info.txt` | 57 B | `74040f989ec3b0f2…` | tamanho e sha1 do dump, escritos pelo port |
| `okamiden.sav` | 65.536 B, 7.726 bytes diferentes de `0xFF` | `3a17a5fb859b1e4e…` | o save canônico no cartão, byte a byte igual ao dump, **0 bytes diferentes** |

**O carimbo de tempo fecha a história.** O `MDTM` do FTPD devolve `20261212120446` para `okamiden.sav`, para `save.bin`, para `save-info.txt` e para o `resumo.json`: os quatro foram escritos no mesmo instante, às 12h04min46s, dentro da sessão que começou às 11h22. Não é arquivo de outra rodada nem cópia minha de uma pasta antiga.

**A ressalva da releitura, que é a parte fácil de errar.** O `[releitura] CONFERE` não é prova independente de nada: `verify_save_readback()` (`port3ds/main-3ds.cpp:938`) lê o `save.bin`, carrega esses bytes no modelo de cartucho e compara com o mesmo `save.bin`. O que ele prova é que o cartucho aceita de volta a imagem que o port gravou; a prova de que a imagem veio do jogo é a série `[save-vivo]` com `dirty=1`, e são duas provas diferentes, medidas por caminhos diferentes.

**O defeito que esta sessão achou no caminho de publicação.** O log tem **1.890 linhas** `[save] flush failed for sdmc:/okamiden/okamiden.sav: cannot atomically publish battery save` e **nenhuma** linha `[save] wrote`. O caminho é `nds_battery_save_write_atomic()` (`runner/src/battery_save.cpp:63`), que passa por `recomp_atomic_file_store()` (`external/recomp-persistence-core/src/atomic_file.c`): abre um temporário exclusivo `okamiden.sav.tmp-<pid>-<ptr>-<tentativa>`, grava os 65.536 bytes, faz `fflush` e `fsync`, fecha e só então `rename()` por cima do alvo. Algum desses passos falha no FAT do 3DS, e a mensagem não carrega `errno`, então o passo exato não está identificado.

Duas leituras continuam possíveis, e o log não separa as duas: ou pelo menos uma publicação passou e a linha de sucesso foi apagada, ou o `rename` executou a troca e mesmo assim voltou erro. As duas dão no mesmo lugar prático: **o arquivo que está no cartão prova que o chip chegou lá, não que o caminho de gravação funcione.** O motivo de o log não separar as duas é um defeito dele: o port abre o próprio log três vezes, `g_log = fopen(kLogPath, "w")` em `port3ds/main-3ds.cpp:1159` e `freopen(kLogPath, "a", stdout)` e `freopen(kLogPath, "a", stderr)` em 389 e 390, então um fluxo sobrescreve linha do outro. A prova está na linha 3551 do `saida.txt`, que começa no meio de uma palavra (`sav: cannot atomically publish battery save`). Conserto barato, e é o primeiro item da seção 22.9: imprimir o `errno` de cada passo e ter um caminho direto de gravação como reserva.

**O ritmo, e por que ele foi pior que o do benchmark.** São 3.060 quadros em 2.111,44 s, ou **1,45 fps**, contra os 2,72 fps da build de 64 KB medidos em 11/12 (seção 14). A diferença tem duas causas medidas. A primeira é a tempestade de gravação: cada tentativa falhada grava 64 KiB num temporário no cartão antes de desistir, e 1.890 tentativas são 118 MiB escritos e jogados fora, com o jogo parando no menu de save entre uma e outra. A segunda é a fatia interpretada: **65% das instruções** rodaram no interpretador, 239.757.758 de 385.843.765 no ARM9 e 64.183.866 de 80.561.512 no ARM7 (`[tier3]` contra o `[q] 3060`), porque só 2 bancos AOT cabem no build (`[aot] 2 banco(s) registrado(s)`). O 1,45 fps desta sessão é piso com a gravação atrapalhando, não a velocidade limpa do port.

**O que a tela mostrou, e a leitura errada que eu tinha feito do log.** A 1,45 fps com paradas de escrita, o app ficou oito minutos parado no menu "Overwrite Data" depois de terminar os 3.060 quadros, e eu registrei isso como "o jogo continuou rodando depois do orçamento de quadros". A contagem do log desmente a leitura, e a contagem foi refeita por um script separado, `analisa-etapa5.py`, justamente para não depender do censo anterior. O arquivo tem exatamente 3.060 linhas `[q]`, uma por quadro, numeradas de 1 a 3.060 sem salto e sem repetição; a linha `[okamiden-3ds] fim; pressione START para sair` é a 3.551 de 5.442, e as 1.891 linhas que vêm depois dela são falhas de publicação. Logo abaixo da linha do fim, na 3.552, o que está escrito é um pedaço de linha, `sav: cannot atomically publish battery save`, sem o prefixo `[save] flush failed for sdmc:/okamiden/okamiden.` que todas as outras têm; a última linha do arquivo, a 5.442, termina no meio da palavra ("cannot atomic") e o arquivo não termina com quebra de linha. Pedaço de linha no começo e linha cortada no fim são a assinatura de um fluxo escrevendo por cima do outro, e é isso que os três escritores faziam. O laço `run_frames()` (`port3ds/main-3ds.cpp:668`) chama `scheduler_run_round()` no mesmo fio, sem núcleo em segundo plano (`nds_gpu3d_set_threaded(false)` em 513 e `nds_gpu2d_set_threaded(false, 0)` em 522), então quando o orçamento acaba o jogo para de rodar na hora e o app passa a esperar START com o último quadro desenhado na tela, exibindo o diálogo "Overwrite Data" que o jogo tinha aberto no quadro 3.060. Os oito minutos parados são o app parado de propósito, não o laço de gravação.

O que produziu a aparência de 1.890 gravações depois do fim é o defeito do próprio log, o mesmo do parágrafo da publicação: `g_log` abria o arquivo em `"w"` com posição própria a partir do zero, enquanto stdout e stderr eram redirecionados em `"a"` e escreviam sempre no fim. Cada linha do `g_log` caía por cima de bytes que os outros dois fluxos já tinham escrito, e o que sobrou no arquivo foram justamente as linhas de stderr do motor, que é por onde saem as falhas de publicação. **A ordem do arquivo não era a ordem do tempo**, e a frase sobre o jogo continuar rodando sai desta edição corrigida.

**O START derruba o app.** Às 12h12min46s, ao apertar START na tela de fim, o app caiu. O Luma gravou dois dumps, `build/console/etapa4/dump-crash_dump_00000000.dmp` (284 B) e `..._00000001.dmp` (276 B), os dois só com metadados, e o `/luma/errdisp.txt` (602 B) só tem erro antigo do menu do sistema, de 2011 (`c8804497`, processo `menu`), então a causa não está lá. O caminho de saída é `archiveUnmountAll(); fsExit(); gfxExit();` no fim de `port3ds/main-3ds.cpp`, com o núcleo do jogo ainda rodando: é o candidato, e ainda não é prova.

**Proveniência da ROM, que muda a leitura dos números.** O `[rom] arquivo` desta sessão é `sdmc:/Roms e cia/Okamiden (limpa).nds`, sha1 `335c57857d120000…`, 134.217.728 bytes. Não é o baserom usado no PC, `ddc0a844d3935297…`: mesmo tamanho, conteúdo diferente. Todos os números desta seção são da cópia que está no aparelho.

**O gate, rodado com a evidência do console.** A pasta `build/console/etapa4/` guarda o log, o dump, o save devolvido pelo cartão, os dumps do Luma e um `PROVENIENCIA.md` que diz o que é cada arquivo. O `okamiden.sav` que eu tinha enviado ao aparelho foi renomeado para `okamiden-enviado-host.sav`, senão o gate leria a prova antiga em vez da nova. Com `ETAPA4_DIR=build/console/etapa4`:

```
== estado das cinco etapas ==
1 bancos ARM11     FECHADA   360 shards, 84 bancos, 0 com rc!=0, 821.3 MB de C
2 runner e link    FECHADA   runner 376778503 B, profile=review optimization=enabled NDEBUG=1 IPO=1 PGO=OFF rings=0; ELF texto=13344256 data=124372 bss=25989412 dec=39458040
3 jogo no console  FECHADA   console, 3967 quadros, 5.09 fps
4 save do jogo     FECHADA   okamiden.sav de 65536 B com conteudo do jogo, sha1 3a17a5fb859b1e4e, releitura 0 bytes diferentes
5 relatorio        FECHADA   1447 linhas, numeros medidos conferidos contra o log do aparelho
```

A contagem de linhas da quinta etapa pede uma nota: ela marcava 1.447 e o arquivo tem 1.530, porque a seção 22.8 é justamente o que ainda não existia quando o gate rodou. Não é número divergente, é ordem de leitura: o gate confere os números medidos contra o log do aparelho, e todos os 25 valores que ele exige continuam presentes depois desta edição.

**Custo desta sessão.** 50 minutos de janela no aparelho, das 11h22 às 12h12, com 35 min 11 s de execução medida (2.111,44 s) e 3.060 quadros. Nenhum build novo foi preciso: a `.3dsx` que estava no cartão desde 11/12 16h44 continuou valendo, e a conferência de sha1 dela contra o build local já estava na seção 21.10.

**A mesma medida, refeita em 12/12 às 19h43 com o build 5.** Esta seção mediu o save no aparelho pela primeira vez, com orçamento de 3.060 quadros e 35 min 11 s de execução. A sessão da seção 22.15 repetiu a medida no menor orçamento que ainda pega a gravação, 1.560 quadros, e acrescentou o pedaço que faltava aqui: a publicação do save pela rota atômica, e não pela escrita direta. Os números que esta seção usa como referência continuam de pé, o `quadro=60` com o save que veio do cartão e o `CONFERE (0 bytes diferentes)` no fim, e o que mudou foi o caminho entre um e outro, com `staged: ok (…) fs(com barra/com barra)` no lugar de `in place: ok`. Custo da repetição: 14 min 20 s de console e nenhuma compilação nova, porque o pacote já estava no cartão desde 18h29.

### 22.9 O que sobra

Não sobra prova, sobra defeito de engenharia. Dos três defeitos que a seção 22.8 mediu, os três primeiros cabem numa build só, e o quarto é a frente grande do projeto:

| defeito | o que ele é | custo estimado |
|---|---|---|
| publicação do save no 3DS | 1.890 falhas de publicação atômica e nenhuma linha de sucesso legível | cerca de 1 h: imprimir o `errno` de cada passo de `recomp_atomic_file_store()` e pôr gravação direta como reserva. **Fechado**: a rota publica pela service `fs` com a forma do caminho corrigida, medido na seção 22.15 |
| saída no START | o app cai quando o START é apertado no fim e o Luma grava dois dumps | menos de 1 h: parar o núcleo do jogo antes de `archiveUnmountAll()`. **Fechado**: quatro passos de saída e nenhum despejo novo, medido três vezes (seções 22.13, 22.14 e 22.15) |
| log com três escritores | as 1.890 falhas de publicação parecem acontecer depois do `[fim]` quando são anteriores: `g_log` abria o log em `"w"`, com posição própria a partir do zero, e cada linha dele caía por cima das linhas que stdout e stderr escreviam em `"a"` | cerca de 1 h: um escritor só no arquivo de log, porque abrir os três em `"a"` não basta quando o sistema de arquivos do 3DS não honra `O_APPEND` a cada escrita. **Fechado**: 1.860 linhas em ordem, sem linha cortada, na seção 22.14 e de novo na 22.15 |
| velocidade | 65% das instruções no interpretador, 2 bancos AOT, 1,45 a 2,72 fps | a frente de semanas da seção 7, e a única que decide se o jogo é jogável |

Os três primeiros se provam juntos, numa sessão de console de cerca de 20 min: um orçamento de 1.560 quadros já basta, porque o save acontece no quadro 1560 (seção 22.8). O quarto não tem número fechado de horas nesta edição e eu não invento um: o que existe medido é a fatia interpretada por CPU (seção 22.8) e o custo de compilar os 360 shards (seção 7), e o que falta é cobertura AOT que caiba nos 128 MiB por processo do 3DS.

**O que a sessão das 16h25 mudou nesta tabela.** As linhas do log e da saída no START fecharam, e a da publicação fechou pela metade, tudo medido na seção 22.13. O log saiu com 1.860 linhas em ordem, sem linha cortada, e o arquivo de passos trouxe os quatro passos da saída sem despejo novo: o defeito dos três escritores não reapareceu. A publicação não perdeu um byte (0 falhas de `flush`, chip igual a arquivo igual a despejo, releitura CONFERE), mas a rota atômica não foi usada, porque o `rename` do POSIX falha com `ENOENT` neste cartão e a gravação caiu na escrita direta. O item que sobra da tabela deixou de ser "descobrir qual passo falha" e virou "atravessar o `rename` por outra porta", que é o que o build 3 tenta pela service `fs`. Custo medido até aqui: 22 min de console na mão na sessão das 16h25 (16h25min06s a 16h39min28s de execução, mais a conferência do cartão às 16h35 e a colheita por FTP), contra as 6 h de estimativa das três linhas.

**O que a sessão das 18h15 e o build 5 mudaram nesta tabela.** A linha da publicação continua aberta, mas a descrição dela envelheceu: "atravessar o `rename` por outra porta, que é o que o build 3 tenta pela service `fs`" não descreve mais o estado, porque o build 3 chegou ao console, o build 4 tentou a troca em três saltos pela service `fs` e o serviço recusou com `0xE0E046BE`, e o build 5 troca a forma do caminho e sonda o `rename` uma vez por sessão. O erro do build 4 decodifica em nível 28 (uso), resumo 7 (argumento inválido), módulo 17 (`fs`) e descrição 702 (caminho inválido), o que apontou para o próprio código e não para o servidor; a correção e a prova de bytes que a acompanha estão na seção 22.14. A estimativa em horas da linha não mudou, mas o que sobra nela deixou de ser "descobrir a porta" e virou "ler a rota do build 5 na sessão que falta", com a causa identificada em vez de suposta.

**O que a sessão das 19h43 fez nesta tabela.** As três primeiras linhas fecharam, com número. A publicação do save publica pela service `fs`, a saída no START tem os quatro passos e nenhum despejo novo em três builds diferentes, e o log sai inteiro e em ordem. O custo real das três ficou muito abaixo da estimativa: 43 min de console em três sessões (14 min 22 s às 16h25, 14 min 23 s às 18h01 e 14 min 20 s às 19h43), mais quatro builds e duas rodadas de emulador, contra as cerca de 3 h estimadas só para escrever as correções, sem contar as sessões que a estimativa não previa. A linha que sobra é a da velocidade, e ela continua sendo a única que decide se o port é jogável; a sessão desta noite acrescentou a ela um dado que a discussão anterior não tinha, o de que trechos do meio da sessão passam de 3,8 fps, então 1,81 fps é o comportamento do fim e não uma propriedade fixa do código.

### 22.10 As três correções, escritas em 12/12 e refeitas às 12h56

A build que está no cartão agora é a segunda da etapa 5. A primeira, das 12h39, foi substituída no mesmo turno porque a terceira correção dela não resolvia o defeito que dizia resolver: abrir os três fluxos em `"a"` não conserta dois `FILE*` com posição própria quando o sistema de arquivos do 3DS não trata `O_APPEND` a cada escrita (o parágrafo do log explica a troca). A que vale é `okamiden-3ds-hot-tela.3dsx`, 13.643.916 B, sha1 `c52fb9022c9c74e5…`, enviada por FTP para `/3ds/okamiden/` às 12h57min12s (o `MDTM` do FTPD devolve `20261212125712` e o `SIZE` os mesmos 13.643.916 B) e baixada de volta inteira para comparar aqui: mesmo tamanho, mesmo sha1, então o que vai rodar é exatamente o que foi medido. O ELF que a gerou é `okamiden-arm11-hot-tela.elf`, 16.922.832 B, sha1 `58b6860808eb5585…`, texto 13.355.752 B, data 124.396 B e bss 25.989.452 B. As contas completas, os sha1 das quatro fontes alteradas e os artefatos substituídos estão em `build/console/etapa5/build-etapa5.txt`.

O que mudou, arquivo por arquivo:

`ndsrecomp/runner/src/battery_save.cpp` (7.094 B, sha1 `3ef3e24fd4396d81…`) é a correção da publicação. `recomp_atomic_file_store()` continua sendo a primeira tentativa; se ele falhar, o port repete a publicação por partes (`fopen` do temporário, `fwrite`, `fflush`, `fsync`, `fclose`, `rename` por cima do alvo) guardando o nome do passo e o `errno` de cada um, inclusive `strerror`; se o `fsync` for o único que falha, ele é anotado mas não impede o `rename`, porque um `fsync` não implementado pelo dispositivo não é motivo para perder o save. Se a publicação por partes também falhar, a última reserva é escrever direto no alvo (`fopen` em `"wb"`), que não é atômica e por isso só roda depois das outras duas. O motivo de cada rota sai como uma linha `[save] publish route: ...`, uma vez por mudança de resultado e não uma vez por gravação, e é essa linha que vai dizer na próxima sessão qual passo do FAT do 3DS recusa a publicação. Ela escreve em `nds_log_stream()`, não em stderr, pela razão do parágrafo do log. O texto do erro final continua curto e ASCII e continua entrando na mensagem `[save] flush failed for <arquivo>: <motivo>` que o `io.cpp` já imprime.

`ndsrecomp/runner/src/io.cpp` (190.446 B, sha1 `2be6f53b2df6db46…`) e `ndsrecomp/runner/src/io.h` (21.714 B, sha1 `ba7f92aeb5bb59ec…`) são a correção do log pelo lado do motor, e ela virou a mais importante das três, porque sem log confiável as outras duas não se leem. O `io.cpp` ganhou `g_nds_log`, um `FILE*` que começa nulo de propósito (um inicializador `= stderr` viraria construtor estático, e este build não deve depender de a tabela de inicialização de C++ ter rodado antes da primeira linha de log), a função `nds_log_stream()` que devolve `g_nds_log` quando o port instalou um e stderr quando não instalou, e `nds_io_set_log_stream()`, que é como o port instala o dele. As 16 chamadas `std::fprintf(stderr, ...)` que existiam espalhadas no `io.cpp` passaram a escrever em `nds_log_stream()`, e o `io.h` declara as três coisas. Com isso, todo o log do motor sai por um `FILE*` só, o que o port controla.

`port3ds/main-3ds.cpp` (57.232 B, sha1 `832f10bafeabf185…`) leva as outras duas correções e a instalação do fluxo. A da saída: `archiveUnmountAll()` saiu do fim do `main`, o `g_log` é fechado antes de `fsExit()` e `gfxExit()`, e cada passo grava uma linha em `sdmc:/okamiden/saida-passos.txt` (`start` ou `apt-saiu`, `log-fechado`, `fs-exit`, `gfx-exit`), num arquivo aberto e fechado passo a passo, porque o log já está fechado quando o desmonte acontece. Se o app morrer de novo no START, a última linha desse arquivo diz em qual passo, e é isso que a seção 22.8 não conseguiu dizer com dois dumps de 284 bytes. O passo inicial agora distingue os dois caminhos de saída: `start` só quando o START foi apertado, `apt-saiu` quando o app saiu por outro caminho (HOME, encerrar pelo menu), para o rastro não mentir. A do log: depois de abrir `sdmc:/okamiden/saida.txt` o `main` chama `setvbuf(g_log, _IONBF)` e `nds_io_set_log_stream(g_log)`, e o bloco que fazia `freopen` de stdout e stderr para o cartão foi removido. Com isso stderr continua sendo o console de texto, o arquivo tem um escritor só, sem buffer, e o único descritor aberto no SD no fim é o do log, que é fechado antes de `fsExit()`.

**Por que a terceira correção foi trocada.** A primeira versão dela, a das 12h39, punha `g_log`, stdout e stderr em `"a"` e deixava os dois últimos sem buffer. Isso resolve o caso em que o problema é a posição inicial do `g_log` no zero, que é o que o log da etapa 4 mostra: a linha de fragmento na 3.552 e as 1.890 falhas no fim do arquivo. Mas não resolve o caso geral, e o caso geral é o que decide a próxima sessão: dois `FILE*` sobre o mesmo caminho só são seguros se cada escrita for anexada ao fim pelo próprio sistema de arquivos, e o desvio de dispositivo do `sdmc` do 3DS não é POSIX nesse ponto. Se ele só posiciona no fim na abertura, dois fluxos em `"a"` voltam a se sobrepor exatamente como em `"w"`, e a sessão de 20 min gastaria a única evidência que interessa: as linhas `[save] publish route:`. Como o aparelho ainda não tinha rodado essa build, trocar custou um ciclo de compilação e envio, não uma medição. Fica registrado com honestidade que a versão em `"a"` nunca foi medida no aparelho: ela foi descartada por desenho, não por falha observada.

`link-3ds.py` (6.058 B, sha1 `bb79d249d460f989…`) entrou na lista `REFRESH` com `battery_save.cpp.o`, que faltava: sem isso o objeto antigo continuava dentro de `libndscore-arm11.a` e o link não via a correção, mesmo com o `.o` novo no disco.

Quatro conferências feitas nos objetos e no cartão, para a correção não ficar só no fonte. Em `build\arm11-obj\io.cpp.o` (489.220 B, sha1 `1edd3d70330f17a9…`) o `nm` mostra `nds_log_stream()` e `nds_io_set_log_stream()` definidos e `g_nds_log` em `.bss`, e o objeto não referencia stderr nem `freopen`. Em `build\arm11-obj\battery_save.cpp.o` (30.828 B, sha1 `b7c8997a41c98b1f…`) as cadeias `[save] publish route:` e ` errno=` estão presentes, o único símbolo indefinido de log é `nds_log_stream()`, e não há referência a stderr. Em `build\arm11-obj\main-3ds.cpp.o` (32.368 B, sha1 `b7176cc36782d9b6…`) estão `saida-passos.txt`, `marca_passo`, `log-fechado`, `fs-exit`, `gfx-exit` e `apt-saiu`, o objeto chama `nds_io_set_log_stream()` e não referencia stderr nem `freopen`, e `archiveUnmountAll` continua aparecendo como símbolo indefinido, o que é esperado: as duas chamadas que restam estão nos caminhos de erro (ROM não encontrada, em `main-3ds.cpp:1214`, e boot abortado, em `main-3ds.cpp:1243`), sempre depois de `fclose(g_log)`, e não no caminho de saída normal. No cartão, o `.3dsx` foi baixado de novo inteiro por FTP e comparado aqui: 13.643.916 B, sha1 `c52fb9022c9c74e5…`, idêntico ao pacote local.

**O que ainda não é prova.** Nada disso foi medido no aparelho ainda. A build está no cartão com o roteiro da sessão (`quadros.txt` = 1560, `limite-min.txt` = 45, `teclas.txt` = 472 B, o mesmo roteiro de A em rajadas a cada 90 quadros a partir do quadro 240), e o que falta é a sessão rodar. Ela vai responder três perguntas, cada uma com uma linha de log própria: qual rota de publicação o SD aceita (a linha `[save] publish route:`), se a saída no START passa ou em qual passo para (`saida-passos.txt`), e se o log de escritor único escreve 1.560 linhas `[q]` em ordem, sem salto, sem repetição e sem linha partida no meio de palavra. Até essa sessão, o estado desta seção é: defeito de diagnóstico fechado, correção escrita e instalada, medição no aparelho pendente. A seção 22.11 já mediu duas dessas três perguntas no emulador, com a mesma build e o mesmo save inicial, e o que sobra para o aparelho é a terceira.

Uma nota de método sobre a terceira linha da tabela da seção 22.9: o defeito não era o jogo continuar rodando, como eu tinha escrito, era o log mentir sobre a ordem. A correção não mexe no laço de quadros, que já parava na hora certa; mexe em quem escreve o log. Quem lê a seção 22.8 depois desta edição encontra a versão corrigida, e a frase anterior fica registrada aqui como erro meu de leitura, não como erro do port.

Enquanto isso, a etapa 4 fica fechada com a metade do aparelho medida, e não com a alegação de que o console grava de forma confiável. A diferença entre as duas frases é o parágrafo da publicação, e ela não some porque o gate passou.

**O build 3, com a quarta rota, escrito às 16h55.** A sessão de console das 16h30 respondeu a pergunta desta seção e a resposta obrigou uma quarta rota: o `rename` do POSIX volta `ENOENT` neste cartão mesmo com o temporário escrito e sincronizado, então a publicação precisa de outra porta para atravessar do temporário para o alvo. Em `ndsrecomp/runner/src/battery_save.cpp` (9.579 B, sha1 `82cfa76d163e0fcbd95a879e16bb6cf61eb11357`), quando o `rename` do POSIX falha, a publicação chama `FSUSER_RenameFile` da service `fs` (`sdmc_archive()` abre o arquivo SDMC uma vez com `FSUSER_OpenArchive`, `rename_via_fs()` tira o prefixo `sdmc:/` e chama a função), e a anotação do passo ganhou o tamanho do temporário naquele instante (`tamanho_do_temporario()`, que devolve "temp com N bytes" ou "temp ausente"), porque as duas causas do `ENOENT` se separam por aí. A ordem final é depósito compartilhado, publicação por partes com `rename` do POSIX, `rename` pela service `fs`, escrita direta. O objeto `battery_save.cpp.o` cresceu de 30.828 B para 35.520 B (sha1 `2c700cacdb97da1f…`), o ELF ficou com texto 13.359.604 B, data 124.396 B e bss 25.989.452 B, o `.3dsx` passou a 13.647.788 B (sha1 `146e9a1abe00a8cfc12ed72720d63ecb188728d5`) e o `.cia` a 6.419.392 B (sha1 `47d03aa6b3893656da8d60a0bea42f97ec936cfa`). As contas completas estão em `build/console/etapa6/build-etapa6.txt`. Nada disso está provado no aparelho até a próxima sessão: o que existe é o fonte compilado, o pacote no cartão desde 16h56 e a linha de log que vai dizer se a service `fs` aceita o que o POSIX recusou. Duas conferências fecham a distância entre o que está no disco e o que vai rodar. A primeira é o pacote: às 17h09min o `.3dsx` do cartão foi baixado de volta inteiro por FTP e bateu com o local nos 13.647.788 B e no sha1 `146e9a1abe00a8cfc12ed72720d63ecb188728d5`, e a cópia ficou em `build/console/etapa6/3dsx-no-cartao.3dsx`; sem esse passo, "o build 3 está no cartão" seria confiança no nome do arquivo. A segunda é o binário: as marcas da quarta rota estão no objeto e no ELF, não só no fonte, e a busca por bytes acha `rename(posix)`, `temp com` e `temp ausente` em `battery_save.cpp.o` e `rename(posix)`, `temp com` e `FSUSER_RenameFile` em `okamiden-arm11-hot-tela.elf`; o objeto continua sem referenciar stderr, como nas duas builds anteriores.

### 22.11 A rota de publicação que o SD aceitou, medida no emulador às 15h09

A pergunta que a sessão do aparelho ia responder primeiro era qual passo da publicação atômica o cartão SD recusa. Ela foi respondida antes, no emulador, sem tocar no console, e o resultado muda o que a sessão do aparelho precisa provar.

O que rodou foi exatamente o `.3dsx` que está no cartão, o mesmo de sha1 `c52fb9022c9c74e555c0504f9bdd426f11c598c6`, no Azahar, com o orçamento de 2.000 quadros e o mesmo roteiro de teclas da sessão do console (472 B, baixado do cartão por FTP, sha1 `d4a27da556b9f8333754958d9f8bf6c13847ac3a`). A única diferença em relação à rodada anterior desta noite foi o save inicial: em vez de deixar o jogo criar um save vazio, o `okamiden.sav` do SD do emulador foi semeado com o arquivo com que a sessão do console das 11h22 começou, `build/console/etapa4/okamiden-enviado-host.sav`, 65.536 B, sha1 `f32fb8eaf83a6aa4f22abb31cb8381b035a3a288`. Sem esse passo o jogo do emulador nunca chegava ao menu de save, e foi por isso que a rodada anterior desta tarde não viu nenhuma gravação.

As linhas do save, transcritas sem edição de `build/console/azahar-save/saida.txt` (139.788 B, sha1 `55165e81c2976762f481db889cc14ab742d413a1`):

```
[save] loaded 65536 bytes from sdmc:/okamiden/okamiden.sav
[save-vivo] quadro=60 65536 bytes dirty=0 sha1=f32fb8eaf83a6aa4f22abb31cb8381b035a3a288
[save] publish route: shared atomic store: failed; staged: ok (fsync ok)
[save] wrote 65536 bytes to sdmc:/okamiden/okamiden.sav
[save] wrote 65536 bytes to sdmc:/okamiden/okamiden.sav
[save] wrote 65536 bytes to sdmc:/okamiden/okamiden.sav
[save-vivo] quadro=1560 65536 bytes dirty=0 sha1=57144011c80bbaf54456d96955f7ae466524045a
[save] wrote 65536 bytes to sdmc:/okamiden/okamiden.sav
[save] wrote 65536 bytes to sdmc:/okamiden/okamiden.sav
[save] wrote 65536 bytes to sdmc:/okamiden/okamiden.sav
[save-vivo] quadro=1620 65536 bytes dirty=0 sha1=f2303d81fcfcbb19141ee56946a73cde67fcb0fc
```

Três coisas ficaram medidas nesse bloco. A primeira é que `recomp_atomic_file_store()` falha, e falha igual nos dois ambientes: o mesmo binário ARM11, rodando sobre o sistema de arquivos do 3DS numa ponta e sobre o NTFS do PC na outra, devolve a mesma rota `shared atomic store: failed`. Isso descarta a hipótese de o cartão SD do aparelho ser o culpado e joga a falha para dentro do caminho que essa função usa na libctru. A segunda é que a reserva por partes funciona e publica: `staged: ok (fsync ok)` e seis linhas `[save] wrote 65536 bytes`, contra as 1.890 falhas da seção 22.8 e nenhuma linha de sucesso daquela sessão. A terceira é que o conteúdo publicado é o mesmo que o aparelho gravou: os digests do quadro 1560 (`57144011c80bbaf54456d96955f7ae466524045a`) e do quadro 1620 (`f2303d81fcfcbb19141ee56946a73cde67fcb0fc`) são idênticos aos dois que a sessão do console registrou nos mesmos quadros, então o jogo do emulador andou o mesmo caminho do jogo do aparelho e a publicação aqui não é de outro trecho.

O `dirty=0` nas três linhas `[save-vivo]` é a diferença que se espera entre as duas builds, e não um defeito: `checa_save_vivo()` lê o contador depois de a gravação ter sido publicada na hora, então ele já o encontra limpo. Na build antiga o contador ficava em 1 porque nada publicava.

O log desta rodada também fecha a pergunta do escritor único, com um número diferente do que a sessão do aparelho vai dar e pelo mesmo motivo: 2.178 linhas, das quais 1.795 são `[q]`, numeradas de 1 a 1795 sem salto, sem repetição e sem linha partida, zero linhas sem o prefixo `[` e zero caracteres de substituição. A rodada pediu 2.000 quadros e parou no 1795 porque o arnês que a conduz desiste de esperar a linha `[okamiden-3ds] fim` depois de 1.500 s e encerra o emulador; por isso esta pasta não tem `saida-passos.txt` nem `[releitura]`, e as duas continuam pendentes do aparelho.

**O que esta medição não prova, e a diferença importa.** Ela não diz qual passo de `recomp_atomic_file_store()` falha, porque a função devolve só sucesso ou falha e o interior dela, em `ndsrecomp/external/recomp-persistence-core/src/atomic_file.c`, abre o temporário com `fopen` em modo `"wbx"` e não reporta `errno` nenhum. O que está medido é que ela falha nos dois ambientes com o mesmo binário; qual das etapas dela recusa o `"wbx"` continua sem medição, e é a próxima instrumentação a escrever, não a próxima suposição a registrar. Ela também não substitui a sessão do aparelho: o que continua sendo do console é a rota no FAT dele, os passos da saída no START e as 1.560 linhas `[q]` do log de escritor único no aparelho.

O custo desta rodada foi de 26 min de parede (15h09 a 15h35), sem nenhuma ação no console, e ela existe porque a sessão do aparelho é a que consome o tempo do usuarior na frente do 2DS: cada pergunta que o emulador responde antes é uma pergunta a menos para descobrir depois de 20 min de espera.

### 22.12 A segunda rodada no emulador, que foi até o fim do orçamento

A seção 22.11 parou no quadro 1795 porque o arnês desiste de esperar o fim depois de 1.500 s, e por isso não teve `saida-passos.txt` nem `[releitura]`. Esta seção é a repetição da mesma sessão com o teto elevado de 1.500 s para 3.600 s e o orçamento em 2.100 quadros, e ela fecha, fora do aparelho, as três perguntas que estavam abertas.

O que rodou foi o mesmo `.3dsx` de sha1 `c52fb9022c9c74e555c0504f9bdd426f11c598c6`, com o mesmo save inicial de sha1 `f32fb8eaf83a6aa4f22abb31cb8381b035a3a288` e o mesmo roteiro de teclas de sha1 `d4a27da556b9f8333754958d9f8bf6c13847ac3a`. A diferença é o script, `roda-azahar-save2.py` (9.381 B, sha1 `54d82b77160b1ef7932a8d5311389fa2cdba0443`), que além do teto maior passou a copiar o roteiro da evidência local quando o FTPD do console não responde, conferindo o sha1 antes de começar: o FTPD estava fora às 15h47 e o roteiro veio de `build/console/azahar-save/`, provado igual ao do cartão pelo sha1.

O primeiro resultado é do defeito 3. O app parou no quadro pedido e não continuou: `[fim] 2100 quadros em 1751.09 s (1.20 fps)` e, como última linha do arquivo, `[okamiden-3ds] fim; pressione START para sair`. O log tem 2.562 linhas e exatamente 2.100 linhas `[q]`, numeradas de 1 a 2100 sem salto nem repetição. Não houve quadro 2101.

O segundo é do defeito 2. `saida-passos.txt` (35 B, sha1 `fce084d7b40ace97123c62a6800f25287f917485`) tem os quatro passos, na ordem:

```
start
log-fechado
fs-exit
gfx-exit
```

Isso é o caminho de saída inteiro percorrido, com o log fechado antes do `fsExit()` e o `gfxExit()` por último. Nenhum dump foi gerado e o processo não morreu no meio do caminho, o que é exatamente o que o crash do START impedia.

O terceiro é do defeito 1, e é o mais completo dos três porque inclui a releitura. Houve uma linha de rota, `[save] publish route: shared atomic store: failed; staged: ok (fsync ok)`, dez linhas `[save] wrote 65536 bytes to sdmc:/okamiden/okamiden.sav` e nenhuma linha `[save] flush failed`. No fim do laço, as linhas do despejo e da conferência:

```
[save] 65536 bytes flush=1 dirty=0 sha1=09aa16a6d952bd36b9230c3d65b7f3fe1e55cbf4
[save] reloaded 65536 bytes from sdmc:/okamiden/save.bin
[releitura] 65536 bytes do cartao SD voltaram ao cartucho: cartucho=65536 bytes sha1=09aa16a6d952bd36b9230c3d65b7f3fe1e55cbf4 CONFERE (0 bytes diferentes)
```

`flush=1 dirty=0` é a diferença medida contra a sessão antiga do aparelho, que fechou em `flush=0 dirty=1`: aqui não sobrou nada para gravar na saída porque a publicação aconteceu durante o jogo. O arquivo ficou igual ao chip, `save.bin` e `okamiden.sav` são os dois de 65.536 B com sha1 `09aa16a6d952bd36b9230c3d65b7f3fe1e55cbf4`, e a releitura achou 0 bytes diferentes.

A reprodutibilidade tem três testemunhas. As linhas `[save-vivo]` desta rodada nos quadros 1560 e 1620 trazem `57144011c80bbaf54456d96955f7ae466524045a` e `f2303d81fcfcbb19141ee56946a73cde67fcb0fc`, os mesmos dois digests da rodada da seção 22.11 e os mesmos dois que a sessão do console da seção 22.8 registrou nos mesmos quadros. Três sessões independentes, um mesmo conteúdo quadro a quadro.

Uma correção de leitura que esta rodada obriga. Na seção 22.11 eu escrevi que o log não tinha nenhuma linha sem o prefixo `[`. Isso valia para aquele arquivo, que parou antes do relatório de saída. Com a sessão chegando ao fim, aparecem quatro linhas com dois espaços no começo, entre `[tier3]` e `[tempo]`, que são continuação de um único bloco de diagnóstico do runner:

```
  Dispatch arm9: total=34679813 (resume=11843112 yield=1853015 exchange=158271) literal branch/call/fallthrough=22162273
  Dispatch arm7: total=3626449 (resume=2137475 yield=52290 exchange=133219) literal branch/call/fallthrough=442051/26858
  GPU2D threading: threaded=0 inline=403200 helped=0 captures_applied=0 fence_wait=0.000 ms
  GPU2D fences:   (drains/lines)
```

São quatro linhas de um bloco só, no lugar esperado do relatório de saída, e nenhuma delas parte uma linha `[q]` ou `[save]`. O critério correto para o escritor único não é "toda linha começa com colchete", e sim "nenhuma linha é cortada no meio e a ordem é a do tempo", que é o que se mede aqui.

**O que continua sendo do aparelho.** Nada nesta seção substitui a sessão do console, porque o emulador não tem o FAT do cartão SD, não tem o ambiente da libctru no aparelho e não tem o `aptMainLoop()` do console. O que a sessão do console precisa provar ficou menor e mais específico: a mesma linha de rota `staged: ok` no cartão do 3DS, os mesmos quatro passos em `saida-passos.txt` sem dump, e as 1.560 linhas `[q]` em ordem no arquivo do aparelho, com `flush=1 dirty=0` no despejo.

**O cartão, conferido às 16h35.** O FTPD do console voltou ao ar às 16h35 e o cartão foi baixado e conferido peça por peça antes da sessão: `/3ds/okamiden/okamiden-3ds-hot-tela.3dsx` com 13.643.916 B e sha1 `c52fb9022c9c74e555c0504f9bdd426f11c598c6`, ou seja, exatamente o build 2 que o emulador acabou de exercitar; `quadros.txt` com `1560`; `limite-min.txt` com `45`; `teclas.txt` com 472 B e sha1 `d4a27da556b9f8333754958d9f8bf6c13847ac3a`; e `okamiden.sav` com 65.536 B e sha1 `3a17a5fb859b1e4e1613b1f77c63353f08f74cca`, que é o save que o próprio console gravou às 12h04, não o semeado no emulador. O cartão ainda carrega os artefatos da etapa 4, e isso não atrapalha: o app recria o `saida.txt` a cada execução.

### 22.13 A sessão de console das 16h25: dois defeitos fechados e o terceiro pela metade

A sessão que a seção 22.12 deixou pendente rodou no New 2DS XL com o build 2 (`/3ds/okamiden/okamiden-3ds-hot-tela.3dsx`, 13.643.916 B, sha1 `c52fb9022c9c74e555c0504f9bdd426f11c598c6`), os mesmos três arquivos de entrada já conferidos no cartão às 16h35 e o save de partida `3a17a5fb859b1e4e…`, que é o que o próprio console gravou às 12h04. O laço começou às 16h25min06s e fechou às 16h39min28s, com `[tempo] parede=862.10 s`. O log inteiro está em `build/console/etapa5/saida.txt`: 118.709 B, sha1 `6e0b0459d4f584ce2ac380d250867eae23ebe91c`, 1.860 linhas não vazias.

**Defeito 3, fechado.** O aparelho parou no quadro pedido e não andou um quadro além: 1.560 linhas `[q]`, numeradas de 1 a 1560 sem salto nem repetição, e a última linha não vazia do arquivo é o marcador de saída. As 17 linhas que vêm depois do `[fim]` são todas de encerramento e nenhuma é trabalho do jogo: duas de `[tier3]` com o total por CPU, duas de dispatch, as três de GPU2D, a de `[tempo]`, o despejo final de 65.536 B, a releitura, o `[resumo]` e o marcador de START. Medido pelo critério do conferente, que é o que conta, trabalho depois do `[fim]` deu zero: nenhuma linha `[q]`, nenhum `[save] wrote`, nenhum `[save-vivo]`, nenhuma falha de `flush`. A comparação com a sessão da etapa 4 é o que dá sentido ao número, porque é o mesmo aparelho, o mesmo roteiro e o mesmo teto de 45 min: lá foram 3.060 linhas `[q]` e 1.907 linhas depois do `[fim]`, das quais 1.890 são trabalho do jogo, todas `[save] flush failed`. Aqui são zero.

```
[quadros] 1560 em 862.06 s = 1.81 fps | insn9=220122186 insn7=29837622
[fim] 1560 quadros em 862.10 s (1.81 fps)
[tempo] parede=862.10 s rodadas=0 amostradas=0 escala=0.00
[save] 65536 bytes flush=1 dirty=0 sha1=7e193866e2cc7715a5f55ea270c85602b38d2688
[releitura] 65536 bytes do cartao SD voltaram ao cartucho: cartucho=65536 bytes sha1=7e193866e2cc7715a5f55ea270c85602b38d2688 CONFERE (0 bytes diferentes)
[okamiden-3ds] fim; pressione START para sair
```

**Defeito 2, fechado.** O START foi apertado com o jogo parado no marcador de saída e o caminho de saída inteiro foi percorrido, uma linha por passo, em `saida-passos.txt` (35 B, sha1 `fce084d7b40ace97123c62a6800f25287f917485`):

```
start
log-fechado
fs-exit
gfx-exit
```

O aparelho não gerou despejo novo, e essa é a parte que exige cuidado: a pasta da colheita tem dois `.dmp` e um `errdisp.txt`, mas os três são byte a byte os do crash das 12h04 (`crash_dump_00000000.dmp`, 284 B, sha1 `9ef538d182815129a9de5fcbf5c1b96567e81a8b`; `crash_dump_00000001.dmp`, 276 B, sha1 `9d4c4305593c36c46c572992551e7836d76749ec`; `errdisp.txt`, 602 B, sha1 `b0d00e872fa67851c099fe164e04155769981703`). A conferência é por sha1 contra a pasta da etapa 4, não por carimbo de tempo nem por nome de arquivo, e é por isso que o veredito automático distingue "despejo novo" de "despejo antigo" por hash e não pela existência do arquivo.

**Defeito 1, metade.** As 1.890 falhas de gravação viraram zero, e o save chegou inteiro ao cartão: chip, `save.bin` e `okamiden.sav` fecham os três em 65.536 B com sha1 `7e193866e2cc7715a5f55ea270c85602b38d2688`, a releitura achou 0 bytes diferentes e o despejo saiu `flush=1 dirty=0`, ou seja, nada ficou pendente para a saída. O que não aconteceu foi a publicação atômica. A linha de rota que o build 2 estreou diz exatamente onde o caminho parou:

```
[save] publish route: shared atomic store: failed; staged: rename errno=2 (No such file or directory); in place: ok
[save] wrote 65536 bytes to sdmc:/okamiden/okamiden.sav
```

Lida termo a termo: o depósito compartilhado falhou, a publicação por partes gravou o temporário e chegou ao `rename`, o `rename` recusou com `ENOENT` mesmo com o temporário recém-escrito e sincronizado, e a gravação caiu na escrita direta sobre o alvo. É a escrita direta que explica o arquivo coerente no fim, e é ela que não é atômica: se a energia caísse no meio daquela escrita, o save do cartão ficaria truncado, que é justamente o desfecho que a publicação atômica existe para impedir. O `errno` por passo foi o que permitiu separar as duas hipóteses que a seção 22.8 tinha deixado em aberto: não é falha de `fflush` nem de `fsync`, e não é o `rename` executando a troca e devolvendo erro por engano. O temporário estava lá e o `rename` do POSIX não atravessa para o alvo neste cartão.

**A correção do `rename`, no build 3.** Em `ndsrecomp/runner/src/battery_save.cpp`, quando o `rename` do POSIX falha, a publicação passa a tentar `FSUSER_RenameFile` da service `fs`, que é o rename de verdade do sistema operacional do aparelho, e a anotação do passo ganhou o tamanho do temporário no instante da falha (`rename(posix) errno=2 [...]`), o que separa defeito da devoltab de temporário ausente. A ordem continua a das três rotas, agora com quatro: depósito compartilhado, publicação por partes com `rename` do POSIX, `rename` pela service `fs`, escrita direta. Build 3 medido aqui: `.3dsx` de 13.647.788 B, sha1 `146e9a1abe00a8cfc12ed72720d63ecb188728d5`, `.cia` de 6.419.392 B, sha1 `47d03aa6b3893656da8d60a0bea42f97ec936cfa`, no cartão desde 16h56 (MDTM `20261212165650`). Essa rota nunca chegou a rodar no aparelho: o build 4 a substituiu antes da sessão, pelo motivo do parágrafo seguinte.

**O build 4, com a troca em três saltos, escrito às 17h31.** Antes de gastar outra sessão de console, a rota do build 3 foi conferida contra a documentação do serviço que ela chama, e não passou: a página `FS:RenameFile` do 3dbrew (https://www.3dbrew.org/wiki/FS:RenameFile) lista `0xC82044BE` como o resultado de "quando o arquivo de destino já existe", e o destino do save existe sempre, porque a publicação anterior o criou. O salto único do build 3 pedia exatamente temporário para destino existente, então ele não podia atravessar, e a publicação teria caído outra vez na escrita direta, com uma sessão de console inteira gasta para aprender o mesmo. Nenhuma medição no aparelho foi feita para descobrir isso: o alcance da conclusão é a tabela de erros da documentação do serviço, não um experimento no cartão, e é por isso que ela vale como motivo para mudar o código antes da sessão e não como prova de comportamento.

Em `ndsrecomp/runner/src/battery_save.cpp` (12.525 B, sha1 `bc4e31bea11f12a5dccd44b8c265af43a8135b66`), a segunda tentativa virou `publica_trocando_fs()`, que troca em três saltos: o destino vira `okamiden.sav.velho`, o temporário vira o destino, e só depois o `.velho` é apagado. O salto do meio é o único que publica; se ele falhar, o primeiro é desfeito e o nome de destino volta a existir com o conteúdo antigo, então em nenhum ponto o save fica sem um arquivo completo com o nome bom. O log leva o `Result` em hexadecimal (`rename(dest->velho rc=0x...` quando o primeiro salto falha, `rename(temp->dest rc=0x...` quando o segundo falha) em vez de um sim ou não, que é o que separa "destino ocupado" de "archive errada" na leitura seguinte. Fechando o ciclo, `recupera_backup_fs()` roda uma vez por sessão, no carregamento do save: se o nome de destino não existe e o `.velho` existe, o `.velho` volta ao lugar antes de o jogo ler o chip.

O build 4 mediu: objeto `battery_save.cpp.o` de 42.752 B (sha1 `15b772c4eebbf215602bcf2d0b0d830d08486714`), ELF de 16.933.868 B com texto 13.364.864 B, data 124.420 B e bss 25.989.428 B, `.3dsx` de 13.653.132 B (sha1 `222ef0d5ee2e3fe9f25644edc70beda8f8025ac1`) e `.cia` de 6.422.464 B (sha1 `45ed96880295aed2e3e4c15c2b65072fd32829ff`). O pacote foi para o cartão às 17h32min52s (MDTM `20261212173252`) e voltou por FTP idêntico ao local, no mesmo tamanho e no mesmo sha1. O registro completo, com tempos por passo e a conferência de strings dentro de cada artefato, está em `build/console/etapa6/build4-etapa6.txt`. O que continua não provado é o que sempre foi: se o cartão aceita a troca. A diferença é que agora a rota pedida é a que a documentação do serviço descreve como capaz de substituir um arquivo existente, e não uma que a mesma documentação diz que devolve erro.

**O que a comparação de digests entre aparelho e emulador não prova.** A tabela de referência da seção 22.12 esperava, no quadro 60 e no 1560, os digests `f32fb8ea…` e `57144011…`, e o aparelho trouxe `3a17a5fb…` e `7e193866…`. Não é divergência de comportamento: são correntes de save diferentes. O emulador partiu de um arquivo semeado cujo conteúdo no quadro 60 é `f32fb8ea…`; o console partiu do save que ele mesmo gravou às 12h04 (`3a17a5fb…`, e o `[save-vivo] quadro=60` traz `dirty=0` justamente porque nada mudou até ali). Duas sessões que começam de estados diferentes não têm por que coincidir byte a byte, e o teste que valeria para comparar as duas exigiria pôr no cartão o mesmo arquivo de partida do emulador. O que a sessão do aparelho prova é coerência interna, chip igual a arquivo igual a despejo, e é isso que ela prova.

**O veredito por código.** `veredito-etapa5.py` na pasta `build/console/etapa5` imprime `VEREDITO DA PASTA: incompleto (2 de 3 defeitos provados)`, com o defeito 3 e o 2 em PASSA e o 1 em FALHA por um critério só: a rota exigida é `staged: ok`, e a rota medida foi `in place: ok`. O número não é opinião do conferente, é a condição que a própria seção 22.9 fixou antes de a sessão existir.

### 22.14 A sessão de console das 18h15, com o build 4: dois defeitos fechados de novo e a causa do terceiro medida

O build 4 subiu para o cartão às 17h32min52s (MDTM `20261212173252`) e foi conferido por FTP às 17h45, baixando de volta 13.653.132 B com sha1 `222ef0d5ee2e3fe9f25644edc70beda8f8025ac1`, idêntico ao local. A sessão seguinte rodou no New 2DS XL com o mesmo roteiro da anterior: `quadros.txt` = 1560, `limite-min.txt` = 45 e `teclas.txt` com 472 B, os três conferidos na colheita. O `saida.txt` do cartão parou de crescer às 18h15min38s (MDTM), e o `[tempo]` da própria sessão mede 862,68 s de parede, o que põe o início às 18h01min15s por aritmética, não por carimbo: o log não escreve hora de início. A colheita por FTP rodou às 18h22 e está em `build/console/etapa6`, com `saida.txt` de 118.745 B, sha1 `dc99f24c256e38d8a1578b2c46b986fb1ade0496`, 1.860 linhas não vazias.

**Defeito 3, fechado de novo.** Os três números do conferente, medidos na pasta `etapa6`: 1.560 linhas `[q]`, zero salto ou repetição na série e zero trabalho do jogo depois do `[fim]`. A última linha do log é o marcador de saída, e entre o `[fim]` e ela só entram as linhas de encerramento (duas de `[tier3]`, `[tempo]`, despejo, releitura, `[resumo]`).

```
[quadros] 1560 em 862.64 s = 1.81 fps | insn9=220122186 insn7=29837622
[fim] 1560 quadros em 862.68 s (1.81 fps)
[tempo] parede=862.68 s rodadas=0 amostradas=0 escala=0.00
```

A comparação com a sessão das 16h25 é o que dá sentido ao número: lá foram 862,10 s para os mesmos 1.560 quadros, aqui 862,68 s. A diferença de 0,58 s em 862 s é 0,07%, ou seja, o código extra do build 4 (a rota `fs` e as anotações de `errno`) não custou velocidade mensurável. E o teto continua sendo obedecido pelo mesmo mecanismo: o laço conta quadros e para no pedido, sem depender do relógio.

**Defeito 2, fechado de novo.** O START foi apertado com o jogo parado no marcador de saída e o caminho de saída inteiro rodou, uma linha por passo, em `saida-passos.txt` (35 B, sha1 `fce084d7b40ace97123c62a6800f25287f917485`):

```
start
log-fechado
fs-exit
gfx-exit
```

Nenhum despejo novo apareceu na pasta. Os três arquivos de despejo que estão lá são byte a byte os do crash das 12h04, conferidos por sha1 contra a pasta da etapa 4: `crash_dump_00000000.dmp`, 284 B, sha1 `9ef538d182815129`, `crash_dump_00000001.dmp`, 276 B, sha1 `9d4c4305593c36c4`, e `errdisp.txt`, 602 B, sha1 `b0d00e872fa67851`. É a segunda sessão seguida em que o START sai limpo, com dois builds diferentes (2 e 4), o que separa "conserto que funcionou uma vez" de "conserto que não regrediu quando a rota do save mudou".

**Uma medida nova sobre o tempo de saída.** O estado do cartão lido por FTP às 18h53, guardado em `build/console/etapa7/cartao-antes-da-sessao5.txt`, traz os MDTM dos arquivos daquela sessão: `saida.txt` fecha em `20261212181538` e `saida-passos.txt` tem `20261212181844`. Como o app fica parado no último quadro até o START e o log fecha no primeiro passo da saída, esses 3 min 6 s são ou a pausa entre o fim do jogo e o dedo no START, ou o tempo do próprio caminho de saída. Este arquivo não separa as duas hipóteses, e a sessão do build 5 separa: se o intervalo se repetir com START imediato, o custo é da saída; se encolher para segundos, era pausa. Nenhuma das duas leituras põe o defeito 2 em dúvida, porque o que ele mede é o despejo que não aparece, não a pressa.

**Defeito 1, ainda em FALHA, agora com a causa medida.** O conferente da pasta imprime `VEREDITO DA PASTA: incompleto (2 de 3 defeitos provados)`, e o critério que falta é o mesmo da seção 22.9: a linha da rota tem de conter `staged: ok`. Ela não contém:

```
[save] publish route: shared atomic store: failed; staged: rename errno=2 (No such file or directory) rename(posix) errno=2 (No such file or directory) [temp com 65536 bytes] rename(dest->velho rc=0xE0E046BE); in place: ok
```

Lida termo a termo: o depósito compartilhado falhou; a publicação por partes gravou o temporário e chegou ao `rename` do POSIX, que recusou com `ENOENT` com o temporário presente e com 65.536 B, o que descarta temporário ausente; a rota do serviço `fs` então tentou o primeiro salto, destino para `.velho`, e recebeu `0xE0E046BE`; sobrou a escrita direta, que fechou com sucesso. As 1.890 falhas de `flush` da etapa 4 continuam em zero: nesta sessão foram 3 linhas `[save] wrote`, zero `flush failed`, e o despejo saiu `flush=1 dirty=0`, com chip, `save.bin` e `okamiden.sav` nos três 65.536 B e sha1 `b10a3f03d2c5f15f15275c5e26832ba682b35b3c`. A releitura fechou em `CONFERE (0 bytes diferentes)`. O estado coerente aparece também no meio da sessão, nos dois `[save-vivo]`:

```
[save-vivo] quadro=60 65536 bytes dirty=0 sha1=7e193866e2cc7715a5f55ea270c85602b38d2688
[save-vivo] quadro=1560 65536 bytes dirty=0 sha1=b10a3f03d2c5f15f15275c5e26832ba682b35b3c
```

O primeiro é o save que o próprio console gravou às 12h04, e o segundo é o que a sessão deixou. O que a medida não mostra é atomicidade: quem publicou foi a escrita direta sobre o alvo, e é essa rota que deixa o nome bom apontando para um arquivo pela metade se a energia cair no meio da gravação.

**O que o código de erro acrescentou.** `0xE0E046BE` não estava na lista de hipóteses: a seção 22.13 tinha deixado aberto `0xC82044BE` (destino ocupado) e `0xC8804478` (origem ausente). A decodificação pela página `Error_codes` do 3dbrew (https://www.3dbrew.org/wiki/Error_codes), que separa o `Result` em nível nos bits 27 a 31, resumo nos bits 21 a 26, módulo nos bits 10 a 17 e descrição nos bits 0 a 9, dá nível 28 (uso), resumo 7 (argumento inválido), módulo 17 (serviço `fs`) e descrição 702, que a tabela desse módulo lista como caminho inválido. A leitura do código confirma o que o número diz: a função que montava o caminho para o serviço tirava `"sdmc:/"` inteiro da string, então `/okamiden/okamiden.sav` virava `okamiden/okamiden.sav`, sem a barra inicial, e o serviço recusou a forma. O erro era do caminho, não do cartão.

O alcance dessa conclusão precisa ficar dito: a tabela é documentação, e o que foi medido no aparelho é só o código de retorno. A ligação entre "caminho sem barra" e "descrição 702" é leitura do código-fonte contra a tabela, não experimento, e é por isso que o build 5 existe: ele testa as duas formas na mesma sessão e registra qual passou, em vez de apostar numa.

**A correção de uma conclusão da seção 22.13.** Lá está escrito que o salto único do build 3 não podia atravessar porque o destino do save já existia (`0xC82044BE`), com base na página `FS:RenameFile` do 3dbrew. A medição não sustenta o motivo: o salto do build 4 quebrou antes, no primeiro rename, por caminho inválido, e `0xC82044BE` nunca apareceu em nenhuma leitura do aparelho. A regra documentada continua de pé como regra do serviço, e a troca em três saltos continua sendo a rota que a respeita, mas o obstáculo que a sessão das 18h15 encontrou era outro, e era do meu código. Também não ficou explicado por que o `rename` do POSIX devolve `ENOENT` neste cartão com o temporário presente: a rota `fs` deve passar a funcionar sem ele, e o porquê fica registrado como pergunta aberta em vez de resolvido.

**O build 5, escrito às 18h26min57s.** Em `ndsrecomp/runner/src/battery_save.cpp` (15.649 B, sha1 `88f538b50bbd4a4d4aa7f23cb38b0a9bb243b9e1`, 422 linhas), três mudanças, todas dentro da rota `fs`:

- `caminho_no_archive()` tira só `"sdmc:"` e mantém a barra inicial, e `rename_fs_result()`/`apaga_via_fs()` tentam primeiro a forma com barra e depois a forma sem barra, devolvendo qual delas foi aceita;
- a anotação do passo ganhou a forma que funcionou, então a linha da rota passa a trazer `fs(com barra/...)` ou `fs(sem barra/...)` quando a publicação fecha por ali;
- `sonda_rename_fs()` roda uma vez por sessão, e só se as duas formas falharem: cria `sonda-a.bin` na pasta do save, tenta renomear para `sonda-b.bin` pelo mesmo caminho de código e apaga o que sobrou, registrando `[save] sonda: rename(a->b) forma=... rc=0x...`. A sonda nunca toca no save, e a existência dela separa "caminho errado" de "cartão que não renomeia".

O build 5 mediu: objeto de 50.840 B (sha1 `b1b4970ca5ac53d0fc5cc9e85465059cd9c03f95`), ELF de 16.947.984 B, ELF sem símbolos de 15.692.456 B, `.3dsx` de 13.659.416 B (sha1 `819694983527581e47f0e0019762226a4f9c854a`) e `.cia` de 6.428.608 B (sha1 `763c8b49804c2d96554bb9d633becd53fb3c3473`). Compilar, linkar e empacotar levou 97 s, do fonte às 18h26min57s ao `.cia` às 18h28min34s. O `.3dsx` foi para o cartão às 18h29min00s (MDTM `20261212182900`), e o teste que conta é o mesmo do build 4: baixado de volta do cartão às 18h29min55s, 13.659.416 B com sha1 `819694983527581e47f0e0019762226a4f9c854a`, idêntico ao local, guardado como `build/console/etapa7/3dsx-no-cartao.3dsx`. As duas cópias do LEI-ME no cartão (`/okamiden/LEIA-ME.txt` e `/3ds/okamiden/LEIA-ME.txt`) foram trocadas e conferidas byte a byte contra `build/console/etapa7/leia-me-build5.txt` (2.974 B, sha1 `b9c89f2e6d047b65cdffdbc8f26e2fdfbafc04ea`, MDTM `20261212182924` nas duas).

**A prova de que a correção está dentro do pacote que o cartão tem.** Como o build 5 saiu de um objeto recompilado, a pergunta "o binário no cartão tem o código novo?" não precisa esperar a sessão. Procurando as strings de log do fonte dentro dos três `.3dsx`, byte a byte: `[save] sonda: rename(a->b) forma=%s %s`, `com barra` e `sem barra` aparecem uma vez cada no build 5 local e uma vez cada na cópia baixada do cartão, e zero vezes no build 4; `[save] publish route: %s` aparece uma vez nos três. O pacote do cartão carrega, portanto, o código que escreve a forma aceita e a sonda, e uma sessão que venha a mostrar a linha antiga não pode ser explicada por artefato velho no cartão.

**O ensaio da colheita.** A cadeia que o vigia roda quando o arquivo novo cai (colher, analisar, veredito, resumo) foi ensaiada numa cópia de `build/console/etapa6` colocada em `build/console/_ensaio`: `veredito-etapa5.py build\console\_ensaio` reproduziu os mesmos 2 de 3, com código de saída 2, e `resume-etapa6.py` leu a pasta copiada sem reclamar do conteúdo. A cópia foi apagada em seguida, para não deixar digest repetido na árvore. O ensaio prova que o caminho de leitura está pronto para a colheita real; não diz nada sobre o build 5, e é por isso que ele não substitui a sessão.

**A segunda passagem pelo ensaio, às 18h53, e o erro que ela achou.** O primeiro ensaio chamou os quatro scripts à mão, na ordem certa, e por isso não viu que o vigia não fazia isso: ele rodava o `resume-etapa6.py` antes de gravar o `analise-automatica.txt` que o resume lê, e o resume respondia `analise-automatica.txt ausente` em toda sessão colhida. O segundo ensaio usou o código do próprio vigia, apontado para uma pasta temporária com o gatilho rebaixado de propósito: ele rodou a cadeia inteira em 5 s, do primeiro FTP ao arquivo final gravado, confirmou o defeito de ordem e depois a correção, em que o resume roda depois da gravação e a saída dele é anexada ao mesmo arquivo. A pasta temporária foi apagada em seguida. É o tipo de erro que só aparece quando se ensaia o código que vai rodar, não o roteiro que se acha que ele roda.

**O que a sessão do build 5 decide.** Uma coisa só: se a linha da rota fecha em `staged: ok (fs(...))`. Se fechar, o defeito 1 passa no mesmo critério do conferente e os três defeitos ficam provados no aparelho. Se não fechar, a linha `[save] sonda:` diz, em hexadecimal, o que o serviço `fs` respondeu a um rename de arquivo novo naquele cartão, e a diferença entre "as duas formas falharam" e "a sonda também falhou" decide se o problema é o caminho ou o cartão.

### 22.15 A sessão de console das 19h43, com o build 5: o save publica pela rota atômica e os três defeitos fecham

A sessão que faltava aconteceu em 12/12 e fechou o que as três anteriores deixaram aberto. O build 5 subiu pelo hbmenu às 19h43min04s, no relógio do cartão, e o jogo rodou até o orçamento: 1.560 quadros em 859,59 s de parede, terminando às 19h57min24s. O START foi apertado às 20h29min46s e a saída terminou dentro do mesmo minuto. A colheita não foi feita à mão: o vigia armado às 18h53min29s viu o FTPD voltar às 20h30min10s, baixou os arquivos, rodou a cadeia e gravou `build/console/etapa7/analise-automatica.txt`. A última tentativa sem resposta antes disso está anotada no log da espera, `vigia-build5c.txt`, como `tentativa 336` às 20h28min10s, e a primeira linha com resposta é `20:30:10  FTPD no ar: saida.txt com 118754 B, MDTM 20261212195724`.

O log da sessão é `build/console/etapa7/saida.txt`, 118.754 B, sha1 `7d51a1df5d12df79ccecd4654b239412344a019b`, com 1.860 linhas não vazias, e a linha da rota está na 1.814. Ela saiu assim, transcrita sem edição:

```
[save] publish route: shared atomic store: failed; staged: ok (rename(posix) errno=2 (No such file or directory) [temp com 65536 bytes] fs(com barra/com barra))
```

Lida termo a termo, ela responde à pergunta da seção 22.14. O depósito compartilhado falhou de novo; a publicação por partes gravou o temporário, tentou o `rename` do POSIX e recebeu `ENOENT` (erro número 2, arquivo não encontrado) com os 65.536 B do temporário presentes; a rota do serviço `fs` então rodou e **fechou**, e a anotação `fs(com barra/com barra)` diz que os dois saltos dela usaram o caminho com a barra inicial `sdmc:/okamiden/...`, que é a forma que a sessão das 18h15 recusou sem a barra. A escrita direta, que era a única reserva que funcionava até ontem, não foi usada: o campo `in place` não aparece na linha.

Isso muda o que o save é. Até o build 4, o nome bom do arquivo era sobrescrito pela escrita direta, e uma queda de energia no meio da gravação deixava `okamiden.sav` pela metade com o nome certo. Agora o caminho foi o de três saltos: o destino vira `.velho`, o temporário vira destino, e o `.velho` é apagado depois. O nome bom só aponta para arquivo completo em qualquer ponto da troca, porque cada passo é um rename do serviço `fs`, que é atômico dentro do mesmo arquivo. A `[save] sonda: rename(a->b) forma=...`, escrita no build 5 para o caso de as duas formas falharem, não aparece nenhuma vez no log: a primeira forma passou, e a sonda não teve motivo para rodar.

O que essa linha não prova, para não deixar a conclusão maior do que a medida. Ela não prova que o `.velho` foi apagado, porque o log não registra o terceiro salto separadamente; não prova comportamento em queda de energia, porque ninguém desligou o aparelho no meio da gravação; e não explica por que o `rename` do POSIX devolve `ENOENT` neste cartão com o temporário presente, que continua sendo pergunta aberta da seção 22.14 e que a rota `fs` tornou irrelevante na prática. A atomicidade que a linha sustenta é a do caminho que publicou, não a de uma prova de falha.

O save em si fechou coerente, com os mesmos números da sessão anterior: 3 linhas `[save] wrote`, zero `flush failed`, e o chip, o arquivo do cartão e o despejo com o mesmo digest. As linhas que interessam, transcritas:

```
[save] 65536 bytes flush=1 dirty=0 sha1=db4bd07bd6dc4953ef9f352e978b75911ad517ba
[releitura] 65536 bytes do cartao SD voltaram ao cartucho: cartucho=65536 bytes sha1=db4bd07bd6dc4953ef9f352e978b75911ad517ba CONFERE (0 bytes diferentes)
[save-vivo] quadro=60 65536 bytes dirty=0 sha1=b10a3f03d2c5f15f15275c5e26832ba682b35b3c
[save-vivo] quadro=1560 65536 bytes dirty=0 sha1=db4bd07bd6dc4953ef9f352e978b75911ad517ba
```

O `quadro=60` traz o save que o console gravou às 12h04 (`b10a3f03…`), igual ao da sessão das 18h15, o que mostra que a leitura do cartão SD entrou no cartucho igual nos dois builds. O `quadro=1560` traz `db4bd07b…`, e o arquivo baixado do cartão tem o mesmo digest: `save.bin` com 65.536 B e sha1 `db4bd07bd6dc4953ef9f352e978b75911ad517ba`, `okamiden-volta.sav` (a cópia do cartão) com o mesmo sha1, `save-info.txt` com 57 B e sha1 `3758629cf0535d08`. Pela primeira vez numa sessão de console o digest final do chip é diferente do digest do quadro 60: o jogo gravou conteúdo novo no meio da sessão e a publicação chegou ao cartão, em vez de ficar só no chip.

**Os dois outros defeitos, medidos de novo no mesmo log.** As 1.560 linhas `[q]`, uma por quadro, estão em ordem, sem salto nem repetição, do quadro 1 ao 1.560, e a última linha do log é `[okamiden-3ds] fim; pressione START para sair`, na posição 1.860 de 1.860, com zero linhas depois: o jogo parou no orçamento e nada do jogo rodou depois do fim. O arquivo de passos, `saida-passos.txt`, tem 35 B e sha1 `fce084d7b40ace97123c62a6800f25287f917485`, o mesmo da sessão do build 4, e o conteúdo é `start`, `log-fechado`, `fs-exit`, `gfx-exit`, na ordem esperada. Nenhum despejo novo apareceu: os dois de crash e o `errdisp.txt` na pasta são os do crash das 12h04, byte a byte, com sha1 `9ef538d182815129`, `9d4c4305593c36c4` e `b0d00e872fa67851`, e o conferente imprime `despejos novos: 0`. É a terceira sessão seguida sem despejo no START, com três builds diferentes (2, 4 e 5), e a primeira em que a rota do save mudou no mesmo pacote em que a saída foi medida.

**A divergência de digest com o emulador, que precisa ficar dita.** O conferente compara os dois quadros de referência com os digests das sessões no emulador e imprime `0 de 2 quadros de referencia com digest igual`: ele esperava `f32fb8eaf83a6aa4` no quadro 60 e `57144011c80bbaf5` no 1.560, e o aparelho deu `b10a3f03d2c5f15f` e `db4bd07bd6dc4953`. Isso não é regressão e não é falha do conferente: os digests de referência vêm de uma sessão em emulador, onde o mesmo port escreve um save diferente por motivo que este relatório nunca isolou, e as duas sessões de console anteriores já divergiam da mesma forma. O critério que o veredito usa no defeito 1 não é o digest de referência, é a cadeia `chip igual a cartão igual a despejo`, e ela fechou.

**A pergunta dos 3 min 6 s está respondida.** A seção 22.14 deixou duas hipóteses para o intervalo entre o fim do log e o último passo da saída na sessão das 18h15, pausa entre o fim do jogo e o dedo no START, ou tempo do próprio caminho de saída. Esta sessão separa as duas com folga: o intervalo medido foi de 1.942 s (`intervalo log -> ultimo passo: 1942 s`), 32 min 22 s, porque o START só veio depois, e o arquivo de passos tem carimbo `20261212202946`, o mesmo minuto em que o START foi apertado. Se o caminho de saída custasse minutos, o carimbo estaria adiante do dedo; ele não está. Então o intervalo das 18h15 era pausa, e a saída em si termina dentro do minuto do START. O roteiro da sessão pedia START imediato justamente para medir isso, e a pausa longa desta vez deu a resposta pelo outro lado, com o custo de saída limitado por cima.

**Velocidade, com a curva em vez da média.** O log imprime `[quadros] 1560 em 859.56 s = 1.81 fps`, e essa média esconde o que a sessão mostra quadro a quadro: o começo é lento (`[quadros] 10 em 12.39 s = 0.81 fps`), o meio da sessão é o trecho mais rápido (`[quadros] 1004 em 262.10 s = 3.83 fps`) e o fim volta para perto da média. São 220.155.125 instruções do ARM9 e 29.837.622 do ARM7 no total, contadas pelo próprio port. Para a frente de velocidade, a lição é que 1,81 fps é o número do fim da sessão e não o do jogo inteiro: o mesmo código, com o mesmo save e o mesmo roteiro de teclas, passa de 3,8 fps em trechos do meio. Nenhuma otimização foi tentada nesta rodada, e esta seção não afirma ganho nenhum.

**O veredito, e o que ele vale.** O conferente da pasta, rodado pelo vigia sobre a pasta recém-colhida, termina com:

```
VEREDITO DA PASTA: 3 de 3 (3 de 3 defeitos provados)
```

com código de saída 0, e as três seções dele imprimem `veredito ....................... PASSA` com os números acima: 1.560 linhas `[q]` contra 1.560 esperadas, os quatro passos da saída, e a rota com `staged: ok` e `fs(com barra/com barra)`. O que isso vale é o que a seção 22.5 já disse sobre gates: o critério é do projeto, escrito antes da sessão, e não uma leitura minha do log depois de vê-lo. E o que ele não cobre: o defeito 1 está provado na forma de uma publicação bem sucedida numa sessão, não de mil publicações nem de uma queda de energia no meio; a atomicidade que o build 5 entrega é a do caminho de três saltos, e a prova dela é a linha da rota mais o desenho do código, não um teste destrutivo.

### Custo medido destas rodadas

| rodada | janela | execução medida | quadros | o que ela respondeu |
|---|---|---|---|---|
| emulador `azahar-save` | 15h09min13s a 15h34min28s, 25 min | cortada no quadro 1795 de 2000 | 1.795 | a primeira tentativa não chegava ao menu de save, achado que virou a semeadura da rodada seguinte |
| emulador `azahar-save2` | 15h41min53s a 16h12min07s, 30 min | 1.751,09 s | 2.100 | a rota `staged: ok (fsync ok)` existe e é alcançável, e os cinco digests de referência |
| console `etapa5`, build 2 | 16h25min06s a 16h39min28s, 14 min 22 s | 862,10 s | 1.560 | dois dos três defeitos, e a recusa do `rename` do POSIX no FAT do cartão |
| build 3, troca de um salto | 16h55min12s às 16h56min19s, 1 min 07 s | não rodou | 0 | a documentação do `FS:RenameFile` mostrou que o salto único não substitui destino existente: o build foi substituído antes da sessão, com custo de console zero |
| console `etapa6`, build 4 | 18h01min15s a 18h15min38s, 14 min 23 s | 862,68 s | 1.560 | dois dos três defeitos outra vez, e a recusa do primeiro salto da rota `fs` com `0xE0E046BE`, que a decodificação mostrou ser caminho inválido |
| build 5, forma do caminho | 18h26min57s às 18h28min34s, 1 min 37 s | não rodou ainda | 0 | a causa do `0xE0E046BE` virou duas formas de caminho, uma sonda e a anotação `fs(...)`, com custo de console zero |
| console `etapa7`, build 5 | 19h43min04s a 19h57min24s, 14 min 20 s | 859,59 s | 1.560 | o save publica pela rota `fs` com a forma do caminho corrigida, e os três defeitos ficam provados no mesmo critério, com o START às 20h29min46s e nenhum despejo novo |

O build 2 fechou às 12h56min04s, com o `main-3ds.cpp` gravado às 12h54min36s e o `.cia` às 12h56min43s. O build 3 fechou em 1 min 07 s de compilação, link e pacote (fonte gravado às 16h55min12s, `.cia` às 16h56min19s), mais 21,0 s de upload por FTP, e é o build mais barato da noite porque mudou um arquivo só. O build 4 fechou em 59 s (fonte gravado às 17h31min29s, objeto às 17h31min40s, ELF às 17h31min48s, `.3dsx` às 17h31min49s, `.cia` às 17h32min28s) mais 24 s de upload, 83 s no total, e também mudou um arquivo só: o custo de trocar o build antes da sessão foi menor que o de uma sessão de console de 14 min que aprendesse o mesmo.

A conta que importa não é o tempo de máquina, é o que cada rodada podia responder. As duas rodadas no emulador custaram 55 min e responderam tudo o que o emulador consegue responder, mas a pergunta central da publicação ela respondeu errado: no emulador a rota fecha em `staged: ok (fsync ok)`, e no aparelho o mesmo código, o mesmo save e o mesmo roteiro fecham em `rename errno=2`. Emulador não tem o FAT do cartão SD nem a devoltab do 3DS, então essa pergunta só o console responde, e foi por isso que a sessão das 16h25 existiu. A sessão do aparelho continua sendo o item mais caro por minuto de atenção: 14 min 22 s com o console na mão, mais 2 min de FTP para a colheita, contra os 25 e 30 min de emulador que não precisam de ninguém na frente do aparelho.

A última linha da tabela fechou o ciclo com o menor custo de atenção das três sessões de console: 14 min 20 s de execução e 5 s de colheita automática por FTP, sem nenhum build novo no dia, porque o pacote do build 5 estava no cartão desde 18h29min00s. O que custou tempo no dia não foi o console, foi a leitura do erro: o `0xE0E046BE` da sessão das 18h15 precisou ser decodificado por bit para virar "caminho inválido", e essa leitura é o que transformou o build 5 em duas formas de caminho medidas em vez de uma aposta.

A ordem seguida até aqui é a que o custo justifica: primeiro o emulador responde o que ele pode responder, depois o console responde uma vez o que só ele responde, e cada sessão de console leva um build só quando a anterior deixou uma pergunta que o código pode fechar. Foi o que aconteceu entre a sessão das 16h25 e o build 3, e de novo entre a sessão das 18h15 e o build 5: a pergunta virou uma função de duas linhas e uma sonda, não uma frente nova.

O build 5 é o mais barato da série: 97 s de compilação, link e pacote, mais o upload de 13,6 MB, que o cartão recebeu às 18h29min00s. A sessão do aparelho continua sendo o item caro por minuto de atenção (14 min com o console na mão, mais 2 min de FTP), e é por isso que ela leva sempre o build que fecha a pergunta pendente, nunca um build que ainda tem duas hipóteses abertas.


## 23. Alavanca de AOT do ARM9: escolha das fatias e a calibracao que falta

O build 5 levava 4 fatias de `arm9_main` (`_05`, `_02`, `_00`, `_31`), escolhidas com o
perfil de 240 quadros da inicializacao. O perfil de 1560 quadros da sessao `etapa7`
mostrou outro conjunto quente, e a escolha das fatias virou a alavanca de maior ganho
porque os 32 shards ja existem compilados com `-Os` em `build/bancos-os-arm11`: trocar a
selecao custa um link, nao as cerca de 2 h de recompilacao que a semeadura de pontos de
entrada exigiria.

O seletor `banco-hot-arm9.py` foi rodado sobre o perfil fresco (`etapa7/pc-quente.csv`,
7.227.260 amostras de ARM9, 29.849 PCs distintos). Cobertura acumulada por fatia, em
ordem de hits: `_03` 37,6%, `_24` 48,1%, `_12` 53,8%, `_01` 59,4%, `_23` 63,3%, `_14`
66,5%, `_31` 69,6%, `_13` 71,9%, `_22` 73,1%, `_19` 74,2%, `_07` 75,3%, `_17` 76,3%. O
joelho da curva esta na 12a fatia: as 12 primeiras custam 23,75 MB de texto e entregam
76,31%; ir ate a 28a entrega 80,45% por 54,91 MB, ou seja, os ultimos 4,14 pontos custam
31,16 MB. O alvo de 76% foi adotado e o `HOT_FATIAS` do `link-3ds.py` passou a listar
exatamente essas 12.

O build `hot12` foi gerado com esse conjunto: 856 funcoes, 46.930 linhas de tabela,
texto de 32.586.276 B, `.3dsx` de 33.157.468 B, link com zero simbolos indefinidos e
sha1 do arquivo no cartao identico ao local (`cc219a70ab7fdc4f19ac5f401c23ac22357433a0`).
A linha de base do build 5 ficou guardada em `build/baseline-hot5/`: 1560 quadros em
859,59 s, 1,81 fps, `insn9` 220.155.125 e `tier3_instrucoes9` 112.917.493, que dao
`interpreted_share` de 51,29% no ARM9.

### A discrepancia que a medicao ainda tem de resolver

O `main-3ds.cpp` registra `tier3_insns` como a contagem de instrucoes que passaram pelo
interpretador, e o resto executou em codigo nativo. Com 48,71% das instrucoes de ARM9
fora do interpretador no build 5, as 4 fatias dele deveriam explicar boa parte disso.
Nao explicam: no perfil fresco, `_31` e a 7a colocada com 223.102 hits e `_02`, `_05` e
`_00` aparecem nas posicoes 22, 26 e 28 de 28, todas abaixo dos 73.152 hits de `_17`.
Somadas, as 4 fatias do build 5 cobrem no maximo cerca de 6,1% das amostras, e nao os
48,71% medidos.

A leitura que fecha essa conta e que o contador do interpretador nao ve o codigo nativo
que nao passa por ele, e `insn9` conta instrucoes de hospede. Alem das fatias AOT, entra
nessa conta a biblioteca recompilada nativamente para ARM11 (`libarmrecomp-arm11.a`) e o
banco ARM7 inteiro. Ou seja: a cobertura de amostras do `arm9_main` nao e um preditor
direto do `interpreted_share`, e o ganho do `hot12` tem faixa larga. Se as amostras
dentro das 12 fatias eram todas interpretadas, o share cai de 51,29% para perto de 12%.
Se boa parte delas ja rodava nativa por outra via, o ganho e bem menor.

Por isso a rodada do console e obrigatoria e nao tem substituto: e a unica medida que
separa as duas leituras. O `colhe-hot12.py` ja baixa `saida.txt`, `resumo.json`,
`pc-quente.csv` e `dispatch_misses.log` e imprime fps e `interpreted_share` do build novo
ao lado do build 5. A rodada ficou bloqueada por depender de alguem na frente do
aparelho: quatro verificacoes por FTP, a ultima cerca de 11 h depois do envio, mostraram
`saida.txt` com 118.754 B e `resumo.json` com 601 B, byte a byte os do build 5, com o
FTPD aberto e o console ocioso.

### A calibracao resolvida: o perfil so enxerga o que o interpretador executa

A duvida acima foi fechada por leitura de codigo, nao por medida. Em
`ndsrecomp/runner/src/tier3.cpp`, o incremento de `g_stats.instructions` (linha 436) e
a chamada de `coverage_note_exec` (linha 442) estao no mesmo ponto, dentro do laco do
interpretador: cada instrucao interpretada incrementa o contador e passa pelo gancho de
cobertura. Codigo que roda nativo em AOT nunca entra nesse laco, entao nunca produz
entrada de cobertura.

E `coverage_note_exec` nao conta instrucao uma a uma: em `coverage_manifest.h` (linhas
95 a 103) ela e um memo por pagina de 4 KB que so dispara
`coverage_capture_exec_page` quando muda a pagina ou a geracao de escrita. Os `hits` do
`pc-quente.csv` vem de `coverage_note` (`tier3.cpp`, linhas 53 a 76), que deduplica por
(cpu, pc, modo, tipo) e incrementa a cada nova observacao de entrada, em fronteiras
nativo-para-interpretador e em retornos. Ou seja: `hits` mede quantas vezes um PC foi
observado como ponto de entrada, nao quantas instrucoes rodaram nele.

Consequencias que importam para a decisao:

1. O perfil e um mapa do trafego **interpretado**. Ele e a base certa para escolher o
   que mandar para AOT, porque tirar do interpretador e exatamente o que a fatia faz.
2. A cobertura de 76,31% das 12 fatias e ponderada por entradas, nao por instrucoes. O
   numero exato de instrucoes removidas depende de quantas instrucoes cada bloco tem
   dentro e fora das fatias, e nao esta no perfil.
3. A previsao de que o `interpreted_share` do ARM9 cai de 51,29% para perto de 12%
   segue valida como ordem de grandeza, mas continua sendo previsao. A medida no
   console e o unico numero que vale.
4. As amostras que caem dentro das 4 fatias do build 5 existem porque a atribuicao do
   seletor e por faixa de endereco, e nao por dono exato do simbolo: codigo de outra
   origem dentro da mesma faixa entra na conta daquela fatia. Isso reforca que a
   cobertura por amostras nao serve como preditor direto do share medido.

Fica registrado tambem que a rodada de console nao aconteceu em cinco verificacoes por
FTP ao longo da noite e da manha seguintes ao envio, sempre com `saida.txt` de
118.754 B e `resumo.json` de 601 B, os mesmos bytes do build 5, e o FTPD aberto.

### Pre-flight do ELF do build `hot12`, antes de gastar console

Verificacao de artefato feita com `arm-none-eabi-nm` e `arm-none-eabi-objdump` sobre
`build/okamiden-arm11-hot12.elf`:

- `g_dispatch_arm9_main` ocupa 750.880 B, que em entradas de 16 B da exatamente 46.930
  linhas, o mesmo numero que o `banco-hot-arm9.json` registra.
- `g_dispatch_arm9_main_len`, lido nos 4 B em 0x01e9608C, vale 0x0000B752 = 46.930.
  Bate com o tamanho da tabela, entao a tabela nao esta truncada nem vazia.
- `g_dispatch_arm7_main_len` vale 0x00001AD2 = 6.866, o mesmo numero de funcoes que o
  banco ARM7 inteiro ja registrava no build 5.
- O link tinha fechado com zero simbolos indefinidos, e o texto total e 32.586.276 B,
  compativel com 23,75 MB de fatias mais 5,06 MB do banco ARM7 mais a tabela e as
  bibliotecas.

Uma tabela de despacho vazia seria a falha silenciosa cara deste build: o jogo rodaria
100% no interpretador e a rodada de console mediria o build 5 com outro nome. Essa
checagem descarta esse modo de falha antes da sessao. Os nomes dos simbolos das funcoes
geradas nao carregam o numero da fatia (sao nomeados por endereco), entao a contagem de
entradas da tabela e a prova disponivel de que as 12 fatias entraram.

## 24. Onde o build 5 gastava o quadro: a serie de checkpoints que faltava usar

O `dispatch_misses.log` do console ja gravava `interpreted_share` a cada checkpoint, e o
`saida.txt` ja gravava fps e `insn9` no mesmo instante. Nenhuma rodada nova e necessaria
para ter a linha de base por trecho: ela estava nos dois arquivos do build 5 baixados em
`build/baseline-hot5/`. A serie inteira esta agora em
`build/baseline-hot5/checkpoints.csv`, e o `colhe-hot12.py` reescreve esse CSV a cada
colheita.

| quadros | segundos | fps | insn9 | tier3_insns9 | interpreted_share |
|---|---|---|---|---|---|
| 6 | 6,16 | 0,97 | 3.145.039 | 41 | 0,00% |
| 10 | 12,39 | 0,81 | 4.992.120 | 712.355 | 14,27% |
| 30 | 23,13 | 1,30 | 11.044.400 | 965.841 | 8,74% |
| 120 | 48,73 | 2,46 | 18.753.518 | 1.945.047 | 10,37% |
| 240 | 61,38 | 3,91 | 19.096.628 | 2.227.611 | 11,66% |
| 360 | 72,42 | 4,97 | 19.446.046 | 2.514.797 | 12,93% |
| 480 | 96,06 | 5,00 | 26.679.572 | 3.112.372 | 11,67% |
| 600 | 131,87 | 4,55 | 33.137.419 | 5.005.784 | 15,11% |
| 720 | 149,42 | 4,82 | 34.122.667 | 5.851.363 | 17,15% |
| 840 | 171,82 | 4,89 | 38.125.239 | 6.765.931 | 17,75% |
| 960 | 226,65 | 4,24 | 58.100.056 | 12.652.632 | 21,78% |
| 1080 | 351,78 | 3,07 | 106.749.745 | 35.742.102 | 33,48% |
| 1200 | 533,52 | 2,25 | 155.617.285 | 70.698.519 | 45,43% |
| 1320 | 692,76 | 1,91 | 195.010.866 | 93.700.890 | 48,05% |
| 1440 | 788,48 | 1,83 | 210.987.898 | 105.885.155 | 50,19% |
| 1560 | 859,56 | 1,81 | 220.155.125 | 112.917.493 | 51,29% |

A leitura dessa serie muda a interpretacao de todos os numeros anteriores deste
relatorio. O fps medio de 1,81 nao descreve o jogo: ate o quadro 480 o port andava a
5,00 fps, e o que derruba a media e o trecho final. Do quadro 600 ao 1560 rodam
187.017.706 das 220.155.125 instrucoes de ARM9, ou 84,95% do total, e 107.911.709 das
112.917.493 instrucoes interpretadas, ou 95,57%. O `interpreted_share` sobe de 15,11% no
quadro 600 para 51,29% no 1560 porque e nesse trecho que o jogo sai do codigo que ja
estava em AOT e passa a rodar no interpretador.

Duas consequencias praticas:

1. A janela de comparacao tem de ser a de 1560 quadros. Uma rodada curta, de 240 ou 600
   quadros, mediria justamente o trecho em que o build 5 ja estava rapido e quase todo
   em AOT, e poderia dar negativo falso mesmo que o ganho exista no trecho que importa.
2. As 12 fatias foram escolhidas pelo perfil dos 1560 quadros, que e dominado por esse
   trecho final. A alavanca aponta para onde a queda de fps acontece.

O `colhe-hot12.py` passou a comparar checkpoint por checkpoint, com segundos e share lado
a lado, e a gravar o CSV do baseline. Ele tambem detecta rodada ausente: se o
`resumo.json` do cartao for byte a byte o do build 5, imprime o aviso e sai com codigo 1,
em vez de comparar o build 5 com ele mesmo e sair com zeros. O teste de fumaça do script
foi feito contra o console e caiu exatamente nesse caminho, com os quatro arquivos
baixados e o CSV gravado.

## 25. Correcao importante: o perfil nao ve o codigo que ja estava em AOT

A selecao das 12 fatias descrita na secao 23 estava enviesada, e o vicio e grave o
bastante para justificar refazer o build antes de gastar o console.

**A prova do vicio.** Os tres arquivos de perfil usados nesta frente tem o mesmo sha1:
`build/console/etapa7/pc-quente.csv`, `build/baseline-hot5/pc-quente.csv` e o perfil que
alimentou o seletor sao o mesmo arquivo, 427.950 B, sha1 `92cd3b69f336eae0`. Ou seja: o
perfil de 1.560 quadros que usei para ranquear as fatias foi produzido pelo **proprio
build 5**, que ja tinha `arm9_main_05`, `arm9_main_02`, `arm9_main_00` e `arm9_main_31`
em AOT (264 funcoes, 6,01 MB de texto, conforme o cabecalho do
`port_dispatch_arm9_hot.cpp.bak-build5`).

Pela secao 23, codigo que roda nativo em AOT nunca passa pelo interpretador e portanto
nunca produz amostra. Combinando as duas coisas: as funcoes dessas quatro fatias ficaram
**invisiveis** no perfil, o ranking as tratou como frias, e elas cairam para 22o, 26o e
28o lugar. As amostras que ainda aparecem na faixa delas vem de codigo nao gerado dentro
da mesma faixa de endereco, e nao das funcoes que estavam em AOT.

Isso tambem explica, sem misterio, a discrepancia registrada na secao 23 entre 48,71% de
AOT medido e no maximo 6,1% de cobertura por amostras: as amostras nao podem ver
justamente o codigo que mais estava em AOT. A leitura anterior, de que o AOT vinha de
caminhos nativos fora do `arm9_main`, era uma hipotese; esta e a explicacao verificavel.

**A consequencia pratica: o build `hot12` era uma regressao.** Ele mantinha apenas
`arm9_main_31` das quatro fatias antigas e descartava `_02`, `_05` e `_00` para abrir
espaco a nove fatias novas. Como o perfil e cego para elas, o seletor nao tinha como
saber que estava jogando fora cobertura ja conquistada.

**A correcao.** O `banco-hot-arm9.py` passou a aceitar `BANCO_SEMPRE`, uma lista de
fatias que entram de qualquer jeito. A selecao nova e o topo por amostras interpretadas
mais as tres fatias que o build 5 ja tinha:

    arm9_main_03 24 12 01 23 14 31 13 22 19 07 17 04  (topo por amostras)
    arm9_main_00 02 05                                 (obrigatorias, AOT no build 5)

Total: 16 fatias, 1.173 funcoes, 61.364 linhas de tabela, 31,70 MB de texto, 77,20% das
amostras de ARM9 cobertas (eram 76,31% com 12 e 6,01 MB com as 4 do build 5).
`amostras_sem_funcao` segue 1.412.660 (19,55%), que e o teto dessa alavanca.

**O build `hot16`, no cartao.** Link limpo, zero simbolos indefinidos: texto 41.192.388 B,
data 220.244 B, bss 25.989.476 B, 67.2 MB no total, contra o teto de ~107 MB em que o
banco cheio morria com `bad_alloc`. `.3dsx` de 41.882.620 B, sha1
`750e5048bf06e944e8683a5e348901edecdd0c9b`, em
`/3ds/okamiden/okamiden-3ds-hot16.3dsx`. O hash foi relido do cartao por FTP depois do
envio e confere com o local, entao o arquivo que esta la e o que foi construido.

Pre-flight do ELF novo, com `arm-none-eabi-nm` e `objdump`: `g_dispatch_arm9_main` ocupa
981.824 B, que em entradas de 16 B da 61.364; `g_dispatch_arm9_main_len` em 0x0269208C
vale `b4ef0000`, isto e, 0xEFB4 = 61.364. Tabela completa, nao truncada.

**Por que este build e o certo para medir.** Ele e um superconjunto estrito do AOT de
ARM9 do build 5: nenhuma fatia que ja estava em AOT foi removida. Entao a comparacao com
o build 5 mede ganho adicionado, e nao a soma de um ganho com uma perda. Se o
`interpreted_share` subir ou o fps cair, a causa nao vai ser cobertura descartada.

O `okamiden-3ds-hot12.3dsx` continua no cartao, mas esta superado: nao deve ser rodado
para esta medicao.

### 25.1 A conta de memória do `hot16`, refeita contra a medição

A versão anterior desta seção dizia "teto de ~107 MB" e esse número estava errado: era
uma estimativa minha somando texto mais tabela mais bss, não uma medição. O que a seção
11 mediu, alocando de verdade até o `malloc` recusar, é outra coisa:

| grandeza | valor medido |
|---|---|
| topo do espaço de processo | `0x08400000`, 138.412.032 B (131,0 MiB desde `0x00100000`) |
| imagem do banco cheio que morreu com `bad_alloc` | 121.708.560 B (116,1 MiB) |
| imagem do `hot16` | 67.385.108 B (64,3 MiB) |

Então o `hot16` ocupa **52,1 MiB menos** que a imagem que chegou a carregar e a rodar por
2,9 s antes de estourar, e deixa 66,7 MiB de espaço de processo livre para o heap do port.
O risco de não bootar por memória está descartado pela aritmética, não por otimismo.

Para comparar com o que já rodou no aparelho: o build 5, que completou os 1.560 quadros no
New 2DS XL, tem a mesma bss (25.989.476 B) e um texto bem menor. O que cresceu no `hot16`
foi só a seção de código, que é mapeada do próprio `.3dsx`; a bss, que é o que o heap
disputa, não mudou um byte.

### 25.2 O que eu espero medir, escrito antes da rodada

Escrever a expectativa antes evita escolher a narrativa depois do número. Esta previsão já
foi revisada duas vezes, as duas antes da rodada: a primeira versão dizia "share em torno
de 15%, faixa de 10% a 25%" e nasceu do denominador inflado que a seção 26 desmonta; a
segunda dizia "5% a 15%, centro 10%". O modelo de custo da seção 27, ajustado nos 15
intervalos medidos do build 5, dá um número mais estreito e é o que vale:

- `interpreted_share` de ARM9 entre **4% e 10%**, centro em **4,0%**, contra 51,29% do
  build 5;
- fps de fim de jogo entre **3,7 e 4,6**, centro em **4,3**, contra 1,81 do build 5;
- tempo de parede dos 1.560 quadros em torno de **360 s**, contra 859,59 s do build 5.

O script `colhe-hot12.py` imprime o veredito de share e de fps separadamente, e um
resultado fora dessa faixa não invalida a medição, só invalida a minha conta: se o tempo
medido ficar perto de 850 s, o interpretador nunca foi o gargalo e a premissa inteira do
AOT cai.

## 26. O perfil do console tinha 19,5% de endereços de host, e a alavanca A já está saturada

Esta seção corrige a base de conta de todas as anteriores. Ela nasceu de uma pergunta
simples que eu não tinha respondido: das 7.227.260 amostras de ARM9 no perfil de 1.560
quadros (`build\console\etapa7\pc-quente.csv`), 1.412.660 apareciam como "sem função"
(19,55%), e eu vinha tratando esse número como teto de cobertura da alavanca A. Não é teto
de nada, porque boa parte dessas amostras não é código de guest.

**O achado.** 1.409.326 dessas amostras, 19,50% do perfil, têm PC **abaixo** de
`0x02000000`, ou seja, abaixo da primeira função gerada do banco (`0x0200006A`), e cabem
todas numa única página de 64 KB, `0x01FF0000`. Conferi onde elas caem no ELF do port:

- 100,000% delas caem dentro de algum símbolo do próprio `okamiden-arm11-hot16.elf`, e
  não sobrou nenhuma fora (0 de 1.409.326);
- são 2.288 PCs distintos, e todos os dois símbolos que os recebem são
  `arm9_main_coverage_02016050` (1.166.930 amostras) e `arm9_main_coverage_020160e0`
  (242.396), ambos definidos em `arm9_main_05.c`, fatia que o build 5 **já tinha em AOT**;
- os dois estão na faixa `0x01FF0000` do texto ARM11, que é o miolo da imagem do port, não
  memória de guest: o texto do app começa em `0x00100000` e tem 41,2 MB.

Ou seja: o perfil mistura PCs de guest, em `0x02xxxxxx`, com endereços de host, em
`0x01FFxxxx`, gravados quando essas duas funções já nativas passaram pela anotação de
cobertura. O mecanismo exato de quem grava o endereço de host eu **não** rastreei até o
fim; o que está provado por contenção de símbolo é que esses valores são endereços do
próprio binário do port e não podem ser PCs de guest. O nome `arm9_main_coverage_` não é
instrumentação: são funções geradas comuns, blocos coalescidos que o recompilador nomeou
assim, e a `02016050` é uma função de 22.384 B.

**O denominador correto.** Separando os dois universos:

| parcela | amostras | % do perfil |
|---|---|---|
| endereços de host (não são guest) | 1.409.326 | 19,50% |
| PCs de guest | 5.817.934 | 80,50% |

Dentro do universo de guest de 5.817.934 amostras, o que o banco cheio (2.167 funções
geradas) alcança:

| parcela | amostras | % do guest |
|---|---|---|
| dentro de função gerada | 5.594.832 | 96,17% |
| em buraco, código de guest sem função gerada | 223.102 | 3,83% |

E o buraco se divide assim:

| região do buraco | amostras | % do guest | o que é |
|---|---|---|---|
| `0xFFFF0000`+ | 66.577 | 1,14% | BIOS do ARM9, emulada de propósito, não se recompila |
| `0x02000000` a `0x023FFFFF` | 156.525 | 2,69% | código de jogo que o recompilador não gerou |

**A conta da alavanca A, agora honesta.** Medindo cada conjunto de fatias contra o
denominador de guest corrigido, com a fatia dona de cada função vindo do `nm` dos 32
objetos `-Os` já compilados:

| conjunto | fatias | texto | amostras de guest cobertas | % do guest |
|---|---|---|---|---|
| build 5 | 4 | 6,01 MB | 16.789 | 0,29% |
| `hot12` | 12 | 23,75 MB | 5.291.847 | 90,96% |
| `hot16` | 16 | 31,70 MB | 5.359.655 | 92,12% |
| todas | 32 | 56,45 MB | 5.594.832 | 96,17% |

O 0,29% do build 5 não é erro: as quatro fatias dele já estavam em AOT, então o
interpretador quase não as executou, e o perfil só enxerga o que o interpretador executa.
É o mesmo viés que motivou o `BANCO_SEMPRE`, agora medido em vez de suposto.

O que essa tabela decide:

- a alavanca A **não** compra mais 20 ou 30 pontos de cobertura, como eu vinha
  imaginando: o `hot16` já leva 92,12% do tráfego de guest para código nativo, e o teto de
  todas as 32 fatias é 96,17%;
- ir de 16 para 32 fatias custa **+24,75 MB** de texto para **+4,05 pontos**, e é uma
  troca ruim no orçamento de memória e no tempo de link;
- o que sobra fora do alcance da alavanca A é 3,83% do guest: 1,14 ponto de BIOS, que não
  se recompila, e 2,69 pontos de código que o recompilador nunca gerou.

**A alavanca B, semeada, tem teto de 2,69% do guest.** Semear pontos de entrada
(`ingest_coverage_manifests.py`) faria o recompilador gerar as funções que faltam nos
buracos de `0x02000000` a `0x023FFFFF`, isto é, no melhor caso 156.525 amostras de 5,8
milhões. Isso é seis vezes menos do que a alavanca A já entregou nesta rodada, e custa
horas de recompilação contra um link. A escolha da alavanca A fica provada por medida, não
por argumento.

**Previsões falsificáveis desta seção, para a rodada do `hot16`.** Escrevo antes para não
ajustar a explicação depois do resultado:

1. as amostras em `0x01FFxxxx` continuam por volta de 1,41 milhão, porque vêm das duas
   funções da fatia 05, que continua em AOT no `hot16`; se elas sumirem, a minha leitura
   de que vêm do caminho nativo está errada e eu volto atrás;
2. as amostras de guest cobertas sobem para perto de 92% do denominador de guest;
3. `interpreted_share` cai para a faixa de 5% a 15%.

Artefatos desta seção: `mapa-sobra.py` e `pesa-alavanca.py`, com os resultados em
`build\mapa-sobra.json` e `build\peso-alavanca.json`.

## 27. Quanto do tempo de quadro é interpretador: modelo ajustado nos checkpoints do build 5

Até aqui eu tinha uma correlação e uma suspeita: o fps do build 5 cai de 5,00 para 1,81
exatamente enquanto as instruções interpretadas sobem de 3,1 M para 112,9 M. Correlação
não diz custo. Esta seção transforma a correlação em número, ajustando um modelo de custo
nos 15 intervalos de checkpoint que o próprio port gravou no console.

**O modelo.** Em cada intervalo entre checkpoints, o tempo de parede gasto é explicado por
três termos: um custo por quadro (o que não é ARM9: rasterização de GPU, escalonador,
ARM7), um custo por instrução ARM9 executada em código nativo e um custo por instrução
ARM9 executada no interpretador. Ajustando por mínimos quadrados nos 15 intervalos
(`build\console\etapa7\checkpoints.csv`, reconstruído em `modelo-custo.py`):

| termo | valor ajustado |
|---|---|
| custo por quadro | 0,1768 s |
| custo por instrução ARM9 nativa | 0,1377 µs |
| custo por instrução ARM9 interpretada | 4,9349 µs |
| razão interpretada / nativa | **35,8x** |

**A qualidade do ajuste.** O erro RMS é 10,56 s em intervalos que vão de 5 s a 181 s, e o
maior desvio é +22,25 s no intervalo 1.200 para 1.320 quadros. Um modelo de três termos
que acerta 15 intervalos com essa dispersão serve para prever, e não é coincidência: o
último checkpoint reconstruído fecha em 220.154.987 instruções contra 220.155.125 do
`resumo.json`, ou seja, a série de checkpoints é internamente consistente com o resumo.

**O que ele diz sobre o build 5.** Dos 859,59 s de parede:

| parcela | tempo | fração |
|---|---|---|
| interpretador de ARM9 (112,9 M instruções a 4,93 µs) | 557 s | 64,8% |
| custo por quadro (GPU, escalonador, ARM7) | 276 s | 32,1% |
| código ARM9 nativo (107,2 M instruções a 0,14 µs) | 15 s | 1,7% |

Ou seja: no build 5 o interpretador de ARM9 era de fato o gargalo dominante, e cada
instrução que sai dele vale 36 instruções nativas. Isso valida a escolha da alavanca A,
mas por medição, não por intuição.

**A previsão para o `hot16`.** Convertendo a cobertura medida na seção 26 em instruções, e
testando a sensibilidade do modelo à eficácia da conversão:

| cobertura efetiva | interpretadas restantes | share previsto | tempo previsto | fps previsto |
|---|---|---|---|---|
| 90,00% | 11,29 M | 5,13% | 372 s | 4,19 |
| **92,12%** (medida) | **8,90 M** | **4,04%** | **361 s** | **4,33** |
| 96,00% | 4,52 M | 2,05% | 340 s | 4,59 |

**O teto da alavanca A, e por que a B não paga.** Depois do `hot16`, 76% do tempo restante
é o custo por quadro, que não é ARM9 interpretado. Mesmo que a cobertura fosse 100%, o
tempo não cairia abaixo de cerca de 290 s, isto é, 5,3 fps. Traduzindo: **depois do
`hot16`, todo o trabalho adicional no interpretador de ARM9 vale no máximo 0,3 s por
quadro**, e a alavanca B (semear pontos de entrada, teto de 2,69% do guest pela seção 26)
compraria algo entre 0,05 e 0,15 fps. A decisão da seção 26 fica confirmada por um segundo
caminho, independente do perfil de cobertura.

**O próximo gargalo, já localizado.** O custo por quadro de 0,1768 s (177 ms por quadro)
não é ARM9: é GPU, escalonador e ARM7. Para calibrar o tamanho: o ARM7 executa 21,45 M
instruções no interpretador ao longo da rodada, e 72,2% das amostras de ARM7 interpretado
caem dentro de funções que já existem geradas no banco ARM7 do ELF (1.309 funções, tabela
de despacho de 6.866 entradas de 16 B, 109.856 B). Não confirmei se falta entrada na
tabela ou se a minha leitura do formato da chave está errada, porque a chave de busca
parece não ser `pc << 1 | thumb` como o comentário do port sugere; sem essa conferência,
não afirmo ganho. Fica registrado como a próxima frente, com o custo por quadro como alvo
maior do que qualquer coisa que reste no ARM9.

**Teste falsificável.** Se o `hot16` medir perto de 360 s de parede para os 1.560 quadros,
o modelo está certo e a alavanca A funcionou. Se medir perto de 850 s, o interpretador
nunca foi o gargalo, a premissa do AOT cai, e eu refaço a conta antes de propor qualquer
coisa. Não existe resultado que me deixe sem resposta: é para isso que a previsão foi
escrita antes.

**A coleta foi testada antes de o dado existir.** `colhe-hot12.py` julga cada checkpoint
contra a previsão desta seção, e não só o número final: se a rodada parar no meio, ainda
restam os checkpoints já gravados. Para não descobrir um erro de comparação depois da
única rodada, `teste-colhe.py` monta em `build\_teste-hot16\` dois cenários sintéticos,
importa o módulo sem tocar no FTP e confere a saída.

Cenário A, rodada completa: 16 checkpoints na tabela, 16 de 16 dentro da faixa de 25 s,
veredito "share caiu = SIM | fps subiu = SIM", código de saída 0. Cenário B, rodada que
começa e morre: `resumo.json` igual ao do build-5 e `saida.txt` novo. Este cenário nasceu
de um buraco real que eu tinha aberto: o `resumo.json` só é escrito no fim
(`fopen "w"` na linha 1051), então uma roda que travou deixaria o resumo antigo no cartão
e a minha coleta diria "a rodada ainda não aconteceu", escondendo a falha. Agora ela
detecta pelo log, imprime as últimas dez linhas e sai com código 3 (`operator new 4MB:
FALHOU std::bad_alloc` no teste). O teste também pegou um defeito meu, um cabeçalho
dizendo "delta s" sobre uma coluna que imprimia porcentagem.

**Os logs não se misturam entre rodadas, e isso foi conferido no código.** `saida.txt` e
`dispatch_misses.log` abrem em modo append (linhas 436 e 1180), o que à primeira vista
faria a rodada nova se somar às antigas no mesmo arquivo: havia até `quadro-3060-A.rgb`
no cartão, de uma rodada anterior. Não acontece, porque `main()` chama
`std::remove(kLogPath)` e `std::remove(kMissLogPath)` antes de abrir (linhas 1178 e 1185),
e a primeira linha escrita é `[okamiden-3ds] inicio`. Por isso não foi preciso apagar
nada no cartão, que era a alternativa arriscada. A coleta ainda lê a partir da última
ocorrência desse marcador, como rede de segurança contra uma versão futura. Regressão
conferida nos logs reais do build-5: 176 leituras de tempo e 18 de share, com o quadro
1560 em 859,56 s e 51,29%.

Artefatos: `modelo-custo.py`, que reconstrói a série e roda o ajuste, `teste-colhe.py`,
que prova o comparador contra a série prevista e contra a rodada interrompida, e
`build\previsao-hot16.csv`, a série prevista checkpoint por checkpoint.

## 28. O cartão tinha o save do fim do build 5, e isso invalidaria a rodada

Antes de pedir a rodada, conferi os arquivos de controle que o app lê no cartão. Dois
deles mudam o resultado: `teclas.txt`, o roteiro de botões, e `limite-min.txt`, o teto de
tempo. Os dois estão iguais aos da rodada de referência: o log do build 5 registra
`[teclas] roteiro com 61 linha(s)` e `[laco] teto de tempo: 45 min (de limite-min.txt)`, e
o arquivo no cartão tem 472 B com 61 linhas (30 pares de A, um a cada 90 quadros), e
`limite-min.txt` diz 45. Como o build 5 levou 14,3 min, o teto não corta nada.

O terceiro arquivo era o problema. O port carrega `okamiden.sav` no boot, e o jogo
**grava o save durante a partida**: no log do build 5 o save vivo tem sha1 `b10a3f03` no
quadro 60 e `db4bd07b` no quadro 1560. O cartão hoje estava com `db4bd07b`, ou seja, com o
estado do **fim** do build 5, porque foi isso que a rodada de referência deixou lá. Um
`hot16` bootando daí começaria 1.560 quadros depois do ponto em que o build 5 começou:
mesmo jogo, outro trecho, outro fluxo de instruções. Aí share e tempo mediriam a diferença
entre dois trechos do jogo, não a troca de build.

Cadeia de evidência do estado de boot, toda medida: a rodada anterior (etapa6) terminou
com save `b10a3f03` (`build\console\etapa6\okamiden-volta.sav`, sha1 conferido); o build 5
bootou desse arquivo e no quadro 60 o save vivo ainda era `b10a3f03`, antes de qualquer
gravação do jogo; o build 5 terminou com `db4bd07b`, que era o arquivo do cartão.

**O que foi feito:** `restaura-save.py` enviou `b10a3f03` para `/okamiden/okamiden.sav`,
baixou de volta e conferiu o sha1, então o cartão agora parte do mesmo estado que o build 5
partiu. O save que estava lá (`db4bd07b`) já tinha cópia em
`build\console\etapa7\okamiden-volta.sav`, e o script se recusa a trocar sem essa cópia.

**O controle que passa a valer sempre:** `ponto_de_partida()` em `colhe-hot12.py` compara o
sha1 do primeiro `[save-vivo]` dos dois logs. Se forem diferentes, a coleta avisa que está
comparando trechos diferentes e manda restaurar o save antes de repetir. Os quatro casos
possíveis estão testados em `teste-colhe.py`: mesmo save (`MESMO`), save do fim (`OUTRO`),
só um log com registro (`indefinido`) e nenhum (`sem registro`). Qualquer nova rodada que
venha depois desta vai precisar da mesma restauração, porque o jogo grava por cima.

**A procedência do binário também está provada, não presumida:** o
`okamiden-3ds-hot16.3dsx` foi baixado inteiro do cartão e comparado: 41.882.620 B, sha1
`750e5048bf06e944e8683a5e348901edecdd0c9b`, idêntico ao construído aqui. Um upload truncado
derrubaria a rodada e a falha apareceria como se fosse do build.

## 29. A tabela de despacho do hot16 foi conferida antes da rodada, e a previsao mudou um pouco

Até aqui o hot16 estava provado por fora: o `.3dsx` confere byte a byte, o ELF tem o banco
certo, a memória cabe. Faltava a pergunta de dentro, a única que pode fazer a rodada sair
sem ganho **sem erro nenhum**: o runtime, ao chegar num endereço quente, encontra a linha
dele na tabela e desvia para o código nativo? Uma tabela torta não quebra o build, não
aparece em log, e o resultado sairia como "a alavanca não funcionou".

O contrato de busca está em `ndsrecomp/runner/src/dispatch_lookup.h`:

- a chave de ordenação é `(addr << 1) | thumb`, e a busca é **binária** sobre um índice
  montado pela fusão dos bancos (`nds_dispatch_lookup_index`);
- a linha só é selecionada quando `addr == pc` **e** o campo `thumb` bate com o modo de
  execução; endereço certo com modo errado é uma falta silenciosa;
- linha com `validation` nula é sempre viva, que é o caso das 61.364 linhas do hot16
  (a ROM é imutável, então a linha vale sempre);
- empate de posto é desempatado pela ordem de registro, e o posto de uma linha sem
  validação é zero, o mais baixo.

Três conferências, então, e não uma:

| o que foi medido | resultado |
|---|---|
| tabela ordenada por `addr` (condição da busca binária) | 61.364 linhas, 61.364 endereços únicos, **0 violações de ordem** |
| endereço com os dois modos (ambíguo) | **0** de 61.364 |
| funções citadas que existem no ELF como código | **1.173 de 1.173**, todas `T`, tamanho mínimo 388 B, mediana 13.544 B, máximo 534.748 B, soma 33,10 MB |

A última linha importa porque separa "a linha aponta para uma função" de "a linha aponta
para um stub". Não há stub: a menor das 1.173 tem 388 bytes de código, e a soma é maior
que os 31,70 MB que o gerador declarou, porque a soma inclui as 1.173 funções e não só o
texto das fatias.

**O número que mudou.** A cobertura que eu vinha usando, 92,12%, media "o pc está dentro
de um símbolo gerado". Isso não é o que o runtime decide: ele decide por linha de tabela.
Medindo do jeito certo, casando cada uma das 25.933 amostras de guest com as linhas:

- **5.284.435 de 5.817.934 hits (90,83%)** caem numa linha de tabela, ou seja, têm para
  onde ser desviados;
- os 9,17% restantes incluem 66.577 hits de BIOS (endereços `FFFF....`, que o banco do
  jogo não cobre por desenho) e código de jogo que nenhuma das 16 fatias contém.

A diferença de 1,3 ponto não é erro de conta: é a diferença entre "está dentro do símbolo"
e "é ponto de entrada que o despacho alcança". O número menor é o honesto para prever
tempo, e é o que passa a valer.

**Previsão refeita, com a banda antiga intacta.** A previsão registrada na seção 27 tinha
centro em 4,04% de share, 4,33 fps e 361 s. Com 90,83% o centro vira **4,70% de share,
4,24 fps e 368 s** (10,35 M de instruções ainda interpretadas). A banda pré-registrada
(share 4% a 10%, fps 3,7 a 4,6) **continua a mesma** e contém os dois centros, então o
critério de julgamento não foi afrouxado por causa do número novo. Os dois centros ficam
registrados: o antigo, que estava escrito antes de eu medir a tabela, e o novo, medido
hoje e anterior à rodada no console. `build\previsao-hot16.csv` foi regerado com 90,83%.

**O que continua não medido.** O CSV de cobertura grava `cpu,pc,hits` e não grava o modo
(ARM ou thumb) de cada amostra, então o casamento de modo não foi verificado amostra por
amostra. O que se pode dizer é que ele é garantido por construção: o modo de cada linha
vem da desmontagem dos mesmos bytes de ROM que a amostra executou, e o mesmo gerador
produziu as fatias que o build 5 rodou no console. Se a rodada sair abaixo da banda, o
primeiro suspeito é exatamente esse, e o teste é barato: regravar o perfil incluindo o
modo por amostra.

**Artefato desta seção:** `confere-despacho.py` (sai com 0 quando as três conferências
passam) e `build\nm-tudo.txt` (tabela de símbolos completa do ELF, 19.898 linhas).

### 29.1 O veredito da rodada e mecanico, e o teste prova que ele nao se confunde

O comparador que vai julgar a rodada tinha um defeito de coerencia: ele decidia a faixa
com `share` de 3,0% a 10,0% e `fps` de 3,7 a 4,8, enquanto o texto publicado nas secoes
27 e 29 diz 4% a 10% e 3,7 a 4,6. O codigo era **mais frouxo que o criterio escrito**, que
e o pior tipo de divergencia: uma rodada poderia sair "dentro da faixa" no log e fora do
que foi prometido no relatorio.

Corrigido: o codigo agora usa os mesmos limites do texto, e imprime os dois centros lado a
lado, o registrado na secao 27 (4,04% / 4,33 fps / 361 s) e o refinado na secao 29 (4,70% /
4,24 fps / 368 s), com a faixa unica valendo para ambos.

O teste ganhou um quarto cenario justamente para provar que os dois julgamentos sao
independentes. O cenario D simula uma rodada que melhora nos dois criterios do objetivo
(share 12,00% e 3,20 fps contra 51,29% e 1,81 fps do build 5) e cai **fora** da faixa. Ele
sai com codigo 0, que e o correto: o objetivo era share cair e fps subir, e isso aconteceu.
E imprime `FORA`, que tambem e o correto: a previsao tinha centro em 4,70% e 4,24 fps. Um
julgamento nao contamina o outro.

Estado do teste, medido nesta rodada: cenario A (rodada completa pela previsao mais ruido
de ate 8 s) 16 de 16 checkpoints, share 4,70%, 4,154 fps, codigo 0 e `DENTRO`; cenario B
(rodada que morreu) codigo 3 com a cauda do log; cenario C (ponto de partida do jogo) 4 de
4 casos; cenario D codigo 0 com `FORA` e as duas violacoes nomeadas (share acima em 2,000,
fps abaixo em 0,500).

## 30. Qual binario foi o build 5, e por que a diferenca medida e atribuivel a alavanca

A rodada do hot16 vai produzir um numero. Para esse numero valer como prova, precisa
existir uma resposta para "por que o numero mudou". Se alguma outra coisa tiver mudado
entre os dois binarios, a queda do share pode ser dela e nao do banco de AOT. Esta secao
fecha essa porta antes de a rodada existir.

**Primeiro: qual binario foi o build 5, provado por conteudo.** Eu me referia ao build 5
como "o build com 4 fatias", sem dizer qual arquivo era. Isso se resolve por hash, nao por
memoria:

| peca | sha1 | tamanho |
|---|---|---|
| `build\baseline-hot5\saida.txt` (o log da rodada) | `7D51A1DF5D12DF79CCECD4654B239412344A019B` | 118.754 B |
| `build\console\etapa7\saida.txt` (a copia do cartao) | `7D51A1DF5D12DF79CCECD4654B239412344A019B` | 118.754 B |
| `build\console\etapa7\3dsx-no-cartao.3dsx` | `819694983527581E47F0E0019762226A4F9C854A` | 13.659.416 B |
| `build\okamiden-3ds-hot-tela5.3dsx` | `819694983527581E47F0E0019762226A4F9C854A` | 13.659.416 B |

O log do baseline e byte a byte o log da coleta etapa7, e a `.3dsx` copiada do cartao nessa
coleta e byte a byte a `hot-tela5`. Portanto **o build 5 e o `okamiden-3ds-hot-tela5.3dsx`**,
e o ELF correspondente e o `okamiden-arm11-hot-tela5.elf`, gravado em 12/12 as 18:27:41.950.
Os outros candidatos (`hot`, `hot-tela`) ficam descartados por hash, nao por preferencia.

**Segundo: o link nao compila nada.** `link-3ds.py` so junta objetos ja compilados por
`compila-3ds.py`. Se todo objeto do runtime tem data anterior ao ELF do build 5, ele estava
no build 5 e e o mesmo arquivo usado no hot16. Medido:

- 102 objetos de `arm11-obj` e `bancos-os-arm11` anteriores ao ELF: reaproveitados;
- **1 objeto posterior**: `port_dispatch_arm9_hot.cpp.o`, gravado as 08:46:05 do dia 13,
  ou seja **858,4 minutos depois** do build 5. Esse e a alavanca, nao um efeito colateral;
- 0 objetos posteriores fora do banco ARM9 e da tabela.

Um caso quase virou erro: `battery_save.cpp.o` tem data 18:27:24.087 e o ELF, 18:27:41.950.
Ele foi compilado **17,9 segundos antes** do link, entao estava no build 5. Com resolucao de
minuto os dois empataeam e a conclusao ficaria ambigua.

**Terceiro: no nivel do ELF, o runtime e o mesmo codigo.** Comparando os 19.343 nomes de
simbolo do hot16 com os 12.334 do build 5, e tirando do universo o que os 33 objetos do
banco definem e os `*_veneer` que o linker cria:

- 10.738 nomes em cada build, **os mesmos 10.738**;
- 0 nomes so no hot16, 0 so no build 5;
- 0 nomes com conjunto de tamanhos diferente.

O delta que sobra e exatamente a alavanca: `g_dispatch_arm9_main` de 171.712 para 981.824
bytes (5,7x), 909 simbolos `arm9_main_*` novos e 111 veneers criados pelo linker porque o
banco ficou 24 MB maior.

**Duas armadilhas que deram falso positivo na primeira versao da conferencia.** Foram
necessarias duas correcoes, e as duas importam para quem for repetir isto:

1. **Simbolo de namespace anonimo tem nome mangled igual em objetos diferentes.** `g_trace`
   aparece como 262.144 bytes num build e 327.680 no outro, `bus_write_u16` e `bus_write_u32`
   parecem trocar de tamanho, e `CSWTCH.192` e `blanks.1` tambem. Nao e codigo diferente: e o
   mesmo nome local definido em varios objetos, e um dicionario simples guarda so a ultima
   ocorrencia. A comparacao correta e por multiconjunto de tamanhos, e o universo tem de
   excluir o banco.
2. **O linker inventa simbolos.** `*_veneer` sao trampolins de desvio longo criados quando o
   banco empurra os alvos para longe: 6.100 deles na primeira contagem, todos legitimamente
   novos e nenhum deles codigo alterado.

Com as duas tratadas, o resultado e zero diferenca no runtime.

**O limite honesto desta secao.** A prova de objetos depende de data de modificacao, e uma
recompilacao que restaurasse a data antiga passaria batido; a prova de simbolos nao depende
de data e cobre o nivel do ELF, e as duas concordam. O que fica afirmado e que o runtime e o
mesmo codigo, com o mesmo tamanho de cada funcao, nos dois binarios; o que muda e o banco
ARM9 quente e a sua tabela de despacho.

**Artefato desta secao:** `proveniencia-ab.py` (sai com 0 quando as duas provas fecham).

## 31. O que a rodada tem de mostrar, e a prova de que a tabela nao pode ficar inerte

Esta secao existe para que a rodada pendente seja julgada contra uma previsao, e nao
contra uma impressao. Ela trata de dois riscos que so se manifestariam como "o build nao
teve efeito nenhum" e que ainda dava para fechar sem o console, e de uma hipotese de
testemunha que foi testada e reprovada.

### 31.1 Por que uma linha sem validacao nao pode ser descartada em silencio

O runtime tem um predicado de liveness com duas metades
(`ndsrecomp\runner\src\runtime_arm.cpp:419-428`):

```
dispatch_validation_live(v) = nds_dispatch_validation_owns_entry(v, pc, thumb)
                              && validation_identity_live(v)
```

A primeira metade devolve **falso** para ponteiro nulo, por construcao
(`dispatch_lookup.h:31-32`: `if (!validation || ...) return false;`). A segunda devolve
**verdadeiro** para ponteiro nulo (`runtime_arm.cpp:396`: `for_each_validation_range`
retorna cedo com `true`). Logo `dispatch_validation_live(nullptr, ...)` e **falso**. Se o
seletor aplicasse esse predicado a toda linha da tabela, as 61.364 linhas do hot16, que
tem todas `validation == nullptr`, seriam rejeitadas uma a uma e o build pareceria nao
ter feito nada.

O seletor nao faz isso. Nas duas rotas de busca o portao so e consultado quando existe
validacao, e a linha nula entra com rank 0:

- caminho de banco unico: `dispatch_lookup.h:95-100`, `if (validation && (!validation_live || ...)) continue;`
- caminho do indice, que e o que `lookup_static()` realmente usa: `dispatch_lookup.h:179-183`, mesma guarda.

O rank esta em `dispatch_lookup.h:67-69` (`validation ? validation->size : 0`) e a
comparacao em `:73-77`: `!best || candidate_rank > best_rank`. Ou seja a linha nula
**ganha quando nao ha candidata validante** e **perde para qualquer validante viva**. Nao
ha linha "sempre preferida" e nem linha "sempre morta".

### 31.2 Prova executavel, nao leitura de codigo

Leitura de codigo erra. O header real foi compilado e consultado por um teste com 300
linhas reais copiadas de `port3ds\port_dispatch_arm9_hot.cpp`, amostradas ao longo da
tabela e ordenadas pela chave que o runtime usa, `(addr << 1) | thumb`, e inseridas por
`nds_dispatch_index_add` como o runtime insere. A consulta usa um predicado que
**rejeita tudo** (`return false`), o pior caso possivel para linhas sem validacao.

Resultado do binario (`build\prova-tabela-viva.exe`, saida do teste):

```
linhas reais da tabela filtrada: 300
escolhidas com predicado que rejeita tudo: 300 de 300
consultas com o modo trocado que casaram: 0
ok: a tabela filtrada e selecionada, e nao rouba corpo de banco validante
```

O teste tambem assere, e passa: `nds_dispatch_validation_owns_entry(nullptr, ...)` e falso
(a armadilha existe); cada linha tem exatamente 1 candidata e nenhuma e marcada inativa;
uma consulta com o modo trocado nunca casa (a busca e exata por modo); uma candidata
validante de tamanho 16 vence a linha nula quando o predicado aceita, e quando o predicado
rejeita a linha nula assume e a validante e reportada como inativa (rank da linha nula
medido em 0).

**Consequencia para a rodada pendente:** se o hot16 rodar e o share nao cair, a causa
**nao** e "linha sem validacao foi descartada". Os dois suspeitos passam a ser, nesta
ordem: quantos bancos foram registrados (a linha `[aot] N banco(s) registrado(s)` do
`saida.txt`) e o descasamento de modo Thumb/ARM, porque o CSV do perfil nao carrega o
campo `mode` e os 90,83% sao limite superior.

**Artefato:** `prova-tabela-viva.py` (gera o `.cpp`, compila com o header do runtime e
sai com 0 quando todas as assercoes passam). Custo: tres segundos.

### 31.3 Taxa de negativa do despacho: testada como segunda testemunha e reprovada

A ideia era usar a taxa de consultas negativas (`cache_hit_absent` sobre o total de
consultas) como testemunha independente da queda do `interpreted_share`: uma conta
instrucoes interpretadas, a outra conta respostas "nao existe codigo estatico aqui". Se as
duas cairem juntas, a coincidencia e forte.

O teste (`calibra-negativa.py`) mediu a taxa nos 19 retratos de `dispatch_stats` do build 5
e comparou com o share de cada ponto:

| quadro | share % | negativa % |
|---|---|---|
| 10 | 14,27 | 88,8 |
| 30 | 8,74 | 72,1 |
| 120 | 10,37 | 70,2 |
| 240 | 11,66 | 71,3 |
| 480 | 11,67 | 68,9 |
| 720 | 17,15 | 73,0 |
| 960 | 21,78 | 78,4 |
| 1080 | 33,48 | 86,0 |
| 1200 | 45,43 | 87,0 |
| 1320 | 48,05 | 84,9 |
| 1560 | 51,29 | 83,0 |

Ajuste linear com 16 pontos: `negativa = 0,312 * share + 70,12`, correlacao `r = 0,7326`,
`r^2 = 0,5367`. A taxa fica entre 68,9% e 88,8% (faixa de 19,9 pontos) enquanto o share
varia de 8,5% a 51,3% (fator 6). Metade da variancia nao e explicada, e a previsao para os
dois centros ja registrados (share 4,04% e 4,70% dariam negativa 71,4% e 71,6%) fica dentro
do ruido do proprio build 5, que terminou em 83,0%. Uma testemunha que nao distingue o
estado final do estado inicial nao testemunha nada.

**Decisao:** a taxa de negativa esta **descartada como testemunha numerica**. Ela fica so
como sinalizador grosseiro, com limite escrito antes da rodada: variar dentro de 75% a 91%
nao diz nada; so uma queda abaixo de 60% indicaria que as consultas negativas em si
mudaram, e nesse caso a explicacao nao seria o banco quente.

**Observacao de custo, com escopo no ultimo retrato do build 5:** o ARM9 soma
128.154.747 consultas (7.176.656 + 106.395.080 + 14.583.011) para 31.818.409 entradas no
despacho, ou 4,03 consultas por despacho. Se cada consulta custasse 100 ns, seriam 12,8 s
nos 859,6 s da rodada, 1,5%. **Nao medi o custo por consulta**, entao isso e limite
superior de ordem de grandeza, nao medida; o suficiente para dizer que perseguir a consulta
negativa nao e a proxima alavanca. A proxima continua sendo o custo fixo por quadro
(`cQ` de 0,177 s, 35,8 vezes o custo de uma instrucao interpretada, secao 27).

### 31.4 O que continua sem verificacao possivel fora do console

Tres coisas, e nenhuma delas tem conserto por analise:

1. **Quantos bancos o hot16 registra em tempo de execucao.** Depende do binario rodando; a
   linha `[aot]` do `saida.txt` responde em segundos.
2. **O modo real de cada PC quente.** O CSV nao carrega `mode`; 90,83% e limite superior.
3. **Se a queda de share vira FPS.** O modelo de custo preve 4,24 fps no centro e 3,96 fps
   se o custo de despacho triplicar, contra 1,81 fps do build 5, mas e previsao.

O que esta fechado antes da rodada: a tabela e selecionada (31.2), a atribuicao ao banco
nao pode vir de mudanca de runtime (secao 30), o ponto de partida do save e o mesmo
(`b10a3f03`, secao 28) e o criterio de julgamento esta escrito com numero (secao 29).

## 32. O cartao conferido byte a byte antes da rodada

Uma rodada de console custa 6 a 15 minutos de maquina fisica e so acontece uma vez por vez.
Se o binario no cartao estiver truncado, ou se o roteiro de teclas nao for o mesmo do build
5, o resultado nao e comparavel e a viagem se perde. Por isso os tres itens foram conferidos
por conteudo, nao por tamanho, antes de pedir a rodada.

**1. O binario.** O `.3dsx` de 41.882.620 B foi baixado inteiro do cartao (52,5 s) e o sha1
comparado com o artefato local:

```
local : 41882620 B  sha1 750e5048bf06e944e8683a5e348901edecdd0c9b
cartao: 41882620 B  sha1 750e5048bf06e944e8683a5e348901edecdd0c9b
```

Identico. Conferir tamanho nao bastaria: uma escrita FTP interrompida pode deixar um arquivo
com tamanho plausivel e bytes errados, e o console falharia ou rodaria outro codigo.

**2. As entradas.** `quadros.txt` = 1560 e `limite-min.txt` = 45, lidos do cartao. O
`teclas.txt` tem 472 B e sha1 `d4a27da556b9f8333754958d9f8bf6c13847ac3a`, igual ao
`etapa7\teclas-no-cartao.txt`, que e o arquivo que o build 5 realmente leu.

**Correcao de uma contagem minha errada.** A nota anterior dizia "61 linhas". O arquivo tem
62 linhas: a primeira e comentario (`# roteiro da sessao do console: ...`) e as outras 61 sao
comandos `quadro tecla`. A checagem por contagem de linha acusou erro onde nao havia; a
checagem correta e por hash contra a referencia da rodada anterior, e e a que ficou.

**3. O save.** `/okamiden/okamiden.sav`, 65.536 B, sha1
`b10a3f03d2c5f15f15275c5e26832ba682b35b3c`, que e exatamente o estado de onde o build 5
partiu (secao 28). Sem isso a comparacao de 1560 quadros nao valeria.

Resultado do conferidor: **PRONTO PARA A RODADA**, saida 0 nos tres itens.

**Artefato:** `confere-3dsx-cartao.py`. Codigos de saida: 0 tudo confere, 1 algo nao
confere (diz o que), 4 o cartao nao pode ser lido agora (nao e veredito sobre o cartao).

## 33. A tabela filtrada e completa? Seis conferencias estaticas, e um buraco pequeno que elas acharam

A secao 31 provou que uma linha com validation nula e escolhida em tempo de execucao.
Faltava a metade complementar: se a tabela filtrada tiver MENOS linhas do que as funcoes que
ela diz cobrir, cada ponto de entrada faltante vira consulta negativa e a fatia fica
parcialmente inerte, sem erro nenhum. Foi conferido contra a tabela completa que o
recompilador gera (`arm9_main_dispatch.c`), 112.540 linhas e 2.330 funcoes nas 33 fatias.

**O que passou.** A tabela filtrada tem 61.364 linhas e 1.173 funcoes.

1. **Nada inventado:** 0 linhas da filtrada que nao existam na completa, com mesmo
   endereco, mesmo modo e mesma funcao.
2. **Nada sobrando:** 0 linhas na filtrada que nao pertencam a uma das 16 fatias escolhidas.
   O dono de cada funcao foi lido dos 33 objetos ARM9 por `nm` (2.167 funcoes com dono
   conhecido, 0 donos ambiguos entre fatias).
3. **Modo coerente com o nome do simbolo:** o prefixo carrega o modo (`arm9_main_afunc_` =
   ARM, `arm9_main_tfunc_` = Thumb), entao o campo `thumb` de cada linha foi comparado com o
   prefixo, que e uma fonte independente da que gerou a tabela. Resultado: **0 linhas com
   modo contrario ao prefixo**, na completa e na filtrada. Escopo honesto: o prefixo declara
   o modo em 16.144 das 112.540 linhas da completa e em 8.274 das 61.364 da filtrada (13,5%);
   nas outras o nome nao declara modo e a conferencia nao se aplica.
4. **Ordenada e unica:** 0 violacoes de ordem na chave `(addr << 1) | thumb`, 0 chaves
   duplicadas, que e a condicao da busca binaria do runtime.
5. **O array no ELF tem o mesmo tamanho:** `g_dispatch_arm9_main` tem 981.824 B, e cada linha
   `NdsDispatchEntry` ocupa 16 B (4 de endereco, 1 de modo com 3 de alinhamento, 4 de funcao,
   4 de validacao) -> 61.364 linhas, exatamente o numero de linhas da tabela em C.
6. **Sem buraco fora do conhecido:** ver abaixo.

**O buraco que a conferencia achou.** 252 linhas da completa pertencem a uma das 16 fatias e
nao estao na filtrada. Sao todas da mesma funcao,
`arm9_main_coverage_02001f6c_chunk_1` (fatia 00).

A causa esta medida, nao suposta: o gerador procura o dono da funcao pelo nome literal da
linha, e essas 252 linhas citam o simbolo com o sufixo `_chunk_1`, que nao aparece no objeto
(o objeto define o chunk como parte da funcao). Prova da causa: a tabela filtrada tem
**zero** linhas com `_chunk_` no nome, enquanto a completa tem exatamente 252, todas dessa
funcao. Nenhuma outra funcao do universo tem nome com `_chunk_`.

**Quanto custa.** 2.287 hits do perfil caem nesses 252 enderecos:

| denominador | hits | fracao |
|---|---|---|
| total ARM9 do perfil (com a contaminacao de host da secao 26) | 7.227.260 | 0,0316% |
| total so de convidado (5.817.934) | 5.817.934 | 0,0393% |

A cobertura registrada na secao 29 era 90,83%; com essas linhas de volta ela seria
**90,8616%**. Ou seja: o buraco vale 0,03 ponto percentual.

**Decisao: nao consertar agora.** O conserto e uma linha (`fn.split("_chunk_")[0]` antes de
procurar o dono, em `banco-hot-arm9.py`), mas aplicar isso exige regerar a tabela, recompilar
o objeto, religar um `.3dsx` de 41,8 MB, reenviar 40 MB por FTP e substituir o binario que ja
esta no cartao e ja foi conferido byte a byte (secao 32). Trocar o binario preregistrado por
0,03 ponto de cobertura, as vesperas da unica rodada de console, e troca ruim. Fica
registrado como item de build futuro, junto com o resto da lista da secao 27.

**O que isto muda na previsao.** Nada que atravesse a faixa de decisao (share entre 4% e 10%):
0,03 ponto de cobertura nao move 51,29% para perto nem para longe de 4% a 10%. O que muda e a
natureza da afirmacao: a tabela nao e "provavelmente completa", ela e completa fora de um
buraco de 252 linhas cujo custo esta medido em hits.

**Artefatos:** `prova-tabela-completa.py` (sai 0 com o buraco conhecido classificado, sai 1
se aparecer buraco novo) e `mede-buraco-chunk.py` (causa e custo em hits).

## 34. O hot16 morria ao abrir: o teto de 64 MiB do loader, a dieta de memoria e a rodada que fechou a alavanca (medido)

A secao 31 preregistrou a rodada com 16 fatias de banco ARM9 esperando share entre 4% e 10% e
FPS entre 3,7 e 4,6. O primeiro binario desse build nem chegou a rodar o jogo: abriu, mostrou a
tela de excecao do Luma e desligou o console em cerca de tres segundos. Esta secao conta o que o
dump disse, a conta que ele revelou, a dieta que tirou o build do muro, e o que o console mediu de
fato quando ele finalmente rodou os 1.560 quadros.

### 34.1 O que o dump disse

O dump ARM11 daquele boot nao era do nosso aplicativo. Decodificado, ele traz `processName =
loader`, `titleId = 0`, `processor = 11`, `core = 1`, `type = 1` (falha ao buscar instrucao),
`pc = 0x14001900`, `lr = 0x14001E94`, `sp = 0x0FFFFE08`, `cpsr = 0xA0000010` e `r6 = 0x0D921E00`,
que e o identificador do nosso programa. Na pilha, os enderecos de retorno `0x140057EC` e
`0x1400B240`. Todos esses enderecos estao entre `0x14000000` e `0x1400B240`, ou seja, dentro do
codigo do proprio loader de homebrew do Luma, e nao do port. O app nao executou uma unica
instrucao do jogo: quem abortou foi o loader, com o proprio codigo corrompido.

### 34.2 A conta que explica, e que ninguem ve no tamanho do arquivo

O loader do Luma carrega o `.3dsx` de uma vez, num mapeamento contiguo que comeca em `0x10000000`,
e o codigo do proprio loader mora em `0x14000000`. O tamanho mapeado nao e o tamanho do arquivo:

    Ldr_Get3dsxSize = round4k(code) + round4k(rodata) + round4k(data) + 0x1000

O `.3dsx` nao carrega a `bss` (a memoria zerada nao vai para o arquivo), mas ela ocupa espaco no
mapeamento. Logo o teto pratico e `0x14000000 - 0x10000000 = 0x04000000 = 67.108.864 B` de
texto + dados + bss.

| build | texto | dados | bss | imagem mapeada | veredito |
|---|---|---|---|---|---|
| build-5, 4 fatias | 13.371.116 | 124.420 | 25.989.428 | 39.484.964 | dentro do teto |
| hot12, 12 fatias | 32.586.276 | 191.044 | 25.989.428 | 58.766.748 | dentro do teto |
| hot16, 16 fatias | 41.192.388 | 220.244 | 25.989.476 | **67.402.108** | **293.244 B acima do teto** |
| cheio, 33 fatias | 95.407.108 | 317.796 | 25.989.500 | 121.714.404 | 54,6 MB acima do teto |

O hot16 antigo terminava em `0x1404797C`, e o mapeamento ia de `0x10000000` ate la. Isso cobre
`0x14001900`, `0x140057EC` e `0x14001E94`: exatamente os enderecos do dump. O `0x1400B240` da
pilha ficava fora do alcance, o que e coerente com um retorno empilhado antes do estrago.

E o detalhe que fez o defeito passar despercebido: **o tamanho do arquivo nao mudou**. O `.3dsx`
antigo tinha 41.882.620 B e o corrigido tambem tem 41.882.620 B, porque code, rodata e data nao
mudaram. So a `bss`, que nao esta no arquivo, encolheu. Um binario identico em tamanho, que
carrega e nao carrega dependendo de um numero que o arquivo nao mostra.

### 34.3 A dieta: tres aneis de diagnostico que nenhum jogador precisa

Os tres maiores blocos de `bss` do port sao aneis de rastreamento usados so por sessao de
depuracao. Eles viraram tamanho configuravel, com a mesma magnitude padrao do host, e o build de
console passou a usa-los pequenos:

| define | antes | depois | custo por entrada | economia |
|---|---|---|---|---|
| `NDS_CARD_TRACE_SIZE` | 8.192 | 512 | 112 B | 860.160 B |
| `NDS_GX_RUN_TRACE_SIZE` | 65.536 | 2.048 | 32 B | 2.031.616 B |
| `NDS_INSN_TRACE_SIZE` | 4.096 | 256 | 96 B x 2 buffers | 737.280 B |

Total: 3.629.056 B a menos. A imagem fechou em **63.773.052 B** (texto 41.192.388 + dados 220.244
+ bss 22.360.420), terminando em `0x13CD197C`, com **3.325.952 B de folga** antes do codigo do
loader.

O que **nao** foi cortado, de proposito: a tabela de cobertura (`kNdsPcHotSlots = 32.768
entradas`). O build-5 medido usou 31.588 dessas entradas; cortar a tabela pela metade limitaria a
cobertura a 16.384 e estragaria a comparacao de cobertura entre os builds, que e justamente o
campo que separa "codigo rodou em AOT" de "codigo voltou para o interpretador".

Junto com a dieta entrou uma trava no empacotador: `tools/pacote-3ds.py` agora le a saida de
`arm-none-eabi-size`, calcula texto + dados + bss e **recusa empacotar acima de 67.108.864 B**,
dizendo quanto falta cortar. O defeito nao pode mais voltar sem aviso.

### 34.4 O que o console mediu

Rodada completa, 1.560 quadros, saindo do mesmo save de partida nos dois builds
(`b10a3f03d2c5f15f15275c5e26832ba682b35b3c`) e chegando ao mesmo save
(`db4bd07bd6dc4953ef9f352e978b75911ad517ba`), com releitura do cartucho conferindo 0 bytes
diferentes:

| medido no console | build-5 (4 fatias) | build-6 (16 fatias, com a dieta) | variacao |
|---|---|---|---|
| quadros | 1.560 | 1.560 | igual |
| segundos | 859,59 | **626,49** | **-233,10 s (-27,1%)** |
| FPS | 1,81 | **2,49** | **+37,2%** |
| instrucoes ARM9 (`insn9`) | 220.155.125 | 220.155.125 | igual |
| `tier3_instrucoes9` | 112.917.493 | **29.256.975** | **-74,1%** |
| `tier3_entradas9` | 3.810.931 | 1.783.182 | -53,2% |
| `interpreted_share` ARM9 | 51,29% | **13,29%** | **-38,00 pontos** |
| ns por instrucao ARM9 | 3.904,47 | 2.845,68 | -27,1% |
| funcoes no registro AOT | 17.598 | 68.230 | 3,9x |
| cobertura: enderecos | 31.588 | 20.102 | -36,4% |
| cobertura: hits ARM9 | 7.227.260 | 2.441.873 | -66,2% |

Controles que sustentam a atribuicao:

1. **`insn9` identico nos dois builds.** O trajeto de jogo e o mesmo, instrucao por instrucao: a
   emulacao e deterministica, entao a unica coisa que mudou foi onde cada instrucao executou.
2. **Lado ARM7 bit a bit igual.** `tier3_entradas7 = 842.406` e `tier3_instrucoes7 = 21.448.217`
   nos dois builds, porque o banco ARM7 nao foi tocado. Se a medida tivesse ruido de ambiente
   (cartao lento, clock, throttling), esse campo teria se mexido.
3. **Save de chegada igual**, com releitura conferindo zero bytes diferentes: o jogo foi
   acelerado, nao alterado.

Serie de checkpoints, que mostra onde o ganho aparece:

| quadro | s build-5 | s build-6 | share build-5 | share build-6 |
|---|---|---|---|---|
| 120 | 48,73 | 46,45 | 10,37% | 7,04% |
| 360 | 72,42 | 68,77 | 12,93% | 7,61% |
| 600 | 131,87 | 122,11 | 15,11% | 5,41% |
| 960 | 226,65 | 200,23 | 21,78% | 4,81% |
| 1.200 | 533,52 | 384,72 | 45,43% | 8,47% |
| 1.440 | 788,48 | 569,68 | 50,19% | 12,72% |
| 1.560 | 859,59 | 626,49 | 51,29% | 13,29% |

O build-6 ganha em todos os checkpoints, e o ganho relativo satura perto de 28% depois do quadro
1.200: e ali que o build-5 gastava a maior parte do tempo no interpretador, e e ali que a fatia
AOT rende.

### 34.5 A previsao errou, e a conta do erro

| | share ARM9 | FPS | segundos |
|---|---|---|---|
| preregistrado na secao 31 | 4,0% a 10% | 3,7 a 4,6 | cerca de 368 |
| refinado na secao 29 | 4,70% | 4,24 | 368 |
| **medido** | **13,29%** | **2,49** | **626,49** |

A parte de instrucoes da previsao acertou: eu esperava tirar 77,2% das instrucoes do interpretador
e sairam 74,1%. A parte de tempo errou feio, e a conta mostra por que. Foram 83.660.518 instrucoes
que deixaram de passar pelo interpretador e 233,10 s economizados, ou seja **2,79 microssegundo
por instrucao removida**, contra 3,90 microssegundo de custo medio por instrucao ARM9 no build-5.
Tirar instrucao do interpretador economiza o custo do interpretador, nao o custo do emulador.

Com o numero medido, o orcamento de um quadro de 401,6 ms (626,49 s / 1.560) fica assim:

- 29.256.975 instrucoes ainda interpretadas: entre 82 s e 114 s no total, ou 13% a 18% do tempo;
- **o resto, cerca de 82% a 87% do tempo, acontece fora do interpretador**: codigo AOT, lado ARM7,
  GX (o 3D em software), SPU, leitura de cartucho e o encontro de 64 ciclos do escalonador.

### 34.6 O que isso fecha, e qual e a proxima conta

A alavanca de AOT do ARM9 esta **esgotada**. O que sobrou para ela e pouco: ligar as 32 fatias
(que nao cabem no teto de 64 MiB, ver 34.2) levaria o share de 13,29% para a faixa de 1,5% a 4% e
renderia no maximo cerca de 70 s, porque as instrucoes restantes ja sao poucas justamente onde o
tempo e grande.

A proxima alavanca nao esta em mais banco AOT: esta nos 82% a 87% do tempo que nao passa pelo
tier3. A primeira medida a fazer, antes de propor qualquer mudanca, e a divisao desse tempo entre
GX, SPU, ARM9 em AOT, ARM7 e custo fixo por quadro. Sem essa divisao, qualquer otimizacao seguinte
e chute.

**Artefatos desta secao:** `_sobe-hot16-leve.py` (apaga o `.3dsx` antigo, sobe o novo com o sha1
no nome, deixa um unico arquivo na pasta), `colhe-hot12.py` (colhe e compara com o build-5,
codigos de saida 0 a 4), a trava de orcamento em `tools/pacote-3ds.py`, e os arquivos da rodada em
`build/hot16-result/` (`resumo.json`, `saida.txt`, `pc-quente.csv`).
