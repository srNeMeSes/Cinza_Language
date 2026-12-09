// Q15: as extensões em C++ na runtime (extensoes/DESENHO.md): o carregador (seção 6.3), o CzHost
// (4.6), a conferência do contrato na partida (4.7), a ponte das chamadas (4.2 a 4.4) e os objetos
// das extern class (4.5)
#include "extensoes.h"
#include "../extensoes/include/cinza/extensao.h"
#include "../plataforma.h"
#include "../runtime_error.h"
#include "../versao.h"
#include <algorithm>
#include <cctype>
#include <cstddef>   // offsetof (ABI 1.1)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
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

// ── os tipos da fronteira (o texto canônico da assinatura, lido de novo aqui) ──

struct TipoExt;
using TipoP = std::shared_ptr<const TipoExt>;
struct TipoExt {
    enum class K { I32, I64, F32, F64, Bool, Texto, Vazio, Lista, Dict, Objeto, Opc };
    K           k = K::Vazio;
    TipoP       a, b;     // Lista: a = o elemento; Dict: a = a chave, b = o valor; Opc: a = o de dentro
    std::string classe;   // Objeto: o nome no contrato (sem o módulo)
    std::string texto;    // o texto canônico, para comparar dois tipos
};

TipoP leTipo(std::string_view& s) {
    auto t = std::make_shared<TipoExt>();
    std::size_t n = 0;
    while (n < s.size() && (std::isalnum(static_cast<unsigned char>(s[n])) || s[n] == '_')) ++n;
    const std::string nome(s.substr(0, n));
    s.remove_prefix(n);
    if (nome == "list" || nome == "dict") {
        if (s.empty() || s[0] != '<') return nullptr;
        s.remove_prefix(1);
        t->k = nome == "list" ? TipoExt::K::Lista : TipoExt::K::Dict;
        t->a = leTipo(s);
        if (!t->a) return nullptr;
        if (t->k == TipoExt::K::Dict) {
            if (s.empty() || s[0] != ',') return nullptr;
            s.remove_prefix(1);
            t->b = leTipo(s);
            if (!t->b) return nullptr;
        }
        if (s.empty() || s[0] != '>') return nullptr;
        s.remove_prefix(1);
        t->texto = nome + "<" + t->a->texto + (t->b ? "," + t->b->texto : "") + ">";
    } else if (nome == "i32") { t->k = TipoExt::K::I32; t->texto = nome; }
    else if (nome == "i64") { t->k = TipoExt::K::I64; t->texto = nome; }
    else if (nome == "f32") { t->k = TipoExt::K::F32; t->texto = nome; }
    else if (nome == "f64") { t->k = TipoExt::K::F64; t->texto = nome; }
    else if (nome == "bool") { t->k = TipoExt::K::Bool; t->texto = nome; }
    else if (nome == "string") { t->k = TipoExt::K::Texto; t->texto = nome; }
    else if (nome == "void") { t->k = TipoExt::K::Vazio; t->texto = nome; }
    else if (!nome.empty()) { t->k = TipoExt::K::Objeto; t->classe = nome; t->texto = nome; }
    else return nullptr;
    TipoP r = t;
    while (!s.empty() && s[0] == '?') {
        s.remove_prefix(1);
        auto o = std::make_shared<TipoExt>();
        o->k = TipoExt::K::Opc;
        o->a = r;
        o->texto = r->texto + "?";
        r = o;
    }
    return r;
}

TipoP leTipoTodo(std::string_view s) {
    TipoP t = leTipo(s);
    return t && s.empty() ? t : nullptr;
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
        case CZ_LISTA: return "uma lista";
        case CZ_DICT: return "um dict";
        case CZ_OBJETO: return "um objeto";
        case CZ_NULO: return "null";
        default: return "um tipo desconhecido";
    }
}

struct Parametro {
    TipoP tipo;
    bool  constante = false;
};

// ABI 1.1: as estruturas cresceram no fim (o `dado`); os vetores de uma extensão compilada com a 1.0
// têm o passo antigo. O elemento i anda pelo `tamanho` que a própria extensão declara, e um campo
// novo só é lido se couber nele
template <class T> const T& elemento(const T* base, std::uint32_t i) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const char*>(base) +
                                       static_cast<std::size_t>(i) * base[0].tamanho);
}
template <class T> void* dadoSeHouver(const T& x) {
    return x.tamanho >= offsetof(T, dado) + sizeof(void*) ? x.dado : nullptr;
}
constexpr std::size_t CLASSE_1_0 = offsetof(CzClasse, dado_construtor);   // o tamanho na ABI 1.0

struct Biblioteca {
    std::string nome;
    std::string arquivo;
    std::string prefixo;                 // o do módulo do contrato ("geo"), para os nomes
    const CzExtensao* ext = nullptr;     // nulo: não carregou (o problema já anotado)
    bool tentou = false;
    std::set<std::string> contratadas;   // as funções, os construtores e os métodos do contrato
    std::set<std::string> erros;         // os error declarados no contrato (o nome completo)

    // Revisão bruta, item 37: as funções, as classes e os métodos da extensão pelo nome, num mapa
    // montado uma vez — a partida conferia cada função do contrato contra a lista inteira (10 mil
    // funções: 960 ms)
    std::unordered_map<std::string, const CzFuncao*> funcoes_por_nome;
    std::unordered_map<std::string, const CzClasse*> classes_por_nome;
    std::unordered_map<std::string, const CzMetodo*> metodos_por_nome;   // "Classe.metodo"
    void indexa() {
        for (std::uint32_t i = 0; i < ext->n_funcoes; ++i) {
            const CzFuncao& fn = elemento(ext->funcoes, i);
            if (fn.assinatura) {
                const std::string sig = fn.assinatura;
                funcoes_por_nome.emplace(sig.substr(0, sig.find('(')), &fn);
            }
        }
        for (std::uint32_t i = 0; i < ext->n_classes; ++i) {
            const CzClasse& cl = elemento(ext->classes, i);
            if (!cl.nome) continue;
            classes_por_nome.emplace(cl.nome, &cl);
            for (std::uint32_t k = 0; k < cl.n_metodos; ++k) {
                const CzMetodo& mt = elemento(cl.metodos, k);
                if (mt.assinatura) {
                    const std::string sig = mt.assinatura;
                    metodos_por_nome.emplace(sig.substr(0, sig.find('(')), &mt);
                }
            }
        }
    }
    const CzClasse* classe(const std::string& n) const {
        const auto it = classes_por_nome.find(n);
        return it == classes_por_nome.end() ? nullptr : it->second;
    }
    std::string nomeCompleto(const std::string& n) const { return prefixo.empty() ? n : prefixo + "::" + n; }
};

enum class Tipo { Funcao, Metodo, Construtor };

struct Externa {
    Biblioteca*            bib = nullptr;
    Tipo                   tipo = Tipo::Funcao;
    std::string            classe;       // num método ou construtor
    std::string            nome;         // "distancia", "insere" (no construtor, o da classe)
    std::string            assinatura;   // a canônica
    std::vector<Parametro> params;       // sem o self
    TipoP                  ret;
    CzImpl                 impl = nullptr;
    void (*destroi)(void*) = nullptr;    // no construtor: a da classe
    void*                  dado = nullptr;    // ABI 1.1: o host->dado desta função
    TipoP                  tipo_self;    // num método ou construtor: o tipo do objeto, lido uma vez (item 25)

    std::string chave() const {
        return tipo == Tipo::Funcao ? nome : tipo == Tipo::Metodo ? classe + "." + nome : classe;
    }
    std::string mostrado() const {
        const std::string m = bib->prefixo.empty() ? "" : bib->prefixo + ".";
        if (tipo == Tipo::Construtor) return "new " + m + classe;
        return m + (tipo == Tipo::Metodo ? classe + "." : "") + nome;
    }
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

// O que a chamada sabe de cada valor da runtime que a extensão recebeu ou criou
struct InfoRef {
    TipoP tipo;
    bool  leitura = false;   // de um parâmetro const (ou lido de dentro de um): não muda
};

}  // namespace cinza::ext

// A chamada em curso (o tipo opaco da ABI): o erro registrado, o que a extensão recebeu e criou
struct CzChamada {
    const cinza::ext::Externa* fn = nullptr;
    bool                       falhou = false;
    bool                       embutido = false;   // IndexError, KeyError... (da própria runtime)
    bool                       tipo_nulo = true;
    std::string                tipo;
    std::string                mensagem;
    std::vector<cinza::Value>  criados;     // o que a extensão criou (solto no fim, se não devolvido)
    std::vector<cinza::Value>  segurados;   // o que ela leu de dentro de uma coleção (vivo até o fim)
    std::unordered_map<const void*, cinza::ext::InfoRef> refs;
    cinza::CzObjeto*           novo_objeto = nullptr;   // no construtor: o objeto a iniciar
    bool                       iniciado = false;
    // Revisão bruta, item 12: a posição do último dict_item de cada dict — ler as entradas em ordem
    // (o que o SDK faz) avança a partir dela, e não do começo a cada uma (era O(n²)); uma escrita
    // no dict (dict_poe, dict_remove) o tira daqui
    struct Cursor {
        std::int64_t                        i;
        cinza::Tabela::const_iterator       it;
    };
    std::unordered_map<const void*, Cursor> cursores;
};

namespace cinza {
const CzClasseDesc* descClassePorNome(const std::string& nome);   // cinzart.cpp
}

namespace cinza::ext {
namespace {

// Revisão bruta, item 24 (extensoes/DESENHO.md 4.8): só a thread da Cinza usa o CzHost — a runtime
// não é segura para threads, e um uso de outra thread corromperia a memória em silêncio. Conferido
// sempre (uma comparação por chamada); de outra thread, o programa termina na hora, com a mensagem
// (não há como lançar um erro na thread da Cinza a partir de outra)
std::thread::id thread_da_cinza;
void confereThread(const char* funcao) {
    if (std::this_thread::get_id() == thread_da_cinza) return;
    std::fprintf(stderr,
                 "ExtensionError: uma extensão chamou %s do CzHost de outra thread (só a thread da chamada pode "
                 "usá-lo: extensoes/DESENHO.md 4.8)\n", funcao);
    std::fflush(stderr);
    std::_Exit(1);
}

// Revisão das extensões (2026-12-08): a mensagem de um erro da extensão que não é UTF-8 — o texto de
// um erro do sistema em Windows-1252, por exemplo ("conex\xe3o recusada") — mantém o que é texto e
// escapa só os bytes inválidos (\xE3). Antes, a mensagem inteira virava um aviso genérico, e o que o
// C++ disse se perdia. (Uma mensagem de erro não é um texto que entra no programa: a decisão 1 da
// revisão bruta, recusar o UTF-8 inválido, vale para os dados; aqui o que importa é o diagnóstico.)
std::string mensagemLegivel(const std::string& m) {
    if (utf8Valido(reinterpret_cast<const unsigned char*>(m.data()), m.size())) return m;
    std::string r;
    for (std::size_t i = 0; i < m.size();) {
        const unsigned char b = static_cast<unsigned char>(m[i]);
        const std::size_t n = b < 0x80 ? 1 : (b & 0xE0) == 0xC0 ? 2 : (b & 0xF0) == 0xE0 ? 3 : (b & 0xF8) == 0xF0 ? 4 : 0;
        if (n && i + n <= m.size() && utf8Valido(reinterpret_cast<const unsigned char*>(m.data() + i), n)) {
            r.append(m, i, n);
            i += n;
            continue;
        }
        static const char* hex = "0123456789ABCDEF";
        r += "\\x";
        r += hex[b >> 4];
        r += hex[b & 0xF];
        ++i;
    }
    return r;
}

void hostErro(CzChamada* c, const char* tipo, const char* mensagem, std::size_t n) {
    confereThread("erro");
    if (!c || c->falhou) return;   // vale o primeiro
    try {
        c->falhou    = true;
        c->tipo_nulo = tipo == nullptr;
        c->tipo      = tipo ? tipo : "";
        c->mensagem  = mensagemLegivel(mensagem ? std::string(mensagem, n) : std::string());
    } catch (...) {
    }
}

void erroTexto(CzChamada* c, const std::string& msg) { hostErro(c, nullptr, msg.data(), msg.size()); }

// Um erro da própria runtime (IndexError, KeyError), com o tipo dele
void erroEmbutido(CzChamada* c, const char* tipo, const std::string& msg) {
    if (!c || c->falhou) return;
    hostErro(c, tipo, msg.data(), msg.size());
    c->embutido = true;
}

void registra(CzChamada& c, const void* o, const TipoP& t, bool leitura) {
    auto [it, novo] = c.refs.emplace(o, InfoRef{t, leitura});
    if (!novo) it->second.leitura = it->second.leitura || leitura;
}

// Um Value da runtime para a ABI (um parâmetro, um elemento lido): os objetos passam emprestados
::CzValor paraAbi(const Value& v, const TipoP& t, bool leitura, CzChamada& c) {
    ::CzValor r{};
    switch (t->k) {
        case TipoExt::K::I32: r.tipo = CZ_I32; r.u.i32 = v.asI32(); break;
        case TipoExt::K::I64: r.tipo = CZ_I64; r.u.i64 = v.asInt(); break;
        case TipoExt::K::F32: r.tipo = CZ_F32; r.u.f32 = v.asF32(); break;
        case TipoExt::K::F64: r.tipo = CZ_F64; r.u.f64 = v.asFloat(); break;
        case TipoExt::K::Bool: r.tipo = CZ_BOOL; r.u.b = v.asBool() ? 1 : 0; break;
        case TipoExt::K::Opc:
            if (v.isNull()) {
                r.tipo = CZ_NULO;
                break;
            }
            return paraAbi(v, t->a, leitura, c);
        case TipoExt::K::Texto: case TipoExt::K::Lista: case TipoExt::K::Dict: case TipoExt::K::Objeto:
            r.tipo = t->k == TipoExt::K::Texto ? CZ_TEXTO : t->k == TipoExt::K::Lista ? CZ_LISTA
                   : t->k == TipoExt::K::Dict  ? CZ_DICT  : CZ_OBJETO;
            r.u.ref = reinterpret_cast<CzRef*>(v.objeto());
            registra(c, v.objeto(), t, leitura);
            break;
        default: throw RuntimeError("ExtensionError", "tipo sem suporte na fronteira", 0, 0);
    }
    return r;
}

// Um valor da ABI para a runtime (um retorno, um valor posto numa coleção): confere o tipo; um
// objeto precisa ser um que a chamada conhece (recebido ou criado), do tipo certo
bool deAbi(const ::CzValor& a, const TipoP& t, CzChamada& c, Value& out, std::string& erro) {
    auto errado = [&](const std::string& esperado) {
        erro = std::string(nomeAbi(a.tipo)) + ", e o tipo é " + esperado;
        return false;
    };
    auto finito = [&](double d) {
        if (std::isfinite(d)) return true;
        erro = "um número que não é finito (NaN ou infinito, que não existem na Cinza)";
        return false;
    };
    switch (t->k) {
        case TipoExt::K::I32:
            if (a.tipo != CZ_I32) return errado("i32");
            out = Value::i32(a.u.i32);
            return true;
        case TipoExt::K::I64:
            if (a.tipo != CZ_I64) return errado("i64");
            out = Value(static_cast<std::int64_t>(a.u.i64));
            return true;
        case TipoExt::K::F32:
            if (a.tipo != CZ_F32) return errado("f32");
            if (!finito(a.u.f32)) return false;
            out = Value::f32(a.u.f32);
            return true;
        case TipoExt::K::F64:
            if (a.tipo != CZ_F64) return errado("f64");
            if (!finito(a.u.f64)) return false;
            out = Value(a.u.f64);
            return true;
        case TipoExt::K::Bool:
            if (a.tipo != CZ_BOOL) return errado("bool");
            out = Value(a.u.b != 0);
            return true;
        case TipoExt::K::Opc:
            if (a.tipo == CZ_NULO) {
                out = Value::nulo();
                return true;
            }
            return deAbi(a, t->a, c, out, erro);
        case TipoExt::K::Texto: case TipoExt::K::Lista: case TipoExt::K::Dict: case TipoExt::K::Objeto: {
            const std::uint32_t esperado = t->k == TipoExt::K::Texto ? CZ_TEXTO : t->k == TipoExt::K::Lista ? CZ_LISTA
                                         : t->k == TipoExt::K::Dict  ? CZ_DICT  : CZ_OBJETO;
            if (a.tipo != esperado || !a.u.ref) return errado(t->texto);
            auto it = c.refs.find(a.u.ref);
            if (it == c.refs.end()) {
                erro = "um valor que não veio do host nesta chamada (dos argumentos, de uma coleção ou de *_novo)";
                return false;
            }
            if (it->second.tipo->texto != t->texto) {
                erro = "um valor do tipo " + it->second.tipo->texto + ", e o tipo é " + t->texto;
                return false;
            }
            cinza::CzValor v{};
            v.tipo = static_cast<std::uint8_t>(t->k == TipoExt::K::Texto ? Value::Kind::STRING
                                             : t->k == TipoExt::K::Lista ? Value::Kind::LIST
                                             : t->k == TipoExt::K::Dict  ? Value::Kind::DICT
                                                                         : Value::Kind::INSTANCE);
            v.u.obj = reinterpret_cast<CzObjeto*>(a.u.ref);
            out = Value::empresta(v);   // com retain: o valor passa a ter mais um dono
            return true;
        }
        default:
            erro = "um tipo sem suporte";
            return false;
    }
}

// ── o CzHost ────────────────────────────────────────────────────────────────

const char* hostTextoBytes(const CzRef* texto, std::size_t* n) {
    confereThread("texto_bytes");
    const auto* s = reinterpret_cast<const CzString*>(texto);
    if (n) *n = s ? s->texto.size() : 0;
    return s ? s->texto.data() : "";
}

CzRef* guardaCriado(CzChamada* c, Value v, const TipoP& t) {
    CzObjeto* o = v.objeto();
    c->criados.push_back(std::move(v));
    registra(*c, o, t, false);
    return reinterpret_cast<CzRef*>(o);
}

CzRef* hostTextoNovo(CzChamada* c, const char* bytes, std::size_t n) {
    confereThread("texto_novo");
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
        static const TipoP texto = leTipoTodo("string");
        return guardaCriado(c, Value{std::string(bytes ? bytes : "", n)}, texto);
    } catch (...) {
        erroTexto(c, "sem memória para o texto");
        return nullptr;
    }
}

// A coleção de um CzRef, com o tipo dela; nulo (e o erro registrado) se não for uma desta chamada
const InfoRef* colecao(CzChamada* c, const CzRef* r, TipoExt::K k, const char* funcao) {
    if (!c) return nullptr;
    auto it = c->refs.find(r);
    if (it == c->refs.end() || it->second.tipo->k != k) {
        erroTexto(c, std::string(funcao) + " recebeu algo que não é " +
                         (k == TipoExt::K::Lista ? "uma lista" : "um dict") + " desta chamada");
        return nullptr;
    }
    return &it->second;
}

bool podeMudar(CzChamada* c, const InfoRef& info, const char* funcao) {
    if (!info.leitura) return true;
    erroTexto(c, std::string(funcao) + ": o valor é const (somente leitura); a extensão não pode alterá-lo");
    return false;
}

std::int64_t hostListaTamanho(const CzRef* lista) {
    confereThread("lista_tamanho");
    const auto* o = reinterpret_cast<const CzObjeto*>(lista);
    if (!o || o->gc_kind != GcKind::List) return -1;
    return static_cast<std::int64_t>(reinterpret_cast<const CinzaList*>(lista)->elements.size());
}

std::string foraDosLimites(std::int64_t i, std::size_t n) {
    return "índice " + std::to_string(i) + " fora dos limites (tamanho: " + std::to_string(n) + ")";
}

std::int32_t hostListaLe(CzChamada* c, const CzRef* lista, std::int64_t i, ::CzValor* valor) {
    confereThread("lista_le");
    try {
        const InfoRef* info = colecao(c, lista, TipoExt::K::Lista, "lista_le");
        if (!info || !valor) return 1;
        const auto& els = reinterpret_cast<const CinzaList*>(lista)->elements;
        if (i < 0 || static_cast<std::size_t>(i) >= els.size()) {
            erroEmbutido(c, "IndexError", foraDosLimites(i, els.size()));
            return 1;
        }
        const Value& e = els[static_cast<std::size_t>(i)];
        if (e.objeto()) c->segurados.push_back(e);   // vivo até o fim da chamada
        *valor = paraAbi(e, info->tipo->a, info->leitura, *c);
        return 0;
    } catch (...) {
        erroTexto(c, "lista_le falhou");
        return 1;
    }
}

CzRef* hostListaNova(CzChamada* c, const char* tipo) {
    confereThread("lista_nova");
    if (!c) return nullptr;
    try {
        TipoP t = tipo ? leTipoTodo(tipo) : nullptr;
        if (!t || t->k != TipoExt::K::Lista) {
            erroTexto(c, std::string("lista_nova recebeu um tipo que não é de lista: '") + (tipo ? tipo : "") + "'");
            return nullptr;
        }
        return guardaCriado(c, Value(novo<CinzaList>()), t);
    } catch (...) {
        erroTexto(c, "sem memória para a lista");
        return nullptr;
    }
}

std::int32_t poeNaLista(CzChamada* c, CzRef* lista, std::int64_t i, const ::CzValor* valor, bool acrescenta,
                        const char* funcao) {
    try {
        const InfoRef* info = colecao(c, lista, TipoExt::K::Lista, funcao);
        if (!info || !valor || !podeMudar(c, *info, funcao)) return 1;
        Value v;
        std::string erro;
        if (!deAbi(*valor, info->tipo->a, *c, v, erro)) {
            erroTexto(c, std::string(funcao) + ": veio " + erro);
            return 1;
        }
        auto& els = reinterpret_cast<CinzaList*>(lista)->elements;
        if (acrescenta) {
            els.push_back(std::move(v));
            return 0;
        }
        if (i < 0 || static_cast<std::size_t>(i) >= els.size()) {
            erroEmbutido(c, "IndexError", foraDosLimites(i, els.size()));
            return 1;
        }
        els[static_cast<std::size_t>(i)] = std::move(v);
        return 0;
    } catch (...) {
        erroTexto(c, std::string(funcao) + " falhou");
        return 1;
    }
}

std::int32_t hostListaPoe(CzChamada* c, CzRef* lista, std::int64_t i, const ::CzValor* valor) {
    confereThread("lista_poe");
    return poeNaLista(c, lista, i, valor, false, "lista_poe");
}
std::int32_t hostListaAcrescenta(CzChamada* c, CzRef* lista, const ::CzValor* valor) {
    confereThread("lista_acrescenta");
    return poeNaLista(c, lista, 0, valor, true, "lista_acrescenta");
}

std::int32_t hostListaRemove(CzChamada* c, CzRef* lista, std::int64_t i) {
    confereThread("lista_remove");
    try {
        const InfoRef* info = colecao(c, lista, TipoExt::K::Lista, "lista_remove");
        if (!info || !podeMudar(c, *info, "lista_remove")) return 1;
        auto& els = reinterpret_cast<CinzaList*>(lista)->elements;
        if (i < 0 || static_cast<std::size_t>(i) >= els.size()) {
            erroEmbutido(c, "IndexError", foraDosLimites(i, els.size()));
            return 1;
        }
        Value morto = els[static_cast<std::size_t>(i)];   // um empréstimo dele ainda vale até o fim da chamada
        removeDaLista(els, static_cast<std::size_t>(i));   // revisão bruta, item 14
        if (morto.objeto()) c->segurados.push_back(std::move(morto));   // um empréstimo dele ainda vale
        return 0;
    } catch (...) {
        erroTexto(c, "lista_remove falhou");
        return 1;
    }
}

std::int64_t hostDictTamanho(const CzRef* dict) {
    confereThread("dict_tamanho");
    const auto* o = reinterpret_cast<const CzObjeto*>(dict);
    if (!o || o->gc_kind != GcKind::Dict) return -1;
    return static_cast<std::int64_t>(reinterpret_cast<const CinzaDict*>(dict)->entries.size());
}

bool chaveDe(CzChamada* c, const InfoRef& info, const ::CzValor* chave, Value& k, const char* funcao) {
    std::string erro;
    if (chave && deAbi(*chave, info.tipo->a, *c, k, erro)) return true;
    erroTexto(c, std::string(funcao) + ": a chave: " + (chave ? "veio " + erro : std::string("nula")));
    return false;
}

std::int32_t hostDictLe(CzChamada* c, const CzRef* dict, const ::CzValor* chave, ::CzValor* valor) {
    confereThread("dict_le");
    try {
        const InfoRef* info = colecao(c, dict, TipoExt::K::Dict, "dict_le");
        Value k;
        if (!info || !valor || !chaveDe(c, *info, chave, k, "dict_le")) return -1;
        const auto* e = reinterpret_cast<const CinzaDict*>(dict)->entries.find(k);
        if (!e) return 0;
        if (e->second.objeto()) c->segurados.push_back(e->second);
        *valor = paraAbi(e->second, info->tipo->b, info->leitura, *c);
        return 1;
    } catch (...) {
        erroTexto(c, "dict_le falhou");
        return -1;
    }
}

std::int32_t hostDictItem(CzChamada* c, const CzRef* dict, std::int64_t i, ::CzValor* chave, ::CzValor* valor) {
    confereThread("dict_item");
    try {
        const InfoRef* info = colecao(c, dict, TipoExt::K::Dict, "dict_item");
        if (!info || !chave || !valor) return 1;
        const auto& t = reinterpret_cast<const CinzaDict*>(dict)->entries;
        if (i < 0 || static_cast<std::size_t>(i) >= t.size()) {
            erroEmbutido(c, "IndexError", foraDosLimites(i, t.size()));
            return 1;
        }
        auto cur = c->cursores.find(dict);
        if (cur == c->cursores.end() || cur->second.i > i)
            cur = c->cursores.insert_or_assign(dict, CzChamada::Cursor{0, t.begin()}).first;
        for (; cur->second.i < i; ++cur->second.i) ++cur->second.it;
        const Value& kv = cur->second.it->first;
        const Value& vv = cur->second.it->second;
        if (kv.objeto()) c->segurados.push_back(kv);
        if (vv.objeto()) c->segurados.push_back(vv);
        *chave = paraAbi(kv, info->tipo->a, true, *c);   // a chave nunca muda
        *valor = paraAbi(vv, info->tipo->b, info->leitura, *c);
        return 0;
    } catch (...) {
        erroTexto(c, "dict_item falhou");
        return 1;
    }
}

CzRef* hostDictNovo(CzChamada* c, const char* tipo) {
    confereThread("dict_novo");
    if (!c) return nullptr;
    try {
        TipoP t = tipo ? leTipoTodo(tipo) : nullptr;
        if (!t || t->k != TipoExt::K::Dict) {
            erroTexto(c, std::string("dict_novo recebeu um tipo que não é de dict: '") + (tipo ? tipo : "") + "'");
            return nullptr;
        }
        return guardaCriado(c, Value(novo<CinzaDict>()), t);
    } catch (...) {
        erroTexto(c, "sem memória para o dict");
        return nullptr;
    }
}

std::int32_t hostDictPoe(CzChamada* c, CzRef* dict, const ::CzValor* chave, const ::CzValor* valor) {
    confereThread("dict_poe");
    try {
        const InfoRef* info = colecao(c, dict, TipoExt::K::Dict, "dict_poe");
        Value k, v;
        if (!info || !valor || !podeMudar(c, *info, "dict_poe") || !chaveDe(c, *info, chave, k, "dict_poe")) return 1;
        std::string erro;
        if (!deAbi(*valor, info->tipo->b, *c, v, erro)) {
            erroTexto(c, "dict_poe: o valor: veio " + erro);
            return 1;
        }
        reinterpret_cast<CinzaDict*>(dict)->entries.poe(k, v);
        c->cursores.erase(dict);   // item 12: as posições mudaram
        return 0;
    } catch (...) {
        erroTexto(c, "dict_poe falhou");
        return 1;
    }
}

std::int32_t hostDictRemove(CzChamada* c, CzRef* dict, const ::CzValor* chave) {
    confereThread("dict_remove");
    try {
        const InfoRef* info = colecao(c, dict, TipoExt::K::Dict, "dict_remove");
        Value k;
        if (!info || !podeMudar(c, *info, "dict_remove") || !chaveDe(c, *info, chave, k, "dict_remove")) return 1;
        Value morto;
        c->cursores.erase(dict);   // item 12: as posições mudam
        if (!reinterpret_cast<CinzaDict*>(dict)->entries.remove(k, &morto)) {
            erroEmbutido(c, "KeyError", "a chave não existe no dict");
            return 1;
        }
        if (morto.objeto()) c->segurados.push_back(std::move(morto));
        return 0;
    } catch (...) {
        erroTexto(c, "dict_remove falhou");
        return 1;
    }
}

// Os dois "campos" de um objeto extern: o dado e a função que o destrói, como ponteiros
void poeDado(ClassInstance& o, void* dado, void (*destroi)(void*)) {
    o.fields[0] = Value(reinterpret_cast<const TypeInfo*>(dado));
    o.fields[1] = Value(reinterpret_cast<const TypeInfo*>(reinterpret_cast<void*>(destroi)));
}

std::int32_t hostObjetoInicia(CzChamada* c, CzRef* objeto, void* dado) {
    confereThread("objeto_inicia");
    if (!c) return 1;
    if (!c->novo_objeto || reinterpret_cast<CzObjeto*>(objeto) != c->novo_objeto || c->iniciado) {
        erroTexto(c, "objeto_inicia só vale no construtor, uma vez, com o objeto novo (args[0])");
        return 1;
    }
    if (!dado) {
        erroTexto(c, "objeto_inicia recebeu um dado nulo");
        return 1;
    }
    poeDado(*reinterpret_cast<ClassInstance*>(objeto), dado, c->fn->destroi);
    c->iniciado = true;
    return 0;
}

CzRef* hostObjetoNovo(CzChamada* c, const char* classe, void* dado) {
    confereThread("objeto_novo");
    if (!c) return nullptr;
    try {
        const Biblioteca& b = *c->fn->bib;
        const std::string nome = classe ? classe : "";
        const CzClasse* cl = b.classe(nome);
        const CzClasseDesc* d = cinza::descClassePorNome(b.nomeCompleto(nome));
        if (!cl || !d || !d->externa) {
            erroTexto(c, "objeto_novo: a classe '" + nome + "' não é uma extern class do contrato");
            return nullptr;
        }
        if (!dado) {
            erroTexto(c, "objeto_novo recebeu um dado nulo");
            return nullptr;
        }
        Ref<ClassInstance> o = novoComCampos<ClassInstance>(2, d);
        poeDado(*o, dado, cl->destroi);
        return guardaCriado(c, Value(std::move(o)), leTipoTodo(nome));
    } catch (...) {
        erroTexto(c, "sem memória para o objeto");
        return nullptr;
    }
}

// ABI 1.1: o dado da função desta chamada
void* hostDado(CzChamada* c) {
    confereThread("dado");
    return c && c->fn ? c->fn->dado : nullptr;
}

// ABI 1.1 (revisão bruta, item 36): as listas em lote — a lista é conferida (de quem, de que tipo,
// se é const) uma vez, e não a cada elemento; os elementos vão num laço daqui
std::int32_t hostListaLeVarios(CzChamada* c, const CzRef* lista, std::int64_t ini, std::int64_t n, ::CzValor* valores) {
    confereThread("lista_le_varios");
    try {
        const InfoRef* info = colecao(c, lista, TipoExt::K::Lista, "lista_le_varios");
        if (!info || (n > 0 && !valores)) return 1;
        const auto& els = reinterpret_cast<const CinzaList*>(lista)->elements;
        const auto tam = static_cast<std::int64_t>(els.size());
        if (ini < 0 || n < 0 || ini > tam || n > tam - ini) {
            erroEmbutido(c, "IndexError", "o trecho [" + std::to_string(ini) + ", " + std::to_string(ini) + " + " +
                                              std::to_string(n) + ") fora dos limites (tamanho: " +
                                              std::to_string(tam) + ")");
            return 1;
        }
        const TipoP& t = info->tipo->a;
        for (std::int64_t k = 0; k < n; ++k) {
            const Value& e = els[static_cast<std::size_t>(ini + k)];
            if (e.objeto()) c->segurados.push_back(e);   // vivo até o fim da chamada
            valores[k] = paraAbi(e, t, info->leitura, *c);
        }
        return 0;
    } catch (...) {
        erroTexto(c, "lista_le_varios falhou");
        return 1;
    }
}

std::int32_t hostListaAcrescentaVarios(CzChamada* c, CzRef* lista, const ::CzValor* valores, std::int64_t n) {
    confereThread("lista_acrescenta_varios");
    try {
        const InfoRef* info = colecao(c, lista, TipoExt::K::Lista, "lista_acrescenta_varios");
        if (!info || n < 0 || (n > 0 && !valores) || !podeMudar(c, *info, "lista_acrescenta_varios")) return 1;
        std::vector<Value> novos;
        novos.reserve(static_cast<std::size_t>(n));
        for (std::int64_t k = 0; k < n; ++k) {   // confere todos antes de pôr algum (tudo ou nada)
            Value v;
            std::string erro;
            if (!deAbi(valores[k], info->tipo->a, *c, v, erro)) {
                erroTexto(c, "lista_acrescenta_varios: o elemento " + std::to_string(k) + ": veio " + erro);
                return 1;
            }
            novos.push_back(std::move(v));
        }
        auto& els = reinterpret_cast<CinzaList*>(lista)->elements;
        // o crescimento geométrico, como o do push_back: a reserva do tamanho exato a cada bloco
        // realocava e movia a lista inteira a cada 4096 elementos (o SDK devolve um std::vector em
        // blocos) — quadrático: 1 milhão de f64 do C++ para a Cinza levava 806 ms (11 ms no outro
        // sentido). Achado ao medir para o capítulo 28 do livro
        if (els.capacity() < els.size() + novos.size())
            els.reserve(std::max(els.size() + novos.size(), els.capacity() * 2));
        for (auto& v : novos) els.push_back(std::move(v));
        return 0;
    } catch (...) {
        erroTexto(c, "lista_acrescenta_varios falhou");
        return 1;
    }
}

void* hostObjetoDado(const CzRef* objeto) {
    confereThread("objeto_dado");
    const auto* o = reinterpret_cast<const CzObjeto*>(objeto);
    if (!o || o->gc_kind != GcKind::Instance) return nullptr;
    const auto* x = reinterpret_cast<const ClassInstance*>(o);
    const CzClasseDesc* d = x->classe();
    if (!d || !d->externa || x->fields.size() < 2) return nullptr;
    return const_cast<void*>(x->fields[0].v.u.ptr);
}

const CzHost& host() {
    static const CzHost h = [] {
        CzHost x{};
        x.tamanho          = sizeof(CzHost);
        x.abi_principal    = CZ_ABI_PRINCIPAL;
        x.abi_menor        = CZ_ABI_MENOR;
        x.recursos         = 0;
        x.versao_cinza     = CINZA_VERSAO;
        x.erro             = hostErro;
        x.texto_bytes      = hostTextoBytes;
        x.texto_novo       = hostTextoNovo;
        x.lista_tamanho    = hostListaTamanho;
        x.lista_le         = hostListaLe;
        x.lista_nova       = hostListaNova;
        x.lista_poe        = hostListaPoe;
        x.lista_acrescenta = hostListaAcrescenta;
        x.lista_remove     = hostListaRemove;
        x.dict_tamanho     = hostDictTamanho;
        x.dict_le          = hostDictLe;
        x.dict_item        = hostDictItem;
        x.dict_novo        = hostDictNovo;
        x.dict_poe         = hostDictPoe;
        x.dict_remove      = hostDictRemove;
        x.objeto_inicia    = hostObjetoInicia;
        x.objeto_novo      = hostObjetoNovo;
        x.objeto_dado      = hostObjetoDado;
        x.dado                    = hostDado;                    // 1.1
        x.lista_le_varios         = hostListaLeVarios;           // 1.1
        x.lista_acrescenta_varios = hostListaAcrescentaVarios;   // 1.1
        return x;
    }();
    return h;
}

// ── o carregador ─────────────────────────────────────────────────────────────

void problema(const std::string& msg) { problemas().push_back(msg); }

// A extensão fica ao lado do programa, na pasta <nome>.nativo/ (seções 6.3 e 6.5): nunca pelo PATH
// nem pela pasta atual. As dependências dela ficam na mesma pasta: no Windows, o
// LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR as procura ali (durante toda a carga); no Linux, o RPATH $ORIGIN
// que o cinza ext build grava na biblioteca
void carrega(Biblioteca& b) {
    b.tentou = true;
    thread_da_cinza = std::this_thread::get_id();   // a partida roda na thread da Cinza (item 24)
#ifdef _WIN32
    const char* extensao = ".dll";
#else
    const char* extensao = ".so";
#endif
    const fs::path arq = caminhoUtf8(caminhoDoExecutavel()).parent_path() / (b.nome + ".nativo") / (b.nome + extensao);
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
                 "na pasta dela?)");
        return;
    }
    entrada = reinterpret_cast<Entrada>(reinterpret_cast<void*>(GetProcAddress(h, "cz_extensao_1")));
#else
    void* h = dlopen(arq.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h) {
        const char* e = dlerror();
        problema("não foi possível carregar a extensão '" + b.nome + "' (" + b.arquivo + "): " +
                 (e ? e : "erro desconhecido"));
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
    if ((e->n_funcoes && !e->funcoes) || (e->n_classes && !e->classes)) {
        problema("a extensão '" + b.nome + "' diz ter funções ou classes, sem a tabela delas");
        return;
    }
    for (std::uint32_t i = 0; i < e->n_classes; ++i) {
        const CzClasse& cl = elemento(e->classes, i);
        if (e->classes[0].tamanho < CLASSE_1_0 || !cl.nome || (cl.n_metodos && !cl.metodos)) {
            problema("a extensão '" + b.nome + "' registra uma classe incompleta");
            return;
        }
    }
    b.ext = e;
    b.indexa();
}

Biblioteca& biblioteca(const std::string& nome) {
    for (auto& b : bibliotecas())
        if (b->nome == nome) return *b;
    bibliotecas().push_back(std::make_unique<Biblioteca>());
    bibliotecas().back()->nome = nome;
    return *bibliotecas().back();
}

std::string antesDoParentese(const std::string& sig) { return sig.substr(0, sig.find('(')); }

// "f(const list<i32>,string)->f64" (ou, num construtor, "Indice(i32)") → os tipos
bool leAssinatura(const std::string& sig, std::vector<Parametro>& params, TipoP& ret) {
    const std::size_t a = sig.find('(');
    std::size_t f = std::string::npos, prof = 0;
    for (std::size_t i = a; a != std::string::npos && i < sig.size(); ++i) {
        if (sig[i] == '(' || sig[i] == '<') ++prof;
        else if ((sig[i] == ')' || sig[i] == '>') && --prof == 0) {
            f = i;
            break;
        }
    }
    if (a == std::string::npos || f == std::string::npos) return false;
    std::string_view dentro(sig.data() + a + 1, f - a - 1);
    while (!dentro.empty()) {
        Parametro p;
        if (dentro.substr(0, 6) == "const ") {
            p.constante = true;
            dentro.remove_prefix(6);
        }
        p.tipo = leTipo(dentro);
        if (!p.tipo || p.tipo->k == TipoExt::K::Vazio) return false;
        params.push_back(p);
        if (!dentro.empty()) {
            if (dentro[0] != ',') return false;
            dentro.remove_prefix(1);
        }
    }
    std::string_view resto(sig.data() + f + 1, sig.size() - f - 1);
    if (resto.empty()) {   // o construtor
        ret = leTipoTodo("void");
        return true;
    }
    if (resto.substr(0, 2) != "->") return false;
    ret = leTipoTodo(resto.substr(2));
    return ret != nullptr;
}

int marcador_erro = 0;   // o resolve de um "@exterro:" devolve o endereço dele

// A função registrada pela extensão com a mesma chave (o nome; a classe e o método; o construtor)
const char* registrada(const Biblioteca& b, const Externa& x, CzImpl& impl, void (*&destroi)(void*),
                       void*& dado) {
    if (x.tipo == Tipo::Funcao) {
        const auto it = b.funcoes_por_nome.find(x.nome);
        if (it == b.funcoes_por_nome.end()) return nullptr;
        impl = it->second->impl;
        dado = dadoSeHouver(*it->second);
        return it->second->assinatura;
    }
    const CzClasse* cl = b.classe(x.classe);
    if (!cl) return nullptr;
    if (x.tipo == Tipo::Construtor) {
        impl = cl->construtor;
        destroi = cl->destroi;
        dado = cl->tamanho >= offsetof(CzClasse, dado_construtor) + sizeof(void*) ? cl->dado_construtor : nullptr;
        return cl->assinatura_construtor;
    }
    const auto it = b.metodos_por_nome.find(x.classe + "." + x.nome);
    if (it == b.metodos_por_nome.end()) return nullptr;
    impl = it->second->impl;
    dado = dadoSeHouver(*it->second);
    return it->second->assinatura;
}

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
    const std::string antes = antesDoParentese(x->assinatura);
    const std::size_t ponto = antes.find('.');
    if (ponto != std::string::npos) {
        x->tipo   = Tipo::Metodo;
        x->classe = antes.substr(0, ponto);
        x->nome   = antes.substr(ponto + 1);
    } else if (x->assinatura.find(")->") == std::string::npos) {
        x->tipo   = Tipo::Construtor;
        x->classe = x->nome = antes;
    } else {
        x->nome = antes;
    }
    leAssinatura(x->assinatura, x->params, x->ret);   // a do contrato: sempre canônica
    if (x->tipo != Tipo::Funcao) x->tipo_self = leTipoTodo(x->classe);
    b.contratadas.insert(x->chave());
    if (b.ext) {
        CzImpl impl = nullptr;
        void (*destroi)(void*) = nullptr;
        void* dado = nullptr;
        const char* sig = registrada(b, *x, impl, destroi, dado);
        const std::string oque = x->tipo == Tipo::Funcao ? "'" + x->nome + "'"
                               : x->tipo == Tipo::Metodo ? "o método '" + x->classe + "." + x->nome + "'"
                                                         : "o construtor de '" + x->classe + "'";
        if (!sig) {
            problema("a extensão '" + b.nome + "' não cumpre o contrato: o contrato declara " + x->assinatura +
                     ", e a extensão não registra " + oque);
        } else if (x->assinatura != sig) {
            problema("a extensão '" + b.nome + "' não cumpre o contrato:\n    o contrato declara " + x->assinatura +
                     "\n    a extensão registra " + sig);
        } else if (!impl || (x->tipo == Tipo::Construtor && !destroi)) {
            problema("a extensão '" + b.nome + "' registra " + x->assinatura + " sem a função" +
                     (x->tipo == Tipo::Construtor ? " (ou sem o destroi da classe)" : ""));
        } else {
            x->impl    = impl;
            x->destroi = destroi;
            x->dado    = dado;
        }
    }
    externas().push_back(std::move(x));
    return externas().back().get();
}

void extensoesConfere() {
    for (const auto& b : bibliotecas()) {
        if (!b->ext) continue;
        std::set<std::string> vistas;
        auto confere = [&](const std::string& chave, const std::string& sig) {
            if (!vistas.insert(chave).second)
                problema("a extensão '" + b->nome + "' registra '" + chave + "' duas vezes");
            else if (!b->contratadas.count(chave))
                problema("a extensão '" + b->nome + "' não cumpre o contrato: ela registra " + sig +
                         ", que o contrato não declara");
        };
        for (std::uint32_t i = 0; i < b->ext->n_funcoes; ++i) {
            const CzFuncao& fn = elemento(b->ext->funcoes, i);
            if (!fn.assinatura) problema("a extensão '" + b->nome + "' registra uma função sem assinatura");
            else confere(antesDoParentese(fn.assinatura), fn.assinatura);
        }
        for (std::uint32_t i = 0; i < b->ext->n_classes; ++i) {
            const CzClasse& cl = elemento(b->ext->classes, i);
            if (cl.assinatura_construtor) confere(cl.nome, cl.assinatura_construtor);
            for (std::uint32_t k = 0; k < cl.n_metodos; ++k) {
                const CzMetodo& mt = elemento(cl.metodos, k);
                if (mt.assinatura) confere(antesDoParentese(mt.assinatura), mt.assinatura);
            }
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
    const std::size_t self = x.tipo == Tipo::Funcao ? 0 : 1;   // o objeto vem antes, num método ou construtor
    if (!x.impl || args.size() != x.params.size() + self)   // a partida não deixaria chegar aqui
        throw RuntimeError("ExtensionError", x.mostrado() + ": a função da extensão não está disponível", 0, 0);

    CzChamada c;
    c.fn = &x;
    // revisão bruta, item 25: até 8 argumentos na pilha (sem alocar a cada chamada)
    ::CzValor pequenos[8];
    std::vector<::CzValor> grandes;
    if (args.size() > 8) grandes.resize(args.size());
    ::CzValor* abi = args.size() > 8 ? grandes.data() : pequenos;   // o ::CzValor da ABI, não o da runtime
    if (self) {
        abi[0].tipo  = CZ_OBJETO;
        abi[0].u.ref = reinterpret_cast<CzRef*>(args[0].objeto());
        registra(c, args[0].objeto(), x.tipo_self, false);
        if (x.tipo == Tipo::Construtor) c.novo_objeto = args[0].objeto();
    }
    for (std::size_t i = 0; i < x.params.size(); ++i)
        abi[i + self] = paraAbi(args[i + self], x.params[i].tipo, x.params[i].constante, c);

    ::CzValor r{};
    std::int32_t estado = 0;
    // o que o programa imprimiu aparece antes da chamada: uma extensão pode esperar (a próxima
    // requisição de um servidor, uma resposta da rede) — decisão do autor, 2026-12-08, como o
    // Time.sleep, o input e o Process. Com o buffer vazio, o flush não custa nada
    std::cout.flush();
    try {
        estado = x.impl(&c, abi, &r);
    } catch (...) {   // uma exceção do C++ que atravessou a ABI (sem o SDK): o melhor que dá
        if (!c.falhou) erroTexto(&c, "uma exceção do C++ escapou da extensão");
        estado = 1;
    }

    if (estado != 0 || c.falhou) {
        if (!c.falhou)
            throw RuntimeError("ExtensionError", x.mostrado() + ": a extensão falhou sem dizer o motivo", 0, 0);
        if (c.embutido) throw RuntimeError(c.tipo, c.mensagem, 0, 0);
        if (c.tipo_nulo) throw RuntimeError("ExtensionError", x.mostrado() + ": " + c.mensagem, 0, 0);
        const std::string completo = x.bib->nomeCompleto(c.tipo);
        if (x.bib->erros.count(completo)) throw RuntimeError(completo, c.mensagem, 0, 0);
        throw RuntimeError("ExtensionError", x.mostrado() + ": o erro '" + c.tipo +
                                                 "' não está declarado no contrato: " + c.mensagem,
                           0, 0);
    }
    if (x.tipo == Tipo::Construtor) {
        if (!c.iniciado)
            throw RuntimeError("ExtensionError", x.mostrado() + ": o construtor não deu o dado do objeto "
                                                                "(host->objeto_inicia)",
                               0, 0);
        return Value();
    }
    if (x.ret->k == TipoExt::K::Vazio) return Value();
    Value v;
    std::string erro;
    if (!deAbi(r, x.ret, c, v, erro))
        throw RuntimeError("ExtensionError", x.mostrado() + ": a extensão devolveu " + erro, 0, 0);
    return v;
}

}  // namespace cinza
