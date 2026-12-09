// cinza/extensao.hpp — o SDK em C++ das extensões da Cinza (extensoes/DESENHO.md, seção 3).
//
// Só cabeçalho, C++17. Por cima da ABI em C (cinza/extensao.h): o autor escreve funções e classes
// C++ comuns e as registra; o SDK deduz a assinatura canônica de cada uma dos tipos C++, gera a
// função da ABI que converte os valores e transforma as exceções em erros da Cinza.
//
//     #include <cinza/extensao.hpp>
//
//     double distancia(double x1, double y1, double x2, double y2);
//     class Indice { public: explicit Indice(int32_t n); void insere(std::string id); ... };
//
//     CINZA_EXTENSAO(geo, m) {
//         m.funcao("distancia", &distancia);
//         m.funcao("versao", [] { return std::string("1.0"); });
//         m.classe<Indice>("Indice")
//             .construtor<int32_t>()
//             .metodo("insere", &Indice::insere);
//     }
//
// Os tipos (o C++ → o contrato .cinza):
//     int32_t → i32      int64_t → i64      float → f32      double → f64      bool → bool
//     os outros inteiros, com a faixa conferida nos dois sentidos (um valor que não cabe é
//     ExtensionError, nunca um número errado em silêncio):
//         int8_t, int16_t, uint8_t, uint16_t → i32       uint32_t → i64 (cabe sempre)
//         uint64_t, size_t → i64 (até 9223372036854775807)
//     std::vector<uint8_t> → list<i32>, de 0 a 255: os bytes (como os do Files.read_bytes)
//     (char não é aceito — texto ou número? —, nem long no Windows, onde ele tem 32 bits e no
//     Linux 64: use std::string, uint8_t ou int32_t/int64_t)
//     std::string, std::string_view (parâmetro, emprestado) → string
//     std::optional<T> → T?
//     std::vector<T> (cópia) → parâmetro "const list<T>", retorno "list<T>"
//     std::map<K, V>, std::unordered_map<K, V> (cópia) → parâmetro "const dict<K, V>", retorno "dict<K, V>"
//         (o retorno de um std::map sai na ordem das chaves)
//     cz::Lista<T> (a lista da Cinza, compartilhada: o que muda, quem chamou vê) → "list<T>"
//     cz::ListaConst<T> (só leitura) → "const list<T>"
//     cz::Dict<K, V> → "dict<K, V>"      cz::DictConst<K, V> → "const dict<K, V>"
//     uma classe registrada com m.classe<T>("Nome"): parâmetro T&, const T& ou T* → "Nome";
//         retorno std::unique_ptr<T> ou T (o objeto novo passa à runtime) → "Nome";
//         retorno std::optional<std::unique_ptr<T>> → "Nome?" (std::nullopt é null)
//         retorno std::vector<std::unique_ptr<T>> → "list<Nome>" (os objetos novos)
//         (um retorno T& ou T* de uma classe registrada não compila: a Cinza não acha o objeto
//         dela por um ponteiro do C++, e devolver uma cópia em silêncio mudaria o significado)
//
// Os erros: `throw cz::Erro("ForaDoMapa", "mensagem")` lança o error declarado no contrato;
// `throw cz::Erro("mensagem")`, qualquer std::exception ou outra exceção viram ExtensionError.
// Nenhuma exceção atravessa a ABI. Os parâmetros emprestados (std::string_view, cz::Lista...)
// valem só durante a chamada: para guardar, copie.
#ifndef CINZA_EXTENSAO_HPP
#define CINZA_EXTENSAO_HPP

#include "extensao.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <exception>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

namespace cz {

// Um erro para a Cinza: com o nome de um `error` do contrato, ou sem ele (ExtensionError)
class Erro : public std::exception {
public:
    explicit Erro(std::string mensagem) : mensagem_(std::move(mensagem)) {}
    Erro(std::string tipo, std::string mensagem)
        : tipo_(std::move(tipo)), tem_tipo_(true), mensagem_(std::move(mensagem)) {}
    const char* what() const noexcept override { return mensagem_.c_str(); }
    const char* tipo() const noexcept { return tem_tipo_ ? tipo_.c_str() : nullptr; }

private:
    std::string tipo_;
    bool        tem_tipo_ = false;
    std::string mensagem_;
};

template <class T> class Lista;
template <class T> class ListaConst;
template <class K, class V> class Dict;
template <class K, class V> class DictConst;

namespace detalhe {

// O host já registrou o erro (um IndexError, um tipo recusado): a função só volta com falha
struct FalhaDoHost {};

inline const CzHost*& host() {
    static const CzHost* h = nullptr;
    return h;
}
inline void confere(std::int32_t r) {
    if (r != 0) throw FalhaDoHost{};
}

template <class T> std::string& nomeDaClasse() {
    static std::string n;
    return n;
}

template <class T> struct EhOpcional : std::false_type {};
template <class T> struct EhOpcional<std::optional<T>> : std::true_type {};

// ── a tabela dos tipos: o texto no contrato, de e para a ABI ─────────────────

template <class T, class = void> struct Tipo;   // sem especialização: uma classe registrada

// Os inteiros (revisão das extensões, 2026-12-08). Antes, todo inteiro de 4 bytes virava i32 e todo
// de 8, i64, sem conferência: um uint32_t de 3 bilhões chegava à Cinza como -1294967296, um size_t
// máximo como -1, e um -1 da Cinza num parâmetro uint32_t virava 4294967295 — contas que mentiam.
// Agora: i32 para os que cabem num i32 (int32_t e os pequenos), i64 para os outros, e a faixa
// conferida onde o tipo do C++ não cobre o da Cinza (ou o contrário)
template <class T> constexpr bool cabeEmI32() {
    return std::is_signed_v<T> ? sizeof(T) <= 4 : sizeof(T) < 4;
}
template <class T> std::string nomeDoInteiro() {
    return std::string(std::is_signed_v<T> ? "int" : "uint") + std::to_string(sizeof(T) * 8) + "_t";
}
template <class T>
struct Tipo<T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>>> {
    static_assert(!std::is_same_v<T, char>,
                  "char não atravessa a fronteira da Cinza (é texto ou número?): use std::string para texto, "
                  "uint8_t para um byte, int32_t para um número");
    static_assert(!((std::is_same_v<T, long> || std::is_same_v<T, unsigned long>) && sizeof(long) == 4),
                  "long tem 32 bits no Windows e 64 no Linux (a assinatura mudaria de um sistema para o outro): "
                  "use int32_t ou int64_t");
    static_assert(sizeof(T) <= 8, "a Cinza tem inteiros de até 64 bits (i64)");
    static constexpr bool valor = true, constante = false;
    static constexpr bool i32 = cabeEmI32<T>();
    static std::string texto() { return i32 ? "i32" : "i64"; }
    static T de(CzChamada*, const CzValor& v) {
        const std::int64_t x = i32 ? static_cast<std::int64_t>(v.u.i32) : v.u.i64;
        if constexpr (std::is_signed_v<T>) {
            if (x < static_cast<std::int64_t>((std::numeric_limits<T>::min)()) ||
                x > static_cast<std::int64_t>((std::numeric_limits<T>::max)()))
                foraDaFaixa(std::to_string(x));
        } else {
            if (x < 0 || (sizeof(T) < 8 && static_cast<std::uint64_t>(x) > static_cast<std::uint64_t>((std::numeric_limits<T>::max)())))
                foraDaFaixa(std::to_string(x));
        }
        return static_cast<T>(x);
    }
    static CzValor para(CzChamada*, T x) {
        CzValor r{};
        if constexpr (!std::is_signed_v<T> && sizeof(T) == 8) {
            if (x > static_cast<T>((std::numeric_limits<std::int64_t>::max)()))
                throw Erro("o C++ devolveu " + std::to_string(x) + " (" + nomeDoInteiro<T>() +
                           "), que não cabe em i64 (até 9223372036854775807)");
        }
        if (i32) { r.tipo = CZ_I32; r.u.i32 = static_cast<std::int32_t>(x); }
        else { r.tipo = CZ_I64; r.u.i64 = static_cast<std::int64_t>(x); }
        return r;
    }
    [[noreturn]] static void foraDaFaixa(const std::string& x) {
        throw Erro("o valor " + x + " não cabe no parâmetro do C++ (" + nomeDoInteiro<T>() + ", de " +
                   std::to_string((std::numeric_limits<T>::min)()) + " a " + std::to_string((std::numeric_limits<T>::max)()) + ")");
    }
};

template <> struct Tipo<bool> {
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return "bool"; }
    static bool de(CzChamada*, const CzValor& v) { return v.u.b != 0; }
    static CzValor para(CzChamada*, bool x) { CzValor r{}; r.tipo = CZ_BOOL; r.u.b = x ? 1 : 0; return r; }
};
template <> struct Tipo<float> {
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return "f32"; }
    static float de(CzChamada*, const CzValor& v) { return v.u.f32; }
    static CzValor para(CzChamada*, float x) { CzValor r{}; r.tipo = CZ_F32; r.u.f32 = x; return r; }
};
template <> struct Tipo<double> {
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return "f64"; }
    static double de(CzChamada*, const CzValor& v) { return v.u.f64; }
    static CzValor para(CzChamada*, double x) { CzValor r{}; r.tipo = CZ_F64; r.u.f64 = x; return r; }
};

inline CzValor texto(CzChamada* c, std::string_view s) {
    CzRef* r = host()->texto_novo(c, s.data(), s.size());
    if (!r) throw FalhaDoHost{};
    CzValor v{};
    v.tipo = CZ_TEXTO;
    v.u.ref = r;
    return v;
}
template <> struct Tipo<std::string> {
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return "string"; }
    static std::string de(CzChamada*, const CzValor& v) {
        std::size_t n = 0;
        const char* p = host()->texto_bytes(v.u.ref, &n);
        return std::string(p, n);
    }
    static CzValor para(CzChamada* c, const std::string& s) { return detalhe::texto(c, s); }
};
template <> struct Tipo<std::string_view> {
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return "string"; }
    static std::string_view de(CzChamada*, const CzValor& v) {
        std::size_t n = 0;
        const char* p = host()->texto_bytes(v.u.ref, &n);
        return std::string_view(p, n);
    }
    static CzValor para(CzChamada* c, std::string_view s) { return detalhe::texto(c, s); }
};
template <> struct Tipo<const char*> {
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return "string"; }
    static CzValor para(CzChamada* c, const char* s) { return detalhe::texto(c, s ? s : ""); }
};

// Um objeto novo, como elemento de uma lista devolvida: std::unique_ptr<T> → "Nome" (o retorno
// direto de um std::unique_ptr<T> vai pelo Retorno, abaixo)
template <class T> struct Tipo<std::unique_ptr<T>> {
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return Tipo<T>::texto(); }
    static CzValor para(CzChamada* c, std::unique_ptr<T> p) { return Tipo<T>::para(c, std::move(p)); }
};

// Um objeto novo que pode faltar: std::optional<std::unique_ptr<T>> → "Nome?" (o retorno; um
// servidor que devolve a próxima requisição, ou null se o tempo acabou)
template <class T> struct Tipo<std::optional<std::unique_ptr<T>>> {
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return Tipo<T>::texto() + "?"; }
    static CzValor para(CzChamada* c, std::optional<std::unique_ptr<T>> x) {
        if (!x || !*x) { CzValor r{}; r.tipo = CZ_NULO; return r; }
        return Tipo<T>::para(c, std::move(*x));
    }
};

template <class T> struct Tipo<std::optional<T>> {
    static_assert(!EhOpcional<T>::value, "não há T?? na Cinza");
    static constexpr bool valor = true, constante = false;
    static std::string texto() { return Tipo<T>::texto() + "?"; }
    static std::optional<T> de(CzChamada* c, const CzValor& v) {
        if (v.tipo == CZ_NULO) return std::nullopt;
        return Tipo<T>::de(c, v);
    }
    static CzValor para(CzChamada* c, const std::optional<T>& x) {
        if (!x) { CzValor r{}; r.tipo = CZ_NULO; return r; }
        return Tipo<T>::para(c, *x);
    }
};

template <class T> struct Tipo<std::vector<T>> {
    static constexpr bool valor = true, constante = true;   // o parâmetro é uma cópia: const list
    static std::string texto() { return "list<" + Tipo<T>::texto() + ">"; }
    // ABI 1.1 (revisão bruta, item 36): em blocos — uma chamada ao host por bloco, não por elemento
    static constexpr std::int64_t BLOCO = 4096;
    static std::vector<T> de(CzChamada* c, const CzValor& v) {
        std::vector<T> r;
        const std::int64_t n = host()->lista_tamanho(v.u.ref);
        r.reserve(static_cast<std::size_t>(n > 0 ? n : 0));
        std::vector<CzValor> bloco(static_cast<std::size_t>(n < BLOCO ? (n > 0 ? n : 0) : BLOCO));
        for (std::int64_t i = 0; i < n; i += BLOCO) {
            const std::int64_t k = n - i < BLOCO ? n - i : BLOCO;
            confere(host()->lista_le_varios(c, v.u.ref, i, k, bloco.data()));
            for (std::int64_t j = 0; j < k; ++j) r.push_back(Tipo<T>::de(c, bloco[static_cast<std::size_t>(j)]));
        }
        return r;
    }
    // por valor: os elementos são movidos (uma lista de objetos novos, std::unique_ptr, não se copia)
    static CzValor para(CzChamada* c, std::vector<T> l) {
        CzRef* r = host()->lista_nova(c, texto().c_str());
        if (!r) throw FalhaDoHost{};
        std::vector<CzValor> bloco;
        bloco.reserve(l.size() < static_cast<std::size_t>(BLOCO) ? l.size() : static_cast<std::size_t>(BLOCO));
        for (auto&& x : l) {
            if constexpr (std::is_same_v<T, bool>) bloco.push_back(Tipo<T>::para(c, static_cast<bool>(x)));
            else bloco.push_back(Tipo<T>::para(c, std::move(x)));
            if (static_cast<std::int64_t>(bloco.size()) == BLOCO) {
                confere(host()->lista_acrescenta_varios(c, r, bloco.data(), BLOCO));
                bloco.clear();
            }
        }
        if (!bloco.empty())
            confere(host()->lista_acrescenta_varios(c, r, bloco.data(), static_cast<std::int64_t>(bloco.size())));
        CzValor v{};
        v.tipo = CZ_LISTA;
        v.u.ref = r;
        return v;
    }
};

template <class M, class K, class V> struct TipoMapa {
    static constexpr bool valor = true, constante = true;
    static std::string texto() { return "dict<" + Tipo<K>::texto() + "," + Tipo<V>::texto() + ">"; }
    static M de(CzChamada* c, const CzValor& v) {
        M r;
        const std::int64_t n = host()->dict_tamanho(v.u.ref);
        for (std::int64_t i = 0; i < n; ++i) {
            CzValor k, x;
            confere(host()->dict_item(c, v.u.ref, i, &k, &x));
            r.emplace(Tipo<K>::de(c, k), Tipo<V>::de(c, x));
        }
        return r;
    }
    static CzValor para(CzChamada* c, const M& d) {
        CzRef* r = host()->dict_novo(c, texto().c_str());
        if (!r) throw FalhaDoHost{};
        for (const auto& kv : d) {
            const CzValor k = Tipo<K>::para(c, kv.first), x = Tipo<V>::para(c, kv.second);
            confere(host()->dict_poe(c, r, &k, &x));
        }
        CzValor v{};
        v.tipo = CZ_DICT;
        v.u.ref = r;
        return v;
    }
};
template <class K, class V> struct Tipo<std::map<K, V>> : TipoMapa<std::map<K, V>, K, V> {};
template <class K, class V> struct Tipo<std::unordered_map<K, V>> : TipoMapa<std::unordered_map<K, V>, K, V> {};

}  // namespace detalhe

// ── as coleções da Cinza, sem copiar (válidas só durante a chamada) ─────────

template <class T> class ListaConst {
public:
    ListaConst(CzChamada* c, CzRef* r) : c_(c), r_(r) {}
    std::int64_t size() const { return detalhe::host()->lista_tamanho(r_); }
    T operator[](std::int64_t i) const {
        CzValor e;
        detalhe::confere(detalhe::host()->lista_le(c_, r_, i, &e));
        return detalhe::Tipo<T>::de(c_, e);
    }
    class iterator {
    public:
        iterator(const ListaConst* l, std::int64_t i) : l_(l), i_(i) {}
        T operator*() const { return (*l_)[i_]; }
        iterator& operator++() { ++i_; return *this; }
        bool operator!=(const iterator& o) const { return i_ != o.i_; }
    private:
        const ListaConst* l_;
        std::int64_t      i_;
    };
    iterator begin() const { return {this, 0}; }
    iterator end() const { return {this, size()}; }
    CzRef* ref() const { return r_; }

protected:
    CzChamada* c_;
    CzRef*     r_;
};

template <class T> class Lista : public ListaConst<T> {
public:
    using ListaConst<T>::ListaConst;
    void set(std::int64_t i, const T& x) {
        const CzValor v = detalhe::Tipo<T>::para(this->c_, x);
        detalhe::confere(detalhe::host()->lista_poe(this->c_, this->r_, i, &v));
    }
    void push_back(const T& x) {
        const CzValor v = detalhe::Tipo<T>::para(this->c_, x);
        detalhe::confere(detalhe::host()->lista_acrescenta(this->c_, this->r_, &v));
    }
    void erase(std::int64_t i) { detalhe::confere(detalhe::host()->lista_remove(this->c_, this->r_, i)); }
};

template <class K, class V> class DictConst {
public:
    DictConst(CzChamada* c, CzRef* r) : c_(c), r_(r) {}
    std::int64_t size() const { return detalhe::host()->dict_tamanho(r_); }
    std::optional<V> get(const K& k) const {
        const CzValor kv = detalhe::Tipo<K>::para(c_, k);
        CzValor v;
        const std::int32_t achou = detalhe::host()->dict_le(c_, r_, &kv, &v);
        if (achou < 0) throw detalhe::FalhaDoHost{};
        if (!achou) return std::nullopt;
        return detalhe::Tipo<V>::de(c_, v);
    }
    bool contains(const K& k) const { return get(k).has_value(); }
    // a i-ésima entrada, na ordem de inserção
    std::pair<K, V> item(std::int64_t i) const {
        CzValor k, v;
        detalhe::confere(detalhe::host()->dict_item(c_, r_, i, &k, &v));
        return {detalhe::Tipo<K>::de(c_, k), detalhe::Tipo<V>::de(c_, v)};
    }
    class iterator {
    public:
        iterator(const DictConst* d, std::int64_t i) : d_(d), i_(i) {}
        std::pair<K, V> operator*() const { return d_->item(i_); }
        iterator& operator++() { ++i_; return *this; }
        bool operator!=(const iterator& o) const { return i_ != o.i_; }
    private:
        const DictConst* d_;
        std::int64_t     i_;
    };
    iterator begin() const { return {this, 0}; }
    iterator end() const { return {this, size()}; }
    CzRef* ref() const { return r_; }

protected:
    CzChamada* c_;
    CzRef*     r_;
};

template <class K, class V> class Dict : public DictConst<K, V> {
public:
    using DictConst<K, V>::DictConst;
    void set(const K& k, const V& x) {
        const CzValor kv = detalhe::Tipo<K>::para(this->c_, k), v = detalhe::Tipo<V>::para(this->c_, x);
        detalhe::confere(detalhe::host()->dict_poe(this->c_, this->r_, &kv, &v));
    }
    void erase(const K& k) {
        const CzValor kv = detalhe::Tipo<K>::para(this->c_, k);
        detalhe::confere(detalhe::host()->dict_remove(this->c_, this->r_, &kv));
    }
};

namespace detalhe {

template <class C, class T, bool SO_LEITURA, std::uint32_t TAG> struct TipoVisao {   // (não CONST: o windows.h o define como macro)
    static constexpr bool valor = true, constante = SO_LEITURA;
    static C de(CzChamada* c, const CzValor& v) { return C(c, v.u.ref); }
    static CzValor para(CzChamada*, const C& x) {
        CzValor v{};
        v.tipo = TAG;
        v.u.ref = x.ref();
        return v;
    }
};
template <class T> struct Tipo<ListaConst<T>> : TipoVisao<ListaConst<T>, T, true, CZ_LISTA> {
    static std::string texto() { return "list<" + Tipo<T>::texto() + ">"; }
};
template <class T> struct Tipo<Lista<T>> : TipoVisao<Lista<T>, T, false, CZ_LISTA> {
    static std::string texto() { return "list<" + Tipo<T>::texto() + ">"; }
};
template <class K, class V> struct Tipo<DictConst<K, V>> : TipoVisao<DictConst<K, V>, K, true, CZ_DICT> {
    static std::string texto() { return "dict<" + Tipo<K>::texto() + "," + Tipo<V>::texto() + ">"; }
};
template <class K, class V> struct Tipo<Dict<K, V>> : TipoVisao<Dict<K, V>, K, false, CZ_DICT> {
    static std::string texto() { return "dict<" + Tipo<K>::texto() + "," + Tipo<V>::texto() + ">"; }
};

// Uma classe registrada (m.classe<T>("Nome")): o objeto da Cinza guarda o T* (o dado da ABI)
template <class T, class> struct Tipo {
    static_assert(std::is_class_v<T>, "este tipo do C++ não atravessa a fronteira de uma extensão da Cinza");
    static constexpr bool valor = false, constante = false;
    static std::string texto() {
        const std::string& n = nomeDaClasse<T>();
        if (n.empty())
            throw std::logic_error(std::string("o tipo C++ '") + typeid(T).name() +
                                   "' aparece numa função, mas não foi registrado com m.classe<T>(\"Nome\")");
        return n;
    }
    static T* objeto(CzChamada*, const CzValor& v) {
        void* d = host()->objeto_dado(v.u.ref);
        if (!d) throw Erro("objeto sem o dado C++ (não foi criado pela extensão)");
        return static_cast<T*>(d);
    }
    // um objeto novo, para devolver: a runtime cuida da vida dele daqui em diante
    static CzValor para(CzChamada* c, std::unique_ptr<T> p) {
        if (!p) throw Erro("a extensão devolveu um objeto nulo");
        CzRef* r = host()->objeto_novo(c, nomeDaClasse<T>().c_str(), p.get());
        if (!r) throw FalhaDoHost{};
        p.release();
        CzValor v{};
        v.tipo = CZ_OBJETO;
        v.u.ref = r;
        return v;
    }
};

// ── os parâmetros e os retornos ──────────────────────────────────────────────

template <class P> struct Parametro {
    using D = std::remove_cv_t<std::remove_reference_t<P>>;
    static std::string texto() { return std::string(Tipo<D>::constante ? "const " : "") + Tipo<D>::texto(); }
    static decltype(auto) de(CzChamada* c, const CzValor& v) {
        if constexpr (Tipo<D>::valor) return Tipo<D>::de(c, v);
        else return static_cast<P>(*Tipo<D>::objeto(c, v));   // T& ou const T&
    }
};
template <class T> struct Parametro<T*> {   // T*: um objeto de classe registrada
    static std::string texto() { return Tipo<T>::texto(); }
    static T* de(CzChamada* c, const CzValor& v) { return Tipo<T>::objeto(c, v); }
};

template <class R> struct Retorno {
    using D = std::remove_cv_t<std::remove_reference_t<R>>;
    // revisão das extensões: um T& de uma classe registrada virava uma CÓPIA em silêncio (um
    // `Caixa& eu()` devolvia outra caixa, e mudar uma não mudava a outra)
    static_assert(!std::is_reference_v<R> || Tipo<D>::valor,
                  "um método não pode devolver uma referência (T&) a um objeto de uma classe registrada: a "
                  "Cinza não acha o objeto dela por um ponteiro do C++. Devolva um std::unique_ptr<T> (um "
                  "objeto novo) ou nada");
    static std::string texto() { return Tipo<D>::texto(); }
    template <class X> static CzValor para(CzChamada* c, X&& x) {
        if constexpr (Tipo<D>::valor) return Tipo<D>::para(c, std::forward<X>(x));
        else return Tipo<D>::para(c, std::make_unique<D>(std::forward<X>(x)));   // o objeto por valor
    }
};
template <class T> struct Retorno<std::unique_ptr<T>> {
    static std::string texto() { return Tipo<T>::texto(); }
    static CzValor para(CzChamada* c, std::unique_ptr<T> p) { return Tipo<T>::para(c, std::move(p)); }
};
template <> struct Retorno<void> {
    static std::string texto() { return "void"; }
};

// ── as funções da ABI: uma por função registrada, numa tabela fixa ───────────

using Corpo = std::function<void(CzChamada*, const CzValor*, CzValor*)>;
inline std::vector<Corpo>& corpos() {
    static std::vector<Corpo> v;
    return v;
}

inline std::int32_t executa(std::size_t i, CzChamada* c, const CzValor* a, CzValor* r) noexcept {
    const CzHost* h = host();
    try {
        corpos()[i](c, a, r);
        return 0;
    } catch (const FalhaDoHost&) {
        return 1;   // o erro já está registrado
    } catch (const Erro& e) {
        h->erro(c, e.tipo(), e.what(), std::strlen(e.what()));
    } catch (const std::exception& e) {
        h->erro(c, nullptr, e.what(), std::strlen(e.what()));
    } catch (...) {
        static const char m[] = "exceção desconhecida do C++";
        h->erro(c, nullptr, m, sizeof m - 1);
    }
    return 1;
}

// ABI 1.1 (revisão bruta, item 35): uma só função da ABI para todas as registradas — o índice do
// corpo vai no `dado` de cada uma, e a chamada o recebe de host->dado. Antes, uma tabela fixa de 1024
// trampolins (um endereço por função) limitava a extensão a 1024 funções, métodos e construtores
inline std::int32_t executaPorDado(CzChamada* c, const CzValor* a, CzValor* r) noexcept {
    return executa(static_cast<std::size_t>(reinterpret_cast<std::uintptr_t>(host()->dado(c))), c, a, r);
}
inline void* dadoDe(std::size_t corpo) { return reinterpret_cast<void*>(static_cast<std::uintptr_t>(corpo)); }

template <class R, class... A, std::size_t... I>
void chama(const std::function<R(A...)>& f, CzChamada* c, const CzValor* a, CzValor* r, std::size_t base,
           std::index_sequence<I...>) {
    if constexpr (std::is_void_v<R>) {
        f(Parametro<A>::de(c, a[base + I])...);
        r->tipo = CZ_VAZIO;
    } else {
        *r = Retorno<R>::para(c, f(Parametro<A>::de(c, a[base + I])...));
    }
}

template <class... A> std::string parametros() {
    std::string s;
    ((s += (s.empty() ? "" : ",") + Parametro<A>::texto()), ...);
    return "(" + s + ")";
}

struct Registro {
    std::function<std::string()> assinatura;   // avaliada no fim (uma classe pode vir depois)
    std::size_t                  corpo = 0;
};

// o construtor: os parâmetros vêm depois do objeto novo (a[0])
template <class T, class... A, std::size_t... I>
std::unique_ptr<T> constroi(CzChamada* c, const CzValor* a, std::index_sequence<I...>) {
    return std::make_unique<T>(Parametro<A>::de(c, a[1 + I])...);
}

// um método: o objeto em a[0], os parâmetros depois
template <class Self, class PM, class R, class... A, std::size_t... I>
void chamaMetodo(Self* self, PM pm, CzChamada* c, const CzValor* a, CzValor* r, std::index_sequence<I...>) {
    if constexpr (std::is_void_v<R>) {
        (self->*pm)(Parametro<A>::de(c, a[1 + I])...);
        r->tipo = CZ_VAZIO;
    } else {
        *r = Retorno<R>::para(c, (self->*pm)(Parametro<A>::de(c, a[1 + I])...));
    }
}

}  // namespace detalhe

class Modulo;

// m.classe<T>("Nome"): o construtor e os métodos de uma extern class
template <class T> class Classe {
public:
    Classe(Modulo& m, std::size_t i) : m_(m), i_(i) {}
    template <class... A> Classe& construtor();
    template <class M> Classe& metodo(const std::string& nome, M T::*pm);

private:
    Modulo&     m_;
    std::size_t i_;
};

class Modulo {
public:
    // Uma função: um ponteiro de função ou um lambda (sem captura genérica)
    template <class F> Modulo& funcao(const std::string& nome, F f) {
        using Fn = decltype(std::function{f});
        registra(nome, Fn(f), 0, &funcoes_);
        return *this;
    }

    template <class T> Classe<T> classe(const std::string& nome) {
        static_assert(std::is_class_v<T>, "m.classe<T>: T precisa ser uma classe do C++");
        detalhe::nomeDaClasse<T>() = nome;
        classes_.push_back({nome, nullptr, {}, {}, [](void* p) { delete static_cast<T*>(p); }});
        return Classe<T>(*this, classes_.size() - 1);
    }

    // ── interno ──
    struct ClasseReg {
        std::string                    nome;
        std::unique_ptr<detalhe::Registro> construtor;
        std::vector<detalhe::Registro> metodos;
        std::vector<std::string>       nomes_metodos;
        void (*destroi)(void*);
    };

    template <class R, class... A>
    void registra(const std::string& nome, std::function<R(A...)> f, std::size_t base,
                  std::vector<detalhe::Registro>* onde, const std::string& prefixo = "") {
        const std::size_t i = detalhe::corpos().size();
        detalhe::corpos().push_back([f](CzChamada* c, const CzValor* a, CzValor* r) {
            detalhe::chama(f, c, a, r, 0, std::index_sequence_for<A...>{});
        });
        (void)base;
        onde->push_back({[nome, prefixo] {
                             return prefixo + nome + detalhe::parametros<A...>() + "->" +
                                    detalhe::Retorno<R>::texto();
                         },
                         i});
    }

    std::vector<ClasseReg>& classes() { return classes_; }

    // Monta as tabelas da ABI (as assinaturas avaliadas agora, com todas as classes conhecidas)
    void monta(const char* nome, CzExtensao& ext) {
        for (const auto& f : funcoes_)
            funcoes_abi_.push_back({sizeof(CzFuncao), guarda(f.assinatura()), &detalhe::executaPorDado,
                                    detalhe::dadoDe(f.corpo)});
        metodos_abi_.resize(classes_.size());
        for (std::size_t k = 0; k < classes_.size(); ++k) {
            ClasseReg& c = classes_[k];
            for (const auto& mt : c.metodos)
                metodos_abi_[k].push_back({sizeof(CzMetodo), guarda(mt.assinatura()), &detalhe::executaPorDado,
                                           detalhe::dadoDe(mt.corpo)});
            CzClasse cl{};
            cl.tamanho = sizeof(CzClasse);
            cl.nome = guarda(c.nome);
            if (c.construtor) {
                cl.assinatura_construtor = guarda(c.construtor->assinatura());
                cl.construtor = &detalhe::executaPorDado;
                cl.dado_construtor = detalhe::dadoDe(c.construtor->corpo);
            }
            cl.destroi = c.destroi;
            cl.n_metodos = static_cast<std::uint32_t>(metodos_abi_[k].size());
            cl.metodos = metodos_abi_[k].empty() ? nullptr : metodos_abi_[k].data();
            classes_abi_.push_back(cl);
        }
        ext.tamanho = sizeof(CzExtensao);
        ext.abi_menor = CZ_ABI_MENOR;
        ext.minimo_menor = 1;   // o host->dado e as listas em lote são da 1.1
        ext.nome = guarda(nome);
        ext.n_funcoes = static_cast<std::uint32_t>(funcoes_abi_.size());
        ext.funcoes = funcoes_abi_.empty() ? nullptr : funcoes_abi_.data();
        ext.n_classes = static_cast<std::uint32_t>(classes_abi_.size());
        ext.classes = classes_abi_.empty() ? nullptr : classes_abi_.data();
    }

private:
    const char* guarda(const std::string& s) {
        textos_.push_back(s);
        return textos_.back().c_str();
    }
    std::vector<detalhe::Registro>    funcoes_;
    std::vector<ClasseReg>            classes_;
    std::deque<std::string>           textos_;   // os textos das tabelas (endereços estáveis)
    std::vector<CzFuncao>             funcoes_abi_;
    std::vector<std::vector<CzMetodo>> metodos_abi_;
    std::vector<CzClasse>             classes_abi_;
};

template <class T> template <class... A> Classe<T>& Classe<T>::construtor() {
    auto& c = m_.classes()[i_];
    const std::size_t corpo = detalhe::corpos().size();
    detalhe::corpos().push_back([](CzChamada* ch, const CzValor* a, CzValor* r) {
        (void)r;
        std::unique_ptr<T> p = detalhe::constroi<T, A...>(ch, a, std::index_sequence_for<A...>{});
        detalhe::confere(detalhe::host()->objeto_inicia(ch, a[0].u.ref, p.get()));
        p.release();   // agora é da runtime
    });
    const std::string nome = c.nome;
    c.construtor = std::make_unique<detalhe::Registro>(
        detalhe::Registro{[nome] { return nome + detalhe::parametros<A...>(); }, corpo});
    return *this;
}

namespace detalhe {
template <class T, class M> struct Metodo;
template <class T, class R, class... A> struct Metodo<T, R(A...)> {
    using F = R (T::*)(A...);
    static void corpo(F pm, CzChamada* c, const CzValor* a, CzValor* r) {
        T* self = Tipo<T>::objeto(c, a[0]);
        chamaMetodo<T, F, R, A...>(self, pm, c, a, r, std::index_sequence_for<A...>{});
    }
    static std::string texto(const std::string& cls, const std::string& n) {
        return cls + "." + n + parametros<A...>() + "->" + Retorno<R>::texto();
    }
};
template <class T, class R, class... A> struct Metodo<T, R(A...) const> {
    using F = R (T::*)(A...) const;
    static void corpo(F pm, CzChamada* c, const CzValor* a, CzValor* r) {
        const T* self = Tipo<T>::objeto(c, a[0]);
        chamaMetodo<const T, F, R, A...>(self, pm, c, a, r, std::index_sequence_for<A...>{});
    }
    static std::string texto(const std::string& cls, const std::string& n) {
        return cls + "." + n + parametros<A...>() + "->" + Retorno<R>::texto();
    }
};
}  // namespace detalhe

template <class T> template <class M> Classe<T>& Classe<T>::metodo(const std::string& nome, M T::*pm) {
    auto& c = m_.classes()[i_];
    const std::size_t corpo = detalhe::corpos().size();
    detalhe::corpos().push_back([pm](CzChamada* ch, const CzValor* a, CzValor* r) {
        detalhe::Metodo<T, M>::corpo(pm, ch, a, r);
    });
    const std::string cls = c.nome;
    c.metodos.push_back({[cls, nome] { return detalhe::Metodo<T, M>::texto(cls, nome); }, corpo});
    return *this;
}

namespace detalhe {
inline const CzExtensao* inicia(const CzHost* h, const char* nome, void (*registra)(Modulo&)) {
    static CzExtensao ext{};
    static bool       pronto = false;
    if (pronto) return &ext;
    if (!h || h->tamanho < sizeof(CzHost) || h->abi_principal != CZ_ABI_PRINCIPAL) {
        std::fprintf(stderr, "cinza/extensao.hpp: o host não oferece a ABI %d.%d\n", CZ_ABI_PRINCIPAL, CZ_ABI_MENOR);
        return nullptr;
    }
    host() = h;
    try {
        static Modulo m;
        registra(m);
        m.monta(nome, ext);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "cinza/extensao.hpp: a extensão '%s' não se registrou: %s\n", nome, e.what());
        return nullptr;
    }
    pronto = true;
    return &ext;
}
}  // namespace detalhe

}  // namespace cz

// A extensão: o nome (o do `nativo` do czm.mod) e o corpo que registra as funções e as classes
#define CINZA_EXTENSAO(NOME, M)                                                        \
    static void cinza_extensao_registra_(::cz::Modulo& M);                             \
    extern "C" CZ_EXPORTA const CzExtensao* cz_extensao_1(const CzHost* host) {        \
        return ::cz::detalhe::inicia(host, #NOME, &cinza_extensao_registra_);           \
    }                                                                                  \
    static void cinza_extensao_registra_(::cz::Modulo& M)

#endif  // CINZA_EXTENSAO_HPP
