# pacote-3ds.py: monta o .3dsx (hbmenu) e o .cia (FBI) a partir do
# okamiden-arm11.elf linkado pelo link-3ds.py.
# Icone 48x48 e gerado aqui mesmo (PIL), sem depender de asset externo.
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths

BUILD = paths.BUILD
DEVKIT = paths.DEVKIT
STRIP = paths.STRIP
SIZE = paths.SIZE
SMDHTOOL = paths.SMDHTOOL
XTOOL = paths.XTOOL
MAKEROM = paths.MAKEROM

# Sufixo opcional (mesmo argumento do link-3ds.py): sem argumento empacota o
# build de console leve, com "cheio" empacota o build de medicao que leva o
# banco arm9_main inteiro.
SUFIXO = "-" + sys.argv[1] if len(sys.argv) > 1 else ""
ELF = os.path.join(BUILD, "okamiden-arm11" + SUFIXO + ".elf")
STRIPPED = os.path.join(BUILD, "okamiden-arm11" + SUFIXO + ".stripped.elf")
ICON = os.path.join(BUILD, "okamiden-icon.png")
SMDH = os.path.join(BUILD, "okamiden-3ds" + SUFIXO + ".smdh")
TDSX = os.path.join(BUILD, "okamiden-3ds" + SUFIXO + ".3dsx")
CIA = os.path.join(BUILD, "okamiden-3ds" + SUFIXO + ".cia")
RSF = os.path.join(BUILD, "okamiden-3ds.rsf")

TITULO = "Okamiden (recompilado)"
AUTOR = "ndsrecomp ARM11"
VERSAO = "port 3DS, build local"

# Teto pratico do carregador de homebrew. O .3dsx nao leva a bss no arquivo, mas
# o loader do Luma mapeia a imagem inteira (texto + dados + bss) de uma vez, em
# 0x10000000, e o codigo do proprio loader mora em 0x14000000. Imagem acima de
# 64 MiB chega em 0x14000000, reescreve o loader e o console aborta com falha de
# busca de instrucao antes de rodar a primeira instrucao do jogo: o arquivo
# parece normal e o tamanho dele nem muda, porque a bss nao e gravada.
LIMITE_LOADER = 0x04000000
BASE_LOADER = 0x14000000


def roda(cmd, rotulo):
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        print("FALHOU %s rc=%d" % (rotulo, p.returncode))
        print((p.stdout or "")[:800])
        print((p.stderr or "")[:800])
        return False
    saida = (p.stdout or "").strip()
    if saida:
        print("%s: %s" % (rotulo, saida.replace("\n", " | ")[:300]))
    return True


def icone():
    from PIL import Image, ImageDraw
    img = Image.new("RGB", (48, 48), (16, 24, 48))
    d = ImageDraw.Draw(img)
    # ceu, sol, colina e uma "tela" de DS: so para o hbmenu nao ficar vazio
    d.rectangle([0, 0, 47, 30], fill=(24, 40, 80))
    d.ellipse([30, 4, 43, 17], fill=(250, 210, 90))
    d.ellipse([-10, 26, 30, 60], fill=(40, 110, 70))
    d.ellipse([18, 30, 60, 62], fill=(30, 90, 60))
    d.rectangle([12, 20, 35, 34], fill=(230, 230, 235), outline=(120, 120, 130))
    d.rectangle([14, 22, 33, 31], fill=(90, 160, 220))
    img.save(ICON)
    print("icone: %s (%d B)" % (ICON, os.path.getsize(ICON)))


def rsf():
    # modelo: um .cia de homebrew que roda em qualquer console (target t),
    # pedindo 124MB porque o port precisa de ~25 MB de bss + cache de ROM.
    texto = """BasicInfo:
  Title                   : "%(titulo)s"
  CompanyCode             : "00"
  ProductCode             : "CTR-P-OKMD"
  ContentType             : Application
  Logo                    : Homebrew

TitleInfo:
  UniqueId                : 0xF0AA2
  Category                : Application

CardInfo:
  MediaSize               : 128MB
  MediaType               : Card1
  CardDevice              : None

Option:
  UseOnSD                 : true
  FreeProductCode         : true
  MediaFootPadding        : false
  EnableCrypt             : false
  EnableCompress          : true

AccessControlInfo:
  FileSystemAccess:
   - DirectSdmc
   - DirectSdmcWrite
  IdealProcessor          : 0
  AffinityMask            : 1
  Priority                : 16
  MaxCpu                  : 0x9E
  DisableDebug            : false
  EnableForceDebug        : false
  CanWriteSharedPage      : false
  CanUsePrivilegedPriority: false
  CanUseNonAlphabetAndNumber: false
  PermitMainFunctionArgument: false
  CanShareDeviceMemory    : false
  RunnableOnSleep         : false
  SpecialMemoryArrange    : false
  CoreVersion             : 2
  DescVersion             : 2
  ReleaseKernelMajor      : "02"
  ReleaseKernelMinor      : "33"
  MemoryType              : Application
  HandleTableSize         : 512
  SystemModeExt           : 124MB
  CpuSpeed                : 804MHz
  EnableL2Cache           : true
  CanAccessCore2          : true
  SystemCallAccess:
    ArbitrateAddress: 34
    Break: 60
    CancelTimer: 28
    ClearEvent: 25
    ClearTimer: 29
    CloseHandle: 35
    ConnectToPort: 45
    ControlMemory: 1
    CreateAddressArbiter: 33
    CreateEvent: 23
    CreateMemoryBlock: 30
    CreateMutex: 19
    CreateSemaphore: 21
    CreateThread: 8
    CreateTimer: 26
    DuplicateHandle: 39
    ExitProcess: 3
    ExitThread: 9
    GetCurrentProcessorNumber: 17
    GetHandleInfo: 41
    GetProcessId: 53
    GetProcessIdOfThread: 54
    GetProcessIdealProcessor: 6
    GetProcessInfo: 43
    GetResourceLimit: 56
    GetResourceLimitCurrentValues: 58
    GetResourceLimitLimitValues: 57
    GetSystemInfo: 42
    GetSystemTick: 40
    GetThreadContext: 59
    GetThreadId: 55
    GetThreadIdealProcessor: 15
    GetThreadInfo: 44
    GetThreadPriority: 11
    MapMemoryBlock: 31
    OutputDebugString: 61
    QueryMemory: 2
    ReleaseMutex: 20
    ReleaseSemaphore: 22
    SendSyncRequest1: 46
    SendSyncRequest2: 47
    SendSyncRequest3: 48
    SendSyncRequest4: 49
    SendSyncRequest: 50
    SetThreadPriority: 12
    SetTimer: 27
    SignalEvent: 24
    SleepThread: 10
    UnmapMemoryBlock: 32
    WaitSynchronization1: 36
    WaitSynchronizationN: 37
  ServiceAccessControl:
   - APT:U
   - cfg:u
   - fs:USER
   - gsp::Gpu
   - hid:USER
   - mcu:u
   - ptm:u
   - ndm:u
   - $hioFIO
   - $hostio0
   - $hostio1

SystemControlInfo:
  SaveDataSize: 128KB
  RemasterVersion: 0
  StackSize: 0x40000
  Dependency:
    ac: 0x0004013000002402L
    am: 0x0004013000001502L
    cfg: 0x0004013000001702L
    codec: 0x0004013000001802L
    gpio: 0x0004013000001b02L
    gsp: 0x0004013000001c02L
    hid: 0x0004013000001d02L
    i2c: 0x0004013000001e02L
    mcu: 0x0004013000001f02L
    ndm: 0x0004013000002b02L
    pdn: 0x0004013000002102L
    ps: 0x0004013000003102L
    ptm: 0x0004013000002202L
    spi: 0x0004013000002302L
""" % {"titulo": TITULO}
    with open(RSF, "w", encoding="utf-8", newline="\n") as f:
        f.write(texto)
    print("rsf: %s" % RSF)


def confere_orcamento():
    """Mede a imagem que o loader vai mapear e recusa empacotar acima do teto.

    O numero que importa nao e o tamanho do .3dsx (que nao carrega a bss): e
    texto + dados + bss, que vira o mapeamento unico em 0x10000000.
    """
    p = subprocess.run([SIZE, STRIPPED], capture_output=True, text=True)
    if p.returncode != 0:
        print("FALHOU size rc=%d" % p.returncode)
        print((p.stdout or "")[:400])
        return False
    linhas = (p.stdout or "").strip().splitlines()
    print("size: %s" % linhas[-1].replace("\t", " "))
    try:
        texto, dados, bss = (int(x) for x in linhas[-1].split()[:3])
    except ValueError:
        print("FALHOU: nao entendi a saida do arm-none-eabi-size")
        return False
    total = texto + dados + bss
    fim = 0x10000000 + total
    print("imagem mapeada pelo loader: %d B de %d B (%.1f%%)" %
          (total, LIMITE_LOADER, 100.0 * total / LIMITE_LOADER))
    print("  texto %d + dados %d + bss %d" % (texto, dados, bss))
    print("  fim do mapeamento 0x%08X, codigo do loader em 0x%08X, folga %d B" %
          (fim, BASE_LOADER, BASE_LOADER - fim))
    if total > LIMITE_LOADER:
        print("FALHOU: a imagem passa do teto do loader. No console o mapeamento")
        print("  invade o codigo do loader e o app aborta na hora de abrir.")
        print("  Corte aneis de diagnostico pelos defines NDS_INSN_TRACE_SIZE,")
        print("  NDS_CARD_TRACE_SIZE e NDS_GX_RUN_TRACE_SIZE, ou use menos")
        print("  fatias de banco ARM9.")
        return False
    return True


def main():
    if not os.path.exists(ELF):
        print("falta o elf:", ELF)
        return 1
    icone()
    if not roda([SMDHTOOL, "--create", TITULO, VERSAO, AUTOR, ICON, SMDH], "smdhtool"):
        return 2
    rsf()
    shutil.copyfile(ELF, STRIPPED)
    if not roda([STRIP, "--strip-unneeded", STRIPPED], "strip"):
        return 3
    if not confere_orcamento():
        return 4
    if not roda([XTOOL, STRIPPED, TDSX, "--smdh=" + SMDH], "3dsxtool"):
        return 5
    ok_cia = roda([MAKEROM, "-f", "cia", "-target", "t", "-elf", STRIPPED,
                   "-rsf", RSF, "-icon", SMDH, "-exefslogo", "-o", CIA], "makerom")
    for p in (TDSX, CIA):
        if os.path.exists(p):
            print("%-24s %10d B" % (os.path.basename(p), os.path.getsize(p)))
    return 0 if ok_cia else 6


if __name__ == "__main__":
    sys.exit(main())
