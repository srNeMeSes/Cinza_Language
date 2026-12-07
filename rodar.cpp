// Q13: o backend único — o cinza compila pelo cinzac, num cache, e roda o executável (rodar.h)
#include "rodar.h"
#include "pacotes.h"
#include "plataforma.h"
#include "versao.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>

namespace fs = std::filesystem;

namespace cinza {

namespace {

#ifdef _WIN32
constexpr const char* EXE = ".exe";
#else
constexpr const char* EXE = "";
#endif

// quantos programas o cache guarda; passando disso, saem os usados há mais tempo
constexpr std::size_t LIMITE_CACHE = 64;

bool leTudo(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream s;
    s << f.rdbuf();
    out = s.str();
    return true;
}

// O cinzac: CINZA_CINZAC, ou ao lado do cinza (os pacotes), ou em llvm/bin/ (o repositório)
std::string localizaCinzac() {
    std::string p;
    if (ambienteUtf8("CINZA_CINZAC", p) && !p.empty()) return p;
    const fs::path pasta = caminhoUtf8(caminhoDoExecutavel()).parent_path();
    const std::string nome = std::string("cinzac") + EXE;
    std::error_code ec;
    for (const fs::path& c : {pasta / nome, pasta / "llvm" / "bin" / nome})
        if (fs::is_regular_file(c, ec)) return textoCaminho(c);
    return "";
}

std::string pastaDoCache() {
    std::string p;
    if (ambienteUtf8("CINZA_CACHE", p) && !p.empty()) return p;
#ifdef _WIN32
    if (!ambienteUtf8("USERPROFILE", p)) p = ".";
#else
    if (!ambienteUtf8("HOME", p)) p = ".";
#endif
    return textoCaminho(caminhoUtf8(p) / ".cinza" / "cache");
}

// O que muda o executável além dos arquivos lidos: o cinzac e a runtime que ele liga (pelo
// tamanho e pela data), a versão, a pasta atual e o nome do arquivo como foi escrito (as
// mensagens de erro mostram os caminhos assim)
std::string identidade(const std::string& cinzac, const std::string& arquivo) {
    std::ostringstream s;
    std::error_code ec;
    s << CINZA_VERSAO << '\n' << textoCaminho(fs::current_path(ec)) << '\n' << arquivo << '\n';
    const fs::path c = caminhoUtf8(cinzac);
    // Q15: e a runtime da glibc, com que o cinzac do Linux liga os programas com extensão
    for (const fs::path& f : {c, c.parent_path() / "runtime" / "libcinzart.a",
                              c.parent_path() / "runtime-glibc" / "libcinzart.a"}) {
        const auto tam = fs::file_size(f, ec);
        const auto data = fs::last_write_time(f, ec).time_since_epoch().count();
        s << textoCaminho(f) << ' ' << (ec ? 0 : tam) << ' ' << data << '\n';
    }
    // as variáveis que mudam a ligação no cinzac
    for (const char* v : {"CINZA_LIGACAO", "CINZA_GXX"}) {
        std::string x;
        if (ambienteUtf8(v, x)) s << v << '=' << x << '\n';
    }
    return s.str();
}

// O manifesto confere: cada arquivo lido tem ainda o mesmo conteúdo, cada um que a compilação
// procurou e não achou (a linha com '-') continua não existindo, e a pasta de cada extensão (a
// linha "pasta-<hex>", revisão bruta, item 9) tem a mesma impressão
bool manifestoConfere(const fs::path& manifesto) {
    std::string texto;
    if (!leTudo(manifesto, texto)) return false;
    std::istringstream linhas(texto);
    bool algum = false;
    for (std::string l; std::getline(linhas, l);) {
        const std::size_t tab = l.find('\t');
        if (tab == std::string::npos) return false;
        const fs::path caminho = caminhoUtf8(l.substr(tab + 1));
        std::error_code ec;
        if (l.compare(0, tab, "-") == 0) {
            if (fs::exists(caminho, ec) || ec) return false;
            continue;
        }
        if (l.compare(0, 6, "pasta-") == 0) {
            if (pacotes::impressaoDaPasta(textoCaminho(caminho)) != l.substr(0, tab)) return false;
            algum = true;
            continue;
        }
        std::string conteudo;
        if (!leTudo(caminho, conteudo)) return false;   // um arquivo que sumiu não confere
        if (pacotes::sha256Hex(conteudo) != l.substr(0, tab)) return false;
        algum = true;
    }
    return algum;
}

// Tira do cache os programas usados há mais tempo, passando do limite
void limpaCache(const fs::path& cache) {
    std::vector<std::pair<fs::file_time_type, fs::path>> entradas;
    std::error_code ec;
    const auto uma_hora_atras = fs::file_time_type::clock::now() - std::chrono::hours(1);
    for (const auto& e : fs::directory_iterator(cache, ec)) {
        if (!e.is_directory(ec)) continue;
        if (e.path().filename().string().find(".tmp-") != std::string::npos) {
            // a pasta de uma compilação interrompida (o processo caiu no meio)
            if (fs::last_write_time(e.path(), ec) < uma_hora_atras) apagaArvore(e.path(), ec);
            continue;
        }
        entradas.emplace_back(fs::last_write_time(e.path() / "manifesto", ec), e.path());
    }
    if (entradas.size() <= LIMITE_CACHE) return;
    std::sort(entradas.begin(), entradas.end());
    for (std::size_t i = 0; i + LIMITE_CACHE < entradas.size(); ++i) apagaArvore(entradas[i].second, ec);
}

std::string sufixoAleatorio() {
    std::random_device rd;
    std::ostringstream s;
    s << std::hex << rd() << rd();
    return s.str();
}

}  // namespace

int rodaPrograma(const std::string& arquivo, const std::vector<std::string>& args) {
    const std::string cinzac = localizaCinzac();
    if (cinzac.empty()) {
        std::cerr << "cinza: o compilador cinzac não foi encontrado ao lado do cinza (" << caminhoDoExecutavel()
                  << "). Ele vem no mesmo pacote; num build do código-fonte, rode 'make cinzac'.\n";
        return 1;
    }
    const fs::path cache = caminhoUtf8(pastaDoCache());
    const std::string chave = pacotes::sha256Hex(identidade(cinzac, arquivo)).substr(0, 32);
    const fs::path entrada = cache / chave;
    const fs::path programa = entrada / (std::string("programa") + EXE);
    std::error_code ec;
    auto entradaConfere = [&] {
        std::error_code e;
        return fs::is_regular_file(programa, e) && manifestoConfere(entrada / "manifesto");
    };

    // Revisão bruta, item 17: vários cinza com o mesmo programa ao mesmo tempo. Quem termina de
    // compilar e acha no lugar uma entrada que confere (a de outro) usa a dela; só uma entrada que
    // não confere é trocada. Se, mesmo assim, o executável sumir antes de rodar (outro cinza trocou a
    // entrada no meio), prepara de novo, uma vez
    for (int tentativa = 0;; ++tentativa) {
        fs::path roda;
        if (entradaConfere()) {
            fs::last_write_time(entrada / "manifesto", fs::file_time_type::clock::now(), ec);   // usado agora
            roda = programa;
        } else {
            // compila numa pasta temporária do cache e a põe no lugar: quem rodar o mesmo programa ao
            // mesmo tempo nunca pega um executável pela metade
            const fs::path temp = cache / (chave + ".tmp-" + sufixoAleatorio());
            fs::create_directories(temp, ec);
            if (ec) {
                std::cerr << "cinza: não foi possível criar o cache em '" << textoCaminho(cache) << "'\n";
                return 1;
            }
            const fs::path novo = temp / (std::string("programa") + EXE);
            // as extensões por link (revisão bruta, item 9): a pasta de uma extensão pode ter GB, e
            // cada programa do cache teria uma cópia dela
            const int r = executaProcesso({cinzac, arquivo, "-o", textoCaminho(novo), "--manifesto",
                                           textoCaminho(temp / "manifesto"), "--extensoes-por-link"});
            if (r != 0) {   // o erro de compilação já foi mostrado pelo cinzac
                apagaArvore(temp, ec);
                if (r < 0) {
                    std::cerr << "cinza: não foi possível executar o cinzac (" << cinzac << ")\n";
                    return 1;
                }
                return r;
            }
            if (entradaConfere()) {   // outro cinza compilou o mesmo e já o pôs no lugar: vale a dele
                apagaArvore(temp, ec);
                roda = programa;
            } else {
                apagaArvore(entrada, ec);   // uma entrada velha (que não confere)
                fs::rename(temp, entrada, ec);
                if (ec) {
                    roda = novo;   // não deu para pôr no lugar (outro cinza no meio): roda esta
                } else {
                    roda = programa;
                    limpaCache(cache);
                }
            }
        }

        std::vector<std::string> linha{textoCaminho(roda)};
        linha.insert(linha.end(), args.begin(), args.end());
        std::cout.flush();
        // Revisão bruta, item 3: no POSIX o cinza vira o programa (execv) — matar um é matar o outro,
        // e os sinais do terminal chegam como chegariam ao executável. A cópia de uma corrida
        // (abaixo) precisa ser apagada depois, então ela roda como filho (que morre com o cinza:
        // vinculaFilhos). No Windows o programa roda como filho, num job que fecha com o cinza.
        const bool copia = roda.parent_path().filename().string().find(".tmp-") != std::string::npos;
        if (!copia) substituiProcesso(linha);
        const int codigo = executaProcesso(linha);
        if (codigo < 0 && tentativa == 0) continue;   // sumiu no meio: de novo
        if (codigo < 0) {
            std::cerr << "cinza: não foi possível executar o programa compilado (" << textoCaminho(roda) << ")\n";
            return 1;
        }
        if (copia) apagaArvore(roda.parent_path(), ec);   // a cópia de uma corrida sai depois de rodar
        return codigo;
    }
}

}  // namespace cinza
