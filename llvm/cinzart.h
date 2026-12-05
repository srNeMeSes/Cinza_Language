#ifndef CINZA_CINZART_H
#define CINZA_CINZART_H

// ============================================================================
// INTERFACE C DO RUNTIME (libcinzart) — llvm/DESENHO.md seção 7
//
// O que o código nativo gerado pelo cinzac chama. Convenções:
//   - funções extern "C", prefixo cz_; nenhuma exceção do C++ escapa delas
//     (seção 5.3: RuntimeError vira o erro pendente; falta de memória é erro
//     fatal; qualquer outra coisa é erro interno fatal);
//   - argumentos emprestados (+0); objetos devolvidos com posse (+1);
//   - as marcadas CZ_FALHA podem deixar um erro pendente em cz_exec.erro.
//
// Os tipos (CzValor, CzObjeto) são os de value.h / gc_object.h: layout C, conferido
// por static_assert e pelo `cinzac --confere-layout`.
// ============================================================================

#include "../value.h"
#include <cstdint>

#define CZ_FALHA   // documentação: a função pode deixar erro pendente

namespace cinza {

// Uma posição do programa (constante gerada pelo cinzac): o arquivo é o file_id dos
// diagnósticos (cz_arquivos registra os nomes na mesma ordem do front-end)
struct CzPos {
    std::int32_t arquivo, linha, coluna;
};

// Uma função da Cinza, para o stack trace e o StackOverflowError: o nome do trace
// ("f", "Classe.metodo") e a posição da declaração
struct CzFuncao {
    const char*  nome;
    std::int32_t arquivo, linha, coluna;
};

// Um quadro da sombra da pilha (llvm/DESENHO.md 6): a função e a posição da chamada
// em andamento (gravada antes de cada chamada de função da Cinza)
struct CzQuadro {
    const CzFuncao* f;
    const CzPos*    pos;
};

constexpr std::int32_t CZ_PROFUNDIDADE = 2000;   // spec 5.8

// Só nos vetores dos literais grandes (cz_lista_nova, cz_dict_novo, cz_struct_novo): um
// elemento que é a string literal número `extra` do programa. O vetor fica constante no
// executável, sem uma instrução por elemento; essas funções trocam a marca pela string
constexpr std::uint8_t CZ_TIPO_LITERAL = 0xFE;
static_assert(CZ_TIPO_LITERAL > static_cast<std::uint8_t>(Value::Kind::NULO), "um tipo que não existe");

// Estado de execução (seção 5.2). Os campos são contrato de layout com o código
// gerado (conferido pelo cinzac --confere-layout): o erro pendente, a profundidade
// (quadros em uso) e a sombra da pilha. A função de inicialização dos const fica fora
// dela.
struct CzExec {
    CzObjeto*    erro = nullptr;   // erro pendente (um ErrorValue), ou nulo
    std::int32_t prof = 0;
    std::int32_t _reservado = 0;
    CzQuadro     quadros[CZ_PROFUNDIDADE];
};
static_assert(offsetof(CzExec, erro) == 0 && offsetof(CzExec, prof) == 8 &&
              offsetof(CzExec, quadros) == 16 && sizeof(CzQuadro) == 16, "llvm/DESENHO.md 5.2");
static_assert(sizeof(CzPos) == 12 && sizeof(CzFuncao) == 24 && offsetof(CzFuncao, arquivo) == 8,
              "llvm/DESENHO.md 5.2");

}  // namespace cinza

extern "C" {

extern cinza::CzExec cz_exec;

// Partida do programa: console em UTF-8, sem janela de relatório de erro do Windows,
// argumentos em UTF-8 (para main(list<string> args), P9)
void cz_inicio(int argc, char** argv) noexcept;

// main(list<string> args): os argumentos depois do programa, como lista (com posse)
cinza::CzObjeto* cz_args() noexcept;

// Fim do programa: relata um erro pendente, solta o que o runtime guarda,
// confere vazamentos (CINZA_VAZAMENTOS=1) e devolve o código de saída
int cz_fim() noexcept;

// As strings literais do programa, todas na partida: imortais (sem contagem), soltas pelo
// cz_fim; destino[i] recebe a i-ésima (o índice das marcas CZ_TIPO_LITERAL)
struct CzTextoLiteral {
    const char*   bytes;
    std::uint64_t n;
};
void cz_literais(const CzTextoLiteral* tabela, std::uint64_t n, cinza::CzObjeto** destino) noexcept;

// Uma função da biblioteca pelo nome do módulo ("" = embutidas: print, range...) e da
// função; nulo se não existir. Resolvida uma vez, na partida.
const void* cz_nativa_resolve(const char* modulo, const char* nome) noexcept;

// Chama uma função da biblioteca: os argumentos são copiados para Value (llvm/DESENHO.md
// 2.3) e o resultado vem com posse em *resultado; um erro sem posição fica com `p`
CZ_FALHA void cz_nativa(const void* fn, const cinza::CzValor* args, std::uint64_t n,
                        cinza::CzValor* resultado, const cinza::CzPos* p) noexcept;

// Q15: uma extern fn (extensoes/DESENHO.md): como cz_nativa, pela ponte das extensões; e, na
// partida, depois de resolver todas, a conferência dos contratos (com problema, termina o programa)
CZ_FALHA void cz_externa(const void* fn, const cinza::CzValor* args, std::uint64_t n,
                         cinza::CzValor* resultado, const cinza::CzPos* p) noexcept;
void cz_extensoes_confere() noexcept;

// Solta a referência que um CzValor segura (fim de um temporário embrulhado)
void cz_solta_valor(cinza::CzValor* v) noexcept;
// Q1b: uma cópia com posse de v (retem o que ele segura, ou clona um struct): guardar um T?
void cz_valor_copia(const cinza::CzValor* v, cinza::CzValor* r) noexcept;
// Q11: l.add(v) sem passar pelo callBuiltin (a cópia de v: retém, ou clona o struct)
void cz_lista_add(cinza::CzObjeto* l, const cinza::CzValor* v) noexcept;
// Q11: o dict sem o despacho geral; a chave ausente lança o erro de sempre
std::int32_t cz_dict_tem(cinza::CzObjeto* d, const cinza::CzValor* k) noexcept;   // bool em i32, como as outras
void cz_dict_le(cinza::CzObjeto* d, const cinza::CzValor* k, std::int32_t lugar, cinza::CzValor* r,
                const cinza::CzPos* p) noexcept;
void cz_dict_grava(cinza::CzObjeto* d, const cinza::CzValor* k, const cinza::CzValor* v,
                   const cinza::CzPos* p) noexcept;
void cz_dict_add(cinza::CzObjeto* d, const cinza::CzValor* k, const cinza::CzValor* v) noexcept;
std::int64_t cz_str_tam(cinza::CzObjeto* s) noexcept;   // Q11: os caracteres, guardados na string
cinza::CzObjeto* cz_str_concat(cinza::CzObjeto* a, cinza::CzObjeto* b) noexcept;   // Q11: a + b, duas strings

// Os nomes dos arquivos do programa, na ordem dos file_id (0 = o principal)
void cz_arquivos(const char* const* nomes, std::uint64_t n) noexcept;

// ── Caminho de erro (o caminho rápido fica no código gerado) ──────────────
// Cada uma refaz a operação pela regra de operacoes.cpp, que lança o erro
// com a mesma mensagem, e o deixa pendente com a posição `p` e o stack trace da sombra
// da pilha. Os valores chegam como os bits do campo `u` do CzValor; `kind`, o
// Value::Kind.

// a op b (op: o TokenType) que estourou ou dividiu por zero
CZ_FALHA void cz_falha_binaria(std::uint32_t op, std::uint8_t kind, std::uint64_t a, std::uint64_t b,
                               const cinza::CzPos* p) noexcept;
// -a no menor valor da largura
CZ_FALHA void cz_falha_neg(std::uint8_t kind, std::uint64_t a, const cinza::CzPos* p) noexcept;
// cast<para>(a) fora da faixa
CZ_FALHA void cz_falha_conv(std::uint8_t de, std::uint64_t a, std::uint8_t para, const cinza::CzPos* p) noexcept;
// range com passo 0
CZ_FALHA void cz_falha_passo(const cinza::CzPos* p) noexcept;
// a chamada de `f` passaria da profundidade máxima (posição: a declaração de f)
CZ_FALHA void cz_estouro(const cinza::CzFuncao* f) noexcept;

// Converte no lugar o resultado de uma nativa genérica para o Value::Kind pedido
CZ_FALHA void cz_conv_valor(cinza::CzValor* v, std::uint8_t kind, const cinza::CzPos* p) noexcept;

// ── Posse ─────────────────────────────────────────────────────────────────
// Uma referência a mais / a menos (nulo: nada; imortal: nada)
void cz_retem(cinza::CzObjeto* o) noexcept;
void cz_solta(cinza::CzObjeto* o) noexcept;
// A destruição de um objeto cuja contagem chegou a zero (o -O2 conta em linha)
void cz_destroi(cinza::CzObjeto* o) noexcept;

// ── Strings (as regras de operacoes.cpp) ───────────────────────────────
// Os resultados de objeto vêm com posse. `valor` chega por ponteiro (emprestado).
cinza::CzObjeto* cz_concat(const cinza::CzValor* a, const cinza::CzValor* b) noexcept;   // o CONCAT
cinza::CzObjeto* cz_texto(const cinza::CzValor* v) noexcept;                              // cast<string>
std::int32_t     cz_str_igual(cinza::CzObjeto* a, cinza::CzObjeto* b) noexcept;
std::int32_t     cz_str_compara(cinza::CzObjeto* a, cinza::CzObjeto* b) noexcept;
std::int64_t     cz_str_bytes(cinza::CzObjeto* s) noexcept;
cinza::CzObjeto* cz_str_caractere(cinza::CzObjeto* s, std::int64_t pos) noexcept;
std::int64_t     cz_str_tam_caractere(cinza::CzObjeto* s, std::int64_t pos) noexcept;
cinza::CzObjeto* cz_formata(const cinza::CzValor* v, std::int32_t largura, std::int32_t casas) noexcept;
CZ_FALHA void cz_de_texto(cinza::CzObjeto* s, std::int32_t kind, cinza::CzValor* r, const cinza::CzPos* p) noexcept;
CZ_FALHA void cz_indice(const cinza::CzValor* o, const cinza::CzValor* i, cinza::CzValor* r,
                        const cinza::CzPos* p) noexcept;
CZ_FALHA void cz_fatia(const cinza::CzValor* s, const cinza::CzValor* ini, const cinza::CzValor* fim,
                       const cinza::CzValor* passo, cinza::CzValor* r, const cinza::CzPos* p) noexcept;
// Métodos embutidos (callBuiltin), com 0, 1 ou 2 argumentos
CZ_FALHA void cz_metodo0(std::int32_t b, const cinza::CzValor* o, cinza::CzValor* r, const cinza::CzPos* p) noexcept;
CZ_FALHA void cz_metodo1(std::int32_t b, const cinza::CzValor* o, const cinza::CzValor* a, cinza::CzValor* r,
                         const cinza::CzPos* p) noexcept;
CZ_FALHA void cz_metodo2(std::int32_t b, const cinza::CzValor* o, const cinza::CzValor* a,
                         const cinza::CzValor* x, cinza::CzValor* r, const cinza::CzPos* p) noexcept;

// ── list, dict e pair (as regras de operacoes.cpp) ──────────────────────
// Os elementos são CzValor copiados (retain); objetos devolvidos com posse.
cinza::CzObjeto* cz_lista_nova(const cinza::CzValor* elems, std::uint64_t n) noexcept;
cinza::CzObjeto* cz_dict_novo(const cinza::CzValor* chaves_valores, std::uint64_t n, const cinza::CzPos* p) noexcept;   // n: quantos CzValor (2 por item)
cinza::CzObjeto* cz_par_novo(const cinza::CzValor* a, const cinza::CzValor* b) noexcept;
void             cz_par_campo(const cinza::CzValor* p, std::int32_t qual, cinza::CzValor* r) noexcept;
std::int32_t     cz_igual(const cinza::CzValor* a, const cinza::CzValor* b) noexcept;
// A cópia dos elementos de um for (forElements: lista; dict em pares, na ordem de inserção)
CZ_FALHA cinza::CzObjeto* cz_elementos(const cinza::CzValor* col, const cinza::CzPos* p) noexcept;
std::int64_t     cz_lista_tam(cinza::CzObjeto* l) noexcept;
void             cz_lista_elem(cinza::CzObjeto* l, std::int64_t i, cinza::CzValor* r) noexcept;
// O lugar obj[k] para gravar (indexPlace: list com índice válido, dict com chave que existe)
CZ_FALHA void cz_indice_lugar(const cinza::CzValor* o, const cinza::CzValor* k, cinza::CzValor* r,
                              const cinza::CzPos* p) noexcept;
CZ_FALHA void cz_grava_indice(const cinza::CzValor* o, const cinza::CzValor* k, const cinza::CzValor* v,
                              const cinza::CzPos* p) noexcept;

// ── Structs, objetos, enums e tipos ───────────────────────────────────────
// Os descritores do programa, criados na partida (vivem até o fim do processo)
// Q11: `rastreia` 0 para um tipo acíclico (os objetos dele ficam fora da coleta de ciclos)
const void* cz_desc_struct(const char* nome, const char* const* campos, std::uint64_t n, std::uint32_t rastreia) noexcept;
const void* cz_desc_classe(const char* nome, std::uint32_t indice, std::uint32_t campos, std::uint32_t bandeiras) noexcept;
const void* cz_desc_enum(const char* nome, const char* const* valores, std::uint64_t n) noexcept;
// Um tipo de type() pelo TypeContext: o TypeInfo::Kind, o nome e os parâmetros (já feitos)
const void* cz_tipo(std::uint8_t kind, const char* nome, const void* const* params, std::uint64_t n) noexcept;
// Um struct novo com os campos (copiados) / um objeto com os campos vazios; os dois são
// pontos da coleta de ciclos: a criação de um struct ou de um objeto
cinza::CzObjeto* cz_struct_novo(const void* desc, const cinza::CzValor* campos, std::uint64_t n) noexcept;
cinza::CzObjeto* cz_obj_novo(const void* desc) noexcept;
// Uma cópia do campo i (um struct dentro é clonado); a gravação muda o próprio objeto
void             cz_campo(const cinza::CzValor* o, std::int32_t i, cinza::CzValor* r) noexcept;
void             cz_grava_campo(const cinza::CzValor* o, std::int32_t i, const cinza::CzValor* v) noexcept;
cinza::CzObjeto* cz_struct_copia(cinza::CzObjeto* s) noexcept;
std::int32_t     cz_classe_de(cinza::CzObjeto* o) noexcept;
void             cz_tipo_de(const cinza::CzValor* x, const cinza::CzValor* estatico, cinza::CzValor* r) noexcept;
// CINZA_GC_STATS=1: a coleta final e o resumo, depois da main
void             cz_gc_estatisticas() noexcept;

// ── Erros (llvm/DESENHO.md 5.3) ───────────────────────────────────────────
// Tipo("msg"): um erro novo, na posição da chamada (msg nula: sem mensagem)
cinza::CzObjeto* cz_erro_novo(cinza::CzObjeto* tipo, cinza::CzObjeto* msg, std::int32_t arquivo,
                              std::int32_t linha, std::int32_t coluna) noexcept;
// e.kind (0, sem o prefixo de módulo), e.message (1), e.line (2), e.column (3)
void             cz_erro_campo(cinza::CzObjeto* e, std::int32_t qual, cinza::CzValor* r) noexcept;
// O erro pendente casa com except (tipo e)? "Error" casa com todos, menos o exit
std::int32_t     cz_erro_casa(cinza::CzObjeto* tipo) noexcept;
// Tira o erro pendente do estado (a posse passa a quem chamou)
cinza::CzObjeto* cz_pega_erro() noexcept;
// throw e: o erro pendente passa a ser uma cópia de e (a posição dele; o stack trace dele,
// ou o de agora, se ele ainda não tem)
CZ_FALHA void    cz_lanca(cinza::CzObjeto* e, const cinza::CzPos* p) noexcept;
// O fim de um finally com erro pendente: devolve ao estado o erro que cz_pega_erro tirou
CZ_FALHA void    cz_relanca(cinza::CzObjeto* e, const cinza::CzPos* p) noexcept;

}  // extern "C"

#endif  // CINZA_CINZART_H
