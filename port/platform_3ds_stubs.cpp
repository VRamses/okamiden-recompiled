// platform_3ds_stubs.cpp -- o que a camada de plataforma do New 2DS XL
// precisa fornecer para o nucleo portado virar executavel ARM11.
//
// Cada funcao aqui substitui um simbolo que o link de `link-arm11c.py`
// apontou como indefinido (73 no total, medidos). A regra do arquivo: nada
// finge funcionar. O que nao existe no 3DS devolve o valor honesto (falso,
// zero, "sem suporte"), e o que existe mas ainda nao esta ligado tem o
// comentario dizendo o que falta.
//
// Estado em 10/12/2026: primeira versao, so para provar o link do nucleo
// portado (interpreter + bus + io + gpu). A camada libctru de verdade (video,
// botoes, SD) entra depois, e e ela que troca estes zeros por comportamento.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "frontend.h"
#include "host_info.h"
#include "wifi.h"
#include "wifi_net.h"
#include "net/net_ring.h"
#include "arm9_native.h"
#include "gpu3d.h"
#include "live_overlay_platform.h"
#include "diagnostics_server.h"
#include "recomp_persistence/atomic_file.h"

// ---------------------------------------------------------------- frontend
// No 3DS o video e o framebuffer do libctru, os botoes sao o pad fisico e o
// touch e a tela de baixo. Nada disso existe ainda nesta versao: as funcoes
// devolvem o estado de um frontend parado, sem SDL.

NdsMphPrimeControlBindings nds_default_mph_pad_bindings() { return {}; }

const char* nds_screen_layout_name(NdsScreenLayout) { return "top"; }
const char* nds_fullscreen_mode_name(NdsFullscreenMode) { return "off"; }
const char* nds_adaptive_screens_name(uint8_t) { return "off"; }
const char* nds_frame_interpolation_name(NdsFrameInterpolation) { return "off"; }

bool nds_frontend_request_exit() { return false; }
bool nds_frontend_read_runtime_menu(std::vector<uint32_t>&, unsigned*, unsigned*) { return false; }
bool nds_frontend_set_paused(bool) { return true; }
bool nds_frontend_paused() { return false; }

void nds_frontend_live_stats(NdsFrontendLiveStats* out) { if (out) *out = {}; }
void nds_frontend_pacing_stats(NdsFrontendPacingStats* out, bool) { if (out) *out = {}; }
void nds_frontend_input_debug_state(NdsFrontendInputDebugState* out) { if (out) *out = {}; }
void nds_frontend_black_band_scan(bool, bool) {}
void nds_frontend_black_band_capture(NdsFrontendBlackBandCapture* out) { if (out) *out = {}; }

// Injecao de teclado e mouse existe so para o modo de depuracao do PC.
bool nds_frontend_debug_key(const char*, bool, bool) { return false; }
bool nds_frontend_debug_mouse_button(uint8_t, bool) { return false; }
bool nds_frontend_debug_mouse_motion(int, int) { return false; }
bool nds_frontend_debug_touch(uint16_t, uint16_t, bool) { return false; }
bool nds_frontend_debug_capture_mouse() { return false; }
bool nds_frontend_debug_release_mouse() { return false; }

// Digest de quadro e o gate de comparacao com o oraculo; no console ele nao
// roda por enquanto, entao o anel se declara desligado.
bool nds_frontend_frame_digest_enabled() { return false; }
uint64_t nds_frontend_frame_digest_count() { return 0; }
uint32_t nds_frontend_frame_digests(uint64_t, uint32_t, NdsFrontendFrameDigest*) { return 0; }
bool nds_frontend_owner_review_enabled() { return false; }
bool nds_frontend_owner_review_paused() { return false; }
void nds_frontend_owner_review_pause(bool) {}

// ------------------------------------------------------------ Wi-Fi / rede
// O Okamiden nao usa Wi-Fi. Estes stubs leem zero de todo registrador de rede
// e nao agendam evento nenhum, que e o estado de um DS com a antena desligada.

bool nds_wifi_address(int, uint32_t) { return false; }
// UINT64_MAX, nao zero: o escalonador trata esse valor como "prazo do proximo
// evento". Zero quer dizer "evento vencido agora", e a rodada inteira passa a
// ser planejada para o instante 0, onde nenhuma CPU executa -- o laco trava
// com o relogio do sistema congelado. Medido em 10/12/2026 no Azahar e no
// console: 0 instrucoes de ARM9 em 277 s com esta funcao devolvendo zero.
uint64_t nds_wifi_next_event_time() { return UINT64_MAX; }
uint32_t nds_wifi_read(uint32_t, uint32_t, bool) { return 0; }
void nds_wifi_run_events(uint64_t) {}
void nds_wifi_write(uint32_t, uint32_t, uint32_t, bool) {}
uint16_t nds_wifi_debug_ie() { return 0; }
uint16_t nds_wifi_debug_if() { return 0; }
void nds_wifi_load_firmware(const uint8_t*, uint32_t) {}
void nds_wifi_rebind_firmware(const uint8_t*, uint32_t) {}
void nds_wifi_reset() {}
void nds_wifi_set_power_control(bool, uint64_t) {}

bool nds_wifi_local_mp_stats(NdsLocalMpStats* out) { if (out) *out = {}; return false; }
bool nds_wifi_network_state(NdsWifiNetworkState* out) { if (out) *out = {}; return false; }
bool nds_wifi_savestate_allowed(std::string* error) {
    if (error) *error = "Wi-Fi indisponivel no port do 3DS";
    return false;
}
bool nds_wifi_replay_status(NdsNetReplayStatus* out) { if (out) *out = {}; return false; }

// Anel de rastreio de pacotes: sem Wi-Fi, sem evento.
const char* nds_net_event_kind_name(uint8_t) { return "none"; }
bool nds_net_event_kind_parse(const char*, uint8_t* out) { if (out) *out = 0; return false; }
uint32_t net_ring_copy_recent(NdsNetTraceEntry*, uint32_t, uint8_t) { return 0; }
void net_ring_debug_state(NdsNetRingState* out) { if (out) *out = {}; }
bool net_ring_get(uint64_t, NdsNetTraceEntry*) { return false; }
bool net_ring_get_hostname(uint64_t, char* buf, size_t buf_size) {
    if (buf && buf_size) buf[0] = 0;
    return false;
}
uint64_t net_ring_latest() { return 0; }
void net_ring_progress(NdsNetConnectionProgress* out) { if (out) *out = {}; }
uint64_t net_ring_push(NdsNetEventKind, uint8_t, uint16_t, uint32_t, const uint8_t*,
                       const uint8_t*, uint32_t, uint32_t, uint16_t, uint16_t,
                       uint16_t, uint32_t) { return 0; }
void net_ring_reset() {}

// -------------------------------------------------- compilacao nativa ARM9
// O runner do PC tem um JIT (Dynarmic) para o ARM9. Ele e x86: nao existe no
// ARM11 e nao vai existir. A resposta certa e "sem suporte", e e assim que o
// nucleo cai no interpretador tier3 em vez de procurar JIT.
bool nds_arm9_native_supported() { return false; }
std::string nds_arm9_native_json() { return "{\"supported\":false}"; }
std::string nds_arm9_native_compilation_json(bool) { return "{\"supported\":false}"; }
std::string nds_arm9_native_preparation_json() { return "{\"supported\":false}"; }
std::string nds_arm9_native_invalidations_json() { return "{\"supported\":false}"; }
bool nds_arm9_native_prepare_idle(uint32_t) { return false; }

// --------------------------------------------------------------- GPU nativa
// Caminho de GPU acelerada do PC (OpenGL). No 3DS quem rasteriza e o
// PICA200, e o rasterizador por software do runner tambem funciona; este
// gancho fica desligado ate existir o caminho PICA200.
void nds_gpu3d_native_mesh(const nds_native_3d::Mesh&) {}
void nds_gpu3d_native_operation(uint8_t, std::span<const uint32_t>) {}

// -------------------------------------------------------------- host info
const NdsHostInfo& nds_host_info() {
    static NdsHostInfo info = [] {
        NdsHostInfo i;
        i.cpu_brand = "ARM11 MPCore";
        i.cpu_vendor = "Nintendo";
        // New 2DS XL: 4 nucleos ARM11, 256 MB de RAM (os 2 nucleos do ARM9
        // ficam para o SO). Os valores reais de MHz e RAM vao ser medidos.
        i.cpu_cores_physical = 4;
        i.cpu_cores_logical = 4;
        i.ram_bytes = 256ull * 1024 * 1024;
        i.os_name = "Nintendo 3DS";
        i.os_version = "libctru";
        i.arch = "armv6k";
        return i;
    }();
    return info;
}
std::string nds_host_gpu_renderer_string() { return "PICA200 (nao usado ainda)"; }

// ------------------------------------------------------------------ overlay
// O overlay de depuracao so mexe em biblioteca de PC. Declarar o caminho como
// "final" faz o codigo de overlay nao tentar recarregar nada.
bool live_overlay_is_final_library_path(const std::filesystem::path&) { return true; }

// --------------------------------------------------------- servidor de log
// O servidor TCP de diagnostico existe e funciona no PC (127.0.0.1). No 3DS
// poderia falar por socket do libctru, mas nesta versao o log vai para o
// cartao em vez de TCP. Devolver nullptr e seguro: quem chama ja trata.
DiagServer* diag_server_create(uint16_t) { return nullptr; }
void diag_server_destroy(DiagServer*) {}
bool diag_server_protocol(DiagServer*, size_t, size_t, DiagCommand, void*) { return false; }
bool diag_server_raw_handler(DiagServer*, DiagCommand, void*) { return false; }
bool diag_server_connected(const DiagServer*) { return false; }
size_t diag_server_pending_output(const DiagServer*) { return 0; }
bool diag_server_poll(DiagServer*) { return false; }
bool diag_server_reply(DiagServer*, const char*) { return false; }

// ----------------------------------------------------- gravacao de arquivo
// Unica funcao desta camada que faz trabalho de verdade, e faz porque o save
// do console depende dela: grava num temporario, forca a descida para o
// cartao com fflush e troca por cima com rename. Devolve 0 em sucesso, como
// o contrato do recomp-persistence-core.
int recomp_atomic_file_store(const char* path, const void* data, size_t size) {
    if (!path) return -1;
    std::string tmp = std::string(path) + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return -1;
    if (size && std::fwrite(data, 1, size, f) != size) {
        std::fclose(f);
        std::remove(tmp.c_str());
        return -1;
    }
    std::fflush(f);
    std::fclose(f);
    std::remove(path);
    if (std::rename(tmp.c_str(), path) != 0) {
        std::remove(tmp.c_str());
        return -1;
    }
    return 0;
}
