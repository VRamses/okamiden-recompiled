# banco-hot-arm9.py: monta o banco ARM9 minimo que cabe no 3DS.
#
# O banco arm9_main inteiro (33 fatias, 61,6 MB de texto) nao cabe na regiao de
# aplicativo do aparelho: medido, a imagem de 116,1 MiB nao deixa heap para o
# bus_init. A saida barata e nao linkar o banco inteiro: o perfil amostrado do
# console diz onde as entradas de despacho se concentram, e cada fatia tem um
# custo em texto que o proprio objeto ja carrega (nm).
#
# Este script faz tres coisas, sem compilar nada:
#   1. le o perfil (pc-quente-aot.csv) e a tabela de despacho gerada, e atribui
#      cada amostra a funcao que a contem;
#   2. ranqueia as 33 fatias por amostras e escolhe o menor conjunto que passa
#      da cobertura pedida;
#   3. emite port3ds/port_dispatch_arm9_hot.cpp, que define g_dispatch_arm9_main
#      e g_dispatch_arm9_main_len para as fatias escolhidas, com validation
#      nula (banco de ROM imutavel, ver dispatch_lookup.h).
#
# Uso: python banco-hot-arm9.py [cobertura_pct]   (padrao 90)
import bisect
import glob
import io
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths

RAIZ = paths.RAIZ
BUILD = paths.BUILD
RECOMP = paths.GENERATED
OBJETOS = paths.BANCOS
PERFIL = os.environ.get("BANCO_PERFIL") or os.path.join(BUILD, "perfil", "pc-quente-aot.csv")
SAIDA_CPP = os.environ.get("BANCO_SAIDA") or os.path.join(paths.PORT, "port_dispatch_arm9_hot.cpp")
SAIDA_JSON = os.path.join(BUILD, "banco-hot-arm9.json")
NM = paths.NM

LINHA = re.compile(r"\{\s*(0x[0-9A-Fa-f]+)u?,\s*(\d+)u,\s*([A-Za-z0-9_]+),\s*&")
FUNCAO = re.compile(r"^arm9_main_[a-z]+_([0-9A-Fa-f]{8})(?:_chunk_\d+)?$")


def le_tabela():
    texto = io.open(os.path.join(RECOMP, "arm9_main_dispatch.c"),
                    encoding="utf-8", errors="replace").read()
    linhas = []
    for m in LINHA.finditer(texto):
        linhas.append((int(m.group(1), 16), int(m.group(2)), m.group(3)))
    vistos = set()
    unicas = []
    for addr, thumb, fn in linhas:
        chave = (addr, thumb, fn)
        if chave in vistos:
            continue
        vistos.add(chave)
        unicas.append((addr, thumb, fn))
    unicas.sort(key=lambda t: (t[0], t[1]))
    return unicas


def le_objetos():
    # nome_da_funcao -> (bytes, fatia)
    dono = {}
    tamanho_por_fatia = {}
    for caminho in sorted(glob.glob(os.path.join(OBJETOS, "arm9_main_??.c.o"))):
        fatia = os.path.basename(caminho).replace(".c.o", "")
        p = subprocess.run([NM, "--print-size", "--radix=d", caminho],
                           capture_output=True, text=True)
        if p.returncode != 0:
            raise SystemExit("nm falhou em %s: %s" % (fatia, p.stderr[:200]))
        total = 0
        for linha in p.stdout.splitlines():
            campos = linha.split()
            if len(campos) < 4:
                continue
            tipo, nome = campos[2], campos[3]
            if tipo.lower() != "t" or not FUNCAO.match(nome):
                continue
            tamanho = int(campos[1])
            total += tamanho
            # uma funcao grande vira varios _chunk_N: o custo e a soma
            base = nome.split("_chunk_")[0]
            dono.setdefault(base, [0, fatia])
            dono[base][0] += tamanho
        tamanho_por_fatia[fatia] = total
    return dono, tamanho_por_fatia


def le_perfil():
    hits = {}
    total = 0
    with io.open(PERFIL, encoding="ascii") as f:
        f.readline()
        for linha in f:
            partes = linha.strip().split(",")
            if len(partes) != 3 or partes[0] != "9":
                continue
            pc = int(partes[1], 16)
            n = int(partes[2])
            hits[pc] = hits.get(pc, 0) + n
            total += n
    return hits, total


def main():
    alvo = float(sys.argv[1]) if len(sys.argv) > 1 else 90.0
    linhas = le_tabela()
    dono, tamanho_por_fatia = le_objetos()
    hits, total_hits = le_perfil()

    enderecos = [t[0] for t in linhas]
    hits_por_funcao = {}
    hits_por_fatia = {}
    sem_funcao = 0
    for pc, n in hits.items():
        i = bisect.bisect_right(enderecos, pc) - 1
        if i < 0:
            sem_funcao += n
            continue
        fn = linhas[i][2]
        hits_por_funcao[fn] = hits_por_funcao.get(fn, 0) + n
        if fn in dono:
            fatia = dono[fn][1]
            hits_por_fatia[fatia] = hits_por_fatia.get(fatia, 0) + n
        else:
            sem_funcao += n

    ranking = sorted(hits_por_fatia.items(), key=lambda t: -t[1])
    escolhidas = []
    acumulado = 0
    for fatia, n in ranking:
        escolhidas.append(fatia)
        acumulado += n
        if 100.0 * acumulado / total_hits >= alvo:
            break

    # Quem manda no link e config/bancos-quentes.txt, entao a lista tambem
    # manda aqui: tabela com fatia a mais do que o link leva nao fecha o
    # .elf (referencia indefinida), e fatia a menos perde cobertura. Sem o
    # arquivo, vale o alvo de cobertura acima.
    lista = paths.bancos_quentes()
    if lista:
        desconhecidas = [f for f in lista if f not in tamanho_por_fatia]
        if desconhecidas:
            raise SystemExit("fatia da lista sem objeto: " + ", ".join(desconhecidas))
        escolhidas = list(lista)
        acumulado = sum(hits_por_fatia.get(f, 0) for f in escolhidas)
        print("lista fixa de config/bancos-quentes.txt: %d fatias" % len(escolhidas))

    # Fatias que TEM de entrar de qualquer jeito (BANCO_SEMPRE=arm9_main_xx,...).
    # O perfil so ve o que passou pelo interpretador: funcao que ja estava em AOT no
    # build que gerou o perfil nao aparece, e o ranking a trata como fria. Forcar a
    # lista evita trocar cobertura ja conquistada por cobertura nova.
    forcadas = [f.strip() for f in os.environ.get("BANCO_SEMPRE", "").split(",") if f.strip()]
    incluidas = []
    for fatia in forcadas:
        if fatia not in tamanho_por_fatia:
            raise SystemExit("fatia forcada inexistente: " + fatia)
        if fatia not in escolhidas:
            escolhidas.append(fatia)
            incluidas.append(fatia)
    if incluidas:
        # regrava o acumulado para o resumo sair coerente
        acumulado = sum(hits_por_fatia.get(f, 0) for f in escolhidas)
        print("forcadas incluídas: " + ", ".join(incluidas))

    funcoes = sorted({fn for fn, (b, f) in dono.items() if f in escolhidas})
    linhas_escolhidas = [t for t in linhas if t[2] in set(funcoes)]
    texto = sum(dono[fn][0] for fn in funcoes)
    coberto = sum(hits_por_funcao.get(fn, 0) for fn in funcoes)

    resumo = {
        "fatias_escolhidas": escolhidas,
        "fatias_total": len(tamanho_por_fatia),
        "funcoes": len(funcoes),
        "linhas_de_tabela": len(linhas_escolhidas),
        "texto_bytes": texto,
        "texto_mb": round(texto / (1024.0 * 1024.0), 2),
        "amostras_arm9": total_hits,
        "amostras_cobertas": coberto,
        "cobertura_pct": round(100.0 * coberto / total_hits, 2),
        "amostras_sem_funcao": sem_funcao,
        "ranking": [{"fatia": f, "hits": n, "texto_b": tamanho_por_fatia.get(f, 0)}
                    for f, n in ranking[:12]],
    }
    with io.open(SAIDA_JSON, "w", encoding="utf-8") as f:
        json.dump(resumo, f, indent=1, ensure_ascii=False)

    # ---- emite o cpp
    out = []
    out.append("// port_dispatch_arm9_hot.cpp: GERADO por banco-hot-arm9.py, nao editar.")
    out.append("//")
    out.append("// Banco ARM9 parcial: so as fatias que o perfil do console mostrou")
    out.append("// quentes. Define g_dispatch_arm9_main e g_dispatch_arm9_main_len com a")
    out.append("// mesma ABI da tabela que o recompilador emite, para port_title_banks.cpp")
    out.append("// registrar sem mudanca. validation nula porque a ROM e imutavel: a linha")
    out.append("// vale sempre (ver o contrato de selecao em dispatch_lookup.h).")
    out.append("#include \"state.h\"")
    out.append("")
    out.append("// funcoes: %d, linhas de tabela: %d, texto: %.2f MB, cobertura das amostras de ARM9: %.2f%%"
               % (len(funcoes), len(linhas_escolhidas), texto / (1024.0 * 1024.0),
                  100.0 * coberto / total_hits))
    out.append("// fatias: " + ", ".join(escolhidas))
    out.append("")
    for fn in funcoes:
        out.append('extern "C" void %s(void);' % fn)
    out.append("")
    out.append('extern "C" const NdsDispatchEntry g_dispatch_arm9_main[] = {')
    for addr, thumb, fn in linhas_escolhidas:
        out.append("    {0x%08Xu, %du, %s, nullptr}," % (addr, thumb, fn))
    out.append("};")
    out.append("")
    out.append('extern "C" const unsigned g_dispatch_arm9_main_len = %du;'
               % len(linhas_escolhidas))
    io.open(SAIDA_CPP, "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")

    print("alvo %.0f%%, fatias escolhidas: %s" % (alvo, ", ".join(escolhidas)))
    print("funcoes %d, linhas %d, texto %.2f MB, cobertura %.2f%% de %d amostras"
          % (len(funcoes), len(linhas_escolhidas), texto / (1024.0 * 1024.0),
             100.0 * coberto / total_hits, total_hits))
    print("amostras fora de qualquer fatia: %d" % sem_funcao)
    print("")
    print("ranking das fatias (hits, texto KB, ganho acumulado):")
    acum = 0
    for fatia, n in ranking[:12]:
        acum += n
        print("  %-14s %8d hits  %8.1f KB  acumulado %5.1f%%"
              % (fatia, n, tamanho_por_fatia.get(fatia, 0) / 1024.0,
                 100.0 * acum / total_hits))
    print("")
    print("cpp: " + SAIDA_CPP)


if __name__ == "__main__":
    main()
