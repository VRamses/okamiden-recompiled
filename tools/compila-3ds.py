# compila-3ds.py: compila UM arquivo do alvo ARM11 com as mesmas flags do link.
# Uso: python compila-3ds.py <fonte-relativa-ou-absoluta> [nome-do-obj]
import io
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths

RAIZ = paths.NDSRECOMP
CORE = os.path.join(RAIZ, "external", "arm-recomp-core")
PORT = paths.PORT
BUILD = paths.BUILD
OBJ = paths.OBJ
DEVKIT = paths.DEVKIT
GXX = paths.GXX

# Caminhos de include e defines vem de paths.py e config/, nao de arquivo
# gerado no build: assim o mesmo script serve em outra maquina.
INC = ["-I" + m for m in paths.INCLUDES]
DEF = paths.defines()

FLAGS = [
    "-std=gnu++20", os.environ.get("CXXOPT", "-O2"),
    "-march=armv6k", "-mtune=mpcore", "-mfloat-abi=hard", "-mfpu=vfp", "-mtp=soft",
    "-D__3DS__", "-DARM11",
    "-I" + os.path.join(DEVKIT, r"libctru\include"),
    "-I" + os.path.join(CORE, "common"),
    "-I" + os.path.join(CORE, "profiles", "armv5te_nds"),
    "-I" + os.path.join(CORE, "include"),
    "-I" + os.path.join(RAIZ, "external", "recomp-diagnostics-core", "include"),
    "-I" + os.path.join(RAIZ, "external", "recomp-persistence-core", "include"),
    "-I" + os.path.join(RAIZ, "recompiler", "support"),
] + DEF + INC


def main():
    fonte = sys.argv[1]
    if not os.path.isabs(fonte):
        fonte = os.path.join(PORT, fonte)
    nome = sys.argv[2] if len(sys.argv) > 2 else os.path.basename(fonte) + ".o"
    if not nome.endswith(".o"):
        nome += ".o"
    os.makedirs(OBJ, exist_ok=True)
    obj = os.path.join(OBJ, nome)
    cmd = [GXX] + FLAGS + ["-c", "-o", obj, fonte]
    p = subprocess.run(cmd, capture_output=True, text=True)
    linhas = (p.stderr or "").splitlines()
    erros = [l for l in linhas if "error:" in l or "warning:" in l]
    print("rc=%d  obj=%s" % (p.returncode, obj))
    vistos = set()
    mostrados = 0
    for l in erros:
        chave = re.sub(r"^.*?:(\d+):", "", l)
        if chave in vistos:
            continue
        vistos.add(chave)
        print("  " + l.strip()[:260])
        mostrados += 1
        if mostrados >= 40:
            print("  ... (%d linhas de diagnostico no total)" % len(erros))
            break
    if p.returncode == 0 and os.path.exists(obj):
        print("tamanho do .o: %d B" % os.path.getsize(obj))


if __name__ == "__main__":
    main()
