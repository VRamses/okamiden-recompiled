# monta-libs-arm11.py: gera codigo de verdade (nao so sintaxe) para ARM11.
# Compila para .o cada arquivo do nucleo que passou no inventario e arquiva
# tudo em libndscore.a. O que falhar aqui e problema de geracao de codigo
# (VFP, 64 bits, alinhamento), nao de cabecalho.
import io
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths

RAIZ = paths.NDSRECOMP
SRC = os.path.join(RAIZ, "runner", "src")
BUILD = paths.BUILD
SAIDA = paths.OBJ
GXX = paths.GXX
AR = paths.AR
LIBCTRU = paths.LIBCTRU

INC = ["-I" + m for m in paths.INCLUDES]
DEF = paths.defines()

FLAGS = [
    "-std=gnu++20", "-c", "-O2",
    "-march=armv6k", "-mtune=mpcore", "-mfloat-abi=hard", "-mfpu=vfp", "-mtp=soft",
    # O codigo usa try/catch e dynamic_cast: desligar excecao/RTTI quebra
    # 10 arquivos. devkitARM ja vem com ambos ligados.
    "-D__3DS__", "-DARM11",
    "-I" + LIBCTRU,
] + DEF + INC

EXCLUIDOS = {
    "frontend.cpp", "ComputeHost.cpp", "CpuSurvivorHost.cpp",
    "D3D11InteropTarget.cpp", "arm9_native.cpp", "main.cpp",
    "frontend_config.cpp", "mod_runtime.cpp", "host_info.cpp",
    "live_overlay_platform.cpp", "wifi_net.cpp",
}


def compilar(caminho):
    nome = os.path.basename(caminho)
    obj = os.path.join(SAIDA, nome + ".o")
    p = subprocess.run([GXX] + FLAGS + ["-o", obj, caminho],
                       capture_output=True, text=True, timeout=1800)
    erros = [l.strip() for l in (p.stderr or "").splitlines() if re.search(r"error:", l)]
    tamanho = os.path.getsize(obj) if (p.returncode == 0 and os.path.exists(obj)) else 0
    return {"arquivo": nome, "ok": p.returncode == 0, "bytes": tamanho,
            "primeiro": erros[0][:260] if erros else ""}


def main():
    os.makedirs(SAIDA, exist_ok=True)
    for velho in os.listdir(SAIDA):
        if velho.endswith(".o"):
            os.remove(os.path.join(SAIDA, velho))
    alvos = sorted(os.path.join(SRC, f) for f in os.listdir(SRC)
                   if f.endswith(".cpp") and f not in EXCLUIDOS)
    print("compilando %d arquivos para ARM11 (objeto real, -O2)" % len(alvos))
    with ThreadPoolExecutor(max_workers=6) as ex:
        res = list(ex.map(compilar, alvos))

    ok = [r for r in res if r["ok"]]
    ruins = [r for r in res if not r["ok"]]
    total = sum(r["bytes"] for r in ok)
    print("objetos: %d ok, %d com erro; tamanho total %.1f MB"
          % (len(ok), len(ruins), total / 1048576.0))

    if ok:
        objs = [os.path.join(SAIDA, r["arquivo"] + ".o") for r in ok]
        ar = os.path.join(BUILD, "libndscore-arm11.a")
        if os.path.exists(ar):
            os.remove(ar)
        p = subprocess.run([AR, "rcs", ar] + objs, capture_output=True, text=True)
        print("arquivo estatico:", ar, os.path.getsize(ar) if os.path.exists(ar) else "FALHOU",
              "rc=%d" % p.returncode)
        if p.returncode != 0:
            print(p.stderr[:400])

    for r in sorted(ruins, key=lambda x: x["arquivo"]):
        print("  ERRO %-26s %s" % (r["arquivo"], r["primeiro"][:170]))

    with io.open(os.path.join(BUILD, "arm11-objetos.json"), "w", encoding="utf-8") as f:
        json.dump({"ok": len(ok), "erros": len(ruins), "bytes": total, "resultados": res},
                  f, ensure_ascii=False, indent=1)


if __name__ == "__main__":
    main()
