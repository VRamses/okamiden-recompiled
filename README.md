# Okamiden recompilado para New 3DS / New 2DS

Recompilação estática de **Okamiden (Nintendo DS, USA)** para rodar nativo no
ARM11 do New 3DS / New 2DS, em vez de emular a DS inteira.

O código do jogo (ARM9 e ARM7) é traduzido para C por um recompilador
estático, e esse C é compilado pelo devkitARM para o ARM11. O que não pôde ser
traduzido cai num interpretador de terceiro nível dentro do mesmo binário. O
jogo não roda em emulador: não existe emulação de CPU no caminho quente, é
código nativo.

Este repositório é **fonte e ferramenta**. Ele **não contém ROM**, não contém
código gerado a partir da ROM, não contém save e não contém binário pronto.

## Traga a sua ROM

O `.3dsx` gerado não embute a ROM: ele lê o seu dump do cartão SD página por
página, na hora, e só mantém o que está em uso. Você precisa do seu próprio
dump de Okamiden (USA) e o app procura nesta ordem:

```
sdmc:/okamiden/Okamiden (USA).nds
sdmc:/okamiden/okamiden.nds
sdmc:/Roms e cia/Okamiden (limpa).nds
sdmc:/Roms e cia/Okamiden.nds
sdmc:/Okamiden (USA).nds
sdmc:/roms/Okamiden (USA).nds
sdmc:/3ds/okamiden/Okamiden (USA).nds
```

A ROM esperada tem 134.217.728 B e SHA-1
`ddc0a844d39352978f3c5ffb419c57d4ad36705c`. Se o seu dump tiver outro
identificador, o build não reconhece a ROM e para.

## Estado medido

O que está medido, no console do autor (New 2DS XL), com um perfil de 1.560
quadros e um roteiro de teclas fixo:

| build | quadro final | segundos | FPS | instruções ARM9 | delas no interpretador |
|---|---|---|---|---|---|
| build-5, 4 fatias de banco | 1.560 | 859,59 | 1,81 | 220.155.125 | 112.917.493 (51,29%) |
| build-6, 16 fatias de banco | 1.560 | 626,49 | 2,49 | 220.155.125 | 29.256.975 (13,29%) |

Os dois builds partem do mesmo save e chegam ao mesmo save (releitura do
cartucho conferindo 0 bytes diferentes), com a mesma contagem total de
instruções ARM9, então a diferença é só de tempo: 37,2% mais rápido e 38 pontos
a menos do que passa pelo interpretador. Como controle, o lado ARM7 ficou bit a
bit igual nos dois builds (`tier3_instrucoes7 = 21.448.217`), porque o banco
ARM7 não foi tocado.

Medido também, e é o que mais dói descobrir tarde: o `.3dsx` não leva a bss, mas
o loader do homebrew mapeia a imagem inteira (texto + dados + bss) de uma vez em
`0x10000000`, e o código do próprio loader mora em `0x14000000`. Imagem acima de
64 MiB (`67.108.864 B`) invade o loader e o console aborta antes de rodar a
primeira instrução do jogo, **sem que o tamanho do arquivo mude**, porque a bss
não está no arquivo. O build-6 fecha em 63.773.052 B, com 3.325.952 B de folga,
e `tools/pacote-3ds.py` agora recusa empacotar acima do teto.

O que também está provado, sem depender do console: a seleção de 16 fatias
reproduz byte a byte a tabela de despacho que gerou esse `.3dsx` (`sha1
8f6b5836f019322f`, 61.364 linhas), pelo próprio `tools/banco-hot-arm9.py`
rodando com um perfil colhido no console.

O relatório de engenharia, com todas as medições, hipóteses descartadas e o
custo de cada alavanca, está em [docs/RELATORIO-PORT-3DS.md](docs/RELATORIO-PORT-3DS.md).

## O que você precisa

- devkitPro com devkitARM instalado (testado com o pacote de 2025). O
  `DEVKITPRO` pode vir da variável de ambiente; sem ela o script assume
  `C:/msys64/opt/devkitPro`.
- Python 3.10 ou mais novo.
- Git e CMake + Ninja para compilar o recompilador.
- [makerom](https://github.com/3DSGuy/Project_Kit) para gerar `.cia` (opcional:
  o `.3dsx` sai sem ele).
- O framework de recompilação
  [RetroPortingToolKit/ndsrecomp](https://github.com/RetroPortingToolKit/ndsrecomp),
  clonado à parte, no commit fixado `1071ea7`, com o patch deste repositório.
- O seu dump de Okamiden (USA).
- Espaço em disco: cerca de 4 GB livres para o código gerado e os objetos, e
  bastante paciência, porque a geração e a compilação do banco ARM9 levam
  horas.

## Como montar

Os comandos abaixo assumem que este repositório está em `okamiden-port/`, que a
sua ROM está em `okamiden-port/rom/Okamiden (USA).nds` e que o framework está em
`okamiden-port/ndsrecomp/`.

**1. O framework, no commit fixado e com o patch do port.**

```bash
git clone https://github.com/RetroPortingToolKit/ndsrecomp.git ndsrecomp
git -C ndsrecomp checkout 1071ea7286af3ebf04912fcbf1019307c07cc3b1
git -C ndsrecomp apply ../patches/ndsrecomp-port-3ds.patch
```

**2. O recompilador.**

```bash
cmake -G Ninja -B ndsrecomp/recompiler/build ndsrecomp/recompiler
cmake --build ndsrecomp/recompiler/build
```

**3. Os bancos de código, a partir da sua ROM.** O `config/game.toml` descreve
o banco `arm9_main` (32 fatias), o `arm7_main` e um banco por overlay, com o
identificador esperado da ROM. Os TOML de cada banco não são escritos à mão: o
comando `prepare` do `nds.py` do framework deriva cada um do próprio cartucho
(endereço de carga, bss, init estático) e escreve em `build/inputs`. Se o seu
dump tiver outro SHA-1, ajuste `[game]` no `game.toml` antes de tudo.

```bash
python ndsrecomp/tools/nds.py prepare --game config/game.toml
mkdir -p generated
./ndsrecomp/recompiler/build/nds_recompile \
    --config build/inputs/arm9_main.toml \
    --bin "rom/Okamiden (USA).nds" --out generated --bank arm9_main
```

O mesmo comando, trocando o `--bank` e o `--config`, vale para `arm7_main` e
para cada overlay (`arm9_ov000` até `arm9_ov081`).

`entry_configs` no `game.toml` aponta para `entries/*.toml`, que são **dicas
opcionais** de ponto de entrada: no build medido elas vieram de um projeto de
decompilação de terceiro
(<https://github.com/dothacktranslate/okamiden-decomp>), e o próprio
recompilador as marcou como não autoritativas (`authoritative entries: no`).
Sem elas a geração continua: o localizador de funções do framework acha as
funções varrendo o banco (18.181 no ARM9, no build medido). Se você não tem
esses arquivos, remova `entry_configs` dos bancos.

`generated/` fica fora do controle de versão, e deve ficar: é código derivado da
ROM.

**4. As bibliotecas do runtime para ARM11.**

```bash
python tools/monta-libs-arm11.py          # nucleo do runner -> libndscore-arm11.a
```

As outras três (`libarmrecomp-arm11.a`, `libvendor-arm11.a`,
`libport3ds-arm11.a`) saem do mesmo jeito, arquivando com
`arm-none-eabi-ar rcs` os objetos que `tools/compila-3ds.py` produz a partir de:

- `ndsrecomp/recompiler/armv4t/` e `ndsrecomp/recompiler/support/`
- `ndsrecomp/runner/vendor/melonds/` (menos os arquivos listados em
  `EXCLUIDOS` no `tools/monta-libs-arm11.py`)
- `port/*.cpp`

**5. As fatias do banco ARM9 que vão para o cartão.** O `config/game.toml`
gera 32 fatias de `arm9_main`, e 56,45 MB de texto não cabem na região de
aplicativo do 3DS: o app morre no boot por falta de heap. A lista medida em
`config/bancos-quentes.txt` traz 16 fatias, 31,70 MB.

```bash
python tools/compila-bancos-arm11.py 4        # .c gerado -> .o ARM11, one por fatia
python tools/banco-hot-arm9.py 90             # tabela de despacho só das fatias da lista
```

O segundo comando precisa de um perfil de execução no formato
`cpu,pc,hits` (o console grava em `sdmc:/okamiden/pc-quente.csv`). Sem perfil
próprio, a lista de `config/bancos-quentes.txt` continua mandando: ela é a
decisão de quais fatias entram no link, e a tabela tem de casar com ela.

**6. Link e pacote.**

```bash
python tools/link-3ds.py hot16
python tools/pacote-3ds.py hot16
```

Saem `build/okamiden-arm11-linkhot16.json` (relatório do link) e o `.3dsx` em
`build/`. Para o `.cia` é preciso o `makerom` no caminho apontado por
`MAKEROM` (ou a variável de ambiente de mesmo nome).

**7. No console.** Copie o `.3dsx` para `sdmc:/3ds/okamiden/` e a sua ROM para
um dos caminhos da lista acima. Abra pelo Homebrew Launcher.

## Como o port conversa com o jogo

- `port/main-3ds.cpp`: o frontend do 3DS. Lê a ROM do SD, monta o heap, cria as
  duas telas, chama o escalonador e grava os diagnósticos (`saida.txt`,
  `resumo.json`, `pc-quente.csv`).
- `port/port_title_banks.cpp`: registra as tabelas de despacho dos bancos que
  entraram no link.
- `port/platform_3ds_stubs.cpp`: o que o kernel do 3DS não tem e a DS tinha.
- `patches/ndsrecomp-port-3ds.patch`: 20 arquivos do framework ajustados para
  ARM11 (GPU 2D, áudio, toque, salvamento, despacho, cabeçalho do runtime). O
  patch é a diferença exata contra o commit fixado; nada em `generated/` foi
  editado à mão.

## O que já foi conferido neste repositório

Estas são provas de que as ferramentas publicadas reproduzem o build medido, e
não promessas:

- `tools/compila-3ds.py` recompilou `port/platform_3ds_stubs.cpp` e o objeto
  saiu **byte a byte idêntico** ao do build que foi para o cartão (12.900 B,
  SHA-1 `0da039a669f846e2`).
- `tools/banco-hot-arm9.py 90`, usando só a lista de
  `config/bancos-quentes.txt` e um perfil de console, gerou a tabela de
  despacho **idêntica** à que entrou no `.3dsx` (3.778.746 B, SHA-1
  `8f6b5836f019322f`, 61.364 linhas, 0 linha faltando, 0 sobrando).
- `tools/monta-libs-arm11.py` compilou os 56 arquivos do núcleo para ARM11, 0
  erro, e arquivou `libndscore-arm11.a` (56 membros, 2.196.056 B). O `.a` do
  build de referência tem 2.204.954 B: mesma lista de membros, 0,4% de
  diferença de bytes por estado de cabeçalho gerado e versão de compilador, ou
  seja, não há promessa de binário idêntico entre máquinas.
- `tools/compila-bancos-arm11.py 4` compilou as 33 unidades do banco ARM9
  (61,6 MB de texto) em 1.092 s, 33 de 33 sem erro, e a fatia
  `arm9_main_31.c.o` saiu **byte a byte idêntica** à do build de referência
  (44.240 B, SHA-1 `3F0CC58970F4D7D4`).

## O que não está aqui

- ROM, BIOS, firmware, save, `.nds`, `.cia`, `.3dsx`.
- `generated/`: o código recompilado é derivado da ROM e não é distribuído.
- Binário pronto: o build medido não é distribuído aqui. Monte o seu a partir do
  seu dump, com os passos acima.

## Licença

O código do port (`port/`, `tools/`, `patches/`) é **GPL-3.0-or-later**, porque
o binário resultante liga código derivado do melonDS, que é GPL. O texto da
licença está em [LICENSE](LICENSE), e as atribuições obrigatórias em
[NOTICE.md](NOTICE.md).

O framework `ndsrecomp` é de terceiro e tem licença própria: a maior parte é
PolyForm Noncommercial 1.0.0, e as partes MIT convivem com o melonDS GPL no
mesmo binário. Leia a licença dele antes de distribuir qualquer build. Este
repositório não redistribui o framework: distribui um patch contra um commit
fixado, e você clona o original.

Okamiden é marca e obra da Capcom e da Nintendo. Este projeto não é afiliado a
nenhuma das duas, não distribui material do jogo e só funciona com o dump que
você mesmo fez do seu cartucho.
