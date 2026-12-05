#include "natives.h"
#include "runtime_error.h"
#include "utf8.h"
#include <iostream>
#include <unordered_map>
#ifdef _WIN32
#include <io.h>        // _isatty, _fileno (pause)
#else
#include <unistd.h>    // isatty
#endif

namespace cinza {

// ============================================================================
// PRELUDE (C6)
// ============================================================================

// print(any...) -> void: argumentos separados por espaço, e fim de linha
static Value nativePrint(std::span<const Value> args) {
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) std::cout << " ";
        std::cout << args[i].toString();
    }
    std::cout << "\n";
    return Value();
}

// range(inicio, fim[, passo]): de inicio (inclusive) até fim (exclusive). Passo
// negativo conta para baixo; passo 0 é ValueError. Seção K: os elementos têm o
// tipo dos argumentos (i32 ou i64; o semântico já os deixou na mesma largura).
static Value nativeRange(std::span<const Value> args) {
    const bool i32 = args[0].kind() == Value::Kind::I32;
    const std::int64_t inicio = args[0].asInt();
    const std::int64_t fim    = args[1].asInt();
    const std::int64_t passo  = args.size() == 3 ? args[2].asInt() : 1;

    if (passo == 0)
        throw RuntimeError("ValueError: o passo de 'range' não pode ser 0");
    // a lista inteira na memória: o mesmo limite de Lists.repeat (antes, um range
    // enorme esgotava a memória com erro interno). O for sobre range não cria a
    // lista e não tem limite.
    const long double qtd = (static_cast<long double>(fim) - inicio) / passo;
    if (qtd > 100'000'000.0L)
        throw RuntimeError("ValueError: 'range' de mais de 100 milhões de elementos (use-o direto no "
                           "for, que não cria a lista)");

    std::vector<Value> elems;
    for (std::int64_t i = inicio; passo > 0 ? i < fim : i > fim;) {
        elems.push_back(i32 ? Value::i32(static_cast<std::int32_t>(i)) : Value(i));
        if (__builtin_add_overflow(i, passo, &i)) break;   // chegou ao limite de i64
    }
    return makeList(std::move(elems));
}

// input(string prompt) -> string: mostra o prompt (sem pular linha) e lê uma
// linha da entrada, sem o fim de linha. Fim da entrada é IOError.
static Value nativeInput(std::span<const Value> args) {
    std::cout << args[0].asString() << std::flush;
    std::string linha;
    if (!std::getline(std::cin, linha)) return Value::nulo();   // Q1b: o fim da entrada é null
    if (!linha.empty() && linha.back() == '\r') linha.pop_back();
    // revisão bruta, decisão 1: o texto que entra é UTF-8 válido
    if (const std::size_t i = utf8::primeiroInvalido(linha); i != std::string::npos)
        throw RuntimeError("ValueError: 'input': a linha lida não é texto UTF-8 válido (byte inválido na posição " +
                           std::to_string(i) + ")");
    return Value(std::move(linha));
}

// pause([string mensagem]) -> void: espera o Enter, para a janela do terminal não fechar no fim do
// programa (o system("pause") do C++, sem shell). Mostra a mensagem (a padrão, ou a do argumento; ""
// não mostra nada) e lê uma linha. Fora de um terminal — a entrada redirecionada, um pipe, um teste —
// não faz nada: nem mostra a mensagem, nem consome a entrada, e o programa nunca fica preso.
static bool entradaEhTerminal() {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

static Value nativePause(std::span<const Value> args) {
    std::cout << std::flush;   // o que o programa escreveu antes aparece antes da espera
    if (!entradaEhTerminal()) return Value();
    std::cout << (args.empty() ? std::string("Pressione Enter para continuar...") : args[0].asString())
              << std::flush;
    std::string linha;
    std::getline(std::cin, linha);   // o fim da entrada (Ctrl+Z, Ctrl+D) também segue
    return Value();
}

// exit([i64 código]) -> void: encerra o programa com o código (padrão 0, de 0
// a 255), depois de rodar os finally pendentes (EXIT_KIND, runtime_error.h)
static Value nativeExit(std::span<const Value> args) {
    const std::int64_t codigo = args.empty() ? 0 : args[0].asInt();
    if (codigo < 0 || codigo > 255)
        throw RuntimeError("ValueError: o código de 'exit' precisa estar entre 0 e 255 (recebeu " +
                           std::to_string(codigo) + ")");
    throw RuntimeError(EXIT_KIND, std::to_string(codigo), 0, 0);
}

const NativeFn* findPrelude(const std::string& name) {
    auto& t = TypeContext::instance();
    static const std::unordered_map<std::string, NativeFn> prelude = {
        {"print", {"print", {t.typeVar("any")}, t.voidType(), nativePrint, 0, true}},
        {"range", {"range", {t.typeVar("inteiro"), t.typeVar("inteiro"), t.typeVar("inteiro")},
                   t.list(t.typeVar("inteiro")), nativeRange, 2, false}},
        {"input", {"input", {t.stringType()}, t.optional(t.stringType()), nativeInput}},
        {"exit",  {"exit",  {t.i64Type()}, t.voidType(), nativeExit, NativeFn::SEM_OBRIGATORIOS}},
        {"pause", {"pause", {t.stringType()}, t.voidType(), nativePause, NativeFn::SEM_OBRIGATORIOS}},
    };
    auto it = prelude.find(name);
    return it != prelude.end() ? &it->second : nullptr;
}

} // namespace cinza
