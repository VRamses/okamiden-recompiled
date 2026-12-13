# Atribuições e licenças de terceiro

Este repositório distribui apenas código próprio (`port/`, `tools/`, `config/`,
`docs/`, `patches/`) e o texto da licença em `LICENSE`. Nada de terceiro é
redistribuído aqui, nem binário, nem código gerado, nem material do jogo.

## ndsrecomp (framework de recompilação)

- Origem: <https://github.com/RetroPortingToolKit/ndsrecomp>
- Commit fixado deste port: `1071ea7286af3ebf04912fcbf1019307c07cc3b1`
- Licença do conjunto: a maior parte sob **PolyForm Noncommercial 1.0.0**; os
  diretórios `runner/src/`, `recompiler/armv4t/`, `recompiler/support/` e
  `oracle/` estão sob **MIT**; `runner/vendor/melonds/`,
  `runner/src/melonds_compute/`, `runner/src/frontend.cpp` e `oracle/patches/`
  estão sob **GPL-3.0-or-later**.

O clone do framework **não** faz parte deste repositório: você clona o original
e aplica `patches/ndsrecomp-port-3ds.patch`, que são as 20 alterações feitas
para o port rodar no ARM11. O patch é uma modificação de obra licenciada, e
mantém a licença do arquivo que altera.

O próprio framework declara que não contém BIOS da Nintendo, firmware, ROM,
save, código recompilado gerado, nem binário que embuta esse material. O mesmo
vale para este repositório.

## melonDS

O binário que sai do link inclui código derivado do melonDS
(<https://github.com/melonDS-emu/melonDS>), sob **GPL-3.0-or-later**. Por isso
o binário resultante é obra combinada GPL-3.0-or-later, e o texto da licença
acompanha o repositório em `LICENSE`. Se você distribuir um build, distribua
junto o `LICENSE` e o código-fonte correspondente, incluindo o seu clone do
framework com o patch aplicado.

## libctru e devkitARM

O frontend usa **libctru** (licença zlib) e é compilado pelo **devkitARM**. Nenhum
dos dois é distribuído aqui; ambos vêm da instalação do devkitPro.

## O jogo

Okamiden, Nintendo DS, é obra da Capcom e da Nintendo. Este projeto não é
afiliado, patrocinado ou aprovado por nenhuma das duas. Não distribui ROM,
executável do jogo, arte, áudio, texto ou qualquer outro material protegido, e
não funciona sem o dump que o usuário fizer do próprio cartucho.

A identificação esperada da ROM (`SHA-1 ddc0a844...`) está publicada apenas como
verificação de compatibilidade do dump, não como chave de acesso a material do
jogo.

## Ferramentas de empacotamento

`smdhtool`, `3dsxtool`, `makerom` e `bannertool` pertencem aos seus autores e não
são redistribuídos aqui. `makerom`, quando usado, é baixado por você.
