# link-3ds.py: link do app ARM11 com o main-3ds como entrada.
# Diferenca do link-arm11d.py: aqui nao entra o stub-main; o main vem do
# port3ds/main-3ds.cpp.o. Os membros recompilados (io, direct_boot, sha1,
# runtime_arm) substituem os antigos dentro das .a antes do link.
import glob
import io
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths

RAIZ = paths.NDSRECOMP
BUILD = paths.BUILD
OBJ = paths.OBJ
DEVKIT = paths.DEVKIT
GXX = paths.GXX
AR = paths.AR

LIBNDS = os.path.join(BUILD, "libndscore-arm11.a")
LIBINT = os.path.join(BUILD, "libarmrecomp-arm11.a")
LIBVEND = os.path.join(BUILD, "libvendor-arm11.a")
LIBPORT = os.path.join(BUILD, "libport3ds-arm11.a")

# Sufixo opcional no nome dos artefatos, para conviver com mais de um build: o
# build de console leve (sem argumento, so o banco ARM7) e o build de medicao
# com o banco ARM9 inteiro ("cheio").
SUFIXO = "-" + sys.argv[1] if len(sys.argv) > 1 else ""
ELF = os.path.join(BUILD, "okamiden-arm11" + SUFIXO + ".elf")

MAIN = os.path.join(OBJ, "main-3ds.cpp.o")

# Codigo AOT gerado da ROM, compilado para ARM11. arm7_main_arm11.o e o banco
# ARM7 inteiro (4 shards + tabela de despacho, 6866 funcoes, 5,06 MB de texto)
# ja reduzido a um objeto por ld -r; port_title_banks.cpp.o e quem registra as
# tabelas no runtime, senao todo dispatch continua ausencia e o jogo roda 100%
# no interpretador.
AOT = [
    os.path.join(BUILD, "arm11-aot", "arm7_main_arm11.o"),
    os.path.join(OBJ, "port_title_banks.cpp.o"),
]

# Banco arm9_main (33 objetos: 32 fatias e a tabela de despacho). Vai objeto por
# objeto, sem ld -r: com a secao somando 88 MB, as chamadas de uma fatia para o
# runtime ficam fora do alcance de +-32 MB do BL e o ld precisa inserir stubs
# entre secoes de entrada (--stub-group-size), coisa que a secao unica do ld -r
# impede.
# O sufixo "os" troca a pasta: os mesmos 33 objetos, recompilados com -Os, para
# o banco caber na regiao de aplicativo do 3DS (o build -O1 morre no bus_init por
# falta de heap).
PASTA_ARM9 = "bancos-os-arm11" if "os" in SUFIXO else "bancos-todos-arm11"
AOT_ARM9 = sorted(glob.glob(os.path.join(BUILD, PASTA_ARM9, "arm9_main_*.c.o")))

# Build "hot": banco ARM9 parcial, montado por banco-hot-arm9.py. Em vez das 33
# fatias entram so as que o perfil do console mostrou quentes, mais o objeto que
# define a tabela filtrada (port_dispatch_arm9_hot.cpp.o, gerado pelo mesmo
# script). E o unico jeito de o banco ARM9 caber no orcamento de memoria do
# aparelho: 6,01 MB de texto em vez de 61,6 MB.
# A escolha das fatias e dado de configuracao, nao codigo: vem de
# config/bancos-quentes.txt, que explica de onde saiu a lista.
HOT_FATIAS = paths.bancos_quentes()
AOT_ARM9_HOT = [os.path.join(BUILD, "arm11-obj", "port_dispatch_arm9_hot.cpp.o")]
AOT_ARM9_HOT += [os.path.join(BUILD, "bancos-os-arm11", f + ".c.o")
                 for f in HOT_FATIAS]


# membros que mudaram depois da montagem das .a
REFRESH = [
    (LIBNDS, ["io.cpp.o", "direct_boot.cpp.o", "runtime_arm.cpp.o", "spu.cpp.o",
              "headroom.cpp.o", "battery_save.cpp.o", "gpu3d.cpp.o"]),
    (LIBPORT, ["port_sha1.cpp.o", "port_platform_3ds_stubs.cpp.o"]),
]


def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True)


def refresh():
    for lib, membros in REFRESH:
        for membro in membros:
            caminho = os.path.join(OBJ, membro)
            if not os.path.exists(caminho):
                print("faltando objeto:", caminho)
                return False
        p = run([AR, "r", lib] + [os.path.join(OBJ, m) for m in membros])
        if p.returncode != 0:
            print("ar falhou em", lib, p.stderr[:400])
            return False
        run([AR, "s", lib])
    return True


def main():
    if not refresh():
        return 1
    if not os.path.exists(MAIN):
        print("falta o main-3ds.cpp.o")
        return 1

    cometido = list(AOT)
    if "hot" in SUFIXO:
        faltando = [c for c in AOT_ARM9_HOT if not os.path.exists(c)]
        if faltando:
            print("faltam objetos do banco ARM9 quente:", faltando)
            return 1
        cometido = AOT_ARM9_HOT + cometido
        print("banco arm9_main parcial: %d objetos" % len(AOT_ARM9_HOT))
    elif "cheio" in SUFIXO or "os" in SUFIXO:
        if not AOT_ARM9:
            print("faltam os objetos do banco arm9_main em " + PASTA_ARM9)
            return 1
        cometido = AOT_ARM9 + cometido
        print("banco arm9_main: %d objetos" % len(AOT_ARM9))

    cmd = [GXX, "-march=armv6k", "-mtune=mpcore", "-mfloat-abi=hard", "-mfpu=vfp",
           "-mtp=soft",
           "-specs=" + os.path.join(DEVKIT, r"devkitARM\arm-none-eabi\lib\3dsx.specs"),
           "-Wl,--stub-group-size=4000000",
           "-o", ELF, MAIN] + cometido + [
           "-Wl,--whole-archive", LIBNDS, LIBINT, LIBVEND, "-Wl,--no-whole-archive",
           LIBPORT,
           "-L" + os.path.join(DEVKIT, r"libctru\lib"), "-lctru", "-lm"]
    p = run(cmd)
    indef = sorted(set(re.findall(r"undefined reference to [`']([^']+)'", p.stderr or "")))
    outros = [l for l in (p.stderr or "").splitlines()
              if "error" in l.lower() and "undefined reference" not in l]
    print("link rc=%d, indefinidos=%d, outros erros=%d"
          % (p.returncode, len(indef), len(outros)))
    for s in indef[:30]:
        print("  indefinido:", s)
    for l in outros[:12]:
        print("  ", l.strip()[:240])
    if p.returncode == 0:
        size = os.path.join(DEVKIT, r"devkitARM\bin\arm-none-eabi-size.exe")
        q = run([size, ELF])
        print(q.stdout)
    with io.open(os.path.join(BUILD, "okamiden-arm11-link" + SUFIXO + ".json"), "w",
                 encoding="utf-8") as f:
        json.dump({"rc": p.returncode, "indefinidos": indef, "outros": outros[:40]},
                  f, ensure_ascii=False, indent=1)
    return 0 if p.returncode == 0 else 2


if __name__ == "__main__":
    sys.exit(main())
