"""paths.py: onde ficam as coisas, sem caminho absoluto cravado no codigo.

Cada raiz vem da variavel de ambiente, se ela existir; senao cai num padrao
relativo a este repositorio. Nenhum script do port deve conhecer caminho
pessoal: quem muda de maquina muda variavel de ambiente, nao codigo.

  OKAMIDEN_ROOT    raiz deste repo            padrao: pasta acima de tools/
  NDSRECOMP_ROOT   clone do framework         padrao: <raiz>/ndsrecomp
  GENERATED_ROOT   saida do nds_recompile     padrao: <raiz>/generated
  BUILD_ROOT       artefatos intermediarios   padrao: <raiz>/build
  DEVKITPRO        instalacao do devkitPro    padrao: %DEVKITPRO% ou C:/msys64/opt/devkitPro
  MAKEROM          3ds makerom                padrao: <raiz>/tools/makerom/makerom.exe

Uso:
    import paths
    print(paths.GXX, paths.OBJ, paths.BANCOS_QUENTES)
"""

import io
import os

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.abspath(os.environ.get("OKAMIDEN_ROOT") or os.path.dirname(AQUI))


def _primeiro(*candidatos):
    for c in candidatos:
        if c and os.path.isdir(c):
            return os.path.abspath(c)
    return os.path.abspath(candidatos[-1])


NDSRECOMP = _primeiro(
    os.environ.get("NDSRECOMP_ROOT"),
    os.path.join(RAIZ, "ndsrecomp"),
    os.path.join(RAIZ, "vendor", "ndsrecomp"),
)

GENERATED = os.path.abspath(os.environ.get("GENERATED_ROOT")
                            or os.path.join(RAIZ, "generated"))
BUILD = os.path.abspath(os.environ.get("BUILD_ROOT") or os.path.join(RAIZ, "build"))
OBJ = os.path.join(BUILD, "arm11-obj")
AOT = os.path.join(BUILD, "arm11-aot")
BANCOS = os.path.join(BUILD, "bancos-os-arm11")
CONFIG = os.path.join(RAIZ, "config")
PORT = os.path.join(RAIZ, "port")
TOOLS = AQUI

DEVKIT = os.path.abspath(os.environ.get("DEVKITPRO") or r"C:/msys64/opt/devkitPro")
DEVKITARM = os.path.join(DEVKIT, "devkitARM", "bin")


def _exe(nome):
    return os.path.join(DEVKITARM, nome + ".exe")


GXX = _exe("arm-none-eabi-g++")
GCC = _exe("arm-none-eabi-gcc")
AR = _exe("arm-none-eabi-ar")
NM = _exe("arm-none-eabi-nm")
STRIP = _exe("arm-none-eabi-strip")
SIZE = _exe("arm-none-eabi-size")
SMDHTOOL = os.path.join(DEVKIT, "tools", "bin", "smdhtool.exe")
XTOOL = os.path.join(DEVKIT, "tools", "bin", "3dsxtool.exe")
MAKEROM = os.path.abspath(os.environ.get("MAKEROM")
                          or os.path.join(RAIZ, "tools", "makerom", "makerom.exe"))

LIBCTRU = os.path.join(DEVKIT, "libctru", "include")
SPECS_3DSX = os.path.join(DEVKIT, "devkitARM", "arm-none-eabi", "lib", "3dsx.specs")
LIBCTRU_LIB = os.path.join(DEVKIT, "libctru", "lib")

# Ordem importa: as pastas do framework vem antes das do core, igual ao build
# que gerou o .3dsx publicado. GENERATED entra primeiro porque e onde o
# nds_recompile escreve as tabelas de despacho do titulo.
INCLUDES = [os.path.join(GENERATED, d) for d in ("", "recomp")] + [
    os.path.join(NDSRECOMP, d) for d in (
        "runner/src",
        "runner/vendor/melonds",
        "recompiler/armv4t",
        "recompiler/support",
        "external/arm-recomp-core/common",
        "external/arm-recomp-core/profiles/armv5te_nds",
        "external/arm-recomp-core/include",
        "vendor/freebios",
        "third_party/recomp-ui/src",
        "third_party/recomp-ui/src/common",
        "external/recomp-persistence-core/include",
        "external/recomp-input-core/include",
        "external/recomp-audio-core/include",
        "external/recomp-diagnostics-core/include",
        "external/recomp-mod-core/include",
    )
]


def defines():
    """Lista de -D do build ARM11, lida de config/defines-arm11.txt."""
    caminho = os.path.join(CONFIG, "defines-arm11.txt")
    if not os.path.exists(caminho):
        return []
    return [l.strip() for l in io.open(caminho, encoding="ascii")
            if l.strip() and not l.strip().startswith("#")]


def bancos_quentes():
    """Nomes das fatias do banco ARM9 que entram no build hot, na ordem do arquivo.

    O padrao e a medicao publicada em docs/MEDICAO-BANCO-QUENTE.md: 16 das 33
    fatias cobrem 90,83% das amostras de despacho do console e somam 31,70 MB
    de texto, contra 56,45 MB do banco inteiro. Quem quiser a propria escolha
    roda o banco-hot-arm9.py com o proprio perfil e reescreve este arquivo.
    """
    caminho = os.path.join(CONFIG, "bancos-quentes.txt")
    nomes = []
    if os.path.exists(caminho):
        for l in io.open(caminho, encoding="utf-8"):
            l = l.strip()
            if l and not l.startswith("#"):
                nomes.append(l)
    return nomes


ROMS = [
    os.path.join(RAIZ, "rom", "Okamiden (USA).nds"),
    os.path.join(RAIZ, "rom", "okamiden.nds"),
]


def rom():
    """Primeira ROM do usuario encontrada, ou None."""
    for c in ROMS:
        if os.path.isfile(c):
            return c
    for d in (os.path.join(RAIZ, "rom"), RAIZ):
        if os.path.isdir(d):
            for nome in sorted(os.listdir(d)):
                if nome.lower().endswith(".nds"):
                    return os.path.join(d, nome)
    return None
