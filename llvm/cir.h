#ifndef CINZA_CIR_H
#define CINZA_CIR_H

// ============================================================================
// CIR — a IR intermediária da Cinza (llvm/DESENHO.md, seção 4)
//
// Entre a AST analisada e o LLVM. A tradução AST → CIR (gera_cir.cpp) decide a
// ordem de avaliação, os temporários e a posse; CIR → LLVM (emissor.cpp) é
// mecânica.
//
//   - slots: as variáveis (parâmetros, locais), lidas e escritas por Carrega e
//     Grava; tudo o que atravessa blocos passa por um slot;
//   - temporários: escritos uma vez (no LLVM viram valores SSA); usados só em
//     blocos que a definição domina — a tradução de uma expressão garante isso
//     (o curto-circuito de and/or abre blocos que voltam ao mesmo ponto);
//   - globais: os const do nível superior, escritos pela função de inicialização.
//
// As operações que podem falhar (contas, conversões, chamadas) levam a posição
// (`pos`) do token da operação: a posição dos erros e do stack trace.
// P4: números, bool, funções, if/while/for range, print, const globais.
// P6: list, dict e pair (objetos do runtime, com os elementos como CzValor).
// P7: structs (valor: guardar uma cópia emprestada a clona), objetos de classe e
// interface (ponteiro), enum e tipo (CzValor sem referência), métodos e type().
// P8: erros (llvm/DESENHO.md 5.3). Toda operação que pode falhar leva o bloco tratador
// (`erro`): com erro pendente depois dela, o fluxo vai para lá — o except de um try da
// função, ou a saída de erro, que solta os slots e volta ao chamador com o erro.
// P5: strings e a posse (llvm/DESENHO.md 4.3): um slot de tipo com referência é
// dono do valor e começa vazio; a tradução escreve cada retem/solta (o emissor não
// decide nada sobre posse).
// ============================================================================

#include "../lexer.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinza::cir {

enum class Tipo : std::uint8_t {
    Void, Bool, I32, I64, F32, F64,
    Str,     // ponteiro para CzString
    Valor,   // CzValor embrulhado (16 bytes)
    Lista,   // ponteiro para CinzaList
    Dict,    // ponteiro para CinzaDict
    Par,     // ponteiro para CinzaPair
    Struct,  // ponteiro para StructValue (cada slot tem o seu: guardar clona)
    Obj,     // ponteiro para ClassInstance (objeto de classe ou valor de interface)
    Enum,    // CzValor do enum (descritor e índice), sem referência
    TipoV,   // CzValor de type() e dos literais de tipo, sem referência
    Desc,    // ponteiro para um descritor do runtime (struct, classe)
    Erro,    // ponteiro para ErrorValue (o erro como valor: except, Tipo("msg"))
    Opc,     // Q1b: um T? — o CzValor inteiro, com posse do que ele segura (null: Kind::NULO)
};

inline bool ehInteiro(Tipo t)   { return t == Tipo::I32 || t == Tipo::I64; }
inline bool ehFlutuante(Tipo t) { return t == Tipo::F32 || t == Tipo::F64; }
// Tipo com referência (um ponteiro para objeto do runtime, com posse)
inline bool ehRef(Tipo t) {
    return t == Tipo::Str || t == Tipo::Lista || t == Tipo::Dict || t == Tipo::Par || t == Tipo::Struct ||
           t == Tipo::Obj || t == Tipo::Erro;
}
// Representado como um CzValor inteiro (embrulhar não muda nada)
inline bool ehValorDireto(Tipo t) {
    return t == Tipo::Valor || t == Tipo::Enum || t == Tipo::TipoV || t == Tipo::Opc;
}
// Q1b: um slot dono do que guarda — os ponteiros (ehRef) e o opcional, um CzValor que pode
// segurar uma referência (copiar: cz_valor_copia; soltar: cz_solta_valor)
inline bool temPosse(Tipo t) { return ehRef(t) || t == Tipo::Opc; }

// Um operando: constante ou temporário
struct Operando {
    enum class K : std::uint8_t {
        Temp, I32, I64, F32, F64, Bool,
        Literal,   // str: uma string do módulo (imortal)
        Nulo,      // str: o ponteiro nulo (slot vazio)
        Vazio,     // valor: o CzValor void (parte omitida de uma fatia)
        DescStruct, DescClasse,   // desc: o descritor `indice`
        Enum,      // enum: o valor `i` do enum `indice` (Modulo::enums)
        TipoLit,   // tipo: o tipo `indice` da tabela (Modulo::tipos)
        Ausente,   // opc: o null (Q1b)
    } k = K::Temp;
    std::uint32_t indice = 0;   // Temp: o temporário; Literal: a string do módulo
    std::int64_t  i      = 0;
    double        f      = 0;

    static Operando temp(std::uint32_t t)    { Operando o; o.k = K::Temp; o.indice = t; return o; }
    static Operando literal(std::uint32_t l) { Operando o; o.k = K::Literal; o.indice = l; return o; }
    static Operando i32(std::int64_t v)      { Operando o; o.k = K::I32; o.i = v; return o; }
    static Operando i64(std::int64_t v)      { Operando o; o.k = K::I64; o.i = v; return o; }
    static Operando boolean(bool v)          { Operando o; o.k = K::Bool; o.i = v; return o; }
    static Operando f32(double v)            { Operando o; o.k = K::F32; o.f = v; return o; }
    static Operando f64(double v)            { Operando o; o.k = K::F64; o.f = v; return o; }
    static Operando nulo()                   { Operando o; o.k = K::Nulo; return o; }
    static Operando vazio()                  { Operando o; o.k = K::Vazio; return o; }
    static Operando ausente()                { Operando o; o.k = K::Ausente; return o; }
    static Operando descStruct(std::uint32_t d) { Operando o; o.k = K::DescStruct; o.indice = d; return o; }
    static Operando descClasse(std::uint32_t d) { Operando o; o.k = K::DescClasse; o.indice = d; return o; }
    static Operando enumerado(std::uint32_t e, std::int64_t v) { Operando o; o.k = K::Enum; o.indice = e; o.i = v; return o; }
    static Operando tipoLit(std::uint32_t t) { Operando o; o.k = K::TipoLit; o.indice = t; return o; }
};

enum class Op : std::uint8_t {
    Carrega,       // dst = carrega slot[aux]
    Grava,         // slot[aux] = a
    CarregaG,      // dst = carrega global[aux]
    GravaG,        // global[aux] = a
    Arit,          // dst = a op b — aux: o TokenType (+ - * / %); confere estouro e zero
    Compara,       // dst: bool = a pred b — aux: o TokenType (== != < <= > >=)
    Neg,           // dst = -a (inteiro: confere o menor valor)
    Nao,           // dst: bool = !a
    Converte,      // dst = a convertido para o tipo de dst (confere a faixa ao estreitar)
    Embrulha,      // dst: valor = embrulha a — sem posse
    Desembrulha,   // dst = desembrulha a (o tipo de dst)
    ChamaNativa,   // dst: valor = call.nativa N(args...) — aux: N; o resultado tem posse
    ConverteValor, // dst: valor = a convertido no runtime para o kind de `tipo` (nativas genéricas)
    Chama,         // [dst =] call F(args...) — aux: F
    ChamaIface,    // [dst =] call.iface T(obj, args...) — aux: a tabela; o método pela classe do obj
    CampoDireto,   // dst = campo aux de a (obj ou struct), emprestado — o campo sem referência no tipo
                   // dele; Q11: o campo com referência como o CzValor inteiro (dst: valor)
    GravaCampoDireto, // campo aux de a = b — grava o CzValor, sem soltar o antigo (quem chama solta)
    Retem,         // retem a (str): uma referência a mais
    Solta,         // solta a — str: solta a referência (nulo: nada); valor: a que ele segura
    ChamaRt,       // [dst =] call.rt R(args...) — aux: o Rt (tabela abaixo)
    ConferePasso,  // confere passo (i64) != 0 — senão ValueError do range (pos: a chamada)
    PassoRange,    // dst: i64 = próximo contador do for range — args: i, passo, fim (i64);
                   // tipo: a largura do iterador; passou da largura: fim (o último)
    Br,            // br alvo
    BrC,           // brc a, alvo, senao
    Ret,           // ret [a]
    RetErro,       // volta ao chamador com o erro pendente (o valor de retorno não importa)
    Inalcancavel,  // fim de um caminho que o semântico garante que não chega
    EhNulo,        // dst: bool = a (opc) é null (Q1b)
    Matematica,    // dst = a função aux (Mat) de args, só a conta IEEE (Q11: Math em linha; as
                   // guardas e o caminho de erro, pela nativa, vêm do gerador)
    Finito,        // dst: bool = a (f64) é finito
    // Q11: listas em linha (o gerador põe as guardas; fora delas, o runtime de sempre)
    TamLista,      // dst: i64 = o tamanho da lista a
    ElemLista,     // dst = a[b] (lista, i64), sem conferir: emprestado (o gerador retém, se for referência);
                   // o tipo de dst: sem referência (número, bool, enum) ou ponteiro (não struct)
    GravaElemLista,// a[b] = c (lista, i64, valor sem referência), sem conferir: o antigo também não tem
    CopiaValor,    // dst: valor = uma cópia com posse de a (valor): retém o objeto que ele segura, ou
                   // clona o struct (o ValorCopia do runtime, em linha no -O2) (Q11)
    TomaElemLista, // dst = a[b] (lista, i64), com posse, e a[b] fica void: o elemento sai da lista
                   // (só a cópia de um for, que é só do laço) (Q11)
};

// Q11: as funções do Math calculadas em linha (Op::Matematica)
enum class Mat : std::uint8_t {
    Sqrt, Fabs, Floor, Ceil, Round, Trunc,   // f64 → f64 (exatas: intrínsecas do LLVM)
    AbsInt,                                  // i32/i64 → o mesmo (o menor valor já foi excluído)
    Min, Max,                                // (T, T) → T: compara como double, empate fica o primeiro
    Pow, Exp, Log, Log10, Log2, Sin, Cos, Tan, Atan, Atan2, Sinh, Cosh, Tanh, Hypot,   // pela libm
};

// As funções do runtime chamadas por ChamaRt (llvm/cinzart.h). Na chamada em C, um
// parâmetro `valor` vai por ponteiro; um resultado `valor` volta por um ponteiro de
// saída; as que podem falhar recebem a posição no fim e o chamador confere o erro.
// Resultados `str` e `valor` vêm com posse.
enum class Rt : std::uint8_t {
    Concat,          // str (valor a, valor b): a + b com string (o outro lado em texto)
    Texto,           // str (valor v): cast<string>(v)
    StrIgual,        // bool (str, str)
    StrCompara,      // i32 (str, str): < 0, 0, > 0
    StrBytes,        // i64 (str): o tamanho em bytes
    StrCaractere,    // str (str, i64 pos): o caractere UTF-8 que começa no byte pos
    StrTamCaractere, // i64 (str, i64 pos): quantos bytes ele tem
    Formata,         // str (valor, i32 largura, i32 casas): um {x:formato} do printf
    DeTexto,         // valor (str, i32 kind): cast<T>(string) — falha
    Indice,          // valor (valor obj, valor idx): obj[idx] — falha
    Fatia,           // valor (valor s, valor ini, valor fim, valor passo) — falha
    Metodo0,         // valor (i32 builtin, valor obj) — falha
    Metodo1,         // valor (i32 builtin, valor obj, valor a) — falha
    Metodo2,         // valor (i32 builtin, valor obj, valor a, valor b) — falha
    ListaNova,       // lista (valor...): os elementos, na ordem
    DictNovo,        // dict (valor...): chave, valor, chave, valor... (uma chave repetida é ValueError)
    ParNovo,         // par (valor a, valor b)
    ParCampo,        // valor (valor par, i32 qual): first (0) ou second (1)
    Igual,           // bool (valor a, valor b): o == de operacoes.cpp (desce nos contêineres)
    Elementos,       // lista (valor col): a cópia dos elementos de um for (spec 5.5) — falha
    ListaTam,        // i64 (lista)
    ListaElem,       // valor (lista, i64 i): uma cópia do elemento
    IndiceLugar,     // valor (valor obj, valor k): o lugar obj[k] para gravar (B5) — falha
    GravaIndice,     // void (valor obj, valor k, valor v): obj[k] = v — falha
    StructNovo,      // struct (desc, valor...): os campos na ordem
    ObjNovo,         // obj (desc): os campos vazios (o inicializador e o construtor vêm depois)
    Campo,           // valor (valor obj, i32 i): uma cópia do campo (struct ou objeto)
    GravaCampo,      // void (valor obj, i32 i, valor v): no próprio objeto (sem clonar o struct)
    StructCopia,     // struct (struct): a cópia rasa (a regra da cópia de struct da spec 5.1)
    ClasseDe,        // i32 (obj): o índice da classe do objeto
    TipoDe,          // valor (valor x, tipo estático): type(x) (runtimeType)
    ErroNovo,        // erro (str tipo, str mensagem ou nulo, i32 arquivo, i32 linha, i32 coluna): Tipo("msg")
    ErroCampo,       // valor (erro, i32 qual): e.kind (0), e.message (1), e.line (2), e.column (3)
    ErroCasa,        // bool (str tipo): o erro pendente casa com except (Tipo e)? (Error: todos, menos o exit)
    PegaErro,        // erro (): tira o erro pendente do estado, com posse
    Lanca,           // void (erro): throw — o erro pendente passa a ser uma cópia dele — falha
    Relanca,         // void (erro com posse): devolve ao estado um erro tirado dele (o fim do finally) — falha
    ValorCopia,      // valor (valor): uma cópia com posse — retem, ou o clone de um struct (Q1b: guardar um T?)
    ListaAdd,        // void (lista, valor v): l.add(v) — guarda a cópia de v (retém, ou clona o struct) (Q11)
    // Q11: o dict sem o despacho geral (a chave ausente: o erro de sempre, pelo indexGet/indexPlace)
    DictTem,         // bool (dict, valor k): d.has(k)
    DictLe,          // valor (dict, valor k, i32 lugar): uma cópia de d[k] — falha (KeyError; lugar: o
                     // de uma atribuição composta, d[k] += x)
    DictGrava,       // void (dict, valor k, valor v): d[k] = v, só numa chave que existe — falha
    DictAdd,         // void (dict, valor k, valor v): d.add({k, v}), sem criar o par
    StrTam,          // i64 (str): s.size(), os caracteres (guardado na string) (Q11)
    StrConcat,       // str (str, str): a + b com as duas strings (o Concat sem embrulhar) (Q11)
};
struct InfoRt {
    const char*       nome;     // o símbolo em C
    Tipo              ret;
    std::vector<Tipo> params;
    bool              falha;    // CZ_FALHA
    // depois dos fixos, os argumentos (valor) vão num vetor: (const CzValor*, uint64 n)
    bool              variadico = false;
};
const InfoRt& infoRt(Rt r);

struct Instr {
    Op                    op;
    std::uint32_t         dst = 0;     // o temporário escrito
    std::vector<Operando> args;
    std::uint32_t         aux = 0;     // slot, global, operador, nativa ou função
    std::uint32_t         alvo = 0, senao = 0;   // Br/BrC: os blocos
    Tipo                  tipo = Tipo::Void;     // ConverteValor: o tipo pedido
    Token                 pos;         // a posição do programa (erros, stack trace)
    std::uint32_t         erro = 0;    // o bloco tratador, se a operação pode falhar
};

struct Bloco {
    std::string        nome;
    std::vector<Instr> instr;
};

struct Funcao {
    std::string        nome;            // símbolo (llvm/DESENHO.md 8.3): cz:::main
    std::string        nome_trace;      // no stack trace: "f", "Classe.metodo"
    Token              decl;            // a declaração (StackOverflowError, stack trace)
    bool               oculta = false;  // a inicialização dos const: fora da pilha e do trace
    std::vector<Tipo>  params;          // os primeiros slots
    Tipo               ret = Tipo::Void;
    std::vector<Tipo>  slots;
    std::vector<Tipo>  temps;           // o tipo de cada temporário
    std::vector<Bloco> blocos;

    std::uint32_t novoTemp(Tipo t) { temps.push_back(t); return static_cast<std::uint32_t>(temps.size() - 1); }
    std::uint32_t novoSlot(Tipo t) { slots.push_back(t); return static_cast<std::uint32_t>(slots.size() - 1); }
    std::uint32_t novoBloco(const std::string& n) {
        blocos.push_back(Bloco{n + std::to_string(blocos.size()), {}});
        return static_cast<std::uint32_t>(blocos.size() - 1);
    }
};

// Uma função da biblioteca usada pelo programa, resolvida pelo nome na partida
struct Nativa {
    std::string modulo;   // "" = embutida (print, range...)
    std::string nome;
};

// Os descritores do runtime, criados na partida (CzStructDesc, CzClasseDesc, CzEnumDesc)
struct DescStruct {
    std::string              nome;
    std::vector<std::string> campos;
    bool                     rastreia = true;   // Q11: falso se o tipo é acíclico
};
struct DescClasse {
    std::string   nome;
    std::uint32_t campos = 0;
    bool          rastreia = true;   // Q11
    bool          externa = false;   // Q15: extern class (os campos: o dado C++ e a função que o destrói)
};
struct DescEnum {
    std::string              nome;
    std::vector<std::string> valores;
};
// Um tipo para type() e os literais de tipo, refeito na partida pelo TypeContext: o
// TypeInfo::Kind, o nome e os parâmetros (índices de tipos anteriores na tabela)
struct DescTipo {
    std::uint8_t               kind = 0;
    std::string                nome;
    std::vector<std::uint32_t> params;
};
// Um método de interface: a função de cada classe (pelo índice da classe; -1 se não
// cumpre) e a assinatura comum (self primeiro)
struct TabelaIface {
    std::string       nome;     // "Forma.area"
    std::vector<Tipo> params;
    Tipo              ret = Tipo::Void;
    std::vector<int>  funcoes;
};

struct Modulo {
    std::vector<std::string> arquivos;   // os nomes dos arquivos, na ordem dos file_id
    std::vector<DescStruct>  structs;
    std::vector<DescClasse>  classes;    // o índice é o da classe no runtime
    std::vector<DescEnum>    enums;
    std::vector<DescTipo>    tipos;
    std::vector<TabelaIface> tabelas;
    std::vector<std::string> literais;   // as strings do programa (imortais)
    std::unordered_map<std::string, std::uint32_t> indice_literais;   // literal → índice (sem repetir)
    std::vector<Nativa>      nativas;
    std::vector<Tipo>        globais;    // os const do nível superior
    std::vector<Funcao>      funcoes;
    int                      init = -1;  // a função oculta que inicializa os const (-1: nenhuma)
    int                      main = -1;  // a main da Cinza
    int                      fim = -1;   // a função oculta que solta os const com referência

    std::uint32_t literal(const std::string& s);
    std::uint32_t nativa(const std::string& modulo, const std::string& nome);
};

// O texto da CIR (cinzac --emit-cir)
std::string texto(const Modulo& m);
// A instrução pode deixar erro pendente (e então segue para o bloco `erro`)
bool podeFalhar(const Instr& in);
const char* nomeTipo(Tipo t);

}  // namespace cinza::cir

#endif  // CINZA_CIR_H
