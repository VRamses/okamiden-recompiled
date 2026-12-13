"""compila-bancos-arm11.py: recompila o banco arm9_main inteiro para ARM11 com -Os.

Motivo medido: com -O1 o banco arm9_main vira 88,5 MB de texto e o app, somado
aos 26 MB de bss do runtime e aos ~8 MB que o bus_init aloca no heap, passa dos
124 MB da regiao de aplicativo do 3DS. O boot morre dentro de bus_init por falta
de heap (o Azahar encerra o processo em 2,4 s sem nenhum diagnostico nosso).

-Os existe aqui por tamanho, nao por gosto: o alvo e caber. O numero que
interessa depois (quanto do ARM9 sai do interpretador) nao depende do nivel de
otimizacao, so de o codigo estar registrado.

Uso: python tools/compila-bancos-arm11.py [numero_de_workers]
Saida: build\\bancos-os-arm11\\*.c.o e build\\aot-arm11-9os.json
"""
import io
import json
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths

BANCOS = paths.GENERATED
GEN = paths.GENERATED
RAIZ = paths.NDSRECOMP
CORE = os.path.join(RAIZ, "external", "arm-recomp-core")
BUILD = paths.BUILD
SAIDA = paths.BANCOS
DEVKIT = paths.DEVKIT
GCC = paths.GCC
SIZE = paths.SIZE

OPT = os.environ.get("AOTOPT", "-Os")
DEF = paths.defines()

BASE = [
    "-c", OPT, "-std=gnu11", "-g0",
    "-march=armv6k", "-mtune=mpcore", "-mfloat-abi=hard", "-mfpu=vfp", "-mtp=soft",
    "-D__3DS__", "-DARM11",
    "-I" + os.path.join(DEVKIT, r"libctru\include"),
    "-I" + BANCOS,
    "-I" + GEN,
    "-I" + os.path.join(RAIZ, "recompiler", "armv4t"),
    "-I" + os.path.join(CORE, "common"),
    "-I" + os.path.join(CORE, "profiles", "armv5te_nds"),
    "-I" + os.path.join(CORE, "include"),
    "-I" + os.path.join(RAIZ, "external", "recomp-diagnostics-core", "include"),
    "-I" + os.path.join(RAIZ, "external", "recomp-persistence-core", "include"),
] + DEF


def compila(nome):
    obj = os.path.join(SAIDA, nome + ".o")
    t0 = time.time()
    p = subprocess.run([GCC] + BASE + ["-o", obj, os.path.join(BANCOS, nome)],
                       capture_output=True, text=True, errors="replace")
    dt = time.time() - t0
    erros = [l.strip() for l in (p.stderr or "").splitlines() if "error:" in l][:3]
    text = data = bss = 0
    if p.returncode == 0 and os.path.exists(obj):
        campos = subprocess.run([SIZE, obj], capture_output=True, text=True).stdout.split("\n")
        if len(campos) > 1:
            nums = campos[1].split()
            text, data, bss = int(nums[0]), int(nums[1]), int(nums[2])
    return {"arquivo": nome, "rc": p.returncode, "segundos": round(dt, 1), "text": text,
            "data": data, "bss": bss, "erros": erros}


def main():
    workers = int(sys.argv[1]) if len(sys.argv) > 1 else 4
    os.makedirs(SAIDA, exist_ok=True)
    nomes = sorted(f for f in os.listdir(BANCOS)
                   if f.startswith("arm9_main_") and f.endswith(".c"))
    print("TUs: %d, opt=%s, workers=%d" % (len(nomes), OPT, workers), flush=True)
    t_total = time.time()
    rel = []
    with ThreadPoolExecutor(max_workers=workers) as ex:
        for i, r in enumerate(ex.map(compila, nomes), 1):
            rel.append(r)
            if r["rc"] != 0:
                print("FALHA %-24s %s" % (r["arquivo"], (r["erros"] or ["sem msg"])[0][:160]),
                      flush=True)
            elif i % 8 == 0 or i == len(nomes):
                print("... %d/%d, texto ate aqui %.1f MB, %.0f s"
                      % (i, len(nomes), sum(x["text"] for x in rel) / 1e6,
                         time.time() - t_total), flush=True)
    ok = [r for r in rel if r["rc"] == 0]
    texto = sum(r["text"] for r in ok)
    resumo = {"opt": OPT, "segundos": round(time.time() - t_total, 1), "worker": workers,
              "ok": len(ok), "falhas": len(rel) - len(ok), "text_total": texto,
              "arquivos": rel}
    io.open(os.path.join(BUILD, "aot-arm11-9os.json"), "w", encoding="utf-8").write(
        json.dumps(resumo, ensure_ascii=False, indent=1))
    print("\n== %d/%d ok, texto total %.1f MB em %.1f s =="
          % (len(ok), len(rel), texto / 1e6, time.time() - t_total))


if __name__ == "__main__":
    main()
