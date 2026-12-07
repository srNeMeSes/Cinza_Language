#ifndef CINZA_VALUE_H
#define CINZA_VALUE_H

#include "types.h"        // TypeInfo: o valor de type() (P1: o runtime não depende da AST)
#include "source_files.h" // C5: displayName
#include "gc_object.h"   // coleta de ciclos: contêineres rastreados
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <stdexcept>
#include <sstream>
#include <charconv>
#include <algorithm>

namespace cinza {

// ============================================================================
// FORWARD DECLARATIONS
// Necessário porque Value é recursivo: uma lista contém Values,
// um dict mapeia Value → Value, um par contém dois Values, etc.
// ============================================================================

struct CinzaList;
struct CinzaDict;
struct CinzaPair;
struct ClassInstance;

// ============================================================================
// DESCRITORES (P1, llvm/DESENHO.md 2.4)
//
// O que o runtime precisa saber de uma classe, struct ou enum, sem apontar para
// a AST: o código gerado, que os tem como constantes, é o dono dos descritores,
// que vivem até o fim do programa.
// Os nomes são os completos ("modulos.geom::Ponto"); as mensagens tiram o prefixo.
// ============================================================================
struct CzClasseDesc {
    std::string   nome;
    std::uint32_t indice = 0;   // na tabela de classes do backend (métodos, interfaces)
    std::uint32_t campos = 0;
    bool          rastreia = true;   // Q11: falso se o tipo é acíclico (fora da coleta de ciclos)
    // Q15: extern class — o objeto guarda, nos dois "campos", o dado C++ e a função que o destrói
    // (TYPE com o ponteiro), postos pela extensão; ao liberar o objeto, a runtime a chama
    bool          externa = false;
};
struct CzStructDesc {
    std::string              nome;
    std::vector<std::string> campos;   // na ordem da declaração (print, s.campo)
    bool                     rastreia = true;   // Q11: como em CzClasseDesc
};
struct CzEnumDesc {
    std::string              nome;
    std::vector<std::string> valores;
};

// Valor de enum: o descritor e o índice do valor. Não há i64 visível na
// linguagem: o índice só serve para comparar e ordenar chaves de dict.
struct EnumValue {
    const CzEnumDesc* desc  = nullptr;
    std::uint32_t     index = 0;
};
struct StructValue;
struct ErrorValue;

// P1 (llvm/DESENHO.md 2.2): string imutável com contagem. Antes o Value guardava
// um std::string por valor, e atribuir, passar ou pôr numa lista copiava o texto
// inteiro; agora copia só a referência. Não é rastreada pela coleta (não contém
// contêineres). O texto fica num std::string interno (o código nativo o lê só por
// funções do runtime, então o layout pode mudar sem afetar ninguém).
struct CzString : CzObjeto {
    const std::string texto;
    mutable std::uint64_t hash = 0;   // Q11: o hash do texto (chave de dict), calculado na primeira vez
    mutable std::int64_t  n_caracteres = -1;   // Q11: o tamanho em caracteres (code points), idem

    explicit CzString(const std::string& t) : CzObjeto(GcKind::String), texto(t) {}
    explicit CzString(std::string&& t) noexcept : CzObjeto(GcKind::String), texto(std::move(t)) {}
    std::uint64_t hashTexto() const noexcept;   // depois da Tabela (tabela::hashTexto)
    // O número de caracteres (o utf8::tamanho: os bytes que não são de continuação), guardado
    std::int64_t caracteres() const noexcept {
        if (n_caracteres < 0) {
            std::int64_t n = 0;
            for (char c : texto) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
            n_caracteres = n;
        }
        return n_caracteres;
    }
    bool ascii() const noexcept { return caracteres() == static_cast<std::int64_t>(texto.size()); }

    // Revisão bruta, itens 7 e 8: o byte onde começa o caractere `i` (0 <= i; de caracteres() em
    // diante, o fim do texto). Em ASCII é o próprio i; num texto com acentos, um índice criado no
    // primeiro uso guarda o byte de cada 32º caractere (~1/4 de byte por caractere), e achar o
    // caractere i anda no máximo 31 caracteres — antes, andava i: percorrer s[i] era quadrático
    static constexpr std::int64_t PASSO_DO_INDICE = 32;
    mutable std::unique_ptr<std::size_t[]> posicoes;
    std::size_t byteDoCaractere(std::int64_t i) const {
        if (ascii()) return static_cast<std::size_t>(i);
        if (i >= caracteres()) return texto.size();
        if (!posicoes) {
            posicoes = std::make_unique<std::size_t[]>(static_cast<std::size_t>(caracteres() / PASSO_DO_INDICE + 1));
            std::int64_t k = 0;
            for (std::size_t b = 0; b < texto.size(); ++b)
                if ((static_cast<unsigned char>(texto[b]) & 0xC0) != 0x80) {
                    if (k % PASSO_DO_INDICE == 0) posicoes[static_cast<std::size_t>(k / PASSO_DO_INDICE)] = b;
                    ++k;
                }
        }
        std::size_t b = posicoes[static_cast<std::size_t>(i / PASSO_DO_INDICE)];
        for (std::int64_t r = i % PASSO_DO_INDICE; r > 0; --r) {
            ++b;
            while (b < texto.size() && (static_cast<unsigned char>(texto[b]) & 0xC0) == 0x80) ++b;
        }
        return b;
    }
    // os bytes do caractere `i` (0 <= i < caracteres())
    std::string caractere(std::int64_t i) const {
        const std::size_t b = byteDoCaractere(i);
        std::size_t f = b + 1;
        while (f < texto.size() && (static_cast<unsigned char>(texto[f]) & 0xC0) == 0x80) ++f;
        return texto.substr(b, f - b);
    }
};

// ============================================================================
// VALUE
//
// Representa qualquer valor em memória durante a execução da Cinza.
// Todos os tipos da linguagem mapeiam para um Kind aqui.
//
// Semântica de cópia:
//   - I32, I64, F32, F64, STRING, BOOL, PAIR → value semantics (cópia por valor)
//   - STRUCT (C3)                      → value semantics: copiar clona os campos
//                                        (cópia rasa, ver Value(const Value&))
//   - LIST, DICT, INSTANCE             → reference semantics (Ref: contagem embutida, gc_object.h)
//
// A semântica de referência para coleções e instâncias garante que
// mutações (list.add(), campo = x) sejam visíveis para todos os
// "donos" do mesmo objeto — comportamento esperado em linguagens imperativas.
// ============================================================================

// P1 (llvm/DESENHO.md 2.3): a representação de um valor, 16 bytes, compatível
// com C — é o que vai atravessar a interface com o código nativo e o que as
// coleções guardam. Não tem construtor nem destrutor: quem a segura cuida da
// posse (o Value, abaixo, ou o código nativo).
struct CzValor {
    std::uint8_t  tipo;       // um Value::Kind
    std::uint8_t  _r[3];
    std::uint32_t extra;      // ENUM: o índice do valor
    union {
        std::int32_t  i32;
        std::int64_t  i64;
        float         f32;
        double        f64;
        std::uint8_t  b;
        CzObjeto*     obj;    // STRING, LIST, DICT, PAIR, INSTANCE, STRUCT, ERROR
        const void*   ptr;    // TYPE (TypeInfo*), ENUM (CzEnumDesc*)
    } u;
};
static_assert(sizeof(CzValor) == 16 && alignof(CzValor) == 8, "llvm/DESENHO.md 2.3");
static_assert(offsetof(CzValor, tipo) == 0 && offsetof(CzValor, extra) == 4 &&
              offsetof(CzValor, u) == 8, "llvm/DESENHO.md 2.3");

struct Value {
    enum class Kind : std::uint8_t {
        I64,         // inteiro de 64 bits (int64_t)
        F64,         // ponto flutuante de 64 bits (double, IEEE 754)
        STRING,
        BOOL,
        LIST,
        DICT,
        PAIR,
        INSTANCE,
        STRUCT,      // C3
        ERROR,       // C4: erro capturado em except / criado com Tipo("msg")
        TYPE,        // valor de type() e literal de tipo (i64, list<i64>, Pessoa)
        ENUM,        // valor de enum (Cor.Verde): a declaração e o índice do valor
        I32,         // inteiro de 32 bits (int32_t) — no fim, para não mudar a ordem dos demais
        F32,         // ponto flutuante de 32 bits (float, IEEE 754)
        // VOID_VAL: valor técnico interno do runtime.
        // Usos legítimos: retorno de funções void, ausência de valor em
        // caminhos internos da runtime.
        // NÃO representa variável não-inicializada do usuário — a linguagem
        // não possui estados UNBOUND. Toda variável não-coleção chega ao
        // runtime com um valor concreto avaliado pelo inicializador obrigatório.
        VOID_VAL,
        NULO         // Q1b: o null de um T? (a ausência de um valor válido ou conhecido)
    };

    // P1: o valor, no formato C (o antigo std::variant saiu). O Value é o dono:
    // copiar faz retain do objeto (e clona o struct), destruir faz release.
    CzValor v;

    // Os kinds que guardam um objeto do runtime (o ponteiro em u.obj, com posse)
    static constexpr bool guardaObjeto(Kind k) noexcept {
        constexpr unsigned mascara = (1u << static_cast<unsigned>(Kind::STRING)) |
            (1u << static_cast<unsigned>(Kind::LIST)) | (1u << static_cast<unsigned>(Kind::DICT)) |
            (1u << static_cast<unsigned>(Kind::PAIR)) | (1u << static_cast<unsigned>(Kind::INSTANCE)) |
            (1u << static_cast<unsigned>(Kind::STRUCT)) | (1u << static_cast<unsigned>(Kind::ERROR));
        return (mascara >> static_cast<unsigned>(k)) & 1u;
    }

    // ── Construtores convenientes ─────────────────────────────────────────

    Value() noexcept { poe(Kind::VOID_VAL); v.u.i64 = 0; }
    // Q1b: o null de um T?
    static Value nulo() noexcept { Value r; r.poe(Kind::NULO); return r; }
    bool isNull() const noexcept { return kind() == Kind::NULO; }

    explicit Value(std::int64_t x) noexcept { poe(Kind::I64); v.u.i64 = x; }
    // int do C++ (literais do próprio runtime: Value(0)) é i64; i32 só por Value::i32
    explicit Value(int x) noexcept          : Value(static_cast<std::int64_t>(x)) {}
    explicit Value(double x) noexcept       { poe(Kind::F64); v.u.f64 = x; }
    explicit Value(const std::string& s)    : Value(novo<CzString>(s)) {}
    explicit Value(std::string&& s)         : Value(novo<CzString>(std::move(s))) {}
    // A11: sem este construtor, Value("x") escolhia a conversão padrão
    // const char* → bool e virava BOOL true
    explicit Value(const char* s)           : Value(novo<CzString>(std::string(s))) {}
    explicit Value(bool x) noexcept         { poe(Kind::BOOL); v.u.i64 = 0; v.u.b = x ? 1 : 0; }
    explicit Value(Ref<CzString> o) noexcept;
    explicit Value(Ref<CinzaList> o) noexcept;
    explicit Value(Ref<CinzaDict> o) noexcept;
    explicit Value(Ref<CinzaPair> o) noexcept;
    explicit Value(Ref<ClassInstance> o) noexcept;
    explicit Value(Ref<StructValue> o) noexcept;
    explicit Value(Ref<ErrorValue> o) noexcept;
    explicit Value(const TypeInfo* t) noexcept  { poe(Kind::TYPE); v.u.ptr = t; }
    explicit Value(EnumValue e) noexcept        { poe(Kind::ENUM); v.u.ptr = e.desc; v.extra = e.index; }

    // ── Cópia (C3) ────────────────────────────────────────────────────────
    // struct é valor: copiar um Value que guarda struct clona os campos. É
    // cópia rasa: list/dict/objetos dentro dele continuam compartilhados,
    // porque copiar esses Values copia só o ponteiro. Assim toda atribuição,
    // argumento, return e .add() copia o struct sem código extra.
    // Mover não clona.
    // Q11: em linha (o clone do struct, o caminho raro, é uma chamada: clonaStruct)
    [[gnu::always_inline]] Value(const Value& other);
    [[gnu::always_inline]] Value& operator=(const Value& other);
    Value(Value&& o) noexcept : v(o.v) { o.poe(Kind::VOID_VAL); o.v.u.i64 = 0; }
    // Q11: inteiro em linha — toda escrita de um Value passa por aqui, e o g++ o partia em dois (o
    // teste inline, o corpo numa chamada)
    [[gnu::always_inline]] Value& operator=(Value&& o) noexcept {
        if (this != &o) [[likely]] {
            const CzValor velho = v;
            v = o.v;
            o.poe(Kind::VOID_VAL);
            o.v.u.i64 = 0;
            solta(velho);
        }
        return *this;
    }
    ~Value() { solta(v); }

    // Os tipos de 32 bits têm fábrica com nome: o construtor Value(int) do C++ é i64
    static Value i32(std::int32_t x) noexcept { Value r; r.v.tipo = static_cast<std::uint8_t>(Kind::I32); r.v.u.i64 = 0; r.v.u.i32 = x; return r; }
    static Value f32(float x) noexcept        { Value r; r.v.tipo = static_cast<std::uint8_t>(Kind::F32); r.v.u.i64 = 0; r.v.u.f32 = x; return r; }

    // ── Kind ──────────────────────────────────────────────────────────────
    // A11: guardado junto do valor, e só os construtores o escrevem: nunca
    // diverge do valor guardado.
    Kind kind() const noexcept { return static_cast<Kind>(v.tipo); }

    // ── Acessores tipados ─────────────────────────────────────────────────
    // Conferem o kind (como o std::get antes): acesso com o tipo errado é erro
    // interno, nunca comportamento indefinido. Os objetos saem como ponteiro
    // sem posse: válido enquanto este Value não mudar.

    // Inteiro de qualquer largura como int64 (i32 → i64 é exato): a promoção
    // dentro da família não precisa de conversão para ser lida
    std::int64_t asInt() const {
        if (kind() == Kind::I32) return v.u.i32;
        confere(Kind::I64);
        return v.u.i64;
    }
    // Ponto flutuante de qualquer largura como double (f32 → f64 é exato)
    double asFloat() const {
        if (kind() == Kind::F32) return v.u.f32;
        confere(Kind::F64);
        return v.u.f64;
    }
    std::int32_t asI32() const { confere(Kind::I32); return v.u.i32; }
    float        asF32() const { confere(Kind::F32); return v.u.f32; }

    bool isInteger() const { const Kind k = kind(); return k == Kind::I64 || k == Kind::I32; }
    bool isFloat()   const { const Kind k = kind(); return k == Kind::F64 || k == Kind::F32; }
    bool isNumber()  const { return isInteger() || isFloat(); }
    // Número de qualquer tipo como double (ordenação, Math): só para leitura
    double asNumber() const { return isInteger() ? static_cast<double>(asInt()) : asFloat(); }
    bool        asBool()     const { confere(Kind::BOOL); return v.u.b != 0; }
    const std::string& asString() const;

    CinzaList* asList() const;
    CinzaDict* asDict() const;
    CinzaPair* asPair() const;
    ClassInstance* asInstance() const;
    StructValue* asStruct() const;
    ErrorValue* asError() const;
    const TypeInfo* asType()    const { confere(Kind::TYPE);     return static_cast<const TypeInfo*>(v.u.ptr); }
    EnumValue      asEnum()     const {
        confere(Kind::ENUM);
        return EnumValue{static_cast<const CzEnumDesc*>(v.u.ptr), v.extra};
    }
    // O objeto do runtime guardado (STRING...ERROR), ou nulo
    CzObjeto* objeto() const noexcept { return guardaObjeto(kind()) ? v.u.obj : nullptr; }

    // P3: a fronteira com o código nativo (llvm/DESENHO.md 2.3), sempre explícita.
    // `empresta`: um Value novo a partir de um CzValor que outro segura (retain; um
    // struct é clonado, como em toda cópia). `toma`: assume a posse (+1) de um CzValor,
    // sem mexer na contagem. `entrega`: devolve o CzValor com a posse e fica vazio.
    static Value empresta(const CzValor& c);
    static Value toma(const CzValor& c) noexcept { Value r; r.v = c; return r; }
    CzValor entrega() noexcept {
        const CzValor c = v;
        poe(Kind::VOID_VAL);
        v.u.i64 = 0;
        return c;
    }

    // ── Utilitário de display ─────────────────────────────────────────────

    std::string toString() const;

    // ── Operadores de comparação (necessários para dict key e ==) ─────────
    //
    // Ordem total pelo Kind; dentro da mesma família numérica (i32/i64 ou
    // f32/f64), pelo valor, como se fosse o mesmo tipo

    bool operator==(const Value& other) const;
    bool operator< (const Value& other) const;
    bool menorGeral(const Value& other) const;   // Q11: o caminho geral do <, fora de linha
    bool operator!=(const Value& other) const { return !(*this == other); }
    bool operator<=(const Value& other) const { return !(other < *this);  }
    bool operator> (const Value& other) const { return other < *this;     }
    bool operator>=(const Value& other) const { return !(*this < other);  }

private:
    void poe(Kind k) noexcept {
        v.tipo = static_cast<std::uint8_t>(k);
        v._r[0] = v._r[1] = v._r[2] = 0;
        v.extra = 0;
    }
    void adota(Kind k, CzObjeto* o) noexcept { poe(k); v.u.obj = o; }
    [[gnu::always_inline]] static void solta(const CzValor& x) noexcept {
        if (guardaObjeto(static_cast<Kind>(x.tipo)) && x.u.obj) czRelease(x.u.obj);
    }
    void confere(Kind k) const {
        if (kind() != k) [[unlikely]] falhaTipo();
    }
    // Fria e fora de linha: o teste dos acessores fica no caminho quente sem o throw
    [[noreturn, gnu::noinline, gnu::cold]] static void falhaTipo() {
        throw std::logic_error("erro interno: valor de tipo inesperado no runtime");
    }
};
static_assert(sizeof(Value) == 16, "o Value é o CzValor com posse");

// ============================================================================
// TIPOS DE COLEÇÃO
// Definidos APÓS Value para que Value seja completo quando são usados.
// ============================================================================

// Q11: os campos de um objeto ou struct DENTRO dele — o número e, logo depois, os N Value, na
// mesma alocação (novoComCampos): um objeto custa uma alocação, não duas (ele e o vetor), e o
// campo i fica num deslocamento fixo (o código nativo o lê sem carregar ponteiro). `Campos` é
// sempre o último membro do objeto; a interface é a de um vetor de tamanho fixo.
class Campos {
    std::uint64_t n_ = 0;
    // o endereço logo depois do contador, por um inteiro: o g++ acompanha `this + 1` como o fim
    // do objeto e acusaria (-Wstringop-overflow) a escrita na área que veio junto na alocação
    Value* base() const noexcept {
        return reinterpret_cast<Value*>(reinterpret_cast<std::uintptr_t>(this) + sizeof(Campos));
    }

public:
    explicit Campos(std::size_t n) noexcept : n_(n) {
        for (std::size_t i = 0; i < n; ++i) ::new (static_cast<void*>(base() + i)) Value();
    }
    // os campos já como cópia de origem[0..n) (o clone de um struct, o NEWSTRUCT): uma passada só
    Campos(std::size_t n, const Value* origem) : n_(0) {
        try {
            for (std::size_t i = 0; i < n; ++i, ++n_) ::new (static_cast<void*>(base() + i)) Value(origem[i]);
        } catch (...) {   // o destrutor não roda num objeto incompleto: solta os já copiados
            for (std::size_t i = 0; i < n_; ++i) base()[i].~Value();
            throw;
        }
    }
    ~Campos() { for (std::size_t i = 0; i < n_; ++i) base()[i].~Value(); }
    Campos(const Campos&) = delete;
    Campos& operator=(const Campos&) = delete;

    std::size_t  size() const noexcept { return static_cast<std::size_t>(n_); }
    bool         empty() const noexcept { return n_ == 0; }
    Value&       operator[](std::size_t i) noexcept { return base()[i]; }
    const Value& operator[](std::size_t i) const noexcept { return base()[i]; }
    Value*       begin() noexcept { return base(); }
    Value*       end() noexcept { return base() + n_; }
    const Value* begin() const noexcept { return base(); }
    const Value* end() const noexcept { return base() + n_; }
    // grava os primeiros campos a partir de [a, b) (b - a <= size())
    template <typename It>
    void assign(It a, It b) {
        for (std::size_t i = 0; a != b && i < n_; ++a, ++i) base()[i] = *a;
    }
};
static_assert(sizeof(Campos) == 8 && alignof(Campos) == 8, "os Value começam logo depois do contador");

// Cria um objeto ou struct com n campos (vazios) na mesma alocação (os construtores não lançam)
template <typename T, typename D>
Ref<T> novoComCampos(std::size_t n, D desc) {
    void* mem = aloca::pega(sizeof(T) + n * sizeof(Value));
    return Ref<T>::adota(::new (mem) T(n, desc));
}
// Idem, com os campos copiados de origem[0..n)
template <typename T, typename D>
Ref<T> novoComCampos(std::size_t n, D desc, const Value* origem) {
    void* mem = aloca::pega(sizeof(T) + n * sizeof(Value));
    try {
        return Ref<T>::adota(::new (mem) T(n, desc, origem));
    } catch (...) {   // a cópia de um struct dentro pode faltar memória
        aloca::solta(mem, sizeof(T) + n * sizeof(Value));
        throw;
    }
}

// ============================================================================
// TABELA DO DICT (Q11, decisão do autor de 2026-11-24: o dict deixa de ser ordenado pela chave)
//
// Como o dict do Python moderno: as entradas num vetor denso, NA ORDEM DE INSERÇÃO (é a ordem do
// print, do for, de keys() e das funções do Dicts), e um índice de hash (endereçamento aberto,
// sondagem linear, tamanho potência de 2, ocupação até 2/3) com a posição de cada uma. Trocar o
// valor de uma chave não a move; remover deixa um buraco (a chave vira void) e uma lápide no
// índice; a próxima reorganização compacta. A chave só pode ser i32, i64, string, bool ou enum
// (spec 3): o hash de um inteiro é pelo valor (i32 e i64 iguais têm o mesmo), o de uma string
// fica guardado nela (CzString::hash).
// ============================================================================
namespace tabela {
inline std::uint64_t mistura(std::uint64_t x) noexcept {   // o finalizador do splitmix64
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27; x *= 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
inline std::uint64_t hashTexto(const std::string& s) noexcept {
    std::uint64_t h = 0x9E3779B97F4A7C15ULL ^ s.size();
    std::size_t i = 0;
    for (; i + 8 <= s.size(); i += 8) {
        std::uint64_t w;
        std::memcpy(&w, s.data() + i, 8);
        h = mistura(h ^ w);
    }
    std::uint64_t resto = 0;
    std::memcpy(&resto, s.data() + i, s.size() - i);
    return mistura(h ^ resto ^ 0xA5);
}
}  // namespace tabela

class Tabela {
public:
    struct Entrada { Value first; Value second; };   // first void: um buraco (removida)

private:
    std::vector<Entrada>       entradas_;   // na ordem de inserção, com buracos
    std::vector<std::uint64_t> hashes_;     // o hash de cada entrada
    std::vector<std::int32_t>  indice_;     // VAZIO, LAPIDE ou a posição em entradas_
    std::size_t                vivas_ = 0;
    static constexpr std::int32_t VAZIO = -1, LAPIDE = -2;

    static bool buraco(const Entrada& e) noexcept { return e.first.kind() == Value::Kind::VOID_VAL; }

public:
    static std::uint64_t hashDe(const Value& k) {
        using K = Value::Kind;
        switch (k.kind()) {
            case K::I32: case K::I64: return tabela::mistura(static_cast<std::uint64_t>(k.asInt()));
            case K::BOOL:   return tabela::mistura(k.asBool() ? 0x51ED : 0x51EC);
            case K::STRING: return static_cast<const CzString*>(k.objeto())->hashTexto();
            case K::ENUM:   return tabela::mistura(reinterpret_cast<std::uintptr_t>(k.asEnum().desc) ^
                                                   (static_cast<std::uint64_t>(k.asEnum().index) << 48));
            default:        return static_cast<std::uint64_t>(k.kind());   // não é chave (só por segurança)
        }
    }
    static bool chaveIgual(const Value& a, const Value& b) {
        using K = Value::Kind;
        if (a.kind() == b.kind()) {
            switch (a.kind()) {
                case K::I32: case K::I64: return a.asInt() == b.asInt();
                case K::BOOL: return a.asBool() == b.asBool();
                case K::STRING: return a.objeto() == b.objeto() || a.asString() == b.asString();
                default: return a == b;
            }
        }
        return a.isInteger() && b.isInteger() && a.asInt() == b.asInt();
    }

    // ── iteração: as entradas vivas, na ordem de inserção (for (auto& [k, v] : t)) ──
    template <typename E, typename V>
    struct Iter {
        V* v; std::size_t i;
        void pula() { while (i < v->size() && buraco((*v)[i])) ++i; }
        E& operator*() const { return (*v)[i]; }
        E* operator->() const { return &(*v)[i]; }
        Iter& operator++() { ++i; pula(); return *this; }
        bool operator!=(const Iter& o) const { return i != o.i; }
        bool operator==(const Iter& o) const { return i == o.i; }
    };
    using iterator       = Iter<Entrada, std::vector<Entrada>>;
    using const_iterator = Iter<const Entrada, const std::vector<Entrada>>;
    iterator begin() { iterator it{&entradas_, 0}; it.pula(); return it; }
    iterator end() { return {&entradas_, entradas_.size()}; }
    const_iterator begin() const { const_iterator it{&entradas_, 0}; it.pula(); return it; }
    const_iterator end() const { return {&entradas_, entradas_.size()}; }

    std::size_t size() const noexcept { return vivas_; }
    bool empty() const noexcept { return vivas_ == 0; }
    void clear() {
        // as entradas saem antes de soltá-las: um destrutor que volte a este dict o vê vazio
        std::vector<Entrada> velhas;
        velhas.swap(entradas_);
        hashes_.clear();
        indice_.clear();
        vivas_ = 0;
    }

    // A entrada da chave, ou nulo
    Entrada* find(const Value& k) { return achar(k, hashDe(k)); }
    const Entrada* find(const Value& k) const { return const_cast<Tabela*>(this)->achar(k, hashDe(k)); }
    bool contem(const Value& k) const { return find(k) != nullptr; }

    // Grava (troca o valor de uma chave que existe, no mesmo lugar; senão, insere no fim)
    void poe(const Value& k, const Value& v) {
        const std::uint64_t h = hashDe(k);
        if (Entrada* e = achar(k, h)) { e->second = v; return; }
        insere(k, v, h);
    }
    // Insere só se a chave não existe; devolve false se já existia (e não muda nada)
    bool insereSeNova(const Value& k, const Value& v) {
        const std::uint64_t h = hashDe(k);
        if (achar(k, h)) return false;
        insere(k, v, h);
        return true;
    }
    // Remove a chave; devolve o valor (void se não existia: veja `tinha`)
    bool remove(const Value& k, Value* valor = nullptr) {
        if (indice_.empty()) return false;
        const std::uint64_t h = hashDe(k);
        const std::size_t mascara = indice_.size() - 1;
        for (std::size_t s = h & mascara;; s = (s + 1) & mascara) {
            const std::int32_t p = indice_[s];
            if (p == VAZIO) return false;
            if (p == LAPIDE) continue;
            Entrada& e = entradas_[static_cast<std::size_t>(p)];
            if (hashes_[static_cast<std::size_t>(p)] == h && chaveIgual(e.first, k)) {
                indice_[s] = LAPIDE;
                Entrada morta = std::move(e);   // solta depois de a tabela estar coerente
                e.first = Value();
                e.second = Value();
                --vivas_;
                if (valor) *valor = std::move(morta.second);
                return true;
            }
        }
    }

private:
    Entrada* achar(const Value& k, std::uint64_t h) {
        if (indice_.empty()) return nullptr;
        const std::size_t mascara = indice_.size() - 1;
        for (std::size_t s = h & mascara;; s = (s + 1) & mascara) {
            const std::int32_t p = indice_[s];
            if (p == VAZIO) return nullptr;
            if (p == LAPIDE) continue;
            if (hashes_[static_cast<std::size_t>(p)] == h && chaveIgual(entradas_[static_cast<std::size_t>(p)].first, k))
                return &entradas_[static_cast<std::size_t>(p)];
        }
    }
    void insere(const Value& k, const Value& v, std::uint64_t h) {
        // a ocupação conta as entradas com buracos (as lápides seguem no índice até reorganizar)
        if ((entradas_.size() + 1) * 3 > indice_.size() * 2) reorganiza();
        entradas_.push_back({k, v});
        hashes_.push_back(h);
        const std::size_t mascara = indice_.size() - 1;
        std::size_t s = h & mascara;
        while (indice_[s] >= 0) s = (s + 1) & mascara;   // a primeira posição vazia ou lápide
        indice_[s] = static_cast<std::int32_t>(entradas_.size() - 1);
        ++vivas_;
    }
    // Compacta os buracos e refaz o índice no tamanho para as vivas (o dobro, com folga)
    void reorganiza() {
        if (vivas_ != entradas_.size()) {
            std::size_t j = 0;
            for (std::size_t i = 0; i < entradas_.size(); ++i) {
                if (buraco(entradas_[i])) continue;
                if (i != j) { entradas_[j] = std::move(entradas_[i]); hashes_[j] = hashes_[i]; }
                ++j;
            }
            entradas_.resize(j);
            hashes_.resize(j);
        }
        // como no Python: o índice com três vezes as vivas (folga até a próxima, a 2/3)
        std::size_t cap = 8;
        while (cap < vivas_ * 3) cap *= 2;
        indice_.assign(cap, VAZIO);
        const std::size_t mascara = cap - 1;
        for (std::size_t i = 0; i < entradas_.size(); ++i) {
            std::size_t s = hashes_[i] & mascara;
            while (indice_[s] != VAZIO) s = (s + 1) & mascara;
            indice_[s] = static_cast<std::int32_t>(i);
        }
    }
};
using Entradas = Tabela;

inline std::uint64_t CzString::hashTexto() const noexcept {
    if (hash == 0) hash = tabela::hashTexto(texto) | 1;   // nunca 0 (0 é "ainda não calculado")
    return hash;
}

// Lista homogênea: list<T>
struct CinzaList : GcObject {
    std::vector<Value> elements;

    CinzaList() : GcObject(GcKind::List) {}
    explicit CinzaList(std::vector<Value> elems)
        : GcObject(GcKind::List), elements(std::move(elems)) {}
};

// Dicionário: dict<K, V> — Q11: a Tabela (ordem de inserção, índice de hash)
struct CinzaDict : GcObject {
    Entradas entries;

    CinzaDict() : GcObject(GcKind::Dict) {}
};

// Par imutável nos campos, mas o todo pode ser reatribuído: pair<A, B>
struct CinzaPair : GcObject {
    Value first;
    Value second;

    CinzaPair() : GcObject(GcKind::Pair) {}
    CinzaPair(Value f, Value s) : GcObject(GcKind::Pair), first(std::move(f)), second(std::move(s)) {}
};

// ============================================================================
// CLASS INSTANCE
//
// Representa um objeto instanciado com `new NomeClasse(...)`.
// Carrega:
//   - desc (no cabeçalho): o CzClasseDesc — nome (mensagens, type()) e o
//                 índice da classe no backend (métodos, interfaces)
//   - fields:     valores dos campos, na ordem da declaração (B2: o
//                 semântico anota o índice em cada acesso)
// ============================================================================

struct ClassInstance : GcObject {
    Campos fields;   // Q11: o último membro — os campos vêm logo depois, na mesma alocação

    // só por novoComCampos (a área dos campos vem junto)
    ClassInstance(std::size_t n, const CzClasseDesc* d) noexcept
        : GcObject(GcKind::Instance, !d || d->rastreia), fields(n) { desc = d; }
    static void* operator new(std::size_t) = delete;
    std::size_t tamanhoAlocado() const noexcept { return sizeof(ClassInstance) + fields.size() * sizeof(Value); }

    const CzClasseDesc* classe() const { return static_cast<const CzClasseDesc*>(desc); }
};

// ============================================================================
// STRUCT VALUE (C3)
//
// Valor de um struct: os campos na ordem da declaração. O descritor (desc, no
// cabeçalho) dá os nomes (para `s.campo` e para o print). Diferente de
// ClassInstance, é copiado a cada cópia do Value que o guarda.
// ============================================================================

struct StructValue : GcObject {
    Campos fields;   // Q11: o último membro — os campos vêm logo depois, na mesma alocação

    // só por novoComCampos (a área dos campos vem junto); a cópia é o clona
    StructValue(std::size_t n, const CzStructDesc* d) noexcept
        : GcObject(GcKind::Struct, !d || d->rastreia), fields(n) { desc = d; }
    StructValue(std::size_t n, const CzStructDesc* d, const Value* origem)
        : GcObject(GcKind::Struct, !d || d->rastreia), fields(n, origem) { desc = d; }
    static void* operator new(std::size_t) = delete;
    StructValue(const StructValue&) = delete;
    std::size_t tamanhoAlocado() const noexcept { return sizeof(StructValue) + fields.size() * sizeof(Value); }
    // A cópia de um struct (spec 5.1): os campos copiados um a um (cópia rasa; um struct dentro
    // é clonado também, pela cópia do Value)
    static Ref<StructValue> clona(const StructValue& s) {
        return novoComCampos<StructValue>(s.fields.size(), s.tipo(), s.fields.begin());
    }

    const CzStructDesc* tipo() const { return static_cast<const CzStructDesc*>(desc); }

    // Índice do campo pelo nome, ou -1
    int indexOf(const std::string& name) const {
        if (!tipo()) return -1;
        for (size_t i = 0; i < tipo()->campos.size(); ++i)
            if (tipo()->campos[i] == name) return static_cast<int>(i);
        return -1;
    }
};

// ============================================================================
// ERROR VALUE (C4)
//
// Um erro como valor da linguagem: `e` em `except (ValueError e)`, ou o
// resultado de `ValueError("mensagem")`. Campos somente leitura: e.kind,
// e.message, e.line, e.column. Compartilhado (imutável), como um objeto.
// ============================================================================

struct ErrorValue : CzObjeto {   // P1: objeto com contagem (não rastreado: não forma ciclo)
    ErrorValue() noexcept : CzObjeto(GcKind::Error) {}
    std::string  kind;      // "ValueError", "SaldoInsuficiente", "Error"...
    std::string  message;
    std::int64_t line   = 0;
    std::int64_t column = 0;
    std::vector<std::string> trace;   // stack trace de onde o erro surgiu (rethrow o mantém)
    int          file_id = 0;         // C5: arquivo onde surgiu (0 = principal)
};

// Construtores e acessores que precisam dos tipos completos (P1)
inline Value::Value(Ref<CzString> o) noexcept { adota(Kind::STRING, static_cast<CzObjeto*>(o.solta())); }
inline Value::Value(Ref<CinzaList> o) noexcept { adota(Kind::LIST, static_cast<CzObjeto*>(o.solta())); }
inline Value::Value(Ref<CinzaDict> o) noexcept { adota(Kind::DICT, static_cast<CzObjeto*>(o.solta())); }
inline Value::Value(Ref<CinzaPair> o) noexcept { adota(Kind::PAIR, static_cast<CzObjeto*>(o.solta())); }
inline Value::Value(Ref<ClassInstance> o) noexcept { adota(Kind::INSTANCE, static_cast<CzObjeto*>(o.solta())); }
inline Value::Value(Ref<StructValue> o) noexcept { adota(Kind::STRUCT, static_cast<CzObjeto*>(o.solta())); }
inline Value::Value(Ref<ErrorValue> o) noexcept { adota(Kind::ERROR, static_cast<CzObjeto*>(o.solta())); }
inline const std::string& Value::asString() const {
    confere(Kind::STRING);
    return static_cast<const CzString*>(v.u.obj)->texto;
}
inline CinzaList* Value::asList() const { confere(Kind::LIST); return static_cast<CinzaList*>(v.u.obj); }
inline CinzaDict* Value::asDict() const { confere(Kind::DICT); return static_cast<CinzaDict*>(v.u.obj); }
inline CinzaPair* Value::asPair() const { confere(Kind::PAIR); return static_cast<CinzaPair*>(v.u.obj); }
inline ClassInstance* Value::asInstance() const { confere(Kind::INSTANCE); return static_cast<ClassInstance*>(v.u.obj); }
inline StructValue* Value::asStruct() const { confere(Kind::STRUCT); return static_cast<StructValue*>(v.u.obj); }
inline ErrorValue* Value::asError() const { confere(Kind::ERROR); return static_cast<ErrorValue*>(v.u.obj); }

// Q11: o clone de um struct, fora de linha — o construtor de cópia do Value está em todo lugar
// (na runtime inteira), e o caminho comum dele é só o retain
[[gnu::noinline]] inline CzObjeto* clonaStruct(const StructValue& s) {
    return static_cast<CzObjeto*>(StructValue::clona(s).solta());
}

inline Value::Value(const Value& other) : v(other.v) {
    if (other.kind() == Kind::STRUCT) {
        // clona; campos copiados um a um
        v.u.obj = clonaStruct(*other.asStruct());
    } else if (guardaObjeto(kind())) {
        czRetain(v.u.obj);
    }
}

inline Value Value::empresta(const CzValor& c) {
    Value alheio;   // não é dono de c: desarmado antes de ser destruído, mesmo se a cópia falhar
    alheio.v = c;
    struct Desarma {
        Value& x;
        ~Desarma() { x.poe(Kind::VOID_VAL); x.v.u.i64 = 0; }
    } desarma{alheio};
    return Value(alheio);
}

inline Value& Value::operator=(const Value& other) {
    if (this == &other) return *this;
    const Kind k = other.kind();
    if (k == Kind::STRUCT) {   // clona antes de soltar o antigo
        Value copia(other);
        return *this = std::move(copia);
    }
    if (guardaObjeto(k)) czRetain(other.v.u.obj);   // retain do novo antes do release do antigo
    const CzValor velho = v;
    v = other.v;
    solta(velho);
    return *this;
}

// ============================================================================
// VALUE — IMPLEMENTAÇÕES INLINE
// (definidas aqui porque dependem de CinzaList/Dict/Pair/ClassInstance)
// ============================================================================

// P1b: a igualdade não é recursiva. Contêineres (list, dict, pair, struct) dentro de
// contêineres podem estar aninhados a qualquer profundidade (struct No { list<No> f; }),
// e a recursão do C++ estourava a pilha do sistema com centenas de milhares de níveis;
// os pares a comparar vão numa pilha explícita, no heap.
namespace detail {
// Revisão bruta, item 2: um struct pode conter a si mesmo por uma lista ou um dict (s.filhos.add(s)),
// e então a comparação nunca terminava. Os pares de listas e de dicts já em comparação ficam aqui:
// um par que volta é igual (se diferissem, a diferença aparece na primeira visita) — todo ciclo
// passa por uma lista ou um dict, porque struct e pair não contêm a si mesmos por valor
using ParesVistos = std::set<std::pair<const void*, const void*>>;

// Compara a e b sem descer: devolve false se já diferem; se são contêineres do mesmo
// tipo e tamanho, empilha os pares de filhos a comparar
inline bool igualRaso(const Value& a, const Value& b,
                      std::vector<std::pair<const Value*, const Value*>>& pendentes, ParesVistos& vistos) {
    using Kind = Value::Kind;
    // o mesmo contêiner é igual a si mesmo (não há NaN): também o atalho de `a == a` num ciclo
    if (a.kind() == b.kind() && a.objeto() && a.objeto() == b.objeto()) return true;
    if ((a.kind() == Kind::LIST || a.kind() == Kind::DICT) && a.kind() == b.kind() &&
        !vistos.emplace(a.objeto(), b.objeto()).second)
        return true;   // o par já está sendo comparado (um ciclo)
    if (a.kind() != b.kind()) {
        // mesma família numérica, larguras diferentes: compara o valor
        if (a.isInteger() && b.isInteger()) return a.asInt() == b.asInt();
        if (a.isFloat() && b.isFloat())     return a.asFloat() == b.asFloat();
        return false;
    }
    switch (a.kind()) {
        case Kind::VOID_VAL:  return true;
        case Kind::NULO:      return true;   // null == null
        case Kind::I64: case Kind::I32: return a.asInt()   == b.asInt();
        case Kind::F64: case Kind::F32: return a.asFloat() == b.asFloat();
        case Kind::STRING:    return a.asString() == b.asString();
        case Kind::BOOL:      return a.asBool()   == b.asBool();
        case Kind::LIST: {
            const auto& x = a.asList()->elements;
            const auto& y = b.asList()->elements;
            if (x.size() != y.size()) return false;
            for (std::size_t i = 0; i < x.size(); ++i) pendentes.emplace_back(&x[i], &y[i]);
            return true;
        }
        case Kind::DICT: {   // Q11: as mesmas chaves com os mesmos valores, em qualquer ordem
            const auto& x = a.asDict()->entries;
            const auto& y = b.asDict()->entries;
            if (x.size() != y.size()) return false;
            for (const auto& e : x) {
                const auto* f = y.find(e.first);
                if (!f) return false;
                pendentes.emplace_back(&e.second, &f->second);
            }
            return true;
        }
        case Kind::PAIR:
            pendentes.emplace_back(&a.asPair()->first, &b.asPair()->first);
            pendentes.emplace_back(&a.asPair()->second, &b.asPair()->second);
            return true;
        case Kind::INSTANCE:
            // Dois objetos são iguais apenas se são o mesmo (identidade de referência)
            return a.asInstance() == b.asInstance();
        case Kind::ERROR:
            // C4: erros são iguais só se forem o mesmo erro (identidade)
            return a.asError() == b.asError();
        case Kind::TYPE:
            // tipos são únicos (TypeContext): mesmo ponteiro = mesmo tipo
            return a.asType() == b.asType();
        case Kind::ENUM:
            return a.asEnum().desc == b.asEnum().desc && a.asEnum().index == b.asEnum().index;
        case Kind::STRUCT: {
            // C3: igualdade estrutural, campo a campo
            const auto& x = *a.asStruct();
            const auto& y = *b.asStruct();
            if (x.tipo() != y.tipo() || x.fields.size() != y.fields.size()) return false;
            for (std::size_t i = 0; i < x.fields.size(); ++i)
                pendentes.emplace_back(&x.fields[i], &y.fields[i]);
            return true;
        }
        default:
            return false;
    }
}
}  // namespace detail

inline bool Value::operator==(const Value& other) const {
    std::vector<std::pair<const Value*, const Value*>> pendentes;
    detail::ParesVistos vistos;   // vazio (sem alocar) no caso comum
    if (!detail::igualRaso(*this, other, pendentes, vistos)) return false;
    while (!pendentes.empty()) {   // vazio no caso comum (números, strings): sem laço
        const auto [a, b] = pendentes.back();
        pendentes.pop_back();
        if (!detail::igualRaso(*a, *b, pendentes, vistos)) return false;
    }
    return true;
}

// Q11: o < é a comparação das chaves do dict (o std::map) e das ordenações: o caminho curto, em
// linha, para as chaves do mesmo tipo mais comuns; o resto, pelo caminho geral
inline bool Value::operator<(const Value& other) const {
    if (v.tipo == other.v.tipo) {
        switch (kind()) {
            case Kind::I32:    return v.u.i32 < other.v.u.i32;
            case Kind::I64:    return v.u.i64 < other.v.u.i64;
            case Kind::STRING: return static_cast<const CzString*>(v.u.obj)->texto <
                                      static_cast<const CzString*>(other.v.u.obj)->texto;
            default: break;
        }
    }
    return menorGeral(other);
}

[[gnu::noinline]] inline bool Value::menorGeral(const Value& other) const {
    // Tipos diferentes: ordem por Kind (mesma família numérica: pelo valor)
    if (kind() != other.kind()) {
        if (isInteger() && other.isInteger()) return asInt() < other.asInt();
        if (isFloat() && other.isFloat())     return asFloat() < other.asFloat();
        return static_cast<int>(kind()) < static_cast<int>(other.kind());
    }

    switch (kind()) {
        case Kind::I64: case Kind::I32: return asInt()   < other.asInt();
        case Kind::F64: case Kind::F32: return asFloat() < other.asFloat();
        case Kind::STRING:  return asString()  < other.asString();
        case Kind::BOOL:    return static_cast<int>(asBool()) < static_cast<int>(other.asBool());
        case Kind::ENUM: {   // chave de dict: ordem da declaração (e por enum)
            const EnumValue a = asEnum(), b = other.asEnum();
            if (a.desc != b.desc) return std::less<const CzEnumDesc*>()(a.desc, b.desc);
            return a.index < b.index;
        }
        default:            return false;   // listas/dicts/pares/instâncias: não ordenáveis
    }
}

// P1b: a conversão em texto não é recursiva (pelo mesmo motivo da igualdade): os
// pedaços a escrever vão numa pilha explícita, no heap. Cada item é um valor (com ou
// sem aspas, se for string) ou um trecho fixo.
namespace detail {
// Q1e (decidido em 2026-11-25): a forma de f32/f64 é a do repr do Python. Os dígitos são os da
// menor forma que volta ao mesmo número no próprio tipo (0.1f sai 0.1); com o expoente de -4 a
// 15 a forma é decimal (100000, 0.0001; inteiro sem ".0"), fora disso científica, com o
// expoente com sinal e pelo menos dois dígitos (1e-05, 1.5e+16).
inline std::string textoFlutuante(double v, bool f32) {
    char buf[64];
    auto [fim, ec] = f32 ? std::to_chars(buf, buf + sizeof buf, static_cast<float>(v),
                                         std::chars_format::scientific)
                         : std::to_chars(buf, buf + sizeof buf, v, std::chars_format::scientific);
    if (ec != std::errc()) return "?";
    const char* e = std::find(buf, fim, 'e');   // "-1.2345e+05": a mantissa e o expoente
    int expoente = 0;
    std::from_chars(e + 1 + (e[1] == '+'), fim, expoente);
    std::string out;
    const char* p = buf;
    if (*p == '-') { out += '-'; ++p; }
    std::string digitos;
    for (; p < e; ++p)
        if (*p != '.') digitos += *p;
    const int n = static_cast<int>(digitos.size());
    if (expoente >= -4 && expoente < 16) {
        if (expoente < 0)
            out += "0." + std::string(static_cast<size_t>(-expoente - 1), '0') + digitos;
        else if (n <= expoente + 1)
            out += digitos + std::string(static_cast<size_t>(expoente + 1 - n), '0');
        else
            out += digitos.substr(0, static_cast<size_t>(expoente + 1)) + "." +
                   digitos.substr(static_cast<size_t>(expoente + 1));
    } else {
        out += digitos[0];
        if (n > 1) out += "." + digitos.substr(1);
        const int a = expoente < 0 ? -expoente : expoente;
        out += expoente < 0 ? "e-" : "e+";
        if (a < 10) out += '0';
        out += std::to_string(a);
    }
    return out;
}

// Um valor que não é contêiner, em texto (strings sem aspas)
inline std::string folhaTexto(const Value& v) {
    using Kind = Value::Kind;
    switch (v.kind()) {
        case Kind::VOID_VAL:  return "void";
        case Kind::NULO:      return "null";
        case Kind::I64: case Kind::I32: return std::to_string(v.asInt());
        case Kind::F64: case Kind::F32: {
            // Infinito e NaN não existem (seção M); a forma está em textoFlutuante
            return v.kind() == Kind::F32 ? textoFlutuante(v.asF32(), true)
                                         : textoFlutuante(v.asFloat(), false);
        }
        case Kind::STRING:  return v.asString();
        case Kind::BOOL:    return v.asBool() ? "true" : "false";
        case Kind::INSTANCE:
            return "<" + (v.asInstance()->classe() ? nomeDeTipo(v.asInstance()->classe()->nome)
                                                   : std::string("?")) + " object>";
        case Kind::ERROR:
            // C4: "ValueError: mensagem"
            return nomeDeTipo(v.asError()->kind) + ": " + v.asError()->message;
        case Kind::TYPE:
            return v.asType()->str();   // "i64", "list<i32>", "Ponto", "util.Ponto" (decisão 7)
        case Kind::ENUM:   // "Cor.Verde"
            return nomeDeTipo(v.asEnum().desc->nome) + "." + v.asEnum().desc->valores[v.asEnum().index];
        default:
            return "<unknown>";
    }
}

struct PedacoTexto {
    const Value* valor;   // nulo: trecho fixo (ou, com `sai`, o fim de um contêiner)
    const char*  trecho;
    bool         aspas;   // string dentro de contêiner: entre aspas
    const void*  sai = nullptr;   // o contêiner cuja escrita termina aqui (item 2)
};

// Revisão bruta, decisão 4: um texto dentro de uma coleção sai entre aspas e escapado, para a forma
// ser inequívoca (["a\"b", "c\nd"]): os escapes da Cinza (\" \\ \n \t \r) e, para os outros
// caracteres de controle, \u00XX
inline void textoEntreAspas(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            default:
                if (c < 0x20 || c == 0x7F) {
                    static const char* h = "0123456789abcdef";
                    out += "\\u00";
                    out += h[c >> 4];
                    out += h[c & 0xF];
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}
}  // namespace detail

inline std::string Value::toString() const {
    switch (kind()) {
        case Kind::LIST: case Kind::DICT: case Kind::PAIR: case Kind::STRUCT: break;
        default: return detail::folhaTexto(*this);
    }
    using detail::PedacoTexto;
    std::string out;
    std::vector<PedacoTexto> pilha;   // em ordem inversa: o topo é o próximo a escrever
    // Revisão bruta, item 2: as listas e os dicts sendo escritos agora — um que aparece de novo
    // dentro de si mesmo (um struct guardado na própria lista) sai como [...] ou {...}, em vez de
    // a escrita nunca terminar (antes: "memória insuficiente")
    std::unordered_set<const void*> ativos;
    auto fixo  = [&](const char* t) { pilha.push_back({nullptr, t, false}); };
    auto valor = [&](const Value& v) { pilha.push_back({&v, nullptr, true}); };
    auto entra = [&](const Value& v) {   // false: já está sendo escrito (um ciclo)
        if (!ativos.insert(v.objeto()).second) return false;
        pilha.push_back({nullptr, "", false, v.objeto()});   // sai do conjunto depois do fecho
        return true;
    };
    pilha.push_back({this, nullptr, false});
    while (!pilha.empty()) {
        const PedacoTexto p = pilha.back();
        pilha.pop_back();
        if (!p.valor) {
            if (p.sai) ativos.erase(p.sai);
            out += p.trecho;
            continue;
        }
        const Value& v = *p.valor;
        switch (v.kind()) {
            case Kind::STRING:
                // Strings dentro de contêineres aparecem com aspas, escapadas (decisão 4)
                if (p.aspas) detail::textoEntreAspas(out, v.asString());
                else out += v.asString();
                break;
            case Kind::LIST: {
                const auto& e = v.asList()->elements;
                if (!entra(v)) { out += "[...]"; break; }
                out += '[';
                fixo("]");
                for (std::size_t i = e.size(); i-- > 0;) {
                    valor(e[i]);
                    if (i > 0) fixo(", ");
                }
                break;
            }
            case Kind::DICT: {
                const auto& entradas = v.asDict()->entries;
                if (!entra(v)) { out += "{...}"; break; }
                std::vector<const Tabela::Entrada*> em_ordem;
                em_ordem.reserve(entradas.size());
                for (const auto& kv : entradas) em_ordem.push_back(&kv);
                out += '{';
                fixo("}");
                for (std::size_t i = em_ordem.size(); i-- > 0;) {
                    valor(em_ordem[i]->second);
                    fixo(": ");
                    valor(em_ordem[i]->first);
                    if (i > 0) fixo(", ");
                }
                break;
            }
            case Kind::PAIR: {
                const auto& par = *v.asPair();
                out += '{';
                fixo("}");
                valor(par.second);
                fixo(", ");
                valor(par.first);
                break;
            }
            case Kind::STRUCT: {
                // C3: Nome{campo: valor, ...}, com strings entre aspas
                const auto& sv = *v.asStruct();
                out += sv.tipo() ? nomeDeTipo(sv.tipo()->nome) : std::string("struct");
                out += '{';
                fixo("}");
                for (std::size_t i = sv.fields.size(); i-- > 0;) {
                    valor(sv.fields[i]);
                    fixo(": ");
                    fixo(sv.tipo() ? sv.tipo()->campos[i].c_str() : "?");
                    if (i > 0) fixo(", ");
                }
                break;
            }
            default:
                out += detail::folhaTexto(v);
                break;
        }
    }
    return out;
}

// ============================================================================
// FACTORY HELPERS
// Funções globais para criar valores de coleção de forma expressiva.
// ============================================================================

// Revisão bruta, item 14: tirar ou pôr um elemento no meio de uma lista move os seguintes EM BLOCO —
// o Value é realocável (só os 16 bytes do CzValor, sem ponteiro para si mesmo) —, em vez de um a um
// pelo move de Value (que testa e solta cada um: l.remove(0) em 100 mil levava 34 s). Continua O(n)
// por chamada, como numa lista contígua de qualquer linguagem (spec 5.7)
inline void removeDaLista(std::vector<Value>& v, std::size_t i) {
    Value morto = std::move(v[i]);   // solto ao sair (depois de a lista estar consistente)
    if (i + 1 < v.size())
        std::memmove(static_cast<void*>(&v[i]), static_cast<const void*>(&v[i + 1]),
                     (v.size() - i - 1) * sizeof(Value));
    ::new (static_cast<void*>(&v.back())) Value();   // o último é cópia rasa do penúltimo: some sem soltar
    v.pop_back();
}
inline void insereNaLista(std::vector<Value>& v, std::size_t i, Value x) {
    v.emplace_back();   // o lugar novo, vazio (pode realocar: aí o vector move cada um, uma vez)
    if (i + 1 < v.size())
        std::memmove(static_cast<void*>(&v[i + 1]), static_cast<const void*>(&v[i]),
                     (v.size() - 1 - i) * sizeof(Value));
    ::new (static_cast<void*>(&v[i])) Value(std::move(x));   // v[i] era cópia rasa de v[i + 1]
}

// Q11: as fábricas fora de linha (a alocação e o registro da coleta não entram em quem chama)
[[gnu::noinline]] inline Value makeList(std::vector<Value> elems = {}) {
    return Value(novo<CinzaList>(std::move(elems)));
}

[[gnu::noinline]] inline Value makeDict() {
    return Value(novo<CinzaDict>());
}

inline Value makePair(Value first, Value second) {
    return Value(novo<CinzaPair>(std::move(first), std::move(second)));
}

[[gnu::noinline]] inline Value makeInstance(const CzClasseDesc* desc) {
    return Value(novoComCampos<ClassInstance>(desc ? desc->campos : 0, desc));
}

// ============================================================================
// DESTRUIÇÃO ITERATIVA (P1, llvm/DESENHO.md 2.1)
//
// Um objeto que chega a zero sai do registro da coleta (se for contêiner) e
// entra na fila de destruição, encadeada pelo próprio campo `prox`. Se ninguém
// mais acima já esvazia a fila, este esvazia: destruir um objeto solta os
// campos dele, e um filho que chega a zero só entra na fila — a profundidade da
// pilha do sistema fica constante, qualquer que seja o tamanho da cadeia.
// ============================================================================

inline void czApaga(CzObjeto* o) noexcept {
    switch (o->gc_kind) {
        case GcKind::List:     delete static_cast<CinzaList*>(o);     break;
        case GcKind::Dict:     delete static_cast<CinzaDict*>(o);     break;
        case GcKind::Pair:     delete static_cast<CinzaPair*>(o);     break;
        case GcKind::Instance: {   // Q11: com os campos na mesma alocação (novoComCampos)
            auto* x = static_cast<ClassInstance*>(o);
            // Q15: o objeto de uma extern class: o C++ destrói o dado dele (uma vez, aqui)
            if (const CzClasseDesc* d = x->classe(); d && d->externa && x->fields.size() >= 2 &&
                                                      x->fields[0].v.u.ptr && x->fields[1].v.u.ptr) {
                auto destroi = reinterpret_cast<void (*)(void*)>(const_cast<void*>(x->fields[1].v.u.ptr));
                destroi(const_cast<void*>(x->fields[0].v.u.ptr));
            }
            const std::size_t t = x->tamanhoAlocado();
            x->~ClassInstance();
            aloca::solta(x, t);
            break;
        }
        case GcKind::Struct: {
            auto* x = static_cast<StructValue*>(o);
            const std::size_t t = x->tamanhoAlocado();
            x->~StructValue();
            aloca::solta(x, t);
            break;
        }
        case GcKind::Error:    delete static_cast<ErrorValue*>(o);    break;
        case GcKind::String:   delete static_cast<CzString*>(o);      break;
    }
}

} // namespace cinza

#endif // CINZA_VALUE_H
