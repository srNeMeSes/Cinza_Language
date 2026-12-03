/*
 * cinza/extensao.h — a ABI em C das extensões da Cinza (extensoes/DESENHO.md, seção 4).
 *
 * Uma extensão é uma biblioteca dinâmica (geo.dll, geo.so) que exporta uma única função,
 * cz_extensao_1, e implementa as `extern fn` do contrato (um arquivo .cinza do projeto cujo
 * czm.mod diz `nativo geo`). A runtime a carrega na partida do programa, confere cada assinatura
 * registrada contra o contrato e chama as funções pela tabela.
 *
 * ABI 1.0 — EXPERIMENTAL até a linguagem chegar à 1.0 (seção 8 do desenho): pode mudar de uma
 * versão da Cinza para a seguinte, e as extensões são recompiladas.
 *
 * As regras da fronteira:
 *   - só tipos da Cinza atravessam (CzValor); nenhuma exceção do C++, nenhum std::string;
 *   - os argumentos são EMPRESTADOS: valem até a função voltar (nem o CzRef nem os bytes de um
 *     texto podem ser guardados para depois — copie o que precisar);
 *   - o resultado criado pelo host (texto_novo) passa à runtime ao ser devolvido;
 *   - só a thread da chamada usa o CzHost, e só durante a chamada;
 *   - a função devolve 0 (deu certo) ou outro valor (falhou, depois de chamar host->erro).
 */
#ifndef CINZA_EXTENSAO_H
#define CINZA_EXTENSAO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CZ_ABI_PRINCIPAL 1
#define CZ_ABI_MENOR     0

#if defined(_WIN32)
#define CZ_EXPORTA __declspec(dllexport)
#else
#define CZ_EXPORTA __attribute__((visibility("default")))
#endif

/* Os tipos de um CzValor (a numeração é da ABI, fixa; não a da runtime) */
enum {
    CZ_I32    = 1,
    CZ_I64    = 2,
    CZ_F32    = 3,
    CZ_F64    = 4,
    CZ_BOOL   = 5,
    CZ_TEXTO  = 6,   /* u.ref: um texto (UTF-8), lido por host->texto_bytes */
    CZ_VAZIO  = 7    /* o resultado de uma função -> void */
    /* fase 3: CZ_LISTA, CZ_DICT, CZ_OBJETO, CZ_NULO */
};

/* Um valor da runtime (texto; depois, lista, dict, objeto): opaco para a extensão */
typedef struct CzRef CzRef;
/* A chamada em curso: o host a usa para os erros e para o que a extensão cria */
typedef struct CzChamada CzChamada;

typedef struct CzValor {
    uint32_t tipo;
    uint32_t _reservado;
    union {
        int32_t i32;
        int64_t i64;
        float   f32;
        double  f64;
        uint8_t b;     /* bool: 0 ou 1 */
        CzRef*  ref;
    } u;
} CzValor;

typedef int32_t (*CzImpl)(CzChamada* c, const CzValor* args, CzValor* resultado);

/* Uma função registrada. A assinatura é a canônica do contrato, sem espaços:
 * "distancia(f64,f64,f64,f64)->f64", "versao()->string", "registra(string)->void" */
typedef struct CzFuncao {
    uint32_t    tamanho;      /* sizeof(CzFuncao) */
    const char* assinatura;
    CzImpl      impl;
} CzFuncao;

/* O que a runtime oferece à extensão (preenchido por ela; leia `tamanho` antes de usar um campo
 * acrescentado numa versão menor posterior) */
typedef struct CzHost {
    uint32_t    tamanho;
    uint16_t    abi_principal;
    uint16_t    abi_menor;
    uint64_t    recursos;       /* bits CZ_RECURSO_* (nenhum na 1.0) */
    const char* versao_cinza;   /* "0.10.0" */

    /* Falha da chamada: `tipo` é o nome de um `error` declarado no contrato ("ForaDoMapa") ou
     * NULL (ExtensionError). Um nome que o contrato não declara vira ExtensionError. A mensagem
     * é UTF-8, com `n` bytes. Depois, a função devolve um valor diferente de 0. */
    void (*erro)(CzChamada* c, const char* tipo, const char* mensagem, size_t n);

    /* Os bytes (UTF-8, sem o '\0' final garantido) de um texto, emprestados como o texto */
    const char* (*texto_bytes)(const CzRef* texto, size_t* n);

    /* Um texto novo (os bytes são copiados; precisam ser UTF-8 válido). Pertence à chamada: se
     * for devolvido em *resultado, passa à runtime; senão, é solto quando a chamada acaba.
     * NULL se falhou (o erro já está registrado na chamada). */
    CzRef* (*texto_novo)(CzChamada* c, const char* bytes, size_t n);
} CzHost;

/* O que a extensão oferece à runtime (devolvido por cz_extensao_1; vive até o fim do processo) */
typedef struct CzExtensao {
    uint32_t        tamanho;        /* sizeof(CzExtensao) */
    uint16_t        abi_menor;      /* a CZ_ABI_MENOR com que foi compilada */
    uint16_t        minimo_menor;   /* a menor versão menor do host de que precisa */
    const char*     nome;           /* o do `nativo` do czm.mod: "geo" */
    uint32_t        n_funcoes;
    const CzFuncao* funcoes;
    uint32_t        n_classes;      /* fase 3 (extern class): 0 */
    const void*     classes;
} CzExtensao;

/* O ponto de entrada (a versão principal da ABI no nome) */
CZ_EXPORTA const CzExtensao* cz_extensao_1(const CzHost* host);

#ifdef __cplusplus
}
#endif

#endif /* CINZA_EXTENSAO_H */
