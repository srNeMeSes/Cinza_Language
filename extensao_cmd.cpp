// Q15, fase 4: cinza ext init e cinza ext build (extensao_cmd.h)
#include "extensao_cmd.h"
#include "module_loader.h"   // extensaoDaBiblioteca, plataformaDaBiblioteca
#include "pacotes.h"
#include "plataforma.h"
#include "versao.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace cinza {

namespace {

bool nomeValido(const std::string& n) {
    if (n.empty() || !(std::isalpha(static_cast<unsigned char>(n[0])) || n[0] == '_')) return false;
    return std::all_of(n.begin(), n.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; });
}

bool grava(const fs::path& p, const std::string& texto) {
    std::ofstream f(p, std::ios::binary);
    f << texto;
    return static_cast<bool>(f);
}

// Um programa no PATH (no Windows, com o .exe)
std::string noPath(const std::string& nome) {
    std::string path;
    if (!ambienteUtf8("PATH", path)) return "";
#ifdef _WIN32
    const char sep = ';';
    const std::string sufixo = ".exe";
#else
    const char sep = ':';
    const std::string sufixo;
#endif
    std::istringstream partes(path);
    std::error_code ec;
    for (std::string d; std::getline(partes, d, sep);) {
        if (d.empty()) continue;
        const fs::path c = caminhoUtf8(d) / (nome + sufixo);
        if (fs::is_regular_file(c, ec)) return textoCaminho(c);
    }
    return "";
}

// O SDK desta instalação: include/ no pacote (ao lado de bin/), extensoes/include no repositório
std::string pastaDoSdk() {
    const fs::path exe = caminhoUtf8(caminhoDoExecutavel()).parent_path();
    std::error_code ec;
    for (const fs::path& p : {exe.parent_path() / "include", exe / "extensoes" / "include", exe / "include"})
        if (fs::is_regular_file(p / "cinza" / "extensao.hpp", ec)) return textoCaminho(p);
    return "";
}

int init(const std::vector<std::string>& args) {
    if (args.empty() || args.size() > 2 || !nomeValido(args[0])) {
        std::cerr << "Uso: cinza ext init <nome> [pasta]   (o nome: letras, dígitos e _; a pasta: o nome, se faltar)\n";
        return 2;
    }
    const std::string nome = args[0];
    const fs::path pasta = caminhoUtf8(args.size() == 2 ? args[1] : nome);
    std::error_code ec;
    if (fs::exists(pasta / "czm.mod", ec)) {
        std::cerr << "cinza ext init: '" << textoCaminho(pasta / "czm.mod") << "' já existe\n";
        return 1;
    }
    fs::create_directories(pasta / "cpp", ec);
    if (ec) {
        std::cerr << "cinza ext init: não foi possível criar a pasta '" << textoCaminho(pasta) << "'\n";
        return 1;
    }
    const std::string versao = CINZA_VERSAO;
    const bool ok =
        grava(pasta / "czm.mod",
              "// czm.mod: um projeto com uma extensão em C++ (extensoes/DESENHO.md). A biblioteca compilada\n"
              "// (cinza ext build) fica em nativo/" + nome + ".dll (Windows) ou nativo/" + nome + ".so (Linux)\n"
              "projeto " + nome + "\ncinza " + versao.substr(0, versao.rfind('.')) + "\nnativo " + nome + "\n") &&
        grava(pasta / (nome + ".cinza"),
              "// O contrato da extensão: as assinaturas que o C++ (cpp/" + nome + ".cpp) implementa.\n"
              "// Quem usa o pacote escreve, no czm.mod dele: requer <caminho ou url> nativo\n"
              "module " + nome + ";\n\n"
              "pub error ForaDoLimite;\n\n"
              "pub extern fn ola(string quem) -> string;\n"
              "pub extern fn soma(const list<i64> numeros) -> i64;\n"
              "pub extern fn raiz(f64 x) -> f64;\n\n"
              "pub extern class Contador {\n"
              "  pub {\n"
              "    Contador(i64 inicio);\n"
              "    fn soma(i64 n);\n"
              "    fn valor() -> i64;\n"
              "  }\n"
              "}\n") &&
        grava(pasta / "cpp" / (nome + ".cpp"),
              "// A extensão " + nome + ", em C++17, pelo SDK da Cinza (cinza/extensao.hpp): funções e classes\n"
              "// comuns; o SDK converte os valores e confere as assinaturas contra o contrato " + nome + ".cinza.\n"
              "// Compile com: cinza ext build\n"
              "#include <cinza/extensao.hpp>\n\n"
              "#include <cmath>\n#include <numeric>\n\n"
              "std::string ola(std::string_view quem) { return \"olá, \" + std::string(quem) + \"!\"; }\n\n"
              "int64_t soma(const std::vector<int64_t>& numeros) {\n"
              "    return std::accumulate(numeros.begin(), numeros.end(), int64_t{0});\n"
              "}\n\n"
              "double raiz(double x) {\n"
              "    if (x < 0) throw cz::Erro(\"ForaDoLimite\", \"raiz de um número negativo\");   // o error do contrato\n"
              "    return std::sqrt(x);\n"
              "}\n\n"
              "class Contador {\n"
              "public:\n"
              "    explicit Contador(int64_t inicio) : valor_(inicio) {}\n"
              "    void soma(int64_t n) { valor_ += n; }\n"
              "    int64_t valor() const { return valor_; }\n\n"
              "private:\n"
              "    int64_t valor_;\n"
              "};\n\n"
              "CINZA_EXTENSAO(" + nome + ", m) {\n"
              "    m.funcao(\"ola\", &ola);\n"
              "    m.funcao(\"soma\", &soma);\n"
              "    m.funcao(\"raiz\", &raiz);\n"
              "    m.classe<Contador>(\"Contador\")\n"
              "        .construtor<int64_t>()\n"
              "        .metodo(\"soma\", &Contador::soma)\n"
              "        .metodo(\"valor\", &Contador::valor);\n"
              "}\n") &&
        grava(pasta / "teste.cinza",
              "// Um teste da extensão, no próprio projeto: cinza ext build, e depois cinza teste.cinza\n"
              "import " + nome + ";\n\n"
              "fn main() {\n"
              "  print(" + nome + ".ola(\"mundo\"), " + nome + ".soma([1, 2, 3]), " + nome + ".raiz(16.ff));\n"
              "  " + nome + ".Contador c = new " + nome + ".Contador(10);\n"
              "  c.soma(5);\n"
              "  print(c.valor());\n"
              "  try {\n"
              "    " + nome + ".raiz(-1.ff);\n"
              "  } except (" + nome + ".ForaDoLimite e) {\n"
              "    print(\"erro:\", e.message);\n"
              "  }\n"
              "}\n") &&
        grava(pasta / ".gitignore", "# a biblioteca compilada (cinza ext build)\nnativo/\n");
    if (!ok) {
        std::cerr << "cinza ext init: não foi possível gravar os arquivos em '" << textoCaminho(pasta) << "'\n";
        return 1;
    }
    const std::vector<std::pair<std::string, std::string>> itens{
        {"czm.mod", "o projeto (nativo " + nome + ")"},
        {nome + ".cinza", "o contrato (as extern fn e extern class)"},
        {"cpp/" + nome + ".cpp", "a implementação, pelo SDK (cinza/extensao.hpp)"},
        {"teste.cinza", "um teste"}};
    std::size_t largura = 0;
    for (const auto& [a, _] : itens) largura = std::max(largura, a.size());
    std::cout << "extensão criada em " << textoCaminho(pasta) << ":\n";
    for (const auto& [a, b] : itens) std::cout << "  " << a << std::string(largura - a.size() + 2, ' ') << b << "\n";
    std::cout
              << "Próximos passos: cd " << textoCaminho(pasta) << ", cinza ext build e cinza teste.cinza\n";
    return 0;
}

int build(const std::vector<std::string>& args) {
    if (!args.empty()) {
        std::cerr << "Uso: cinza ext build   (na pasta de um projeto com 'nativo nome' no czm.mod)\n";
        return 2;
    }
    // a raiz: o czm.mod mais próximo, subindo a partir da pasta atual
    std::error_code ec;
    fs::path raiz;
    for (fs::path p = fs::current_path(ec); !p.empty(); p = p.parent_path()) {
        if (fs::is_regular_file(p / "czm.mod", ec)) { raiz = p; break; }
        if (p == p.parent_path()) break;
    }
    if (raiz.empty()) {
        std::cerr << "cinza ext build: não há um czm.mod nesta pasta nem acima (cinza ext init cria um projeto)\n";
        return 1;
    }
    pacotes::Manifesto m;
    std::string erro, texto;
    int linha = 0;
    {
        std::ifstream f(raiz / "czm.mod", std::ios::binary);
        std::ostringstream s;
        s << f.rdbuf();
        texto = s.str();
    }
    if (!pacotes::leManifesto(texto, m, erro, linha)) {
        std::cerr << "cinza ext build: " << textoCaminho(raiz / "czm.mod") << ":" << linha << ": " << erro << "\n";
        return 1;
    }
    if (m.nativo.empty()) {
        std::cerr << "cinza ext build: o czm.mod de '" << textoCaminho(raiz) << "' não declara uma extensão (nativo nome)\n";
        return 1;
    }
    fs::create_directories(raiz / "nativo", ec);
    const fs::path saida = raiz / "nativo" / (m.nativo + extensaoDaBiblioteca());
    std::string erro_c;
    if (!compilaExtensao(textoCaminho(raiz), m.nativo, textoCaminho(saida), erro_c)) {
        std::cerr << "cinza ext build: " << erro_c << "\n";
        return 1;
    }
    std::cout << "pronto: " << textoCaminho(saida) << "\n";
    return 0;
}

}  // namespace

// uma fonte só para os dois (module_loader.cpp): o pacote, o lock e a compilação concordam
std::string plataformaAtual() { return plataformaDaBiblioteca(); }

std::string extensaoDaPlataforma() { return extensaoDaBiblioteca(); }

bool compilaExtensao(const std::string& raiz_projeto, const std::string& nome, const std::string& saida,
                     std::string& erro) {
    std::error_code ec;
    const fs::path raiz = caminhoUtf8(raiz_projeto);
    std::vector<std::string> fontes;
    for (const auto& e : fs::recursive_directory_iterator(raiz / "cpp", ec)) {
        const std::string x = e.path().extension().string();
        if (e.is_regular_file(ec) && (x == ".cpp" || x == ".cc" || x == ".cxx")) fontes.push_back(textoCaminho(e.path()));
    }
    std::sort(fontes.begin(), fontes.end());
    if (fontes.empty()) {
        erro = "não há fontes C++ em '" + textoCaminho(raiz / "cpp") + "'";
        return false;
    }
    const std::string sdk = pastaDoSdk();
    if (sdk.empty()) {
        erro = "o SDK (cinza/extensao.hpp) não foi encontrado junto do cinza";
        return false;
    }
    std::string cxx;
    if (!ambienteUtf8("CINZA_CXX", cxx) || cxx.empty())
        for (const char* c : {"c++", "g++", "clang++"})
            if (!(cxx = noPath(c)).empty()) break;
    if (cxx.empty()) {
        erro = "não achei um compilador de C++ (c++, g++ ou clang++ no PATH; ou a variável CINZA_CXX)";
        return false;
    }
    fs::create_directories(caminhoUtf8(saida).parent_path(), ec);
    std::vector<std::string> cmd{cxx, "-std=c++17", "-shared", "-O2", "-I", sdk, "-o", saida};
    cmd.insert(cmd.end(), fontes.begin(), fontes.end());
#ifdef _WIN32
    cmd.push_back("-static");   // a biblioteca do C++ dentro da DLL (extensoes/DESENHO.md 6.1)
#else
    // a biblioteca do C++ dentro da .so, e escondida (6.2): só cz_extensao_1 é exportada
    for (const char* x : {"-fPIC", "-fvisibility=hidden", "-static-libstdc++", "-static-libgcc", "-Wl,--exclude-libs,ALL"})
        cmd.push_back(x);
#endif
    std::string extras;
    if (ambienteUtf8("CINZA_CXXFLAGS", extras)) {   // opções a mais (bibliotecas: -lsqlite3...)
        std::istringstream partes(extras);
        for (std::string x; partes >> x;) cmd.push_back(x);
    }
    std::cout << "compilando " << nome << ":";
    for (const auto& x : cmd) std::cout << " " << x;
    std::cout << "\n";
    std::cout.flush();
    int r = executaProcesso(cmd);
#ifndef _WIN32
    if (r > 0) {
        // sem a libstdc++ estática instalada (no RHEL e derivados, o pacote libstdc++-static): a da
        // extensão fica dinâmica — funciona, mas a extensão passa a depender da libstdc++ do sistema
        std::vector<std::string> sem;
        for (const auto& x : cmd)
            if (x != "-static-libstdc++" && x != "-static-libgcc") sem.push_back(x);
        std::cout << "(a ligação estática da libstdc++ falhou: de novo, com a dinâmica)\n";
        std::cout.flush();
        r = executaProcesso(sem);
    }
#endif
    if (r != 0) {
        erro = std::string("a compilação de '") + nome + "' falhou" +
               (r < 0 ? " (não foi possível executar o compilador)" : "");
        return false;
    }
    return true;
}

int comandoExt(const std::vector<std::string>& args) {
    if (!args.empty() && args[0] == "init") return init({args.begin() + 1, args.end()});
    if (!args.empty() && args[0] == "build") return build({args.begin() + 1, args.end()});
    std::cerr << "Uso: cinza ext init <nome> [pasta]   (um projeto de extensão em C++)\n"
                 "     cinza ext build                 (compila o cpp/ do projeto em nativo/)\n";
    return 2;
}

}  // namespace cinza
