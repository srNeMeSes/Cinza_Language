// O núcleo do framework mat, o programa do capítulo 28 do livro (livro/28-bibliotecas-em-cpp.md): o
// mesmo código do livro. O run_tests.py o compila como a extensão do SDK.
#include <cinza/extensao.hpp>

#include <memory>
#include <string>
#include <vector>

class Matriz {
public:
    Matriz(int32_t linhas, int32_t colunas) : l_(linhas), c_(colunas) {
        if (linhas < 1 || colunas < 1) throw cz::Erro("DimensaoErrada", "uma matriz tem ao menos 1x1");
        v_.assign(static_cast<std::size_t>(linhas) * colunas, 0.0);
    }

    int32_t linhas() const { return l_; }
    int32_t colunas() const { return c_; }

    double get(int32_t i, int32_t j) const { return v_[indice(i, j)]; }
    void set(int32_t i, int32_t j, double x) { v_[indice(i, j)] = x; }

    // os valores linha por linha, de uma vez (uma lista da Cinza → o vetor do C++)
    void preenche(const std::vector<double>& valores) {
        if (valores.size() != v_.size())
            throw cz::Erro("DimensaoErrada", "esperados " + std::to_string(v_.size()) + " valores, vieram " +
                                                 std::to_string(valores.size()));
        v_ = valores;
    }
    std::vector<double> valores() const { return v_; }

    std::unique_ptr<Matriz> multiplica(const Matriz& b) const {
        if (c_ != b.l_)
            throw cz::Erro("DimensaoErrada", std::to_string(l_) + "x" + std::to_string(c_) + " vezes " +
                                                 std::to_string(b.l_) + "x" + std::to_string(b.c_));
        auto r = std::make_unique<Matriz>(l_, b.c_);
        for (int32_t i = 0; i < l_; ++i)
            for (int32_t k = 0; k < c_; ++k) {
                const double a = v_[static_cast<std::size_t>(i) * c_ + k];
                for (int32_t j = 0; j < b.c_; ++j)
                    r->v_[static_cast<std::size_t>(i) * b.c_ + j] += a * b.v_[static_cast<std::size_t>(k) * b.c_ + j];
            }
        return r;
    }

    std::unique_ptr<Matriz> transposta() const {
        auto r = std::make_unique<Matriz>(c_, l_);
        for (int32_t i = 0; i < l_; ++i)
            for (int32_t j = 0; j < c_; ++j) r->set(j, i, get(i, j));
        return r;
    }

private:
    // a conferência que a Cinza faria sozinha: dentro do C++, ela é da extensão
    std::size_t indice(int32_t i, int32_t j) const {
        if (i < 0 || i >= l_ || j < 0 || j >= c_)
            throw cz::Erro("DimensaoErrada", "(" + std::to_string(i) + ", " + std::to_string(j) + ") fora de " +
                                                 std::to_string(l_) + "x" + std::to_string(c_));
        return static_cast<std::size_t>(i) * c_ + j;
    }

    int32_t             l_, c_;
    std::vector<double> v_;
};

// uma fábrica: a identidade n x n
std::unique_ptr<Matriz> identidade(int32_t n) {
    auto m = std::make_unique<Matriz>(n, n);
    for (int32_t i = 0; i < n; ++i) m->set(i, i, 1.0);
    return m;
}

CINZA_EXTENSAO(mat, m) {
    m.funcao("identidade", &identidade);
    m.classe<Matriz>("Matriz")
        .construtor<int32_t, int32_t>()
        .metodo("linhas", &Matriz::linhas)
        .metodo("colunas", &Matriz::colunas)
        .metodo("get", &Matriz::get)
        .metodo("set", &Matriz::set)
        .metodo("preenche", &Matriz::preenche)
        .metodo("valores", &Matriz::valores)
        .metodo("multiplica", &Matriz::multiplica)
        .metodo("transposta", &Matriz::transposta);
}
