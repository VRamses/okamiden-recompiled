// port_title_banks.cpp: registra no runtime do console os bancos AOT gerados
// da ROM pelo ndsrecomp.
//
// Por que este arquivo existe: o registro de banco no runner do PC e gerado
// pelo CMake (title_bank_registry.cpp) a partir do diretorio de bancos
// configurado, e depende do SHA-1 do arquivo da ROM. No console o caminho e
// outro: a ROM fica mapeada por pagina do cartao SD e o SHA-1 calculado no
// aparelho e o do cartucho depois do patch da area segura, entao nao serve
// como portao. Como este app carrega um unico jogo, o registro e direto e o
// log diz o que foi registrado.
//
// Efeito medido antes deste arquivo: sem nenhum banco registrado, todo
// dispatch e ausencia e o jogo inteiro roda no interpretador Tier 3 (240
// quadros: cache hit/absent/slow = 0/20.162.840/0 no ARM9 e 0/4.297.800/0 no
// ARM7). Com o banco ARM7 registrado, o laco do Tier 3 entrega a execucao
// para o codigo nativo compilado do ARM11 assim que o PC cai numa funcao que
// o banco cobre: 240 quadros deram 38,84% das instrucoes de ARM7 em codigo
// nativo, com o quadro 240 identico pixel a pixel ao da execucao sem banco.
//
// O quarto argumento de nds_register_dispatch e a base de vetores de excecao
// do banco (0xFFFF0000u no ARM9 com vetores altos, 0 no ARM7), e nao uma
// mascara de endereco: a busca da tabela e por chave exata (pc << 1 | thumb).
#include "state.h"

extern "C" const NdsDispatchEntry g_dispatch_arm9_main[];
extern "C" const unsigned g_dispatch_arm9_main_len;
extern "C" const NdsDispatchEntry g_dispatch_arm7_main[];
extern "C" const unsigned g_dispatch_arm7_main_len;

// Devolve quantas linhas de banco foram registradas, para o log do app nao
// mentir sobre o que aconteceu.
extern "C" int port_registra_bancos_aot(void) {
    int registrados = 0;
    if (g_dispatch_arm9_main_len > 0u) {
        nds_register_dispatch(NDS_ARM9, g_dispatch_arm9_main,
                              g_dispatch_arm9_main_len, 0xFFFF0000u);
        registrados += 1;
    }
    if (g_dispatch_arm7_main_len > 0u) {
        nds_register_dispatch(NDS_ARM7, g_dispatch_arm7_main,
                              g_dispatch_arm7_main_len, 0x00000000u);
        registrados += 1;
    }
    return registrados;
}

// Soma das entradas registradas, para o log reportar o tamanho real das
// tabelas.
extern "C" unsigned port_bancos_aot_entradas(void) {
    return g_dispatch_arm9_main_len + g_dispatch_arm7_main_len;
}
