// cinzac — o compilador nativo da Cinza (llvm/DESENHO.md, seção 9):
//
//   cinzac prog.cinza -o prog.exe          compila e liga
//   cinzac -O2 prog.cinza -o prog.exe      com otimização
//   cinzac --emit-cir prog.cinza           mostra a CIR
//   cinzac --emit-llvm prog.cinza [-o p.ll] grava (ou mostra) o IR do LLVM
//   cinzac --confere-layout                confere as estruturas da interface (LLVM x GCC)
//
// O front-end é o mesmo do cinza (mesmos diagnósticos). Códigos de saída: 0 certo,
// 1 erro do programa ou da ligação, 75 recurso que o cinzac ainda não compila.
#include "../ast.h"
#include "../diagnostics.h"
#include "../module_loader.h"
#include "../pacotes.h"
#include "../plataforma.h"
#include "../semantic.h"
#include "../source_files.h"
#include "../versao.h"
#include "emissor.h"
#include "gera_cir.h"
#ifdef CINZA_LLD
#include "ligador.h"
#endif
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>

using namespace cinza;

namespace {

constexpr int NAO_SUPORTADO = 75;

void ajuda() {
    std::cout << "cinzac — compilador nativo da Cinza (LLVM)\n\n"
                 "Uso: cinzac [opções] arquivo.cinza [-o saída]\n\n"
                 "  -o ARQUIVO        executável (padrão: o nome do programa; .exe no Windows)\n"
                 "  -O2               com otimização\n"
                 "  --emit-cir        mostra a CIR e para\n"
                 "  --emit-llvm       grava o IR do LLVM (em -o, ou na saída) e para\n"
                 "  --manter-objeto   não apaga o .o depois de ligar\n"
                 "  --depuracao       mantém os símbolos e a informação de depuração no executável\n"
                 "                    (para um depurador; o executável fica maior)\n"
                 "  --asan            o código gerado com o AddressSanitizer (ligar com o runtime\n"
                 "                    dele: CINZA_GXX=clang++ CINZA_LIGACAO=-fsanitize=address)\n"
                 "  --confere-layout  confere as estruturas da interface com o runtime\n"
                 "  --version         mostra a versão da linguagem, do cinzac e do LLVM\n";
}

bool leArquivo(const std::string& nome, std::string& conteudo) {
    std::ifstream f(caminhoUtf8(nome), std::ios::binary);
    if (!f) return false;
    std::ostringstream s;
    s << f.rdbuf();
    conteudo = s.str();
    return true;
}

// Revisão bruta, item 19: a saída nunca é um arquivo de entrada da compilação — o principal, um
// módulo importado, um czm.mod ou czm.lock lido, a biblioteca de uma extensão —, comparados como
// arquivos (o mesmo arquivo por outro caminho, outra caixa no Windows, um link): o executável o
// apagaria. `qual`: o arquivo de entrada
bool saidaSobreEntrada(const std::string& saida, std::string& qual) {
    std::error_code ec;
    const std::filesystem::path s = caminhoUtf8(saida);
    if (!std::filesystem::exists(s, ec)) return false;   // um arquivo novo não apaga nada
    auto mesmo = [&](const std::string& c) {
        std::error_code e;
        return std::filesystem::equivalent(s, caminhoUtf8(c), e) && !e;
    };
    for (const ArquivoLido& a : arquivosLidos())
        if (!a.sha256.empty() && mesmo(a.caminho)) {
            qual = a.caminho;
            return true;
        }
    for (const BibliotecaNativa& b : bibliotecasNativas())
        if (mesmo(b.arquivo)) {
            qual = b.arquivo;
            return true;
        }
    return false;
}

// Revisão bruta, item 9: `p` é `pasta` ou fica dentro dela (comparadas como pastas: outra caixa no
// Windows, um link)
bool dentroDe(const std::filesystem::path& p, const std::filesystem::path& pasta) {
    std::error_code ec;
    for (std::filesystem::path x = p; !x.empty(); x = x.parent_path()) {
        if (std::filesystem::equivalent(x, pasta, ec)) return true;
        if (x == x.parent_path()) break;
    }
    return false;
}

// Revisão bruta, item 9 (extensoes/DESENHO.md 6.5): a pasta de uma extensão vai para `destino`
// (<nome>.nativo/, ao lado do executável). Na cópia, só os arquivos que mudaram (pelo tamanho e
// pelo instante; a cópia leva o instante da origem), e o que sobrou de uma cópia anterior sai: uma
// pasta de GB (o libtorch) não é copiada a cada compilação. Com `por_link` (o cache do cinza), um
// link para a pasta (uma junção no Windows), sem cópia; sem link possível, a cópia
bool entregaExtensao(const std::filesystem::path& origem, const std::filesystem::path& destino, bool por_link,
                     std::string& erro) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (fs::equivalent(origem, destino, ec)) return true;   // já é ela
    if (por_link) {
        apagaArvore(destino, ec);
        ec.clear();
        if (criaLinkDePasta(destino, origem, ec)) return true;
        ec.clear();
    }
    if (ehLink(destino) || (fs::exists(destino, ec) && !fs::is_directory(destino, ec))) apagaArvore(destino, ec);
    ec.clear();
    fs::create_directories(destino, ec);
    if (!fs::is_directory(destino, ec)) {
        erro = "não foi possível criar a pasta '" + textoCaminho(destino) + "'";
        return false;
    }
    std::set<std::string> copiados;
    for (const pacotes::ArquivoDaPasta& a : pacotes::arquivosDaPasta(textoCaminho(origem))) {
        copiados.insert(a.relativo);
        const fs::path d = destino / caminhoUtf8(a.relativo);
        std::error_code e;
        std::int64_t instante = 0;
        if (!ehLink(d) && fs::is_regular_file(d, e) && fs::file_size(d, e) == a.tamanho &&
            instanteDoArquivo(d, instante) && instante == a.instante)
            continue;   // igual: fica
        if (ehLink(d) || fs::is_directory(d, e)) apagaArvore(d, e);
        e.clear();
        fs::create_directories(d.parent_path(), e);
        e.clear();
        if (!copiaArquivo(caminhoUtf8(a.caminho), d, e)) {
            erro = "não foi possível copiar '" + a.caminho + "' para '" + textoCaminho(d) +
                   "' (o programa está rodando?)";
            return false;
        }
    }
    // as sobras: os arquivos (e os links) que não vieram da origem; depois, as pastas vazias
    std::vector<fs::path> sobras, pastas;
    for (auto it = fs::recursive_directory_iterator(destino, ec); !ec && it != fs::recursive_directory_iterator();
         it.increment(ec)) {
        std::error_code e;
        const fs::path& p = it->path();
        if (ehLink(p)) {
            it.disable_recursion_pending();
            if (!copiados.count(textoCaminho(p.lexically_relative(destino)))) sobras.push_back(p);
        } else if (fs::is_directory(p, e)) {
            pastas.push_back(p);
        } else if (!copiados.count(textoCaminho(p.lexically_relative(destino)))) {
            sobras.push_back(p);
        }
    }
    for (const fs::path& p : sobras) apagaArvore(p, ec);
    for (auto it = pastas.rbegin(); it != pastas.rend(); ++it) {
        std::error_code e;
        if (fs::is_empty(*it, e)) fs::remove(*it, e);
    }
    return true;
}

int recusaSaida(const std::string& saida, const std::string& qual) {
    std::cerr << "Erro: a saída '" << saida << "' é o arquivo de entrada '" << qual
              << "' (gravar nela o apagaria): escolha outro nome com -o.\n";
    return 1;
}

}  // namespace

static int principal(int argc, char* argv[]);

// A6/Q4: a pilha de 64 MB em todo sistema (plataforma.h), para o front-end
int main(int argc, char* argv[]) { return comPilhaGrande(principal, argc, argv); }

static int principal(int argc, char* argv[]) {
    std::ios::sync_with_stdio(false);
    preparaConsole();
    vinculaFilhos();   // revisão bruta, item 3: o g++ da ligação externa morre com o cinzac
    const std::vector<std::string> args = argumentosUtf8(argc, argv);

    std::string arquivo, saida, manifesto;
    bool otimiza = false, emit_cir = false, emit_llvm = false, manter_objeto = false, asan = false,
         depuracao = false, extensoes_por_link = false;
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "-h" || a == "--help") { ajuda(); return 0; }
        if (a == "--version") {
            std::cout << "cinzac " CINZA_VERSAO " (LLVM " << llvm::Emissor::versaoLLVM() << ", alvo "
                      << llvm::Emissor::alvo() << ")\n";
            return 0;
        }
        if (a == "--confere-layout") {
            std::string relato;
            const bool ok = llvm::Emissor::confereLayout(relato);
            std::cout << relato;
            return ok ? 0 : 1;
        }
        if (a == "-o" && i + 1 < args.size()) { saida = args[++i]; continue; }
        // Q13: o cache do cinza — grava, depois de ligar, o hash de cada arquivo que a compilação leu
        if (a == "--manifesto" && i + 1 < args.size()) { manifesto = args[++i]; continue; }
        // revisão bruta, item 9: o cache do cinza — a pasta de cada extensão por um link, sem cópia
        if (a == "--extensoes-por-link") { extensoes_por_link = true; continue; }
        if (a == "-O2") { otimiza = true; continue; }
        if (a == "-O0") { otimiza = false; continue; }
        if (a == "--emit-cir") { emit_cir = true; continue; }
        if (a == "--emit-llvm") { emit_llvm = true; continue; }
        if (a == "--manter-objeto") { manter_objeto = true; continue; }
        if (a == "--asan") { asan = true; continue; }
        if (a == "--depuracao") { depuracao = true; continue; }
        if (!a.empty() && a[0] == '-') {
            std::cerr << "Erro: opção desconhecida '" << a << "'.\n";
            ajuda();
            return 1;
        }
        if (!arquivo.empty()) {
            std::cerr << "Erro: mais de um arquivo ('" << arquivo << "' e '" << a << "').\n";
            return 1;
        }
        arquivo = a;
    }
    if (arquivo.empty()) { ajuda(); return 1; }

    // O front-end, como no cinza: o arquivo principal aparece como foi informado
    arquivo = textoCaminho(caminhoUtf8(arquivo));
    setMainFile(arquivo);
    std::string codigo;
    if (!leArquivo(arquivo, codigo)) {
        diagnostics().report("IOError", "não foi possível abrir o arquivo", SourceLocation{0, 0, 0});
        diagnostics().flush(std::cerr);
        return 1;
    }
    registraLido(arquivo, codigo);   // Q13: o manifesto do cache do cinza
    ModuleLoader carregador;
    if (!carregador.load(arquivo, codigo)) {
        diagnostics().flush(std::cerr);
        return 1;
    }
    std::vector<Module>& modulos = carregador.ordered();
    std::vector<ModuleUnit> unidades;
    for (auto& m : modulos) unidades.push_back(ModuleUnit{m.program.get(), m.prefix, m.imports, m.native});
    SemanticAnalyzer analisador;
    try {
        analisador.analyze(unidades);
    } catch (const SemanticError& e) {
        diagnostics().report("SemanticError", e.message, e.loc, e.notes);
        diagnostics().flush(std::cerr);
        return 1;
    }

    // AST → CIR
    cir::Modulo modulo;
    try {
        modulo = cir::gera(modulos, analisador.globalLayout(), sourceFiles());
    } catch (const cir::NaoSuportado& n) {
        std::cerr << (n.tok.line ? formatPosition(n.tok.loc()) + ": " : std::string())
                  << "[cinzac] ainda não suportado: " << n.o_que << "\n";
        return NAO_SUPORTADO;
    }
    if (emit_cir) {
        std::cout << cir::texto(modulo);
        return 0;
    }

    // CIR → LLVM → objeto
    llvm::Emissor emissor(otimiza, asan);
    std::string erro;
    if (!emissor.gera(modulo, erro)) {
        std::cerr << "Erro interno do cinzac: " << erro << "\n";
        return 1;
    }
    if (emit_llvm) {   // o IR depois dos passes (o de -O2, com -O2)
        if (!emissor.otimiza(erro)) {
            std::cerr << "Erro interno do cinzac: " << erro << "\n";
            return 1;
        }
        if (saida.empty()) { std::cout << emissor.textoIR(); return 0; }
        if (std::string qual; saidaSobreEntrada(saida, qual)) return recusaSaida(saida, qual);
        std::ofstream f(caminhoUtf8(saida), std::ios::binary);
        f << emissor.textoIR();
        return f ? 0 : 1;
    }
    if (saida.empty()) {   // o nome do programa, com .exe no Windows e sem extensão nos outros
#ifdef _WIN32
        saida = textoCaminho(caminhoUtf8(arquivo).replace_extension(".exe"));
#else
        saida = textoCaminho(caminhoUtf8(arquivo).replace_extension(""));
#endif
    }
    if (std::string qual; saidaSobreEntrada(saida, qual) || saidaSobreEntrada(saida + ".o", qual))
        return recusaSaida(saida, qual);
    const std::string objeto = saida + ".o";
    std::vector<std::string> objetos;   // o segundo, com as funções enormes, se houver
    if (!emissor.emiteObjeto(objeto, objetos, erro)) {
        std::cerr << "Erro interno do cinzac: " << erro << "\n";
        return 1;
    }

    // A ligação (Q5). O runtime fica na pasta runtime/ ao lado do cinzac: a libcinzart.a e, com o
    // lld embutido (CINZA_LLD), as bibliotecas de partida e a do C++ já compiladas — o cinzac liga
    // sozinho, sem g++ nem MSYS2. CINZA_GXX liga por um compilador externo (o build de depuração,
    // com o ASan: CINZA_GXX=clang++), e CINZA_LIGACAO acrescenta opções, separadas por espaço.
    const std::filesystem::path runtime = caminhoUtf8(caminhoDoExecutavel()).parent_path() / "runtime";
    std::vector<std::string> extras;
    if (std::string extra; ambienteUtf8("CINZA_LIGACAO", extra)) {
        std::istringstream partes(extra);
        for (std::string p; partes >> p;) extras.push_back(p);
    }
    std::string gxx;
    const bool externo = ambienteUtf8("CINZA_GXX", gxx);
    bool ligou = false;
    std::string relato;
#ifdef CINZA_LLD
    if (!externo) {
        auto rt = [&](const char* f) { return textoCaminho(runtime / f); };
        std::vector<std::string> a{"ld.lld"};
#ifdef _WIN32
        // a linha do clang -static do CLANG64, com tudo vindo de runtime/ (só ela no -L)
        for (const char* x : {"-m", "i386pep", "-Bstatic", "--stack", "67108864", "-o"}) a.push_back(x);
        a.push_back(saida);
        a.push_back(rt("crt2.o"));
        a.push_back(rt("crtbegin.o"));
        a.push_back("-L" + textoCaminho(runtime));
        a.insert(a.end(), objetos.begin(), objetos.end());
        a.push_back(rt("libcinzart.a"));
        for (const char* x : {"-lc++", "--start-group", "-lmingw32"}) a.push_back(x);
        a.push_back(rt("libclang_rt.builtins-x86_64.a"));
        for (const char* x : {"-l:libunwind.a", "-lmoldname", "-lmingwex", "-lmsvcrt", "-ladvapi32", "-lshell32",
                              "-luser32", "-lkernel32", "-lwinpthread", "-lbcrypt", "--end-group"})
            a.push_back(x);
        a.push_back(rt("crtend.o"));
#else
        // Linux (Q5): estático com a musl e as bibliotecas do LLVM para o C++ (libc++, libc++abi,
        // libunwind, compiler-rt), tudo vindo de runtime/: o programa roda em qualquer Linux x86-64,
        // sem nada instalado
        // --no-dependent-libraries: os objetos da libc++ pedem -lrt, -lpthread e -ldl, que na musl
        // estão todos dentro da libc.a. --eh-frame-hdr: sem a tabela dele, a libunwind não acha
        // onde desempilhar, e as exceções do runtime (os erros da Cinza) terminam o programa
        if (bibliotecasNativas().empty()) {
            for (const char* x : {"-static", "-m", "elf_x86_64", "--eh-frame-hdr", "--no-dependent-libraries", "-o"})
                a.push_back(x);
            a.push_back(saida);
            for (const char* f : {"crt1.o", "crti.o", "crtbegin.o"}) a.push_back(rt(f));
            a.push_back("-L" + textoCaminho(runtime));
            a.insert(a.end(), objetos.begin(), objetos.end());
            a.push_back(rt("libcinzart.a"));
            for (const char* x : {"--start-group", "-lc++", "-lc++abi", "-lunwind", "-lc"}) a.push_back(x);
            a.push_back(rt("libclang_rt.builtins-x86_64.a"));
            a.push_back("--end-group");
            for (const char* f : {"crtend.o", "crtn.o"}) a.push_back(rt(f));
        } else {
            // Q15 (extensoes/DESENHO.md 6.2): um executável estático com a musl não carrega .so; o
            // programa com extensão é ligado dinamicamente à glibc mínima (2.28), pela runtime-glibc/:
            // a libcinzart, a libstdc++ e a libgcc dentro dele, e a glibc pelas fachadas (só os
            // símbolos e as versões) — quem roda é a glibc do sistema, a mesma ou mais nova
            const std::filesystem::path g = runtime.parent_path() / "runtime-glibc";
            std::error_code ec;
            if (!std::filesystem::is_regular_file(g / "libcinzart.a", ec)) {
                std::cerr << "Erro: o programa usa uma extensão em C++, e este cinzac não tem a runtime para a glibc ("
                          << textoCaminho(g) << "): no Linux, um programa com extensão é ligado a ela.\n";
                return 1;
            }
            auto gl = [&](const char* f) { return textoCaminho(g / f); };
            for (const char* x : {"-m", "elf_x86_64", "--eh-frame-hdr", "-dynamic-linker",
                                  "/lib64/ld-linux-x86-64.so.2", "-o"})
                a.push_back(x);
            a.push_back(saida);
            for (const char* f : {"crt1.o", "crti.o", "crtbegin.o"}) a.push_back(gl(f));
            a.insert(a.end(), objetos.begin(), objetos.end());
            a.push_back(gl("libcinzart.a"));
            a.push_back("--start-group");
            for (const char* f : {"libstdc++.a", "libgcc.a", "libgcc_eh.a", "libc_nonshared.a"}) a.push_back(gl(f));
            a.push_back("--end-group");
            a.push_back("--as-needed");
            for (const char* f : {"libm.so.6", "libc.so.6", "libpthread.so.0", "libdl.so.2", "librt.so.1",
                                  "ld-linux-x86-64.so.2"})
                a.push_back(gl(f));
            a.push_back("--no-as-needed");
            for (const char* f : {"crtend.o", "crtn.o"}) a.push_back(gl(f));
        }
#endif
        // Q12: sem o código que o programa não usa (a runtime é compilada com uma seção por função) e,
        // a menos que se peça --depuracao, sem os símbolos e a depuração: o stack trace da Cinza não
        // depende deles (vem das posições que o próprio código gerado guarda)
        a.push_back("--gc-sections");
        if (!depuracao) a.push_back("-s");
        a.insert(a.end(), extras.begin(), extras.end());
        ligou = llvm::liga(a, relato);
        if (!ligou) relato = "Erro: a ligação falhou:\n" + relato;
    }
#endif
    if (externo || (relato.empty() && !ligou)) {   // sem o lld embutido, ou pedido

        if (!externo) gxx = "g++";
        std::vector<std::string> ligacao{gxx};
        ligacao.insert(ligacao.end(), objetos.begin(), objetos.end());
        for (const std::string& a : {textoCaminho(runtime / "libcinzart.a"), std::string("-o"), saida,
                                     std::string("-static-libstdc++"), std::string("-static-libgcc")})
            ligacao.push_back(a);
#ifdef _WIN32
        ligacao.push_back("-Wl,--stack,67108864");   // A6: a pilha de 64 MB (a padrão do Windows tem 1 MB)
#endif
        // Q12: como na ligação embutida, sem o código não usado e (sem --depuracao) sem os símbolos;
        // o --asan (o build de depuração, com o runtime do ASan) liga como sempre
        if (!asan) {
            ligacao.push_back("-Wl,--gc-sections");
            if (!depuracao) ligacao.push_back("-s");
        }
        ligacao.insert(ligacao.end(), extras.begin(), extras.end());
        const int r = executaProcesso(ligacao);
        ligou = r == 0;
        if (!ligou)
            relato = "Erro: a ligação com o " + gxx + " falhou" + (r < 0 ? " (não foi possível executá-lo)" : "") + ".";
    }
    if (!manter_objeto) {
        std::error_code ec;
        for (const std::string& o : objetos) std::filesystem::remove(caminhoUtf8(o), ec);
    }
    if (!ligou) {
        std::cerr << relato << "\n";
        return 1;
    }
    // Q15 e revisão bruta, item 9 (extensoes/DESENHO.md 6.3 e 6.5): a pasta de cada extensão
    // (nativo/ na raiz do projeto dela, ou a pasta nativa do cache) vai para <nome>.nativo/, ao lado
    // do executável, onde o programa a procura; o manifesto do cache inclui a impressão dela
    for (const BibliotecaNativa& b : bibliotecasNativas()) {
        std::error_code ec;
        const std::filesystem::path pasta_saida = std::filesystem::absolute(caminhoUtf8(saida), ec).parent_path();
        if (!std::filesystem::is_regular_file(caminhoUtf8(b.arquivo), ec)) {
            std::filesystem::remove(caminhoUtf8(saida), ec);
            std::cerr << "Erro: a extensão em C++ '" << b.nome << "' não foi encontrada em '" << b.arquivo
                      << "': o czm.mod do projeto diz 'nativo " << b.nome
                      << "', e a biblioteca compilada fica nesse lugar.\n";
            return 1;
        }
        if (dentroDe(pasta_saida, caminhoUtf8(b.pasta))) {
            std::filesystem::remove(caminhoUtf8(saida), ec);
            std::cerr << "Erro: a saída '" << saida << "' fica dentro da pasta da extensão '" << b.nome << "' ("
                      << b.pasta << "), que vai inteira para a pasta do executável: escolha outro lugar com -o.\n";
            return 1;
        }
        registraPastaLida(b.pasta);
        std::string erro;
        if (!entregaExtensao(caminhoUtf8(b.pasta), pasta_saida / caminhoUtf8(b.nome + ".nativo"), extensoes_por_link,
                             erro)) {
            std::cerr << "Erro: a extensão '" << b.nome << "': " << erro << ".\n";
            return 1;
        }
    }
    // Q13: o manifesto do cache do cinza — uma linha por arquivo: o SHA-256 do conteúdo na hora da
    // leitura (ou '-', para um arquivo procurado que não existia), um tab, o caminho canônico
    if (!manifesto.empty()) {
        std::ofstream m(caminhoUtf8(manifesto), std::ios::binary);
        std::vector<std::string> vistos;
        for (const ArquivoLido& a : arquivosLidos()) {
            const std::string linha = (a.sha256.empty() ? std::string("-") : a.sha256) + '\t' + a.caminho;
            if (std::find(vistos.begin(), vistos.end(), linha) != vistos.end()) continue;
            vistos.push_back(linha);
            m << linha << '\n';
        }
        if (!m) {
            std::cerr << "Erro: não foi possível gravar o manifesto '" << manifesto << "'.\n";
            return 1;
        }
    }
    return 0;
}
