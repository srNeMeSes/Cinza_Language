/* Q15: a extensão de teste, em C puro (sem o SDK): a ABI 1 direto (extensoes/include/cinza/extensao.h).
 * O tests/run_tests.py a compila duas vezes: como geo (nativo/geo.dll|.so, o contrato geo.cinza) e,
 * com -DNOME="geo_errado", para o contrato de ../geo_errado, que não confere com ela. */
#include <cinza/extensao.h>
#include <math.h>
#include <string.h>

#ifndef NOME
#define NOME "geo"
#endif

static const CzHost* H;

static void falha(CzChamada* c, const char* tipo, const char* msg) { H->erro(c, tipo, msg, strlen(msg)); }

static int32_t distancia(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c;
    double dx = a[2].u.f64 - a[0].u.f64, dy = a[3].u.f64 - a[1].u.f64;
    r->tipo = CZ_F64;
    r->u.f64 = sqrt(dx * dx + dy * dy);
    return 0;
}

/* um texto novo, a partir de um recebido */
static int32_t saudacao(CzChamada* c, const CzValor* a, CzValor* r) {
    size_t n;
    const char* nome = H->texto_bytes(a[0].u.ref, &n);
    char buf[256];
    if (n > 200) {
        falha(c, NULL, "nome comprido demais");
        return 1;
    }
    memcpy(buf, "olá, ", 6);
    memcpy(buf + 6, nome, n);
    r->tipo = CZ_TEXTO;
    r->u.ref = H->texto_novo(c, buf, 6 + n);
    return r->u.ref ? 0 : 1;
}

/* devolve o próprio texto recebido (a runtime o segura de novo) */
static int32_t mesmo(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c;
    r->tipo = CZ_TEXTO;
    r->u.ref = a[0].u.ref;
    return 0;
}

/* um error declarado no contrato */
static int32_t latitude(CzChamada* c, const CzValor* a, CzValor* r) {
    if (a[0].u.f64 < -90 || a[0].u.f64 > 90) {
        falha(c, "ForaDoMapa", "latitude fora de [-90, 90]");
        return 1;
    }
    r->tipo = CZ_F64;
    r->u.f64 = a[0].u.f64;
    return 0;
}

static int32_t soma(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c;
    r->tipo = CZ_I64;
    r->u.i64 = a[0].u.i32 + a[1].u.i64;
    return 0;
}

static int32_t metade(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c;
    r->tipo = CZ_F32;
    r->u.f32 = a[0].u.f32 / 2;
    return 0;
}

static int32_t par(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c;
    r->tipo = CZ_BOOL;
    r->u.b = (a[0].u.i32 % 2) == 0;
    return 0;
}

/* falha sem chamar host->erro */
static int32_t falha_muda(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c; (void)a; (void)r;
    return 1;
}

/* um erro com um nome que o contrato não declara */
static int32_t erro_estranho(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)a; (void)r;
    falha(c, "Inventado", "o tipo não existe");
    return 1;
}

/* um número que não existe na Cinza */
static int32_t nao_finito(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c; (void)a;
    r->tipo = CZ_F64;
    r->u.f64 = sqrt(-1.0);
    return 0;
}

/* devolve o tipo errado (o contrato diz i32) */
static int32_t tipo_errado(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c; (void)a;
    r->tipo = CZ_F64;
    r->u.f64 = 1.5;
    return 0;
}

/* bytes que não são UTF-8 */
static int32_t texto_invalido(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)a;
    r->tipo = CZ_TEXTO;
    r->u.ref = H->texto_novo(c, "\xff\xfe", 2);
    return r->u.ref ? 0 : 1;
}

/* cria um texto e não o devolve: a runtime o solta (o CINZA_VAZAMENTOS confere) */
static int32_t nada(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)a; (void)r;
    H->texto_novo(c, "descartado", 10);
    return 0;
}

/* ── fase 3: coleções, opcionais, const ───────────────────────────────── */

static CzValor f64v(double d) { CzValor v; v.tipo = CZ_F64; v._reservado = 0; v.u.f64 = d; return v; }
static CzValor i32v(int32_t x) { CzValor v; v.tipo = CZ_I32; v._reservado = 0; v.u.i64 = 0; v.u.i32 = x; return v; }
static CzValor refv(uint32_t t, CzRef* r) { CzValor v; v.tipo = t; v._reservado = 0; v.u.ref = r; return v; }

/* soma uma const list<f64> */
static int32_t soma_lista(CzChamada* c, const CzValor* a, CzValor* r) {
    double s = 0;
    int64_t n = H->lista_tamanho(a[0].u.ref);
    for (int64_t i = 0; i < n; ++i) {
        CzValor e;
        if (H->lista_le(c, a[0].u.ref, i, &e)) return 1;
        s += e.u.f64;
    }
    *r = f64v(s);
    return 0;
}

/* dobra cada elemento de uma list<i32> (a mudança aparece para quem chamou) */
static int32_t dobra(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)r;
    int64_t n = H->lista_tamanho(a[0].u.ref);
    for (int64_t i = 0; i < n; ++i) {
        CzValor e;
        if (H->lista_le(c, a[0].u.ref, i, &e)) return 1;
        CzValor d = i32v(e.u.i32 * 2);
        if (H->lista_poe(c, a[0].u.ref, i, &d)) return 1;
    }
    CzValor extra = i32v(-1);
    return H->lista_acrescenta(c, a[0].u.ref, &extra);
}

/* tenta mudar uma const list<i32>: o host recusa */
static int32_t mexe_const(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)r;
    CzValor d = i32v(0);
    return H->lista_poe(c, a[0].u.ref, 0, &d);
}

/* as palavras de um texto (separadas por espaço), numa list<string> nova */
static int32_t palavras(CzChamada* c, const CzValor* a, CzValor* r) {
    size_t n;
    const char* s = H->texto_bytes(a[0].u.ref, &n);
    CzRef* l = H->lista_nova(c, "list<string>");
    if (!l) return 1;
    size_t i = 0;
    while (i < n) {
        while (i < n && s[i] == ' ') ++i;
        size_t j = i;
        while (j < n && s[j] != ' ') ++j;
        if (j > i) {
            CzRef* t = H->texto_novo(c, s + i, j - i);
            if (!t) return 1;
            CzValor v = refv(CZ_TEXTO, t);
            if (H->lista_acrescenta(c, l, &v)) return 1;
        }
        i = j;
    }
    *r = refv(CZ_LISTA, l);
    return 0;
}

/* quantas vezes cada texto aparece: um dict<string,i32> novo */
static int32_t conta(CzChamada* c, const CzValor* a, CzValor* r) {
    CzRef* d = H->dict_novo(c, "dict<string,i32>");
    if (!d) return 1;
    int64_t n = H->lista_tamanho(a[0].u.ref);
    for (int64_t i = 0; i < n; ++i) {
        CzValor k, atual;
        if (H->lista_le(c, a[0].u.ref, i, &k)) return 1;
        int32_t achou = H->dict_le(c, d, &k, &atual);
        if (achou < 0) return 1;
        CzValor novo = i32v(achou ? atual.u.i32 + 1 : 1);
        if (H->dict_poe(c, d, &k, &novo)) return 1;
    }
    *r = refv(CZ_DICT, d);
    return 0;
}

/* o valor de uma chave, ou null */
static int32_t busca(CzChamada* c, const CzValor* a, CzValor* r) {
    CzValor v;
    int32_t achou = H->dict_le(c, a[0].u.ref, &a[1], &v);
    if (achou < 0) return 1;
    if (!achou) { r->tipo = CZ_NULO; return 0; }
    *r = v;
    return 0;
}

/* as chaves, na ordem de inserção */
static int32_t chaves(CzChamada* c, const CzValor* a, CzValor* r) {
    CzRef* l = H->lista_nova(c, "list<string>");
    if (!l) return 1;
    int64_t n = H->dict_tamanho(a[0].u.ref);
    for (int64_t i = 0; i < n; ++i) {
        CzValor k, v;
        if (H->dict_item(c, a[0].u.ref, i, &k, &v)) return 1;
        if (H->lista_acrescenta(c, l, &k)) return 1;
    }
    *r = refv(CZ_LISTA, l);
    return 0;
}

/* um i32? */
static int32_t talvez(CzChamada* c, const CzValor* a, CzValor* r) {
    const char* t = a[0].tipo == CZ_NULO ? "nada" : (a[0].u.i32 > 0 ? "positivo" : "não positivo");
    CzRef* s = H->texto_novo(c, t, strlen(t));
    if (!s) return 1;
    *r = refv(CZ_TEXTO, s);
    return 0;
}

/* lê além do fim: o IndexError da runtime */
static int32_t fora(CzChamada* c, const CzValor* a, CzValor* r) {
    CzValor e;
    if (H->lista_le(c, a[0].u.ref, 99, &e)) return 1;
    *r = e;
    return 0;
}

/* põe um f64 numa list<i32>: o host recusa */
static int32_t tipo_lista_errado(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)r;
    CzValor v = f64v(1.5);
    return H->lista_acrescenta(c, a[0].u.ref, &v);
}

/* uma list<list<i32>> n x n, com i*n+j */
static int32_t matriz(CzChamada* c, const CzValor* a, CzValor* r) {
    CzRef* m = H->lista_nova(c, "list<list<i32>>");
    if (!m) return 1;
    for (int32_t i = 0; i < a[0].u.i32; ++i) {
        CzRef* linha = H->lista_nova(c, "list<i32>");
        if (!linha) return 1;
        for (int32_t j = 0; j < a[0].u.i32; ++j) {
            CzValor v = i32v(i * a[0].u.i32 + j);
            if (H->lista_acrescenta(c, linha, &v)) return 1;
        }
        CzValor l = refv(CZ_LISTA, linha);
        if (H->lista_acrescenta(c, m, &l)) return 1;
    }
    *r = refv(CZ_LISTA, m);
    return 0;
}

/* ── fase 3: as extern class ─────────────────────────────────────────── */

#include <stdlib.h>

static int32_t n_destruidos = 0;

typedef struct {
    char    nome[64];
    int32_t valor;
} Contador;

static void contador_destroi(void* d) {
    free(d);
    ++n_destruidos;
}

static Contador* contador_de(const char* nome, size_t n) {
    Contador* k = (Contador*)calloc(1, sizeof(Contador));
    if (!k) return NULL;
    if (n > sizeof k->nome - 1) n = sizeof k->nome - 1;
    memcpy(k->nome, nome, n);
    return k;
}

static int32_t contador_novo(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)r;
    size_t n;
    const char* nome = H->texto_bytes(a[1].u.ref, &n);
    Contador* k = contador_de(nome, n);
    if (!k) { falha(c, NULL, "sem memória"); return 1; }
    if (H->objeto_inicia(c, a[0].u.ref, k)) { free(k); return 1; }
    return 0;
}

static int32_t contador_soma(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c; (void)r;
    Contador* k = (Contador*)H->objeto_dado(a[0].u.ref);
    k->valor += a[1].u.i32;
    return 0;
}

static int32_t contador_valor(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c;
    *r = i32v(((Contador*)H->objeto_dado(a[0].u.ref))->valor);
    return 0;
}

static int32_t contador_nome(CzChamada* c, const CzValor* a, CzValor* r) {
    Contador* k = (Contador*)H->objeto_dado(a[0].u.ref);
    CzRef* s = H->texto_novo(c, k->nome, strlen(k->nome));
    if (!s) return 1;
    *r = refv(CZ_TEXTO, s);
    return 0;
}

/* uma fábrica: o objeto criado pela extensão (objeto_novo) */
static int32_t novo_contador(CzChamada* c, const CzValor* a, CzValor* r) {
    size_t n;
    const char* nome = H->texto_bytes(a[0].u.ref, &n);
    Contador* k = contador_de(nome, n);
    if (!k) { falha(c, NULL, "sem memória"); return 1; }
    k->valor = 100;
    CzRef* o = H->objeto_novo(c, "Contador", k);
    if (!o) { free(k); return 1; }
    *r = refv(CZ_OBJETO, o);
    return 0;
}

/* a soma dos valores de uma const list<Contador> */
static int32_t total(CzChamada* c, const CzValor* a, CzValor* r) {
    int32_t s = 0;
    int64_t n = H->lista_tamanho(a[0].u.ref);
    for (int64_t i = 0; i < n; ++i) {
        CzValor e;
        if (H->lista_le(c, a[0].u.ref, i, &e)) return 1;
        s += ((Contador*)H->objeto_dado(e.u.ref))->valor;
    }
    *r = i32v(s);
    return 0;
}

static int32_t destruidos(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c; (void)a;
    *r = i32v(n_destruidos);
    return 0;
}

/* SemNew: uma classe sem construtor, só com a fábrica */
static void semnew_destroi(void* d) { free(d); ++n_destruidos; }

static int32_t cria_sem_new(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)a;
    int32_t* x = (int32_t*)malloc(sizeof(int32_t));
    if (!x) { falha(c, NULL, "sem memória"); return 1; }
    *x = 7;
    CzRef* o = H->objeto_novo(c, "SemNew", x);
    if (!o) { free(x); return 1; }
    *r = refv(CZ_OBJETO, o);
    return 0;
}

static int32_t semnew_x(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)c;
    *r = i32v(*(int32_t*)H->objeto_dado(a[0].u.ref));
    return 0;
}

static const CzMetodo METODOS_CONTADOR[] = {
    {sizeof(CzMetodo), "Contador.soma(i32)->void", contador_soma},
    {sizeof(CzMetodo), "Contador.valor()->i32", contador_valor},
    {sizeof(CzMetodo), "Contador.nome()->string", contador_nome},
};

static const CzMetodo METODOS_SEMNEW[] = {
    {sizeof(CzMetodo), "SemNew.x()->i32", semnew_x},
};

static const CzClasse CLASSES[] = {
    {sizeof(CzClasse), "Contador", "Contador(string)", contador_novo, contador_destroi,
     sizeof METODOS_CONTADOR / sizeof METODOS_CONTADOR[0], METODOS_CONTADOR},
    {sizeof(CzClasse), "SemNew", NULL, NULL, semnew_destroi, 1, METODOS_SEMNEW},
};

static const CzFuncao FUNCOES[] = {
    {sizeof(CzFuncao), "distancia(f64,f64,f64,f64)->f64", distancia},
    {sizeof(CzFuncao), "saudacao(string)->string", saudacao},
    {sizeof(CzFuncao), "mesmo(string)->string", mesmo},
    {sizeof(CzFuncao), "latitude(f64)->f64", latitude},
    {sizeof(CzFuncao), "soma(i32,i64)->i64", soma},
    {sizeof(CzFuncao), "metade(f32)->f32", metade},
    {sizeof(CzFuncao), "par(i32)->bool", par},
    {sizeof(CzFuncao), "falha_muda()->void", falha_muda},
    {sizeof(CzFuncao), "erro_estranho()->void", erro_estranho},
    {sizeof(CzFuncao), "nao_finito()->f64", nao_finito},
    {sizeof(CzFuncao), "tipo_errado()->i32", tipo_errado},
    {sizeof(CzFuncao), "texto_invalido()->string", texto_invalido},
    {sizeof(CzFuncao), "nada(string)->void", nada},
    {sizeof(CzFuncao), "soma_lista(const list<f64>)->f64", soma_lista},
    {sizeof(CzFuncao), "dobra(list<i32>)->void", dobra},
    {sizeof(CzFuncao), "mexe_const(const list<i32>)->void", mexe_const},
    {sizeof(CzFuncao), "palavras(string)->list<string>", palavras},
    {sizeof(CzFuncao), "conta(const list<string>)->dict<string,i32>", conta},
    {sizeof(CzFuncao), "busca(const dict<string,i32>,string)->i32?", busca},
    {sizeof(CzFuncao), "chaves(const dict<string,i32>)->list<string>", chaves},
    {sizeof(CzFuncao), "talvez(i32?)->string", talvez},
    {sizeof(CzFuncao), "fora(const list<i32>)->i32", fora},
    {sizeof(CzFuncao), "tipo_lista_errado(list<i32>)->void", tipo_lista_errado},
    {sizeof(CzFuncao), "matriz(i32)->list<list<i32>>", matriz},
    {sizeof(CzFuncao), "novo_contador(string)->Contador", novo_contador},
    {sizeof(CzFuncao), "total(const list<Contador>)->i32", total},
    {sizeof(CzFuncao), "destruidos()->i32", destruidos},
    {sizeof(CzFuncao), "cria_sem_new()->SemNew", cria_sem_new},
};

static const CzExtensao EXT = {
    sizeof(CzExtensao), CZ_ABI_MENOR, 0, NOME,
    sizeof FUNCOES / sizeof FUNCOES[0], FUNCOES,
    sizeof CLASSES / sizeof CLASSES[0], CLASSES,
};

CZ_EXPORTA const CzExtensao* cz_extensao_1(const CzHost* host) {
    H = host;
    return &EXT;
}
