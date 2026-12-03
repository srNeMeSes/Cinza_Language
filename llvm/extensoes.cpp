// Q15: as extensões em C++ na runtime (extensoes/DESENHO.md): o carregador (seção 6.3), o CzHost
// (4.6), a conferência do contrato na partida (4.7) e a ponte das chamadas (4.2 a 4.4)
#include "extensoes.h"
#include "../extensoes/include/cinza/extensao.h"
#include "../plataforma.h"
#include "../runtime_error.h"
#include "../versao.h"
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace fs = std::filesystem;

namespace cinza::ext {

enum class TipoAbi { I32, I64, F32, F64, Bool, Texto, Vazio, Invalido };

TipoAbi tipoDoTexto(std::string_view t) {
    if (t == "i32") return TipoAbi::I32;
    if (t == "i64") return TipoAbi::I64;
    if (t == "f32") return TipoAbi::F32;
    if (t == "f64") return TipoAbi::F64;
    if (t == "bool") return TipoAbi::Bool;
    if (t == "string") return TipoAbi::Texto;
    if (t == "void") return TipoAbi::Vazio;
    return TipoAbi::Invalido;
}

const char* nomeAbi(std::uint32_t t) {
    switch (t) {
        case CZ_I32: return "i32";
        case CZ_I64: return "i64";
        case CZ_F32: return "f32";
        case CZ_F64: return "f64";
        case CZ_BOOL: return "bool";
        case CZ_TEXTO: return "string";
        case CZ_VAZIO: return "void";
        default: return "um tipo desconhecido";
    }
}

struct Biblioteca {
    std::string nome;
    std::string arquivo;
    std::string prefixo;                 // o do módulo do contrato ("geo"), para os nomes
    const CzExtensao* ext = nullptr;     // nulo: não carregou (o problema já anotado)
    bool tentou = false;
    std::set<std::string> contratadas;   // os nomes das extern fn do contrato
    std::set<std::string> erros;         // os error declarados no contrato (o nome completo)
};

struct Externa {
    Biblioteca*          bib = nullptr;
    std::string          nome;           // "distancia"
    std::string          assinatura;     // "distancia(f64,f64,f64,f64)->f64"
    std::vector<TipoAbi> params;
    TipoAbi              ret = TipoAbi::Vazio;
    CzImpl               impl = nullptr;

    std::string mostrado() const { return (bib->prefixo.empty() ? "" : bib->prefixo + ".") + nome; }
};

std::vector<std::unique_ptr<Biblioteca>>& bibliotecas() {
    static std::vector<std::unique_ptr<Biblioteca>> v;
    return v;
}
std::vector<std::unique_ptr<Externa>>& externas() {
    static std::vector<std::unique_ptr<Externa>> v;
    return v;
}
std::vector<std::string>& problemas() {
    static std::vector<std::string> v;
    return v;
}

bool utf8Valido(const unsigned char* s, std::size_t n) {
    for (std::size_t i = 0; i < n;) {
        const unsigned char c = s[i];
        std::size_t k = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (k == 0 || i + k > n) return false;
        std::uint32_t cp = k == 1 ? c : k == 2 ? (c & 0x1Fu) : k == 3 ? (c & 0x0Fu) : (c & 0x07u);
        for (std::size_t j = 1; j < k; ++j) {
            if ((s[i + j] & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (s[i + j] & 0x3Fu);
        }
        // sem formas longas, sem os substitutos, até U+10FFFF
        if ((k == 2 && cp < 0x80) || (k == 3 && cp < 0x800) || (k == 4 && cp < 0x10000) || cp > 0x10FFFF ||
            (cp >= 0xD800 && cp <= 0xDFFF))
            return false;
        i += k;
    }
    return true;
}

}  // namespace cinza::ext

// A chamada em curso (o tipo opaco da ABI): o erro registrado e o que a extensão criou
struct CzChamada {
    const cinza::ext::Externa* fn = nullptr;
    bool                       falhou = false;
    bool                       tipo_nulo = true;
    std::string                tipo;
    std::string                mensagem;
    std::vector<cinza::Value>  criados;
};

namespace cinza::ext {
namespace {

void hostErro(CzChamada* c, const char* tipo, const char* mensagem, std::size_t n) {
    if (!c || c->falhou) return;   // vale o primeiro
    try {
        c->falhou    = true;
        c->tipo_nulo = tipo == nullptr;
        c->tipo      = tipo ? tipo : "";
        c->mensagem  = mensagem ? std::string(mensagem, n) : std::string();
        if (!utf8Valido(reinterpret_cast<const unsigned char*>(c->mensagem.data()), c->mensagem.size()))
            c->mensagem = "(a mensagem da extensão não é UTF-8 válido)";
    } catch (...) {
    }
}

void erroTexto(CzChamada* c, const char* msg) { hostErro(c, nullptr, msg, std::strlen(msg)); }

const char* hostTextoBytes(const CzRef* texto, std::size_t* n) {
    const auto* s = reinterpret_cast<const CzString*>(texto);
    if (n) *n = s ? s->texto.size() : 0;
    return s ? s->texto.data() : "";
}

CzRef* hostTextoNovo(CzChamada* c, const char* bytes, std::size_t n) {
    if (!c) return nullptr;
    if (n && !bytes) {
        erroTexto(c, "texto_novo recebeu bytes nulos");
        return nullptr;
    }
    if (!utf8Valido(reinterpret_cast<const unsigned char*>(bytes), n)) {
        erroTexto(c, "texto_novo recebeu bytes que não são UTF-8 válido");
        return nullptr;
    }
    try {
        Value v{std::string(bytes ? bytes : "", n)};
        CzObjeto* o = v.objeto();
        c->criados.push_back(std::move(v));
        return reinterpret_cast<CzRef*>(o);
    } catch (...) {
        erroTexto(c, "sem memória para o texto");
        return nullptr;
    }
}

const CzHost& host() {
    static const CzHost h = [] {
        CzHost x{};
        x.tamanho       = sizeof(CzHost);
        x.abi_principal = CZ_ABI_PRINCIPAL;
        x.abi_menor     = CZ_ABI_MENOR;
        x.recursos      = 0;
        x.versao_cinza  = CINZA_VERSAO;
        x.erro          = hostErro;
        x.texto_bytes   = hostTextoBytes;
        x.texto_novo    = hostTextoNovo;
        return x;
    }();
    return h;
}

void problema(const std::string& msg) { problemas().push_back(msg); }

// A biblioteca fica ao lado do programa (seção 6.3): nunca pelo PATH nem pela pasta atual
void carrega(Biblioteca& b) {
    b.tentou = true;
#ifdef _WIN32
    const char* extensao = ".dll";
#else
    const char* extensao = ".so";
#endif
    const fs::path arq = caminhoUtf8(caminhoDoExecutavel()).parent_path() / (b.nome + extensao);
    b.arquivo = textoCaminho(arq);
    std::error_code ec;
    if (!fs::is_regular_file(arq, ec)) {
        problema("a extensão '" + b.nome + "' não foi encontrada: o programa a procura na pasta dele, em '" +
                 b.arquivo + "'");
        return;
    }
    using Entrada = const CzExtensao* (*)(const CzHost*);
    Entrada entrada = nullptr;
#ifdef _WIN32
    HMODULE h = LoadLibraryExW(arq.wstring().c_str(), nullptr,
                               LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!h) {
        problema("não foi possível carregar a extensão '" + b.nome + "' (" + b.arquivo + "): erro " +
                 std::to_string(GetLastError()) + " do Windows (a DLL é de 64 bits? as DLLs de que ela precisa estão "
                 "ao lado dela?)");
        return;
    }
    entrada = reinterpret_cast<Entrada>(reinterpret_cast<void*>(GetProcAddress(h, "cz_extensao_1")));
#else
    void* h = dlopen(arq.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h) {
        const char* e = dlerror();
        problema("não foi possível carregar a extensão '" + b.nome + "' (" + b.arquivo + "): " +
                 (e ? e : "erro desconhecido") +
                 " (um programa ligado estaticamente à musl, como os do pacote da Cinza para Linux, ainda "
                 "não carrega extensões)");
        return;
    }
    entrada = reinterpret_cast<Entrada>(dlsym(h, "cz_extensao_1"));
#endif
    if (!entrada) {
        problema("'" + b.arquivo + "' não é uma extensão da Cinza para a ABI 1: não exporta cz_extensao_1");
        return;
    }
    const CzExtensao* e = entrada(&host());
    if (!e || e->tamanho < sizeof(CzExtensao)) {
        problema("a extensão '" + b.nome + "' não se registrou (cz_extensao_1 devolveu " +
                 (e ? "uma estrutura menor que a da ABI 1.0" : "nulo") + ")");
        return;
    }
    if (e->minimo_menor > CZ_ABI_MENOR) {
        problema("a extensão '" + b.nome + "' precisa da ABI 1." + std::to_string(e->minimo_menor) +
                 ", e esta Cinza oferece a 1." + std::to_string(CZ_ABI_MENOR) + ": atualize a Cinza");
        return;
    }
    if (!e->nome || b.nome != e->nome) {
        problema("'" + b.arquivo + "' é a extensão '" + std::string(e->nome ? e->nome : "") + "', não '" + b.nome +
                 "' (o nome do 'nativo' no czm.mod)");
        return;
    }
    if (e->n_funcoes && !e->funcoes) {
        problema("a extensão '" + b.nome + "' diz ter " + std::to_string(e->n_funcoes) + " funções, sem a tabela");
        return;
    }
    b.ext = e;
}

Biblioteca& biblioteca(const std::string& nome) {
    for (auto& b : bibliotecas())
        if (b->nome == nome) return *b;
    bibliotecas().push_back(std::make_unique<Biblioteca>());
    bibliotecas().back()->nome = nome;
    return *bibliotecas().back();
}

std::string nomeDaAssinatura(const std::string& sig) { return sig.substr(0, sig.find('(')); }

// "f(i32,string)->f64" → os tipos; false se não tiver a forma canônica
bool leAssinatura(const std::string& sig, std::vector<TipoAbi>& params, TipoAbi& ret) {
    const std::size_t a = sig.find('('), f = sig.find(")->");
    if (a == std::string::npos || f == std::string::npos || f < a) return false;
    const std::string dentro = sig.substr(a + 1, f - a - 1);
    for (std::size_t i = 0; i < dentro.size();) {
        std::size_t j = dentro.find(',', i);
        if (j == std::string::npos) j = dentro.size();
        const TipoAbi t = tipoDoTexto(std::string_view(dentro).substr(i, j - i));
        if (t == TipoAbi::Invalido || t == TipoAbi::Vazio) return false;
        params.push_back(t);
        i = j + 1;
    }
    ret = tipoDoTexto(std::string_view(sig).substr(f + 3));
    return ret != TipoAbi::Invalido;
}

int marcador_erro = 0;   // o resolve de um "@exterro:" devolve o endereço dele

}  // namespace
}  // namespace cinza::ext

namespace cinza {

using namespace ext;

const void* extensaoResolve(const char* modulo, const char* nome) {
    const std::string mod = modulo;
    if (mod.rfind("@exterro:", 0) == 0) {
        biblioteca(mod.substr(9)).erros.insert(nome);
        return &marcador_erro;
    }
    // "@ext:<biblioteca>\t<prefixo>"
    const std::size_t tab = mod.find('\t');
    Biblioteca& b = biblioteca(mod.substr(5, tab == std::string::npos ? std::string::npos : tab - 5));
    if (tab != std::string::npos) b.prefixo = mod.substr(tab + 1);
    if (!b.tentou) carrega(b);

    auto x = std::make_unique<Externa>();
    x->bib        = &b;
    x->assinatura = nome;
    x->nome       = nomeDaAssinatura(x->assinatura);
    leAssinatura(x->assinatura, x->params, x->ret);   // a do contrato: sempre canônica
    b.contratadas.insert(x->nome);
    if (b.ext) {
        const CzFuncao* achada = nullptr;
        for (std::uint32_t i = 0; i < b.ext->n_funcoes; ++i) {
            const CzFuncao& fn = b.ext->funcoes[i];
            if (fn.assinatura && nomeDaAssinatura(fn.assinatura) == x->nome) achada = &fn;
        }
        if (!achada) {
            problema("a extensão '" + b.nome + "' não cumpre o contrato: o contrato declara " + x->assinatura +
                     ", e a extensão não registra '" + x->nome + "'");
        } else if (x->assinatura != achada->assinatura) {
            problema("a extensão '" + b.nome + "' não cumpre o contrato:\n    o contrato declara " + x->assinatura +
                     "\n    a extensão registra " + achada->assinatura);
        } else if (!achada->impl) {
            problema("a extensão '" + b.nome + "' registra " + x->assinatura + " sem a função");
        } else {
            x->impl = achada->impl;
        }
    }
    externas().push_back(std::move(x));
    return externas().back().get();
}

void extensoesConfere() {
    for (const auto& b : bibliotecas()) {
        if (!b->ext) continue;
        std::set<std::string> vistas;
        for (std::uint32_t i = 0; i < b->ext->n_funcoes; ++i) {
            const CzFuncao& fn = b->ext->funcoes[i];
            if (!fn.assinatura) {
                problema("a extensão '" + b->nome + "' registra uma função sem assinatura");
                continue;
            }
            const std::string n = nomeDaAssinatura(fn.assinatura);
            if (!vistas.insert(n).second)
                problema("a extensão '" + b->nome + "' registra '" + n + "' duas vezes");
            else if (!b->contratadas.count(n))
                problema("a extensão '" + b->nome + "' não cumpre o contrato: ela registra " +
                         std::string(fn.assinatura) + ", que o contrato não declara");
        }
    }
    if (problemas().empty()) return;
    std::cout.flush();
    for (const std::string& p : problemas()) std::cerr << "ExtensionError: " << p << "\n";
    std::cerr.flush();
    std::exit(1);
}

Value extensaoChama(const void* fn, std::span<const Value> args) {
    const auto& x = *static_cast<const Externa*>(fn);
    if (!x.impl || args.size() != x.params.size())   // a partida não deixaria chegar aqui
        throw RuntimeError("ExtensionError", x.mostrado() + ": a função da extensão não está disponível", 0, 0);

    std::vector<::CzValor> abi(args.size());   // o CzValor da ABI, não o da runtime
    for (std::size_t i = 0; i < args.size(); ++i) {
        ::CzValor& v = abi[i];
        switch (x.params[i]) {
            case TipoAbi::I32: v.tipo = CZ_I32; v.u.i32 = args[i].asI32(); break;
            case TipoAbi::I64: v.tipo = CZ_I64; v.u.i64 = args[i].asInt(); break;
            case TipoAbi::F32: v.tipo = CZ_F32; v.u.f32 = args[i].asF32(); break;
            case TipoAbi::F64: v.tipo = CZ_F64; v.u.f64 = args[i].asFloat(); break;
            case TipoAbi::Bool: v.tipo = CZ_BOOL; v.u.b = args[i].asBool() ? 1 : 0; break;
            case TipoAbi::Texto: v.tipo = CZ_TEXTO; v.u.ref = reinterpret_cast<CzRef*>(args[i].objeto()); break;
            default: throw RuntimeError("ExtensionError", x.mostrado() + ": tipo de parâmetro sem suporte", 0, 0);
        }
    }

    CzChamada c;
    c.fn = &x;
    ::CzValor r{};
    std::int32_t estado = 0;
    try {
        estado = x.impl(&c, abi.data(), &r);
    } catch (...) {   // uma exceção do C++ que atravessou a ABI (sem o SDK): o melhor que dá
        if (!c.falhou) erroTexto(&c, "uma exceção do C++ escapou da extensão");
        estado = 1;
    }

    if (estado != 0 || c.falhou) {
        if (!c.falhou)
            throw RuntimeError("ExtensionError", x.mostrado() + ": a extensão falhou sem dizer o motivo", 0, 0);
        if (c.tipo_nulo) throw RuntimeError("ExtensionError", x.mostrado() + ": " + c.mensagem, 0, 0);
        const std::string completo = x.bib->prefixo.empty() ? c.tipo : x.bib->prefixo + "::" + c.tipo;
        if (x.bib->erros.count(completo)) throw RuntimeError(completo, c.mensagem, 0, 0);
        throw RuntimeError("ExtensionError", x.mostrado() + ": o erro '" + c.tipo +
                                                 "' não está declarado no contrato: " + c.mensagem,
                           0, 0);
    }

    auto tipoErrado = [&](const char* esperado) {
        return RuntimeError("ExtensionError", x.mostrado() + ": a extensão devolveu " + nomeAbi(r.tipo) +
                                                  ", e o contrato diz " + esperado,
                            0, 0);
    };
    auto finito = [&](double d) {
        if (!std::isfinite(d))
            throw RuntimeError("ExtensionError", x.mostrado() + ": a extensão devolveu um número que não é finito "
                                                                "(NaN ou infinito, que não existem na Cinza)",
                               0, 0);
    };
    switch (x.ret) {
        case TipoAbi::Vazio: return Value();
        case TipoAbi::I32:
            if (r.tipo != CZ_I32) throw tipoErrado("i32");
            return Value::i32(r.u.i32);
        case TipoAbi::I64:
            if (r.tipo != CZ_I64) throw tipoErrado("i64");
            return Value(static_cast<std::int64_t>(r.u.i64));
        case TipoAbi::F32:
            if (r.tipo != CZ_F32) throw tipoErrado("f32");
            finito(r.u.f32);
            return Value::f32(r.u.f32);
        case TipoAbi::F64:
            if (r.tipo != CZ_F64) throw tipoErrado("f64");
            finito(r.u.f64);
            return Value(r.u.f64);
        case TipoAbi::Bool:
            if (r.tipo != CZ_BOOL) throw tipoErrado("bool");
            return Value(r.u.b != 0);
        case TipoAbi::Texto: {
            if (r.tipo != CZ_TEXTO || !r.u.ref) throw tipoErrado("string");
            auto* o = reinterpret_cast<CzObjeto*>(r.u.ref);
            for (Value& v : c.criados)
                if (v.objeto() == o) return std::move(v);
            for (const Value& a : args)   // devolveu um texto recebido: a runtime o segura de novo
                if (a.objeto() == o) return a;
            throw RuntimeError("ExtensionError", x.mostrado() +
                                                     ": a extensão devolveu um texto que não veio de texto_novo "
                                                     "nem dos argumentos",
                               0, 0);
        }
        default: throw RuntimeError("ExtensionError", x.mostrado() + ": tipo de retorno sem suporte", 0, 0);
    }
}

}  // namespace cinza
