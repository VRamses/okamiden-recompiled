// main-3ds.cpp — ponto de entrada do Okamiden recompilado no 3DS (libctru).
//
// Este arquivo substitui o main.cpp do runner no alvo console. Ele NAO tem
// frontend SDL, NAO tem servidor de depuracao TCP e NAO le BIOS nem firmware
// do disco: usa o FreeBIOS embutido e o firmware gerado em memoria, que e o
// mesmo caminho "sem dump" ja provado no PC (NDS_RETAIL_BIOS_BANKS=OFF).
//
// Duas diferencas de desenho em relacao ao PC:
//   1. a ROM de 128 MiB nao cabe na RAM do console, entao ela e lida por
//      pagina direto do cartao SD (nds_io_cartridge_rom_map_file);
//   2. o conjunto inteiro de bancos AOT nao cabe na RAM do console (476 MB de
//      texto projetado contra 124 MB de teto do aplicativo), mas o banco ARM7
//      cabe: 5,06 MB de texto. Ele e registrado por port_title_banks.cpp, e o
//      log por CPU registra a divisao real (tier3_stats contra g_insn_count),
//      que e o numero que o relatorio final precisa. O que nao estiver no
//      interpretador e codigo AOT gerado da ROM rodando nativo no ARM11.
//
// Saida: tudo vai para o console do teclado de baixo e para
// sdmc:/okamiden/*.txt, para poder ser lido por FTP sem depender da tela.

#include <3ds.h>
#include <3ds/archive.h>
#include <3ds/services/fs.h>
#include <sys/stat.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <cstring>
#include <string>
#include <vector>

#include "state.h"
#include "io.h"
#include "scheduler.h"
#include "direct_boot.h"
#include "runtime_arm.h"
#include "generated_firmware.h"
#include "freebios_images.h"
#include "live_overlay.h"
#include "net/net_ring.h"
#include "gpu2d.h"
#include "gpu3d.h"
#include "cartridge_config.h"
#include "dispatch_stats.h"
#include "tier3.h"
#include "firmware_user_settings.h"
#include "profile_report.h"
#include "sha1.h"

namespace {

constexpr const char* kOutDir = "sdmc:/okamiden";
constexpr const char* kLogPath = "sdmc:/okamiden/saida.txt";
constexpr const char* kMissLogPath = "sdmc:/okamiden/dispatch_misses.log";
constexpr const char* kSavePath = "sdmc:/okamiden/okamiden.sav";
constexpr const char* kSaveDump = "sdmc:/okamiden/save.bin";
constexpr const char* kResumoPath = "sdmc:/okamiden/resumo.json";
// Quantos quadros rodar. Padrao 1800; se existir quadros.txt no SD, vale o
// numero de dentro dele (1..6000), para encurtar uma execucao de teste.
constexpr const char* kFramesPath = "sdmc:/okamiden/quadros.txt";
constexpr uint64_t kFramesDefault = 1800;
// Teto de tempo de parede da sessao, em minutos. Padrao 360 (6 h); se existir
// limite-min.txt no SD, vale o numero de dentro dele (1..1440). O teto antigo
// de 60 min cortava a sessao antes de o jogo chegar num ponto de salvamento: a
// 5 fps, 60 min de relogio sao apenas 5 min de tempo de jogo.
constexpr const char* kLimitePath = "sdmc:/okamiden/limite-min.txt";
constexpr uint64_t kLimiteDefaultMin = 360;

// Entrada do jogo. Dois caminhos: os botoes do proprio 3DS (para jogar no
// aparelho) e um roteiro em arquivo (para automatizar uma sessao sem ninguem
// apertando nada). O teclado do DS e ativo em nivel baixo: 0x0FFF quer dizer
// "nada apertado" e cada bit zerado e uma tecla pressionada, na ordem
// 0x0001=A 0x0002=B 0x0004=SELECT 0x0008=START 0x0010=direita 0x0020=esquerda
// 0x0040=cima 0x0080=baixo 0x0100=R 0x0200=L 0x0400=X 0x0800=Y.
constexpr const char* kTeclasPath = "sdmc:/okamiden/teclas.txt";
constexpr uint32_t kSemTecla = 0x0FFFu;

struct TeclaRoteiro {
    uint64_t quadro;
    uint32_t apertada;  // bits 1 = tecla apertada (o inverso da mascara do DS)
};
constexpr int kRoteiroMax = 256;
TeclaRoteiro g_roteiro[kRoteiroMax];
int g_roteiro_n = 0;
int g_roteiro_i = 0;
uint32_t g_roteiro_atual = 0;

// 3DS: 400x240 no superior, 240x320 no inferior.
constexpr int kTopW = 400;
constexpr int kTopH = 240;
constexpr int kBottomW = 320;
constexpr int kRowStride = 240;  // framebuffer do 3DS e transposto

std::FILE* g_log = nullptr;
// Depois que o jogo desenha a primeira tela de baixo, o console de texto para
// de escrever nela, senao as linhas de log apagariam o jogo.
bool g_sem_console = false;
// Arquivo separado do log para anotar um passo por vez da saida do app. Existe
// porque o app morreu ao apertar START em 12/12 e o log nao diz onde: este
// arquivo e aberto e fechado a cada passo, entao sobrevive ao que derrubar o
// resto e o ultimo passo escrito aponta onde parou.
constexpr const char* kPassosPath = "sdmc:/okamiden/saida-passos.txt";

void log_line(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (!g_sem_console) std::printf("%s\n", buf);
    if (g_log) {
        std::fprintf(g_log, "%s\n", buf);
        std::fflush(g_log);
    }
}

// Anota um passo da saida. Chamado antes e depois de cada passo que pode
// derrubar o processo. Nao usa o log de proposito: o log e fechado no meio da
// saida e o desmonte do SD pode invalidar o arquivo antes do fim.
void marca_passo(const char* passo) {
    std::FILE* out = std::fopen(kPassosPath, "a");
    if (!out) return;
    std::fprintf(out, "%s\n", passo);
    std::fflush(out);
    std::fclose(out);
}

// Sondas de memoria do port. Ficam desligadas no build normal: elas alocam
// dezenas de MB para descobrir o teto e isso muda o estado do heap antes do
// boot. Ligar com -DPORTA_SONDAS=1 quando for medir orcamento de memoria.
#ifndef PORTA_SONDAS
#define PORTA_SONDAS 0
#endif

// Perfil do motor (scheduler + rasterizacao do 2D). Desligado no build normal:
// medir cada rodada custa ~66 s em 240 quadros, ou seja, mais que o proprio
// trabalho medido. Ligar com -DPORTA_PERFIL=1 quando for atribuir o tempo.
#ifndef PORTA_PERFIL
#define PORTA_PERFIL 0
#endif

// Le o roteiro de teclas do cartao SD: cada linha e "quadro mascara", em que a
// mascara traz os bits das teclas APERTADAS a partir daquele quadro (o inverso
// da mascara do DS). Linhas com # sao comentario. Exemplo que martela A a cada
// 30 quadros: "0 0", "60 1", "63 0", "90 1", "93 0".
void carrega_roteiro() {
    std::FILE* f = std::fopen(kTeclasPath, "r");
    if (!f) {
        log_line("[teclas] sem roteiro em %s: valem so os botoes do 3DS",
                 kTeclasPath);
        return;
    }
    char linha[128];
    while (g_roteiro_n < kRoteiroMax && std::fgets(linha, sizeof(linha), f)) {
        const char* p = linha;
        while (*p == ' ' || *p == '\t') ++p;
        if (*p == '#' || *p == '\n' || *p == '\r' || *p == 0) continue;
        unsigned long long quadro = 0;
        unsigned mascara = 0;
        if (std::sscanf(p, "%llu %x", &quadro, &mascara) != 2) continue;
        g_roteiro[g_roteiro_n].quadro = quadro;
        g_roteiro[g_roteiro_n].apertada = static_cast<uint32_t>(mascara) & kSemTecla;
        ++g_roteiro_n;
    }
    std::fclose(f);
    // Ordena por quadro: o roteiro e consumido em ordem crescente, e quem
    // escreve o arquivo nao precisa se preocupar com isso.
    for (int i = 1; i < g_roteiro_n; ++i) {
        const TeclaRoteiro atual = g_roteiro[i];
        int j = i - 1;
        while (j >= 0 && g_roteiro[j].quadro > atual.quadro) {
            g_roteiro[j + 1] = g_roteiro[j];
            --j;
        }
        g_roteiro[j + 1] = atual;
    }
    log_line("[teclas] roteiro com %d linha(s) de %s", g_roteiro_n, kTeclasPath);
    for (int i = 0; i < g_roteiro_n && i < 16; ++i) {
        log_line("[teclas] quadro>=%llu apertadas=%03X",
                 (unsigned long long)g_roteiro[i].quadro,
                 (unsigned)g_roteiro[i].apertada);
    }
}

// Aplica no jogo a entrada deste quadro: o roteiro somado aos botoes que
// estiverem fisicamente apertados no 3DS, mais o toque escalado para a tela de
// baixo. Sem isso o jogo fica parado na tela de titulo para sempre, porque
// ninguem nunca aperta nada.
void aplica_teclas(uint64_t quadro) {
    while (g_roteiro_i < g_roteiro_n &&
           quadro >= g_roteiro[g_roteiro_i].quadro) {
        g_roteiro_atual = g_roteiro[g_roteiro_i].apertada;
        ++g_roteiro_i;
    }
    uint32_t apertada = g_roteiro_atual;
    const u32 seguradas = hidKeysHeld();
    if (seguradas & KEY_A) apertada |= 0x0001u;
    if (seguradas & KEY_B) apertada |= 0x0002u;
    if (seguradas & KEY_SELECT) apertada |= 0x0004u;
    if (seguradas & KEY_START) apertada |= 0x0008u;
    if (seguradas & KEY_DRIGHT) apertada |= 0x0010u;
    if (seguradas & KEY_DLEFT) apertada |= 0x0020u;
    if (seguradas & KEY_DUP) apertada |= 0x0040u;
    if (seguradas & KEY_DDOWN) apertada |= 0x0080u;
    if (seguradas & KEY_R) apertada |= 0x0100u;
    if (seguradas & KEY_L) apertada |= 0x0200u;
    if (seguradas & KEY_X) apertada |= 0x0400u;
    if (seguradas & KEY_Y) apertada |= 0x0800u;
    nds_set_key_mask(kSemTecla & ~apertada);

    // O toque do DS vai de 0 a 255 em x e 0 a 191 em y; a tela de baixo do 3DS
    // tem 320x240. Sem a escala, encostar no canto do 3DS nao chega no canto do
    // DS e o jogo ignora o toque.
    if (seguradas & KEY_TOUCH) {
        touchPosition toque;
        hidTouchRead(&toque);
        const uint16_t x =
            static_cast<uint16_t>((static_cast<unsigned>(toque.px) * 256u) / 320u);
        const uint16_t y =
            static_cast<uint16_t>((static_cast<unsigned>(toque.py) * 192u) / 240u);
        nds_set_touch(x, y, true);
    } else {
        nds_set_touch(0, 0, false);
    }
}

#if PORTA_SONDAS
// Sonda de heap: osGetMemRegionFree() nao serve de teto (devolve 0 no console e
// lixo no emulador), entao o tamanho real que sobra depois do binario e medido
// alocando de verdade e tocando cada pagina. E isso que decide se um banco AOT
// cabe: o bus_init sozinho pede ~8,7 MB em vetores.
unsigned mede_heap(const char* tag) {
    static const unsigned kSondasKb[] = {1024u, 2048u, 4096u, 8192u, 16384u};
    unsigned maior = 0;
    const unsigned break_antes = (unsigned)(uintptr_t)sbrk(0);
    for (unsigned kb : kSondasKb) {
        const size_t bytes = static_cast<size_t>(kb) * 1024u;
        void* p = std::malloc(bytes);
        if (!p) break;
        std::memset(p, 0, bytes);
        std::free(p);
        maior = kb;
    }
    log_line("[heap] %s: maior bloco unico alocavel = %u KB (break %08X -> %08X)",
             tag, maior, break_antes, (unsigned)(uintptr_t)sbrk(0));
    return maior;
}

// Teste de alocacao em tres camadas: malloc puro, operator new e vector::assign.
// Se malloc passa e o vector estoura, o problema e o libstdc++ (ou o alinhamento
// que ele pede), nao a memoria livre.
void testa_alocacao(const char* tag) {
    const size_t kBytes = 4u * 1024u * 1024u;
    void* m = std::malloc(kBytes);
    log_line("[aloca] %s malloc 4MB: %s (break %08X)", tag, m ? "ok" : "FALHOU",
             (unsigned)(uintptr_t)sbrk(0));
    std::free(m);
    try {
        void* n = ::operator new(kBytes);
        log_line("[aloca] %s operator new 4MB: ok", tag);
        ::operator delete(n);
    } catch (const std::exception& e) {
        log_line("[aloca] %s operator new 4MB: FALHOU %s", tag, e.what());
    }
    try {
        std::vector<uint8_t> v;
        v.assign(kBytes, 0);
        log_line("[aloca] %s vector assign 4MB: ok", tag);
    } catch (const std::exception& e) {
        log_line("[aloca] %s vector assign 4MB: FALHOU %s", tag, e.what());
    }
}

// Teto real do heap: aloca blocos de 256 KB ate o malloc recusar, guardando os
// ponteiros num array estatico (vector nao serve: ele proprio aloca). E o numero
// que diz se o binario de 96 MB deixou espaco para o runtime, que pede ~9 MB.
void mede_teto(const char* tag) {
    static void* blocos[1024];
    const size_t kBloco = 256u * 1024u;
    unsigned n = 0;
    while (n < 1024u) {
        void* p = std::malloc(kBloco);
        if (!p) break;
        std::memset(p, 1, kBloco);
        blocos[n++] = p;
    }
    log_line("[heap] %s: teto = %u KB em blocos de 256 KB (break %08X)", tag,
             n * 256u, (unsigned)(uintptr_t)sbrk(0));
    for (unsigned i = 0; i < n; ++i) std::free(blocos[i]);
    log_line("[heap] %s: liberado, break %08X", tag, (unsigned)(uintptr_t)sbrk(0));
}
#endif  // PORTA_SONDAS

// ---------------------------------------------------------------- ROM no SD

bool file_size(const char* path, uint32_t* out) {
    struct stat st {};
    if (stat(path, &st) != 0) return false;
    if (st.st_size <= 0) return false;
    *out = static_cast<uint32_t>(st.st_size);
    return true;
}

// Ordem de procura: primeiro os nomes que o envio por FTP usa, depois as
// copias que ja existem no cartao (evita copiar 128 MiB por FTP).
const char* const kRomCandidates[] = {
    "sdmc:/okamiden/Okamiden (USA).nds",
    "sdmc:/okamiden/okamiden.nds",
    "sdmc:/Roms e cia/Okamiden (limpa).nds",
    "sdmc:/Roms e cia/Okamiden.nds",
    "sdmc:/Okamiden (USA).nds",
    "sdmc:/roms/Okamiden (USA).nds",
    "sdmc:/3ds/okamiden/Okamiden (USA).nds",
};

const char* find_rom(uint32_t* size) {
    for (const char* path : kRomCandidates) {
        if (file_size(path, size)) return path;
    }
    return nullptr;
}

bool rom_read_cb(void* /*context*/, uint64_t offset, uint8_t* destination,
                 uint32_t length) {
    return card_rom_read(offset, destination, length);
}

std::string sha1_of_cartridge() {
    gba::Sha1Stream stream;
    static uint8_t chunk[1u << 16];  // = uma pagina do cartao mapeado
    const uint64_t size = card_rom_size();
    for (uint64_t offset = 0; offset < size;) {
        const uint64_t left = size - offset;
        const uint32_t take = static_cast<uint32_t>(
            left < sizeof(chunk) ? left : sizeof(chunk));
        if (!card_rom_read(offset, chunk, take)) return std::string();
        stream.update(chunk, take);
        offset += take;
    }
    return stream.final().hex();
}

// --------------------------------------------------------- imagem na tela

// Copia uma tela do DS (256x192, ARGB8888) para um retangulo do framebuffer do
// 3DS em BGR8, esticando ou reduzindo sem interpolacao. O framebuffer do 3DS e
// guardado transposto, entao o indice e x * 240 + y; por isso a largura do alvo
// entra como limite de x e a altura e sempre 240.
// O framebuffer da TELA DE CIMA do 3DS e transposto e invertido (a coluna x
// vira x * 240 e a linha y vira 239 - y); o da TELA DE BAIXO e linha a linha
// normal, porque o painel de baixo nao e rotacionado. Errar isso entorta a
// imagem: no primeiro teste o CAPCOM saiu de cabeca para baixo e o "Licensed by
// Nintendo" saiu esticado.
void blit_ds_screen(const uint32_t* src, uint8_t* fb, int x0, int y0, int dw,
                    int dh, bool transposto, int largura_alvo, int passo_linha) {
    for (int y = 0; y < dh; ++y) {
        const int sy = (y * 192) / dh;
        if (sy < 0 || sy >= 192) continue;
        for (int x = 0; x < dw; ++x) {
            const int sx = (x * 256) / dw;
            if (sx < 0 || sx >= 256) continue;
            const uint32_t pixel = src[sy * 256 + sx];
            const int dx = x0 + x;
            const int dy = y0 + y;
            if (dx < 0 || dx >= largura_alvo || dy < 0 || dy >= kTopH) continue;
            // O framebuffer do 3DS e transposto E invertido: a coluna x vira
            // x * 240 e a linha y vira 239 - y. Sem a inversao a imagem aparece
            // de cabeca para baixo (CAPCOM virou "MOTdAC" no primeiro teste).
            const size_t pos = transposto
                ? static_cast<size_t>(dx) * passo_linha + (passo_linha - 1 - dy)
                : static_cast<size_t>(dy) * passo_linha + dx;
            uint8_t* out = fb + pos * 3;
            out[0] = static_cast<uint8_t>(pixel & 0xFFu);         // B
            out[1] = static_cast<uint8_t>((pixel >> 8) & 0xFFu);  // G
            out[2] = static_cast<uint8_t>((pixel >> 16) & 0xFFu); // R
        }
    }
}

void present_both_screens() {
    // Tela de cima do 3DS: a tela de cima do DS ocupando a altura toda (320x240,
    // centrada, 1,25x). Tela de baixo do 3DS: a tela de baixo do DS esticada a
    // 320x240, que e exatamente a proporcao que aplica_teclas usa para converter
    // o toque, entao o dedo cai no pixel que ele esta vendo.
    if (uint8_t* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr)) {
        std::memset(fb, 0, static_cast<size_t>(kTopW) * kRowStride * 3);
        if (const uint32_t* top = nds_gpu2d_framebuffer(0))
            blit_ds_screen(top, fb, 40, 0, 320, kTopH, true, kTopW, kRowStride);
        gfxFlushBuffers();
    }
    if (uint8_t* fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, nullptr, nullptr)) {
        if (const uint32_t* bottom = nds_gpu2d_framebuffer(1)) {
            // A partir do primeiro quadro a tela de baixo e do jogo: o texto do
            // console pararia de ser desenhado por cima dela (ver log_line).
            // Nao ha mais freopen aqui: o motor escreve no mesmo FILE* do log
            // (g_nds_log, apontado no inicio do main), entao o arquivo tem um
            // escritor so e stderr nunca fica aberto em cima do SD no fim.
            if (!g_sem_console) {
                g_sem_console = true;
            }
            std::memset(fb, 0, static_cast<size_t>(kBottomW) * kRowStride * 3);
            blit_ds_screen(bottom, fb, 0, 0, kBottomW, kTopH, true, kBottomW,
                           kRowStride);
            gfxFlushBuffers();
        }
    }
}

// Grava a tela do DS em RGB cru para conferencia no PC (sem zlib no alvo).
void dump_screen_rgb(int screen, const char* path) {
    const uint32_t* src = nds_gpu2d_framebuffer(screen);
    if (!src) return;
    std::FILE* out = std::fopen(path, "wb");
    if (!out) return;
    static uint8_t line[256 * 3];
    for (int y = 0; y < 192; ++y) {
        for (int x = 0; x < 256; ++x) {
            const uint32_t pixel = src[y * 256 + x];
            line[x * 3 + 0] = static_cast<uint8_t>((pixel >> 16) & 0xFFu);
            line[x * 3 + 1] = static_cast<uint8_t>((pixel >> 8) & 0xFFu);
            line[x * 3 + 2] = static_cast<uint8_t>(pixel & 0xFFu);
        }
        std::fwrite(line, 1, sizeof(line), out);
    }
    std::fclose(out);
}

// --------------------------------------------------------- log de dispatch

void append_dispatch_log(uint64_t frames, uint64_t insn9, uint64_t insn7,
                         bool header, unsigned bancos_aot,
                         unsigned aot_entradas) {
    std::FILE* out = std::fopen(kMissLogPath, "ab");
    if (!out) return;
    const Tier3Stats stats = tier3_stats();
    if (header) {
        std::fprintf(out,
                     "# Okamiden no 3DS: divisao AOT x interpretador por CPU.\n"
                     "# Bancos AOT registrados nesta execucao: %u (%u funcoes).\n"
                     "# tier3_insns e a contagem de instrucoes que passaram pelo\n"
                     "# interpretador; o resto executou em codigo AOT nativo.\n",
                     bancos_aot, aot_entradas);
    }
    for (int cpu = 0; cpu < 2; ++cpu) {
        const uint64_t total = cpu ? insn7 : insn9;
        const uint64_t interp = stats.instructions[cpu];
        const double share =
            total ? (100.0 * static_cast<double>(interp) /
                     static_cast<double>(total))
                  : 0.0;
        std::fprintf(out,
                     "frames=%llu cpu=%s insn_total=%llu tier3_entries=%llu "
                     "tier3_insns=%llu clean_ram_rejects=%llu "
                     "interpreted_share=%.3f%%\n",
                     (unsigned long long)frames, cpu ? "arm7" : "arm9",
                     (unsigned long long)total,
                     (unsigned long long)stats.entries[cpu],
                     (unsigned long long)interp,
                     (unsigned long long)stats.clean_ram_rejects[cpu],
                     share);
    }
    const std::string dispatch = nds_dispatch_stats_json();
    std::fprintf(out, "dispatch_stats=%s\n", dispatch.c_str());
    uint64_t hits = 0;
    uint64_t misses = 0;
    if (nds_io_cartridge_rom_page_stats(&hits, &misses))
        std::fprintf(out, "rom_pages hits=%llu misses=%llu\n",
                     (unsigned long long)hits,
                     (unsigned long long)misses);
    std::fclose(out);
}

// ------------------------------------------------------------------- boot

struct ConsoleDirectBootMachine final : NdsDirectBootMachine {
    void write16(int cpu, uint32_t addr, uint16_t value) override {
        bus_device_write16(cpu == 1 ? 7 : 9, addr, value);
    }
    void write32(int cpu, uint32_t addr, uint32_t value) override {
        bus_device_write32(cpu == 1 ? 7 : 9, addr, value);
    }
    void cp15_write(uint32_t crn, uint32_t crm, uint32_t op2,
                    uint32_t value) override {
        runtime_coproc_write(15, 0, crn, crm, op2, value);
    }
    void set_cpu_boot(int cpu, uint32_t entry, uint32_t sp, uint32_t sp_irq,
                      uint32_t sp_svc) override {
        scheduler_set_cpu_boot(cpu, entry, sp, sp_irq, sp_svc);
    }
    void set_wramcnt(uint8_t value) override { nds_io_set_wramcnt(value); }
    void set_arm7_bios_prot(uint32_t value) override {
        nds_io_set_arm7_bios_prot(value);
    }
    void set_post_boot_latches() override {
        nds_io_apply_direct_boot_latches();
    }
    void copy_logo_into_arm9_bios(const uint8_t* logo, uint32_t size) override {
        bus_patch_arm9_bios(0x20, logo, size);
    }
};

void log_sched_state(const char* tag);

// Implementados em port_title_banks.cpp: registram no runtime os bancos AOT
// gerados da ROM que couberam na RAM do console. Devolvem quantas linhas de
// banco entraram e quantas funcoes a tabela carrega.
extern "C" int port_registra_bancos_aot(void);
extern "C" unsigned port_bancos_aot_entradas(void);

bool boot_machine(const char* rom_path, uint32_t rom_size) {
    static const uint8_t kMac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    std::vector<uint8_t> firmware = nds_generate_firmware(kMac);
    if (firmware.size() < 0x200) {
        log_line("[erro] firmware gerado tem %u bytes", (unsigned)firmware.size());
        return false;
    }
    if (!nds_normalize_touch_calibration(firmware))
        log_line("[aviso] calibracao de toque do firmware gerado nao normalizou");
    log_line("[fw] imagem gerada: %u bytes", (unsigned)firmware.size());

    nds_gpu3d_set_threaded(false);
    log_line("[marco] gpu3d_set_threaded");
    // O 2D e o unico trabalho do motor que se divide entre nucleos sem mexer
    // na linha do tempo do guest: cada linha de varredura e independente. Nos
    // 240 quadros medidos neste emulador a rasterizacao custou 8,22 s de 73,34 s
    // (11,2%), entao o teto do ganho e esse. Medido: dois workers nao deram
    // ganho nenhum (73,37 s contra 73,34 s), porque present_both_screens() le o
    // framebuffer a cada quadro e cerca os workers (fence_wait 7.490 ms). Fica
    // serial ate o teste no console, que tem dois nucleos de verdade.
    nds_gpu2d_set_threaded(false, 0);
    log_line("[marco] gpu2d serial");
#if PORTA_SONDAS
    mede_heap("antes do bus_init");
    testa_alocacao("antes do bus_init");
#endif
    bus_init();
    log_line("[marco] bus_init");
    bus_load_arm9_bios(nds_freebios9, sizeof(nds_freebios9));
    bus_load_arm7_bios(nds_freebios7, sizeof(nds_freebios7));
    log_line("[marco] bios carregada");
    cp15_reset();
    nds_io_reset();
    log_line("[marco] io_reset");
    nds_io_reset_firmware(firmware.data(), static_cast<uint32_t>(firmware.size()));
    log_line("[marco] fw_reset");

    if (!nds_io_cartridge_rom_map_file(rom_path, rom_size)) {
        log_line("[erro] nao consegui mapear a ROM por pagina: %s", rom_path);
        return false;
    }
    log_line("[marco] arquivo da ROM aberto");
    if (!nds_io_cartridge_install(nds_freebios7, sizeof(nds_freebios7))) {
        log_line("[erro] instalacao do cartao falhou (chave KEY1 do FreeBIOS)");
        return false;
    }
    log_line("[rom] mapeada por pagina: %u bytes", (unsigned)rom_size);

    runtime_init(nullptr);
    live_overlay_runtime_reset();
    runtime_trace_reset();
    net_ring_reset();

    // O registro dos bancos AOT nao acontece aqui: ele e feito no main, depois
    // do boot, quando o codigo do jogo ja esta copiado para a RAM do convidado
    // (ver port_registra_bancos_aot em port_title_banks.cpp).
    const uint32_t reset_cpsr = 0x13u | CPSR_I_BIT | CPSR_F_BIT;
    scheduler_init();
    scheduler_reset_cpu(0, 0xFFFF0000u, reset_cpsr);
    scheduler_reset_cpu(1, 0x00000000u, reset_cpsr);

    uint32_t arm9_rom_offset = 0;
    if (!card_rom_le32(0x20u, &arm9_rom_offset)) {
        log_line("[erro] cabecalho da ROM ilegivel");
        return false;
    }
    std::vector<uint8_t> secure_area(0x800);
    const bool has_secure_area =
        arm9_rom_offset >= 0x4000u && arm9_rom_offset < 0x8000u;
    if (has_secure_area && !nds_cart_secure_area_plaintext(secure_area.data())) {
        log_line("[erro] area segura do cartao nao decifrou");
        return false;
    }

    NdsDirectBootInputs inputs;
    inputs.rom = nullptr;
    inputs.rom_size = rom_size;
    inputs.rom_read = &rom_read_cb;
    inputs.rom_read_context = nullptr;
    inputs.secure_area = has_secure_area ? secure_area.data() : nullptr;
    inputs.firmware = nds_firmware_bytes();
    inputs.firmware_size = nds_firmware_size();
    inputs.cart_chip_id = nds_cart_chip_id();
    inputs.arm9_bios_is_native = false;  // FreeBIOS nao e dump

    ConsoleDirectBootMachine machine;
    std::string error;
    if (!nds_direct_boot(machine, inputs, &error)) {
        log_line("[erro] direct boot recusou: %s", error.c_str());
        return false;
    }
    log_line("[boot] direct boot aplicado (PC=%08X)",
             (unsigned)scheduler_cpu_state(0).R[15]);
    log_sched_state("pos-boot");
    return true;
}

// Numeros medidos desta execucao. Preenchidos por run_frames, dump_save,
// verify_save_readback e dump_hot_pcs para o resumo em JSON sair da mesma
// fonte do log, sem ninguem reinterpretar texto depois.
struct ResumoExecucao {
    unsigned long long quadros = 0;
    double segundos = 0.0;
    unsigned long long insn9 = 0;
    unsigned long long insn7 = 0;
    unsigned bancos_aot = 0;
    unsigned aot_entradas = 0;
    bool terminal9 = false;
    bool terminal7 = false;
    unsigned long long tier3_entradas9 = 0;
    unsigned long long tier3_instrucoes9 = 0;
    unsigned long long tier3_entradas7 = 0;
    unsigned long long tier3_instrucoes7 = 0;
    unsigned cobertura_enderecos = 0;
    unsigned long long cobertura_hits9 = 0;
    unsigned long long cobertura_hits7 = 0;
    char save_sha1[41] = {0};
    unsigned save_bytes = 0;
    char releitura[16] = "nao-testei";
    unsigned long long releitura_bytes = 0;
    unsigned releitura_diferencas = 0;
};
ResumoExecucao g_resumo;

// ------------------------------------------------------------------ laco

// Retrato do escalonador: diz por que o laco parado nao entrega quadro.
void log_sched_state(const char* tag) {
    NdsSchedulerDebugState st{};
    scheduler_debug_state(&st);
    const ArmCpuState& c9 = scheduler_cpu_state(0);
    const ArmCpuState& c7 = scheduler_cpu_state(1);
    log_line("[estado] %s pc9=%08X pc7=%08X iniciado=%d/%d parado=%d/%d "
             "acordar=%d/%d dma=%d/%d ciclos=%llu/%llu sys=%llu prox_ev=%llu "
             "prox_timer=%llu gxfifo=%d motivo9=%s motivo7=%s",
             tag, (unsigned)c9.R[15], (unsigned)c7.R[15],
             (int)st.started[0], (int)st.started[1],
             (int)st.guest_halted[0], (int)st.guest_halted[1],
             (int)st.halt_wake_pending[0], (int)st.halt_wake_pending[1],
             (int)st.dma_stalled[0], (int)st.dma_stalled[1],
             (unsigned long long)st.cycles[0], (unsigned long long)st.cycles[1],
             (unsigned long long)st.system_timestamp,
             (unsigned long long)st.next_event_timestamp,
             (unsigned long long)st.next_timer_overflow,
             (int)nds_gxfifo_stalled(),
             st.halt_reason[0] ? st.halt_reason[0] : "-",
             st.halt_reason[1] ? st.halt_reason[1] : "-");
}

// Grava o save do jogo para o cartao SD no quadro em que ele muda (definido
// depois de dump_save, mais abaixo).
void checa_save_vivo(uint64_t frame);

// Le o teto de tempo da sessao de sdmc:/okamiden/limite-min.txt. Sem o arquivo,
// kLimiteDefaultMin minutos.
uint64_t read_budget_min() {
    std::FILE* f = std::fopen(kLimitePath, "r");
    if (!f) return kLimiteDefaultMin;
    long long v = 0;
    const int got = std::fscanf(f, "%lld", &v);
    std::fclose(f);
    if (got != 1 || v < 1) return kLimiteDefaultMin;
    if (v > 1440) v = 1440;
    return static_cast<uint64_t>(v);
}

void run_frames(uint64_t frames_requested) {
    // nds_io_display_frame() conta quadros concluidos pela linha do tempo do
    // video. Antes eu usava nds_event_counts().vblank9, que so sobe quando o
    // IRQ de vblank esta habilitado pelo jogo: se o jogo ainda nao habilitou,
    // o laco esperava para sempre mesmo com o video andando.
    const uint64_t start_frame = nds_io_display_frame();
    uint64_t frames = 0;
    const uint64_t started_ms = osGetTime();
    uint64_t last_report_ms = started_ms;
    // Teto de tempo de parede: o app sempre termina e grava o resumo, mesmo que
    // o aparelho fique muito mais lento que o previsto. O padrao de 6 h existe
    // porque o objetivo de uma sessao de jogo e chegar num ponto de salvamento,
    // e a 5 fps isso pede horas de relogio. Quem quiser parar antes aperta
    // SELECT; limite-min.txt no SD troca o teto sem recompilar.
    const uint64_t budget_min = read_budget_min();
    const uint64_t budget_ms = budget_min * 60000ull;
    log_line("[laco] teto de tempo: %llu min%s", (unsigned long long)budget_min,
             budget_min == kLimiteDefaultMin ? " (padrao)"
                                             : " (de limite-min.txt)");

    while (frames < frames_requested) {
        if (osGetTime() - started_ms >= budget_ms) {
            log_line("[laco] orcamento de %llu s esgotado no quadro %llu",
                     (unsigned long long)(budget_ms / 1000u),
                     (unsigned long long)frames);
            break;
        }
        if (!aptMainLoop()) break;
        hidScanInput();
        // Encerrar de fora e SELECT, nao START: o START agora vai para o jogo
        // (a tela de titulo pede START) e quem quiser parar a sessao aperta
        // SELECT, que nao e usado pelo jogo em menu nenhum.
        if (hidKeysDown() & KEY_SELECT) {
            log_line("[laco] SELECT pressionado, encerrando no quadro %llu",
                     (unsigned long long)frames);
            break;
        }
        aplica_teclas(frames);
        const uint64_t target = start_frame + frames + 1;
        const uint64_t frame_deadline_ms = osGetTime() + 20000u;
        uint32_t rounds = 0;
        while (nds_io_display_frame() < target && rounds < 100000000u) {
            scheduler_run_round();
            ++rounds;
            // O relogio do aparelho e uma chamada de sistema e este e o laco
            // mais quente do port: uma rodada por ~75 us, 4.239 rodadas por
            // quadro, 1.017.486 em 240 quadros. Conferir prazo e CPU parada a
            // cada 4096 rodadas (a 75 us por rodada, a cada ~300 ms) tira tres
            // chamadas de sistema por rodada sem mudar o resultado: o prazo de
            // 20 s por quadro continua valendo com folga de 300 ms.
            if ((rounds & 4095u) == 0u) {
                if (osGetTime() >= frame_deadline_ms) break;
                if (scheduler_cpu_terminal_halted(0) ||
                    scheduler_cpu_terminal_halted(1))
                    break;
                if (rounds % 2000000u == 0u) log_sched_state("parado");
            }
        }
        if (nds_io_display_frame() < target) {
            log_sched_state("desistiu");
            log_line("[laco] CPU parou no quadro %llu (terminal9=%d terminal7=%d)",
                     (unsigned long long)frames,
                     (int)scheduler_cpu_terminal_halted(0),
                     (int)scheduler_cpu_terminal_halted(1));
            break;
        }
        ++frames;
        present_both_screens();
        if (frames % 60u == 0u) checa_save_vivo(frames);

        // Diagnostico de quadro a quadro: se o app morrer no meio, a ultima
        // linha desta no log diz em que quadro e em que PC cada CPU estava.
        if (g_log) {
            const struct ArmCpuState& st9 = scheduler_cpu_state(0);
            const struct ArmCpuState& st7 = scheduler_cpu_state(1);
            std::fprintf(g_log,
                         "[q] %llu pc9=%08X pc7=%08X insn9=%llu insn7=%llu\n",
                         (unsigned long long)frames, (unsigned)st9.R[15],
                         (unsigned)st7.R[15],
                         (unsigned long long)g_insn_count[0],
                         (unsigned long long)g_insn_count[1]);
            std::fflush(g_log);
        }

        if (frames == 1 || frames == 30 || frames == 60 || frames == 120 ||
            frames == 240 || frames == 600 || frames == 1200 ||
            frames == frames_requested) {
            char path[128];
            std::snprintf(path, sizeof(path), "%s/quadro-%03llu-A.rgb", kOutDir,
                          (unsigned long long)frames);
            dump_screen_rgb(0, path);
            std::snprintf(path, sizeof(path), "%s/quadro-%03llu-B.rgb", kOutDir,
                          (unsigned long long)frames);
            dump_screen_rgb(1, path);
        }

        const uint64_t now_ms = osGetTime();
        if (frames % 30 == 0 || now_ms - last_report_ms >= 5000) {
            last_report_ms = now_ms;
            const double seconds =
                static_cast<double>(now_ms - started_ms) / 1000.0;
            const double fps =
                seconds > 0.0 ? static_cast<double>(frames) / seconds : 0.0;
            log_line("[quadros] %llu em %.2f s = %.2f fps | insn9=%llu insn7=%llu",
                     (unsigned long long)frames, seconds, fps,
                     (unsigned long long)g_insn_count[0],
                     (unsigned long long)g_insn_count[1]);
            if (frames % 120 == 0 || frames <= 30) {
                append_dispatch_log(frames, g_insn_count[0], g_insn_count[1],
                                    false, g_resumo.bancos_aot,
                                    g_resumo.aot_entradas);
            }
        }
    }

    const uint64_t elapsed_ms = osGetTime() - started_ms;
    const double seconds = static_cast<double>(elapsed_ms) / 1000.0;
    log_line("[fim] %llu quadros em %.2f s (%.2f fps)",
             (unsigned long long)frames, seconds,
             seconds > 0.0 ? static_cast<double>(frames) / seconds : 0.0);

    append_dispatch_log(frames, g_insn_count[0], g_insn_count[1], false,
                        g_resumo.bancos_aot, g_resumo.aot_entradas);

    // Fracao de instrucoes interpretadas versus o total aposentado: e a
    // resposta medida de "quanto do codigo caiu no AOT".
    for (int cpu = 0; cpu < 2; ++cpu) {
        const Tier3Stats stats = tier3_stats();
        log_line("[tier3] cpu=%s entradas=%llu instrucoes=%llu",
                 cpu ? "arm7" : "arm9",
                 (unsigned long long)stats.entries[cpu],
                 (unsigned long long)stats.instructions[cpu]);
        if (cpu == 0) {
            g_resumo.tier3_entradas9 = stats.entries[0];
            g_resumo.tier3_instrucoes9 = stats.instructions[0];
        } else {
            g_resumo.tier3_entradas7 = stats.entries[1];
            g_resumo.tier3_instrucoes7 = stats.instructions[1];
        }
    }
    g_resumo.quadros = frames;
    g_resumo.segundos = seconds;
    g_resumo.insn9 = g_insn_count[0];
    g_resumo.insn7 = g_insn_count[1];
    g_resumo.terminal9 = scheduler_cpu_terminal_halted(0);
    g_resumo.terminal7 = scheduler_cpu_terminal_halted(1);
    nds_profile_report(g_log ? g_log : stdout);

    // Atribuicao do tempo de parede. O sampler do scheduler mede 1 rodada em
    // cada 1009, entao cada bucket sai escalado por rodadas/rodadas amostradas,
    // que e a mesma conta que o modulo de diagnostico do motor faz. O total do
    // round e a soma de arm9 + arm7 + devices; a rasterizacao do 2D acontece
    // dentro do arm9 quando o jogo escreve registrador de linha, e por isso
    // aparece separada na linha do gpu2d.
    if (g_log) {
        NdsSchedulerProfile sched{};
        scheduler_profile(&sched);
        const double escala =
            sched.sampled_rounds
                ? static_cast<double>(sched.rounds) /
                      static_cast<double>(sched.sampled_rounds)
                : 0.0;
        auto seg = [&](uint64_t ns) { return ns * escala / 1.0e9; };
        log_line("[tempo] parede=%.2f s rodadas=%llu amostradas=%llu escala=%.2f",
                 seconds, (unsigned long long)sched.rounds,
                 (unsigned long long)sched.sampled_rounds, escala);
        log_line("[tempo] round=%.2f s arm9=%.2f s arm7=%.2f s devices=%.2f s",
                 seg(sched.sampled_round_ns), seg(sched.arm9_ns),
                 seg(sched.arm7_ns), seg(sched.devices_ns));
        log_line("[tempo] devices: display=%.2f spu=%.2f wifi=%.2f rtc=%.2f "
                 "sysev=%.2f troca=%.2f evento=%.2f",
                 seg(sched.display_ns), seg(sched.spu_ns), seg(sched.wifi_ns),
                 seg(sched.rtc_ns), seg(sched.sysev_ns), seg(sched.switch_ns),
                 seg(sched.next_event_ns));
        NdsGpu2dProfile gpu{};
        nds_gpu2d_profile(&gpu);
        log_line("[tempo] gpu2d raster=%.2f s (A %.2f B %.2f OBJ %.2f) em "
                 "%llu linhas",
                 static_cast<double>(gpu.render_ns) / 1.0e9,
                 static_cast<double>(gpu.engine_ns[0]) / 1.0e9,
                 static_cast<double>(gpu.engine_ns[1]) / 1.0e9,
                 static_cast<double>(gpu.obj_ns) / 1.0e9,
                 (unsigned long long)gpu.scanlines);
        if (gpu.scanlines) {
            log_line("[tempo] gpu2d por linha=%.3f ms",
                     static_cast<double>(gpu.render_ns) /
                         static_cast<double>(gpu.scanlines) / 1.0e6);
        }
    }
}

// Save do cartucho: grava o snapshot e o hash, para conferir no PC.
void dump_save() {
    nds_io_set_cartridge_save_path(kSavePath);
    const bool flushed = nds_io_flush_cartridge_save();
    const uint8_t* data = nullptr;
    uint32_t size = 0;
    bool dirty = false;
    if (!nds_io_cartridge_save_snapshot(&data, &size, &dirty) || !data ||
        size == 0) {
        log_line("[save] sem snapshot (flush=%d)", (int)flushed);
        return;
    }
    gba::Sha1Stream stream;
    stream.update(data, size);
    const std::string digest = stream.final().hex();
    log_line("[save] %u bytes flush=%d dirty=%d sha1=%s", (unsigned)size,
             (int)flushed, (int)dirty, digest.c_str());
    g_resumo.save_bytes = (unsigned)size;
    std::snprintf(g_resumo.save_sha1, sizeof(g_resumo.save_sha1), "%s",
                  digest.c_str());
    if (std::FILE* out = std::fopen(kSaveDump, "wb")) {
        std::fwrite(data, 1, size, out);
        std::fclose(out);
    }
    if (std::FILE* out = std::fopen("sdmc:/okamiden/save-info.txt", "w")) {
        std::fprintf(out, "size=%u\nsha1=%s\n", (unsigned)size, digest.c_str());
        std::fclose(out);
    }
}

// Save vivo: o jogo grava quando chega num ponto de salvamento, e o quadro em
// que isso acontece nao da para prever (depende do jogo, nao do port). Em vez de
// olhar o cartao so no fim, compara o snapshot com o ultimo hash gravado de 60
// em 60 quadros e escreve save.bin no instante em que o conteudo muda. Assim uma
// sessao interrompida no meio ainda deixa o save do jogo no cartao SD, e o
// proprio log diz em que quadro o jogo gravou pela primeira vez.
void checa_save_vivo(uint64_t frame) {
    static char ultimo[48] = "";
    static unsigned ultimo_bytes = 0;
    static bool ja_sujo = false;
    const uint8_t* data = nullptr;
    uint32_t size = 0;
    bool dirty = false;
    if (!nds_io_cartridge_save_snapshot(&data, &size, &dirty) || !data ||
        size == 0)
        return;
    gba::Sha1Stream stream;
    stream.update(data, size);
    const std::string digest = stream.final().hex();
    if (ultimo_bytes == size && digest == ultimo) {
        if (dirty && !ja_sujo) {
            ja_sujo = true;
            log_line("[save-vivo] quadro=%llu o jogo marcou o cartao como sujo",
                     (unsigned long long)frame);
        }
        return;
    }
    std::snprintf(ultimo, sizeof(ultimo), "%s", digest.c_str());
    ultimo_bytes = size;
    ja_sujo = dirty;
    log_line("[save-vivo] quadro=%llu %u bytes dirty=%d sha1=%s",
             (unsigned long long)frame, (unsigned)size, (int)dirty,
             digest.c_str());
    if (std::FILE* out = std::fopen(kSaveDump, "wb")) {
        std::fwrite(data, 1, size, out);
        std::fclose(out);
    }
    if (std::FILE* out = std::fopen("sdmc:/okamiden/save-info.txt", "w")) {
        std::fprintf(out, "size=%u\nsha1=%s\nquadro=%llu\ndirty=%d\n",
                     (unsigned)size, digest.c_str(),
                     (unsigned long long)frame, (int)dirty);
        std::fclose(out);
    }
}

// Prova do item 4 no proprio console: le de volta o save.bin que acabamos de
// escrever no cartao SD, manda o emulador de cartucho carregar esses bytes e
// compara, byte a byte, com o estado do cartucho. Sem esta volta, "gravou o
// save" seria so a palavra do log de escrita.
void verify_save_readback() {
    std::FILE* in = std::fopen(kSaveDump, "rb");
    if (!in) {
        log_line("[releitura] nao abri %s", kSaveDump);
        std::snprintf(g_resumo.releitura, sizeof(g_resumo.releitura),
                      "sem-arquivo");
        return;
    }
    std::vector<uint8_t> do_disco;
    uint8_t bloco[4096];
    size_t lidos = 0;
    while ((lidos = std::fread(bloco, 1, sizeof(bloco), in)) > 0) {
        do_disco.insert(do_disco.end(), bloco, bloco + lidos);
    }
    std::fclose(in);
    if (do_disco.empty()) {
        log_line("[releitura] %s esta vazio", kSaveDump);
        std::snprintf(g_resumo.releitura, sizeof(g_resumo.releitura),
                      "arquivo-vazio");
        return;
    }
    if (!nds_io_cartridge_save_load(kSaveDump)) {
        log_line("[releitura] o emulador nao carregou %s", kSaveDump);
        std::snprintf(g_resumo.releitura, sizeof(g_resumo.releitura),
                      "nao-carregou");
        return;
    }
    const uint8_t* depois = nullptr;
    uint32_t tamanho = 0;
    bool sujo = false;
    if (!nds_io_cartridge_save_snapshot(&depois, &tamanho, &sujo) || !depois) {
        log_line("[releitura] sem snapshot depois de carregar");
        std::snprintf(g_resumo.releitura, sizeof(g_resumo.releitura),
                      "sem-snapshot");
        return;
    }
    unsigned diferencas = 0;
    const size_t comparar =
        tamanho < do_disco.size() ? tamanho : do_disco.size();
    for (size_t i = 0; i < comparar; ++i) {
        if (depois[i] != do_disco[i]) ++diferencas;
    }
    diferencas += (unsigned)((tamanho > do_disco.size()
                                  ? tamanho - do_disco.size()
                                  : do_disco.size() - tamanho));
    gba::Sha1Stream stream;
    stream.update(depois, tamanho);
    const std::string digest = stream.final().hex();
    g_resumo.releitura_bytes = do_disco.size();
    g_resumo.releitura_diferencas = diferencas;
    std::snprintf(g_resumo.releitura, sizeof(g_resumo.releitura), "%s",
                  diferencas == 0 ? "CONFERE" : "DIVERGE");
    log_line("[releitura] %llu bytes do cartao SD voltaram ao cartucho: "
             "cartucho=%u bytes sha1=%s %s (%u bytes diferentes)",
             (unsigned long long)do_disco.size(), (unsigned)tamanho,
             digest.c_str(), diferencas == 0 ? "CONFERE" : "DIVERGE",
             diferencas);
}

// Ranking de PCs quentes medido no proprio console: e a fonte de dado que
// faltava para escolher quais bancos valem compilacao AOT para ARM11. Grava
// pc-quente.csv (cpu,pc,hits) para o PC cruzar com as tabelas de dispatch.
void dump_hot_pcs() {
    constexpr uint32_t kCap = 262144;
    Tier3CoverageEntry* buf = static_cast<Tier3CoverageEntry*>(
        std::malloc(sizeof(Tier3CoverageEntry) * kCap));
    if (!buf) {
        log_line("[quente] sem memoria para %u entradas", (unsigned)kCap);
        return;
    }
    const uint32_t total = tier3_coverage_copy(buf, kCap);
    log_line("[quente] %u entradas de cobertura (teto %u)", (unsigned)total,
             (unsigned)kCap);
    if (total > 0) {
        if (std::FILE* out = std::fopen("sdmc:/okamiden/pc-quente.csv", "w")) {
            std::fprintf(out, "cpu,pc,hits\n");
            unsigned long long hits9 = 0;
            unsigned long long hits7 = 0;
            for (uint32_t i = 0; i < total; ++i) {
                std::fprintf(out, "%u,%08X,%llu\n", buf[i].cpu ? 7u : 9u,
                             (unsigned)buf[i].pc,
                             (unsigned long long)buf[i].hits);
                if (buf[i].cpu) {
                    hits7 += buf[i].hits;
                } else {
                    hits9 += buf[i].hits;
                }
            }
            std::fclose(out);
            g_resumo.cobertura_enderecos = total;
            log_line("[quente] hits por CPU: arm9=%llu arm7=%llu", hits9, hits7);
            g_resumo.cobertura_hits9 = hits9;
            g_resumo.cobertura_hits7 = hits7;
        } else {
            log_line("[quente] nao abri pc-quente.csv");
        }
    }
    std::free(buf);
}

// Resumo em JSON com os numeros medidos, para o PC ler sem parser de texto.
void write_summary() {
    std::FILE* out = std::fopen(kResumoPath, "w");
    if (!out) {
        log_line("[resumo] nao abri %s", kResumoPath);
        return;
    }
    const double fps = g_resumo.segundos > 0.0
                           ? static_cast<double>(g_resumo.quadros) /
                                 g_resumo.segundos
                           : 0.0;
    const double ns9 = g_resumo.insn9
                           ? g_resumo.segundos * 1e9 / (double)g_resumo.insn9
                           : 0.0;
    std::fprintf(out, "{\n");
    std::fprintf(out, "  \"quadros\": %llu,\n", g_resumo.quadros);
    std::fprintf(out, "  \"segundos\": %.3f,\n", g_resumo.segundos);
    std::fprintf(out, "  \"fps\": %.2f,\n", fps);
    std::fprintf(out, "  \"insn9\": %llu,\n", g_resumo.insn9);
    std::fprintf(out, "  \"insn7\": %llu,\n", g_resumo.insn7);
    std::fprintf(out, "  \"bancos_aot\": %u,\n", g_resumo.bancos_aot);
    std::fprintf(out, "  \"aot_entradas\": %u,\n", g_resumo.aot_entradas);
    std::fprintf(out, "  \"ns_por_insn9\": %.2f,\n", ns9);
    std::fprintf(out, "  \"terminal9\": %s,\n",
                 g_resumo.terminal9 ? "true" : "false");
    std::fprintf(out, "  \"terminal7\": %s,\n",
                 g_resumo.terminal7 ? "true" : "false");
    std::fprintf(out, "  \"tier3_entradas9\": %llu,\n",
                 g_resumo.tier3_entradas9);
    std::fprintf(out, "  \"tier3_instrucoes9\": %llu,\n",
                 g_resumo.tier3_instrucoes9);
    std::fprintf(out, "  \"tier3_entradas7\": %llu,\n",
                 g_resumo.tier3_entradas7);
    std::fprintf(out, "  \"tier3_instrucoes7\": %llu,\n",
                 g_resumo.tier3_instrucoes7);
    std::fprintf(out, "  \"cobertura_enderecos\": %u,\n",
                 g_resumo.cobertura_enderecos);
    std::fprintf(out, "  \"cobertura_hits9\": %llu,\n",
                 g_resumo.cobertura_hits9);
    std::fprintf(out, "  \"cobertura_hits7\": %llu,\n",
                 g_resumo.cobertura_hits7);
    std::fprintf(out, "  \"save_bytes\": %u,\n", g_resumo.save_bytes);
    std::fprintf(out, "  \"save_sha1\": \"%s\",\n", g_resumo.save_sha1);
    std::fprintf(out, "  \"releitura\": \"%s\",\n", g_resumo.releitura);
    std::fprintf(out, "  \"releitura_bytes\": %llu,\n",
                 g_resumo.releitura_bytes);
    std::fprintf(out, "  \"releitura_diferencas\": %u\n",
                 g_resumo.releitura_diferencas);
    std::fprintf(out, "}\n");
    std::fclose(out);
    log_line("[resumo] gravado %s", kResumoPath);
}

}  // namespace

// Le quantos quadros rodar de sdmc:/okamiden/quadros.txt. Sem o arquivo, 1800.
uint64_t read_frame_count() {
    std::FILE* f = std::fopen(kFramesPath, "r");
    if (!f) return kFramesDefault;
    long long v = 0;
    const int got = std::fscanf(f, "%lld", &v);
    std::fclose(f);
    if (got != 1 || v < 1) return kFramesDefault;
    // 200.000 quadros ~ 3 h de jogo a 16 fps: e o teto de uma sessao para jogar
    // de verdade. Para medir velocidade, 240 e o numero util.
    if (v > 200000) v = 200000;
    return static_cast<uint64_t>(v);
}

// Se alguma alocacao ou chamada C++ lancar excecao e ninguem pegar, o
// std::terminate roda sem dizer nada e o console so ve o processo sumir. Este
// gancho grava o motivo no log antes de abortar, que e a unica forma de saber
// o que aconteceu quando o sintoma e "o app morreu em 3 s sem mensagem".
static void port_terminate_handler() {
    if (std::current_exception()) {
        try {
            std::rethrow_exception(std::current_exception());
        } catch (const std::exception& erro) {
            log_line("[fatal] excecao C++: %s", erro.what());
        } catch (...) {
            log_line("[fatal] excecao C++ desconhecida");
        }
    } else {
        log_line("[fatal] std::terminate sem excecao ativa");
    }
    if (g_log) std::fflush(g_log);
    std::abort();
}

int main(int argc, char** argv) {
    std::set_terminate(port_terminate_handler);

    // Perfil do motor ligado por variavel de ambiente: no aparelho nao existe
    // linha de comando nem shell, entao as flags sao ligadas aqui, antes da
    // primeira chamada do motor (elas sao lidas uma vez, na inicializacao
    // estatica de cada modulo). "exact" mede TODAS as rodadas e por isso custa
    // caro: 142,88 s contra 76,03 s sem perfil nos mesmos 240 quadros. Com
    // 1-in-1009 o numero agregado e o mesmo (129,17 s estimados contra 132,37 s
    // exatos), entao para atribuir tempo os dois modos servem; para medir
    // velocidade, nenhum dos dois. O perfil por bucket de emulacao continua
    // desligado porque este build tem NDS_DIAGNOSTIC_RINGS=0.
#if PORTA_PERFIL
    setenv("NDS_PROFILE_SCHED", "exact", 0);
    // Atencao: gpu2d.cpp e gpu3d.cpp so conferem se a variavel EXISTE, nao o
    // valor. Por isso o build sem perfil nao define NDS_PROFILE_GPU de forma
    // nenhuma; definir "0" ligaria o perfil do mesmo jeito.
    setenv("NDS_PROFILE_GPU", "1", 0);
#endif

    // As duas telas precisam nascer em BGR8 (3 bytes por pixel), que e o
    // formato que o blit escreve. gfxInitDefault + consoleInit deixava a tela
    // de baixo em RGB565 (2 bytes) e trocar o formato depois nao realoca o
    // buffer: o resultado no emulador foi a tela de baixo rosa e listrada.
    // Por isso o console de texto sai de cena e o log vai so para o arquivo.
    gfxInit(GSP_BGR8_OES, GSP_BGR8_OES, false);
    gfxSetDoubleBuffering(GFX_TOP, false);
    gfxSetDoubleBuffering(GFX_BOTTOM, false);
    fsInit();
    archiveMountSdmc();
    osSetSpeedupEnable(true);  // New 3DS: libera o clock cheio
    mkdir(kOutDir, 0777);
    // Um unico escritor no arquivo de log. Ate 12/12 12h39 o port tinha tres
    // fluxos abertos em cima de sdmc:/okamiden/saida.txt (g_log, stdout e
    // stderr), e no 3DS cada FILE* guarda posicao propria: eles se sobrescrevem
    // dentro do mesmo arquivo e a ordem do log deixa de ser a ordem real. Foi
    // isso que apagou a linha de sucesso da gravacao e empurrou 1.890 falhas
    // para o fim do arquivo, onde pareciam ter acontecido depois do "[fim]".
    // Agora todo mundo escreve pelo mesmo FILE* (g_nds_log no runner), sem
    // buffer, e stderr continua sendo o console de texto.
    std::remove(kLogPath);
    std::remove(kPassosPath);
    g_log = std::fopen(kLogPath, "a");
    if (g_log) {
        std::setvbuf(g_log, nullptr, _IONBF, 0);
        nds_io_set_log_stream(g_log);
    }
    std::remove(kMissLogPath);
    log_line("[okamiden-3ds] inicio");
    log_line("[okamiden-3ds] memoria livre antes do boot: %u KB",
             (unsigned)(osGetMemRegionFree(MEMREGION_APPLICATION) / 1024u));

    // Sonda de heap: osGetMemRegionFree() nao serve de teto (devolve 0 no
    // console e lixo no emulador), entao o tamanho real que sobra depois do
    // binario e medido alocando de verdade e tocando cada pagina. E isso que
    // decide se um banco AOT cabe: o bus_init sozinho pede ~8,7 MB.
#if PORTA_SONDAS
    mede_heap("antes do boot");
    mede_teto("antes do boot");
#endif

    uint32_t rom_size = 0;
    const char* rom_path = argc > 1 ? argv[1] : find_rom(&rom_size);
    if (argc > 1) {
        if (!file_size(rom_path, &rom_size)) rom_path = nullptr;
    }
    if (!rom_path) {
        log_line("[erro] nenhuma ROM encontrada. Esperado em %s",
                 kRomCandidates[0]);
        log_line("[erro] pressione START para sair");
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gspWaitForVBlank();
        }
        if (g_log) std::fclose(g_log);
        archiveUnmountAll();
        fsExit();
        gfxExit();
        return 1;
    }
    log_line("[rom] arquivo: %s (%u bytes)", rom_path, (unsigned)rom_size);

    // Chip de save do Okamiden: EEPROM 512 Kbit = 64 KiB, nao 8 KiB. O banco de
    // dados do No-Intro listava 8 KiB e foi corrigido para "EEPROM 512K,
    // segundo o lot check" (ticket 4266 do DAT-o-MATIC), e a nota de lancamento
    // da ROM descreve "EEPROM 64 KBs". A 64 KiB o driver do jogo usa endereco
    // de 2 bytes, o mesmo caminho que o modelo de chip em cart_backup.cpp ja
    // implementa para tamanhos ate 65536; a 8 KiB qualquer gravacao acima de
    // 0x1FFF cairia em endereco mascarado e o save sairia corrompido.
    nds_io_configure_cartridge_save(
        NdsCartridgeSaveConfig{NdsCartridgeSaveType::Eeprom, 65536});
    // O caminho do save precisa estar definido ANTES de instalar o cartucho: e
    // na instalacao que o emulador tenta carregar um save de 64 KiB ja existente
    // no cartao SD, que e o que a segunda execucao le de volta.
    nds_io_set_cartridge_save_path(kSavePath);

    if (!boot_machine(rom_path, rom_size)) {
        log_line("[erro] boot abortado");
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gspWaitForVBlank();
        }
        if (g_log) std::fclose(g_log);
        archiveUnmountAll();
        fsExit();
        gfxExit();
        return 1;
    }

    const std::string digest = sha1_of_cartridge();
    log_line("[rom] sha1=%s", digest.empty() ? "(falhou)" : digest.c_str());

    // Registro dos bancos AOT depois do boot: e aqui que o codigo do jogo ja
    // esta copiado para a RAM do convidado, entao a validacao por bytes de cada
    // linha do banco compara contra o codigo de verdade.
    const int bancos = port_registra_bancos_aot();
    g_resumo.bancos_aot = bancos > 0 ? (unsigned)bancos : 0u;
    g_resumo.aot_entradas = port_bancos_aot_entradas();
    if (bancos > 0) {
        log_line("[aot] %d banco(s) registrado(s), %u funcoes na tabela do ARM7",
                 bancos, (unsigned)port_bancos_aot_entradas());
    } else {
        log_line("[aot] nenhum banco registrado: tudo cai no interpretador");
    }

    append_dispatch_log(0, g_insn_count[0], g_insn_count[1], true,
                        g_resumo.bancos_aot, g_resumo.aot_entradas);
    const uint64_t quadros = read_frame_count();
    log_line("[laco] quadros a rodar: %llu%s", (unsigned long long)quadros,
             quadros == 1800 ? " (padrao)" : " (de quadros.txt)");
    carrega_roteiro();
    run_frames(quadros);
    dump_save();
    verify_save_readback();
    dump_hot_pcs();
    write_summary();

    log_line("[okamiden-3ds] fim; pressione START para sair");
    if (g_log) std::fflush(g_log);
    // "start" so quando o START foi apertado: se o app sair por outro caminho
    // (HOME, encerrar pelo menu), o passo diz isso em vez de mentir "start".
    bool por_start = false;
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) {
            por_start = true;
            break;
        }
        gspWaitForVBlank();
    }
    // Saida medida passo a passo. `archiveUnmountAll()` saiu daqui: ele
    // desmontava o SD enquanto o proprio port ainda tinha arquivo aberto, e quem
    // montou o arquivo desmonta o que montou quando o main retorna. Cada passo
    // vai para kPassosPath porque o log fecha no meio da saida.
    marca_passo(por_start ? "start" : "apt-saiu");
    if (g_log) {
        std::fflush(g_log);
        // Devolve o fluxo do motor para stderr antes de fechar o arquivo, senao
        // uma linha tardia do motor escreveria num FILE* ja fechado.
        nds_io_set_log_stream(nullptr);
        std::fclose(g_log);
        g_log = nullptr;
    }
    marca_passo("log-fechado");
    fsExit();
    marca_passo("fs-exit");
    gfxExit();
    marca_passo("gfx-exit");
    return 0;
}
