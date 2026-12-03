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
};

static const CzExtensao EXT = {
    sizeof(CzExtensao), CZ_ABI_MENOR, 0, NOME,
    sizeof FUNCOES / sizeof FUNCOES[0], FUNCOES, 0, NULL,
};

CZ_EXPORTA const CzExtensao* cz_extensao_1(const CzHost* host) {
    H = host;
    return &EXT;
}
