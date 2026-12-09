// Q15, fase 4: cinza ext init e cinza ext build (extensao_cmd.h)
#include "extensao_cmd.h"
#include "module_loader.h"   // extensaoDaBiblioteca, plataformaDaBiblioteca
#include "pacotes.h"
#include "plataforma.h"
#include "versao.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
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
        grava(pasta / "cpp" / "opcoes.txt",
              "// As opções do compilador e do ligador desta extensão, por plataforma (o cinza ext build e o\n"
              "// cinza get as usam ao compilar a fonte). Uma linha por grupo: todas:, windows: ou linux:\n"
              "// todas:   -DMINHA_OPCAO=1\n"
              "// windows: -lws2_32\n"
              "// linux:   -pthread\n") &&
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
        grava(pasta / ".gitignore",
              "# a extensão compilada (cinza ext build) e os pacotes para o release (ext build --empacotar)\n"
              "nativo/\ndist/\n");
    if (!ok) {
        std::cerr << "cinza ext init: não foi possível gravar os arquivos em '" << textoCaminho(pasta) << "'\n";
        return 1;
    }
    const std::vector<std::pair<std::string, std::string>> itens{
        {"czm.mod", "o projeto (nativo " + nome + ")"},
        {nome + ".cinza", "o contrato (as extern fn e extern class)"},
        {"cpp/" + nome + ".cpp", "a implementação, pelo SDK (cinza/extensao.hpp)"},
        {"cpp/opcoes.txt", "as opções do compilador por plataforma (a receita do pacote)"},
        {"teste.cinza", "um teste"}};
    std::size_t largura = 0;
    for (const auto& [a, _] : itens) largura = std::max(largura, a.size());
    std::cout << "extensão criada em " << textoCaminho(pasta) << ":\n";
    for (const auto& [a, b] : itens) std::cout << "  " << a << std::string(largura - a.size() + 2, ' ') << b << "\n";
    std::cout
              << "Próximos passos: cd " << textoCaminho(pasta) << ", cinza ext build e cinza teste.cinza\n";
    return 0;
}

// O compilador de C++: CINZA_CXX, ou c++, g++, clang++ no PATH
std::string compiladorCxx() {
    std::string cxx;
    if (ambienteUtf8("CINZA_CXX", cxx) && !cxx.empty()) return cxx;
    for (const char* c : {"c++", "g++", "clang++"})
        if (!(cxx = noPath(c)).empty()) return cxx;
    return "";
}

// Uma versão no nome do pacote (a tag do release: v1.2.0): letras, dígitos, . _ + -
bool versaoValida(const std::string& v) {
    return !v.empty() && std::all_of(v.begin(), v.end(), [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '_' || c == '+' || c == '-';
    });
}

// O carregador de teste do --empacotar: carrega a biblioteca (o nome, relativo à pasta atual)
// como a runtime a carrega e procura cz_extensao_1 — uma dependência que não está na pasta (ou,
// no Linux, que o RPATH não acha) falha aqui, e não no computador de quem usa o pacote
const char* CARREGADOR = R"CZ(#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    wchar_t rel[1024], cheio[32768];
    if (!MultiByteToWideChar(CP_UTF8, 0, argv[1], -1, rel, 1024) || !GetFullPathNameW(rel, 32768, cheio, 0)) return 3;
    HMODULE h = LoadLibraryExW(cheio, 0, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!h) {
        unsigned long e = GetLastError();
        printf("erro %lu do Windows%s\n", e, e == 126 ? " (uma DLL de que ela depende não foi achada: ela precisa estar na raiz da pasta nativo/)" : "");
        return 1;
    }
    if (!GetProcAddress(h, "cz_extensao_1")) { printf("a biblioteca não exporta cz_extensao_1\n"); return 1; }
    return 0;
}
#else
#include <dlfcn.h>
#include <stdio.h>
#include <string>
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string p = std::string("./") + argv[1];
    void* h = dlopen(p.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h) { printf("%s\n", dlerror()); return 1; }
    if (!dlsym(h, "cz_extensao_1")) { printf("a biblioteca não exporta cz_extensao_1\n"); return 1; }
    return 0;
}
#endif
)CZ";

// cinza ext build --empacotar <versão>: a pasta nativo/ inteira num .tar.gz em dist/, conferido
// como o cinza get o confere (extraído numa pasta temporária) e carregado num processo à parte
int empacota(const fs::path& raiz, const std::string& nome, const std::string& versao) {
    const fs::path nativo = raiz / "nativo";
    std::error_code ec;
    // os nomes primeiro: o mesmo critério do cinza get (um nome que ele recusaria não entra)
    std::vector<std::string> topo;
    for (const auto& a : pacotes::arquivosDaPasta(textoCaminho(nativo))) {
        std::string motivo;
        if (!pacotes::nomeDeEntradaValido(a.relativo, motivo)) {
            std::cerr << "cinza ext build: 'nativo/" << a.relativo << "' tem " << motivo
                      << ": o cinza get recusaria o pacote\n";
            return 1;
        }
        const std::string t = a.relativo.substr(0, a.relativo.find('/'));
        if (std::find(topo.begin(), topo.end(), t) == topo.end()) topo.push_back(t);
    }
    const std::string arquivo = nome + "-" + versao + "-" + plataformaAtual() + ".tar.gz";
    fs::create_directories(raiz / "dist", ec);
    fs::remove(raiz / "dist" / arquivo, ec);
    // pela pasta nativo/ e com nomes relativos (o tar do Windows só abre caminhos em ANSI); -h: um
    // link vira o arquivo para que aponta (o get recusa links)
    std::vector<std::string> cmd{"tar", "-czhf", "../dist/" + arquivo};
    cmd.insert(cmd.end(), topo.begin(), topo.end());
    int codigo = 0;
    if (!executa(cmd, codigo, nullptr, nullptr, textoCaminho(nativo)) || codigo != 0) {
        std::cerr << "cinza ext build: o tar não conseguiu criar 'dist/" << arquivo
                  << "' (o tar do sistema vem no Windows 10 ou mais novo e em todo Linux)\n";
        return 1;
    }
    // a conferência do cinza get e a carga, numa pasta temporária
    std::random_device rd;
    const fs::path temp = fs::temp_directory_path(ec) / ("cinza-empacota-" + std::to_string(rd()) + std::to_string(rd()));
    fs::create_directories(temp, ec);
    auto falha = [&](const std::string& msg) {
        std::cerr << "cinza ext build: " << msg << "\n";
        fs::remove(raiz / "dist" / arquivo, ec);
        apagaArvore(temp, ec);
        return 1;
    };
    fs::copy_file(raiz / "dist" / arquivo, temp / "pacote.tar.gz", ec);
    if (ec) return falha("não foi possível copiar o pacote para '" + textoCaminho(temp) + "'");
    std::string erro;
    if (!pacotes::extraiPacote(textoCaminho(temp), "pacote.tar.gz", "pasta", nome, erro))
        return falha("o pacote gerado não passa na conferência do cinza get: " + erro);
    const std::string cxx = compiladorCxx();
    if (cxx.empty()) return falha("não achei um compilador de C++ para o teste de carga (CINZA_CXX)");
    if (!grava(temp / "carrega.cpp", CARREGADOR)) return falha("não foi possível gravar o carregador de teste");
#ifdef _WIN32
    const std::string exe = textoCaminho(temp / "carrega.exe");
    std::vector<std::string> cc{cxx, "-O0", "-static", "-o", exe, textoCaminho(temp / "carrega.cpp")};
#else
    const std::string exe = textoCaminho(temp / "carrega");
    std::vector<std::string> cc{cxx, "-O0", "-o", exe, textoCaminho(temp / "carrega.cpp"), "-ldl"};
#endif
    std::string lixo;
    if (!executa(cc, codigo, &lixo) || codigo != 0) return falha("não foi possível compilar o carregador de teste");
    std::string saida;
    if (!executa({exe, nome + extensaoDaPlataforma()}, codigo, &saida, nullptr, textoCaminho(temp / "pasta")) ||
        codigo != 0) {
        while (!saida.empty() && (saida.back() == '\n' || saida.back() == '\r')) saida.pop_back();
        return falha("a extensão, extraída do pacote, não carrega: " + (saida.empty() ? "o carregador falhou" : saida));
    }
    apagaArvore(temp, ec);
    std::cout << "pacote: " << textoCaminho(raiz / "dist" / arquivo) << " ("
              << pacotes::hashDoArquivo(textoCaminho(raiz / "dist" / arquivo)) << ")\n"
              << "conferido e carregado. Publique-o no release da tag " << versao
              << ": o cinza get o procura em <repositório>/releases/download/" << versao << "/" << arquivo << "\n";
    return 0;
}

int build(const std::vector<std::string>& args) {
    bool empacotar = false, depuracao = false, uso_ok = true;
    std::string versao_pedida;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "--depuracao" && !depuracao) depuracao = true;
        else if (args[i] == "--empacotar" && !empacotar && i + 1 < args.size() && versaoValida(args[i + 1])) {
            empacotar = true;
            versao_pedida = args[++i];
        } else uso_ok = false;
    }
    if (!uso_ok) {
        std::cerr << "Uso: cinza ext build [--depuracao] [--empacotar <versão>]   (na pasta de um projeto com "
                     "'nativo nome' no czm.mod; a versão é a tag do release: v1.2.0; --depuracao mantém os "
                     "símbolos e a informação de depuração)\n";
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
    if (!compilaExtensao(textoCaminho(raiz), m.nativo, textoCaminho(saida), erro_c, depuracao)) {
        std::cerr << "cinza ext build: " << erro_c << "\n";
        return 1;
    }
    std::cout << "pronto: " << textoCaminho(saida) << "\n";
    return empacotar ? empacota(raiz, m.nativo, versao_pedida) : 0;
}

}  // namespace

// uma fonte só para os dois (module_loader.cpp): o pacote, o lock e a compilação concordam
std::string plataformaAtual() { return plataformaDaBiblioteca(); }

std::string extensaoDaPlataforma() { return extensaoDaBiblioteca(); }

// O código de saída do compilador, para a mensagem. No Windows, um processo que cai (e não só sai
// com um erro) tem um código de status do sistema: o g++ do MSYS2 fora do terminal dele, sem as DLLs
// do cc1plus no PATH, terminava "sem dizer nada" — com o código, a causa aparece
std::string descreveCodigo(int r) {
    const unsigned u = static_cast<unsigned>(r);
    if (u < 0xC0000000u) return std::to_string(r);
    char hex[16];
    std::snprintf(hex, sizeof hex, "0x%08X", u);
    std::string s = hex;
    if (u == 0xC0000135u) s += ": uma DLL de que ele precisa não foi achada — a pasta dele está no PATH?";
    else if (u == 0xC0000139u) s += ": uma função não foi achada numa DLL — duas versões da mesma DLL no PATH?";
    else if (u == 0xC0000005u) s += ": um acesso inválido à memória (o compilador caiu)";
    else if (u == 0xC000013Au) s += ": interrompido (Ctrl+C)";
    return s;
}

// A receita do pacote (extensoes/DESENHO.md 7.1): cpp/opcoes.txt, as opções do compilador e do
// ligador de que a extensão precisa, por plataforma — uma biblioteca de rede no Windows pede a
// ws2_32, e um pacote compilado pelo cinza get não tem a variável CINZA_CXXFLAGS de quem o escreveu.
// Uma linha por grupo: "todas:", "windows:" ou "linux:", e as opções separadas por espaço; "//"
// começa um comentário. Um -o é recusado (a saída é a do ext build). false com o erro
bool leOpcoes(const fs::path& raiz, std::vector<std::string>& out, std::string& erro) {
    const fs::path arquivo = raiz / "cpp" / "opcoes.txt";
    std::error_code ec;
    if (!fs::exists(arquivo, ec)) return true;
    std::ifstream f(arquivo, std::ios::binary);
    if (!f) {
        erro = "não foi possível ler '" + textoCaminho(arquivo) + "'";
        return false;
    }
#ifdef _WIN32
    const std::string aqui = "windows:";
#else
    const std::string aqui = "linux:";
#endif
    int n = 0;
    for (std::string linha; std::getline(f, linha);) {
        ++n;
        if (const std::size_t c = linha.find("//"); c != std::string::npos) linha.resize(c);
        std::istringstream partes(linha);
        std::string grupo;
        if (!(partes >> grupo)) continue;   // vazia
        if (grupo != "todas:" && grupo != "windows:" && grupo != "linux:") {
            erro = textoCaminho(arquivo) + ":" + std::to_string(n) + ": a linha começa por 'todas:', 'windows:' ou "
                   "'linux:' (as opções de que plataforma?), e não por '" + grupo + "'";
            return false;
        }
        for (std::string x; partes >> x;) {
            if (x == "-o" || x.rfind("-o", 0) == 0) {
                erro = textoCaminho(arquivo) + ":" + std::to_string(n) + ": '" + x +
                       "' não vale aqui (a saída é a do cinza ext build, nativo/<nome>)";
                return false;
            }
            if (grupo == "todas:" || grupo == aqui) out.push_back(x);
        }
    }
    return true;
}

bool compilaExtensao(const std::string& raiz_projeto, const std::string& nome, const std::string& saida,
                     std::string& erro, bool depuracao) {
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
    const std::string cxx = compiladorCxx();
    if (cxx.empty()) {
        erro = "não achei um compilador de C++ (c++, g++ ou clang++ no PATH; ou a variável CINZA_CXX)";
        return false;
    }
    fs::create_directories(caminhoUtf8(saida).parent_path(), ec);
    std::vector<std::string> cmd{cxx, "-std=c++17", "-shared", "-O2", "-I", sdk, "-o", saida};
    // sem os símbolos, como os executáveis do cinzac (Q12): uma extensão que liga o OpenSSL cai de
    // 12 MB para 8 MB; --depuracao os mantém, com a informação de depuração, para o gdb
    cmd.push_back(depuracao ? "-g" : "-s");
    cmd.insert(cmd.end(), fontes.begin(), fontes.end());
#ifdef _WIN32
    cmd.push_back("-static");   // a biblioteca do C++ dentro da DLL (extensoes/DESENHO.md 6.1)
#else
    // a biblioteca do C++ dentro da .so, e escondida (6.2): só cz_extensao_1 é exportada. Revisão
    // bruta, item 9 (6.5): as dependências ficam na pasta da extensão — o RPATH $ORIGIN, no formato
    // antigo (DT_RPATH, não o DT_RUNPATH), que vale também para as dependências das dependências
    for (const char* x : {"-fPIC", "-fvisibility=hidden", "-static-libstdc++", "-static-libgcc", "-Wl,--exclude-libs,ALL",
                          "-Wl,-rpath,$ORIGIN", "-Wl,--disable-new-dtags"})
        cmd.push_back(x);
#endif
    std::vector<std::string> receita;   // cpp/opcoes.txt: as opções que o pacote pede
    if (!leOpcoes(raiz, receita, erro)) return false;
    cmd.insert(cmd.end(), receita.begin(), receita.end());
    std::string extras;
    if (ambienteUtf8("CINZA_CXXFLAGS", extras)) {   // opções a mais, de quem compila (bibliotecas: -lsqlite3...)
        std::istringstream partes(extras);
        for (std::string x; partes >> x;) cmd.push_back(x);
    }
    std::cout << "compilando " << nome << ":";
    for (const auto& x : cmd) std::cout << " " << x;
    std::cout << "\n";
    std::cout.flush();
    // o compilador roda na raiz do pacote: um caminho relativo da receita (-Ivendor/include) vale do
    // mesmo jeito no ext build (de qualquer subpasta) e no cinza get, que compila o pacote no cache a
    // partir do projeto de quem usa. (Os caminhos do CINZA_CXXFLAGS, da máquina de quem compila, vão
    // absolutos.) Revisão depois da seção S, achado T1
    const std::string pasta = textoCaminho(raiz);
    int r = 0;
    const bool iniciou = executa(cmd, r, nullptr, nullptr, pasta);
#ifndef _WIN32
    if (iniciou && r > 0) {
        // sem a libstdc++ estática instalada (no RHEL e derivados, o pacote libstdc++-static): a da
        // extensão fica dinâmica — funciona, mas a extensão passa a depender da libstdc++ do sistema
        std::vector<std::string> sem;
        for (const auto& x : cmd)
            if (x != "-static-libstdc++" && x != "-static-libgcc") sem.push_back(x);
        std::cout << "(a ligação estática da libstdc++ falhou: de novo, com a dinâmica)\n";
        std::cout.flush();
        if (!executa(sem, r, nullptr, nullptr, pasta)) r = -1;
    }
#endif
    if (!iniciou) {
        erro = std::string("a compilação de '") + nome + "' falhou: não foi possível executar o compilador (" +
               cmd[0] + ")";
        return false;
    }
    if (r != 0) {
        erro = std::string("a compilação de '") + nome + "' falhou (o compilador saiu com o código " +
               descreveCodigo(r) + ")";
        return false;
    }
    return true;
}

int comandoExt(const std::vector<std::string>& args) {
    if (!args.empty() && args[0] == "init") return init({args.begin() + 1, args.end()});
    if (!args.empty() && args[0] == "build") return build({args.begin() + 1, args.end()});
    std::cerr << "Uso: cinza ext init <nome> [pasta]   (um projeto de extensão em C++)\n"
                 "     cinza ext build [--depuracao]   (compila o cpp/ do projeto em nativo/; --depuracao\n"
                 "                                     mantém os símbolos e a informação de depuração)\n"
                 "     cinza ext build --empacotar <versão>\n"
                 "                                     (e empacota nativo/ em dist/, para o release)\n";
    return 2;
}

}  // namespace cinza
