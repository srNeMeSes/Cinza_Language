// Q15, fase 4: a extensão de teste do SDK (cinza/extensao.hpp) — C++ comum, sem a ABI à vista.
// O tests/run_tests.py a compila com o compilador de C++ do sistema (CINZA_CXX, ou c++, g++, clang++).
#include <cinza/extensao.hpp>

#include <cctype>
#include <cmath>
#include <numeric>
#include <chrono>
#include <stdexcept>
#include <thread>

double hipotenusa(double a, double b) { return std::sqrt(a * a + b * b); }

std::string grita(std::string_view s) {
    std::string r(s);
    for (char& ch : r) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return r + "!";
}

int64_t soma(const std::vector<int64_t>& l) { return std::accumulate(l.begin(), l.end(), int64_t{0}); }

// 0, 1, ..., n-1: uma lista grande do C++ para a Cinza (o retorno passa pelo lista_acrescenta_varios)
std::vector<int64_t> sequencia(int32_t n) {
    std::vector<int64_t> r(static_cast<std::size_t>(n));
    std::iota(r.begin(), r.end(), int64_t{0});
    return r;
}

// Revisão das extensões (2026-12-08): os inteiros sem sinal e os pequenos, com a faixa conferida
uint32_t tres_bilhoes() { return 3000000000u; }
std::size_t tamanho_enorme() { return static_cast<std::size_t>(-1); }
uint32_t dobro_sem_sinal(uint32_t x) { return x * 2u; }
int16_t curto(int16_t x) { return x; }
// os bytes, de ida e volta
std::vector<uint8_t> inverte_bytes(const std::vector<uint8_t>& b) { return std::vector<uint8_t>(b.rbegin(), b.rend()); }
// a mensagem de um erro do sistema em Windows-1252 (não é UTF-8): o texto fica, o byte é escapado
int32_t falha_latin1() { throw std::runtime_error("conex\xe3o recusada"); }
// uma chamada que espera (como o next() de um servidor): o print de antes tem de aparecer já
void espera(int32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

std::vector<std::string> separa(const std::string& s, const std::string& sep) {
    std::vector<std::string> r;
    std::size_t i = 0;
    for (std::size_t j; (j = s.find(sep, i)) != std::string::npos; i = j + sep.size()) r.push_back(s.substr(i, j - i));
    r.push_back(s.substr(i));
    return r;
}

std::map<std::string, int32_t> frequencia(const std::vector<std::string>& ps) {
    std::map<std::string, int32_t> f;
    for (const auto& p : ps) ++f[p];
    return f;
}

std::optional<int32_t> posicao(const std::vector<std::string>& l, std::string_view x) {
    for (std::size_t i = 0; i < l.size(); ++i)
        if (l[i] == x) return static_cast<int32_t>(i);
    return std::nullopt;
}

// a lista da Cinza, sem copiar: o que muda aqui, quem chamou vê
void dobra(cz::Lista<int32_t> l) {
    for (int64_t i = 0; i < l.size(); ++i) l.set(i, l[i] * 2);
    l.push_back(0);
}

int32_t total(cz::DictConst<std::string, int32_t> d) {
    int32_t s = 0;
    for (auto kv : d) s += kv.second;
    return s;
}

double raiz(double x) {
    if (x < 0) throw cz::Erro("Negativo", "raiz de " + std::to_string(static_cast<int>(x)));
    return std::sqrt(x);
}

int32_t falha() { throw std::runtime_error("deu errado no C++"); }

class Pilha {
public:
    explicit Pilha(std::string nome) : nome_(std::move(nome)) { ++vivas; }
    ~Pilha() { --vivas; }
    void empilha(int32_t x) { v_.push_back(x); }
    std::optional<int32_t> desempilha() {
        if (v_.empty()) return std::nullopt;
        const int32_t x = v_.back();
        v_.pop_back();
        return x;
    }
    int32_t tamanho() const { return static_cast<int32_t>(v_.size()); }
    const std::string& nome() const { return nome_; }
    std::vector<int32_t> itens() const { return v_; }

    static inline int32_t vivas = 0;

private:
    std::string          nome_;
    std::vector<int32_t> v_;
};

// o objeto que pode faltar, e uma lista de objetos novos (revisão das extensões)
std::optional<std::unique_ptr<Pilha>> talvez_pilha(bool tem) {
    if (!tem) return std::nullopt;
    return std::make_unique<Pilha>("talvez");
}
std::vector<std::unique_ptr<Pilha>> varias_pilhas(int32_t n) {
    std::vector<std::unique_ptr<Pilha>> r;
    for (int32_t i = 0; i < n; ++i) r.push_back(std::make_unique<Pilha>("p" + std::to_string(i)));
    return r;
}

std::unique_ptr<Pilha> pilha_de(const std::vector<int32_t>& l) {
    auto p = std::make_unique<Pilha>("de lista");
    for (int32_t x : l) p->empilha(x);
    return p;
}

int32_t soma_pilha(const Pilha& p) {
    const auto v = p.itens();
    return std::accumulate(v.begin(), v.end(), 0);
}

CINZA_EXTENSAO(sdk, m) {
    m.funcao("hipotenusa", &hipotenusa);
    m.funcao("grita", &grita);
    m.funcao("soma", &soma);
    m.funcao("sequencia", &sequencia);
    m.funcao("separa", &separa);
    m.funcao("frequencia", &frequencia);
    m.funcao("posicao", &posicao);
    m.funcao("dobra", &dobra);
    m.funcao("total", &total);
    m.funcao("raiz", &raiz);
    m.funcao("falha", &falha);
    m.funcao("pilhas_vivas", [] { return Pilha::vivas; });
    m.classe<Pilha>("Pilha")
        .construtor<std::string>()
        .metodo("empilha", &Pilha::empilha)
        .metodo("desempilha", &Pilha::desempilha)
        .metodo("tamanho", &Pilha::tamanho)
        .metodo("nome", &Pilha::nome)
        .metodo("itens", &Pilha::itens);
    m.funcao("pilha_de", &pilha_de);
    m.funcao("tres_bilhoes", &tres_bilhoes);
    m.funcao("tamanho_enorme", &tamanho_enorme);
    m.funcao("dobro_sem_sinal", &dobro_sem_sinal);
    m.funcao("curto", &curto);
    m.funcao("inverte_bytes", &inverte_bytes);
    m.funcao("falha_latin1", &falha_latin1);
    m.funcao("espera", &espera);
    m.funcao("talvez_pilha", &talvez_pilha);
    m.funcao("varias_pilhas", &varias_pilhas);
    m.funcao("soma_pilha", &soma_pilha);
}
