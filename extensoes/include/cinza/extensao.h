/*
 * cinza/extensao.h — a ABI em C das extensões da Cinza (extensoes/DESENHO.md, seção 4).
 *
 * Uma extensão é uma biblioteca dinâmica (geo.dll, geo.so) que exporta uma única função,
 * cz_extensao_1, e implementa as `extern fn` do contrato (um arquivo .cinza do projeto cujo
 * czm.mod diz `nativo geo`). A runtime a carrega na partida do programa, confere cada assinatura
 * registrada contra o contrato e chama as funções pela tabela.
 *
 * ABI 1.1 — EXPERIMENTAL até a linguagem chegar à 1.0 (seção 8 do desenho): pode mudar de uma
 * versão da Cinza para a seguinte, e as extensões são recompiladas. A 1.1 (2026-12-07) só
 * acrescentou, no fim das estruturas: o `dado` de cada função, método e construtor (com
 * host->dado), e a leitura e a gravação de listas em lote (lista_le_varios, lista_acrescenta_varios).
 * Uma extensão que usa algo da 1.1 declara minimo_menor = 1; a runtime confere o `tamanho` de cada
 * estrutura antes de ler um campo novo, então uma extensão 1.0 continua carregando.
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
#define CZ_ABI_MENOR     1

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
    CZ_VAZIO  = 7,   /* o resultado de uma função -> void */
    CZ_LISTA  = 8,   /* u.ref: uma lista, pelas funções lista_* */
    CZ_DICT   = 9,   /* u.ref: um dict, pelas funções dict_* (na ordem de inserção) */
    CZ_OBJETO = 10,  /* u.ref: um objeto de uma extern class; o dado C++ por host->objeto_dado */
    CZ_NULO   = 11   /* o null de um T? */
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

/* Uma função registrada. A assinatura é a canônica do contrato, sem espaços (os tipos como na
 * Cinza, um parâmetro const com "const ", as classes sem o nome do módulo):
 * "distancia(f64,f64,f64,f64)->f64", "versao()->string", "soma(const list<f64>)->f64",
 * "acha(dict<string,i32>,string)->i32?", "abre(string)->Arquivo" */
typedef struct CzFuncao {
    uint32_t    tamanho;      /* sizeof(CzFuncao) */
    const char* assinatura;
    CzImpl      impl;
    void*       dado;         /* 1.1: devolvido por host->dado durante a chamada (um ponteiro, um
                                 índice): uma só CzImpl atende várias funções */
} CzFuncao;

/* Um método de uma extern class: args[0] é o objeto (o self), e depois os parâmetros. A
 * assinatura leva o nome da classe: "Indice.insere(string,f64,f64)->void" */
typedef struct CzMetodo {
    uint32_t    tamanho;      /* sizeof(CzMetodo) */
    const char* assinatura;
    CzImpl      impl;
    void*       dado;         /* 1.1: como o de CzFuncao */
} CzMetodo;

/* Uma extern class. O construtor ("Indice(i32)") recebe em args[0] o objeto novo, ainda vazio, e
 * nele põe o dado C++ com host->objeto_inicia; a partir daí a runtime cuida da vida do objeto e
 * chama destroi(dado) quando a última referência some (no fim do programa, os que restarem). */
typedef struct CzClasse {
    uint32_t        tamanho;       /* sizeof(CzClasse) */
    const char*     nome;          /* "Indice" */
    const char*     assinatura_construtor;
    CzImpl          construtor;
    void          (*destroi)(void* dado);
    uint32_t        n_metodos;
    const CzMetodo* metodos;
    void*           dado_construtor;   /* 1.1: o host->dado do construtor */
} CzClasse;

/* O que a runtime oferece à extensão (preenchido por ela; leia `tamanho` antes de usar um campo
 * acrescentado numa versão menor posterior) */
typedef struct CzHost {
    uint32_t    tamanho;
    uint16_t    abi_principal;
    uint16_t    abi_menor;
    uint64_t    recursos;       /* bits CZ_RECURSO_* (nenhum na 1.0) */
    const char* versao_cinza;   /* "0.11.0" */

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

    /* As listas. O que se lê de uma lista (um texto, uma lista de dentro) é emprestado até o fim
     * da chamada. As funções que mudam a lista recusam uma lista recebida num parâmetro const
     * (ou lida de dentro de uma), e conferem o tipo de cada valor posto. Devolvem 0 (deu certo)
     * ou outro valor (o erro já registrado na chamada: IndexError, ExtensionError...).
     * lista_nova: o tipo da lista como na Cinza ("list<i32>", "list<list<string>>"). */
    int64_t (*lista_tamanho)(const CzRef* lista);
    int32_t (*lista_le)(CzChamada* c, const CzRef* lista, int64_t i, CzValor* valor);
    CzRef*  (*lista_nova)(CzChamada* c, const char* tipo);
    int32_t (*lista_poe)(CzChamada* c, CzRef* lista, int64_t i, const CzValor* valor);
    int32_t (*lista_acrescenta)(CzChamada* c, CzRef* lista, const CzValor* valor);
    int32_t (*lista_remove)(CzChamada* c, CzRef* lista, int64_t i);

    /* Os dicts (as mesmas regras das listas). dict_le devolve 1 (achou), 0 (não achou) ou -1
     * (falhou); dict_item lê a i-ésima entrada, na ordem de inserção. dict_novo: "dict<string,i32>" */
    int64_t (*dict_tamanho)(const CzRef* dict);
    int32_t (*dict_le)(CzChamada* c, const CzRef* dict, const CzValor* chave, CzValor* valor);
    int32_t (*dict_item)(CzChamada* c, const CzRef* dict, int64_t i, CzValor* chave, CzValor* valor);
    CzRef*  (*dict_novo)(CzChamada* c, const char* tipo);
    int32_t (*dict_poe)(CzChamada* c, CzRef* dict, const CzValor* chave, const CzValor* valor);
    int32_t (*dict_remove)(CzChamada* c, CzRef* dict, const CzValor* chave);

    /* Os objetos das extern class. objeto_inicia: no construtor, o dado C++ do objeto novo
     * (args[0]). objeto_novo: um objeto da classe `classe` (o nome dela no contrato) com o dado,
     * para devolver (uma função fábrica). objeto_dado: o dado de um objeto, ou NULL. */
    int32_t (*objeto_inicia)(CzChamada* c, CzRef* objeto, void* dado);
    CzRef*  (*objeto_novo)(CzChamada* c, const char* classe, void* dado);
    void*   (*objeto_dado)(const CzRef* objeto);

    /* ── 1.1 (confira host->tamanho, ou declare minimo_menor = 1) ── */

    /* O `dado` registrado para a função, o método ou o construtor desta chamada (NULL se não há) */
    void*   (*dado)(CzChamada* c);

    /* As listas em lote: lê os `n` elementos a partir de `ini` em `valores` (as mesmas regras de
     * lista_le, numa chamada só — sem uma chamada por elemento), e acrescenta os `n` de `valores`
     * no fim (as regras de lista_acrescenta). Devolvem 0, ou outro valor com o erro registrado
     * (um trecho fora da lista é IndexError, e nada é lido). */
    int32_t (*lista_le_varios)(CzChamada* c, const CzRef* lista, int64_t ini, int64_t n, CzValor* valores);
    int32_t (*lista_acrescenta_varios)(CzChamada* c, CzRef* lista, const CzValor* valores, int64_t n);
} CzHost;

/* O que a extensão oferece à runtime (devolvido por cz_extensao_1; vive até o fim do processo) */
typedef struct CzExtensao {
    uint32_t        tamanho;        /* sizeof(CzExtensao) */
    uint16_t        abi_menor;      /* a CZ_ABI_MENOR com que foi compilada */
    uint16_t        minimo_menor;   /* a menor versão menor do host de que precisa */
    const char*     nome;           /* o do `nativo` do czm.mod: "geo" */
    uint32_t        n_funcoes;
    const CzFuncao* funcoes;
    uint32_t        n_classes;
    const CzClasse* classes;
} CzExtensao;

/* O ponto de entrada (a versão principal da ABI no nome) */
CZ_EXPORTA const CzExtensao* cz_extensao_1(const CzHost* host);

#ifdef __cplusplus
}
#endif

#endif /* CINZA_EXTENSAO_H */
