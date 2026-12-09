#include "parser.h"
#include "source_files.h"
#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>




namespace cinza {

// RAII para contadores de profundidade do parser (A8/A9): desconta mesmo
// quando um ParseError atravessa o trecho
struct DepthGuard {
    int& depth;
    explicit DepthGuard(int& d) : depth(d) { ++depth; }
    ~DepthGuard() noexcept { --depth; }

    DepthGuard(const DepthGuard&)            = delete;
    DepthGuard& operator=(const DepthGuard&) = delete;
};

// A7: 'var' em qualquer ponto do tipo (inclusive list<var>)
// Uma palavra reservada para uma versão futura (lexer.cpp: big), na mensagem
static std::string reservadaParaOFuturo(const std::string& palavra) {
    std::string para = palavra == "big" ? " (o inteiro de precisão arbitrária)" : "";
    return "'" + palavra + "' é uma palavra reservada para uma versão futura da Cinza" + para;
}

static bool containsVar(const Type* type) {
    if (!type) return false;
    if (type->kind == Type::Kind::VAR) return true;
    for (const auto& param : type->type_params)
        if (containsVar(param.get())) return true;
    return false;
}

// Construtor da classe Parser
Parser::Parser(std::vector<Token> token_list) 
    : tokens(std::move(token_list)), current(0), has_errors(false) {
}

// ============================================================================
// HELPER METHODS
// ============================================================================

bool Parser::isAtEnd() const {
    // passou do limite de aninhamento: a análise para (sem erros em cascata)
    return aninhamento_excedido || peek().type == TokenType::END_OF_FILE;
}

const Token& Parser::peek() const {
    return tokens[current];
}

const Token& Parser::peekNext() const {
    return current + 1 < tokens.size() ? tokens[current + 1] : tokens.back();
}

const Token& Parser::previous() const {
    return tokens[current - 1];
}

const Token& Parser::advance() {
    if (!isAtEnd()) current++;
    return previous();
}

bool Parser::check(TokenType type) const {
    if (isAtEnd()) return false;
    return peek().type == type;
}

bool Parser::match(TokenType type) {
    if (check(type)) {
        advance();
        return true;
    }
    return false;
}

bool Parser::match(const std::vector<TokenType>& types) {
    for (TokenType type : types) {
        if (check(type)) {
            advance();
            return true;
        }
    }
    return false;
}

const Token& Parser::consume(TokenType type, const std::string& message) {
    if (check(type)) return advance();

    // Q7: a atribuição usada como valor, que outras linguagens têm
    if (check(TokenType::COLON) && type == TokenType::RPAREN && current > 0 &&
        previous().type == TokenType::IDENTIFIER) {
        error("Argumentos pelo nome (" + previous().lexeme + ": valor) só existem na criação de struct "
              "(new Ponto(x: 1)); numa chamada, os argumentos vão em ordem", peek());
        throw ParseError(message, peek());
    }
    // Revisão bruta, item 31: printf("{d["a"]}") — a aspa do texto de dentro fecha o texto da
    // interpolação, e o que sobra não é um argumento. O texto anterior terminou com uma '{' aberta:
    // a dica é a aspa com escape
    if (type == TokenType::RPAREN && current > 0 && previous().type == TokenType::STRING_LITERAL) {
        const std::string& t = previous().lexeme;
        const std::size_t abre = t.rfind('{');
        if (abre != std::string::npos && t.find('}', abre) == std::string::npos &&
            !(abre > 0 && t[abre - 1] == '{')) {
            error(message + ": um texto dentro de {...} fecha o texto da interpolação — escreva as aspas "
                  "dele com a barra: printf(\"{d[\\\"a\\\"]}\")", peek());
            throw ParseError(message, peek());
        }
    }
    if (check(TokenType::OP_ASSIGN) &&
        (type == TokenType::RPAREN || type == TokenType::COMMA || type == TokenType::SEMICOLON)) {
        // (antes do ';': a atribuição encadeada, i32 b = a = 5; ou x = y = 0;)
        error("Uma atribuição não é uma expressão na Cinza (não tem valor): faça a atribuição numa "
              "instrução própria", peek());
        throw ParseError(message, peek());
    }

    // Q7: o ';' que falta no fim de uma linha é relatado logo depois do último token dela, não
    // no começo da linha seguinte (o token que veio no lugar continua na mensagem)
    if (type == TokenType::SEMICOLON && current > 0 && previous().end_line > 0 &&
        previous().end_line < peek().line) {
        Token onde = peek();
        onde.line   = previous().end_line;
        onde.column = previous().end_column;
        error(message, onde);
        throw ParseError(message, onde);
    }

    // uma palavra reservada para uma versão futura (big), onde se espera um nome
    if (type == TokenType::IDENTIFIER && check(TokenType::KW_RESERVADA)) {
        const std::string m = message + ": " + reservadaParaOFuturo(peek().lexeme) + ", e não pode ser usada "
                              "como nome; escolha outro";
        error(m, peek());
        throw ParseError(m, peek());
    }
    // Q7: uma palavra reservada (class, i32, list...) onde se espera um nome: um identificador já
    // teria passado pelo check acima, então uma palavra aqui só pode ser reservada. Só quando o
    // esperado é um nome (onde se espera um tipo, como no except, a mensagem de quem chamou basta)
    const std::string& lex = peek().lexeme;
    if (type == TokenType::IDENTIFIER && message.find("nome") != std::string::npos && !lex.empty() &&
        (std::isalpha(static_cast<unsigned char>(lex[0])) || lex[0] == '_') &&
        std::all_of(lex.begin(), lex.end(),
                    [](unsigned char c) { return std::isalnum(c) || c == '_'; })) {
        std::string m = message + ": '" + lex + "' é uma palavra reservada e não pode ser usada como "
                        "nome; escolha outro";
        error(m, peek());
        throw ParseError(m, peek());
    }
    error(message, peek());
    throw ParseError(message, peek());
}

void Parser::error(const std::string& message) {
    error(message, peek());
}

void Parser::error(const std::string& message, const Token& token) {
    has_errors = true;
    if (silencioso) {                  // parseEmbedded/cópia genérica: quem chamou relata
        if (primeiro_erro.empty()) { primeiro_erro = message; primeiro_erro_tok = token; }
        return;
    }
    if (aninhamento_excedido) return;  // já relatado uma vez; o resto é consequência
    // B6: vai para o motor único de diagnósticos (impresso por quem chamou)
    diagnostics().report("SyntaxError", message + " (token: '" + token.lexeme + "')",
                         token.loc());
}

void Parser::synchronize() {
    // A9: '}' fecha a chave em que o erro ocorreu: não consumir, para quem a
    // abriu fechá-la normalmente. No nível superior não há chave aberta, então
    // o '}' avulso é consumido (garante que o parser avança).
    if (check(TokenType::RBRACE) && brace_depth > 0) return;
    // Q7: um bloco aberto no meio do que se pula é pulado inteiro — senão o '}' dele fecharia a
    // função, e o '}' dela viraria um segundo erro, falso
    if (check(TokenType::LBRACE)) { pulaBloco(); return; }
    advance();

    while (!isAtEnd()) {
        if (previous().type == TokenType::SEMICOLON) return;

        switch (peek().type) {
            case TokenType::LBRACE:
                pulaBloco();
                return;
            case TokenType::RBRACE:
                if (brace_depth > 0) return;
                advance();
                break;
            case TokenType::KW_FN:
            case TokenType::KW_CLASS:
            case TokenType::KW_IF:
            case TokenType::KW_WHILE:
            case TokenType::KW_FOR:
            case TokenType::KW_RETURN:
            case TokenType::TYPE_I32:
            case TokenType::TYPE_I64:
            case TokenType::TYPE_F32:
            case TokenType::TYPE_F64:
            case TokenType::TYPE_STRING:
            case TokenType::TYPE_BOOL:
            case TokenType::TYPE_LIST:
            case TokenType::TYPE_DICT:
            case TokenType::TYPE_PAIR:
            case TokenType::TYPE_VAR:
                return;
            default:
                advance();
        }
    }
}


void Parser::pulaBloco() {
    if (!check(TokenType::LBRACE)) return;
    int nivel = 0;
    do {
        if (check(TokenType::LBRACE)) ++nivel;
        else if (check(TokenType::RBRACE)) --nivel;
        advance();
    } while (nivel > 0 && !isAtEnd());
}

void Parser::pulaParenteses() {
    if (!check(TokenType::LPAREN)) return;
    int nivel = 0;
    do {
        if (check(TokenType::LPAREN)) ++nivel;
        else if (check(TokenType::RPAREN)) --nivel;
        advance();
    } while (nivel > 0 && !isAtEnd());
}

// Q7: uma construção que a Cinza escreve de outro jeito (elif, switch, do/while, o for do C):
// relata uma vez, pula o resto dela e segue com uma instrução vazia (com o erro de sintaxe
// registrado, o programa não passa desta fase)
StmtPtr Parser::construcaoDeFora(const std::string& msg, const Token& onde) {
    error(msg, onde);
    return std::make_unique<BlockStmt>(onde, std::vector<StmtPtr>{});
}

// ============================================================================
// TYPE PARSING
// ============================================================================

// C5: guarda no Type o token onde ele foi escrito. Q1b: T? é o tipo que admite null
TypePtr Parser::parseType() {
    Token start = peek();
    TypePtr type = parseTypeInner();
    type->token = start;
    if (match(TokenType::QUESTION)) {
        if (check(TokenType::QUESTION)) {
            error("'" + type->toString() + "?" "?' não existe: um opcional já admite null, e não há "
                  "opcional de opcional", peek());
            throw ParseError("opcional de opcional", peek());
        }
        auto opcional = std::make_unique<Type>(Type::Kind::OPTIONAL);
        opcional->token = start;
        opcional->type_params.push_back(std::move(type));
        return opcional;
    }
    return type;
}

// r: retorna um objeto do tipo 'Type<T>'
TypePtr Parser::parseTypeInner() {
    Token type_token = peek();
    Type::Kind kind;

    // const dentro de parâmetros de tipo é proibido: list<const i64>, dict<const str, V>
    if (check(TokenType::KW_CONST)) {
        error("'const' não pode ser usado dentro de parâmetros de tipo como "
              "list<const T>, dict<const K, V>. "
              "Use 'const list<T>' para declarar uma coleção imutável.", peek());
        advance();   // Q7: segue com o tipo de dentro, sem um segundo erro em cascata
    }
    
    if (match(TokenType::TYPE_I32)) {
        kind = Type::Kind::I32;
    } else if (match(TokenType::TYPE_I64)) {
        kind = Type::Kind::I64;
    } else if (match(TokenType::TYPE_F32)) {
        kind = Type::Kind::F32;
    } else if (match(TokenType::TYPE_F64)) {
        kind = Type::Kind::F64;
    } else if (match(TokenType::TYPE_STRING)) {
        kind = Type::Kind::STRING;
    } else if (match(TokenType::TYPE_BOOL)) {
        kind = Type::Kind::BOOL;
    } else if (match(TokenType::TYPE_VOID)) {   // POSSIVEL BUG
        kind = Type::Kind::VOID;
    } else if (match(TokenType::TYPE_VAR)) {
        kind = Type::Kind::VAR;
    } else if (match(TokenType::TYPE_LIST)) {
        auto list_type = std::make_unique<Type>(Type::Kind::LIST);
        
        // Parse tipo genérico: list<T> — A9: '<T>' é obrigatório
        consume(TokenType::OP_LESS,
                "Esperado '<' após 'list': informe o tipo dos elementos, ex.: list<i64>");
        {
            list_type->type_params.push_back(parseType());
            consume(TokenType::OP_GREATER, "Esperado '>' após tipo do list");
        }
        return list_type;

    } else if (match(TokenType::TYPE_DICT)) {
        auto dict_type = std::make_unique<Type>(Type::Kind::DICT);
        
        // Parse tipo genérico: dict<K, V> — A9: '<K, V>' é obrigatório
        consume(TokenType::OP_LESS,
                "Esperado '<' após 'dict': informe chave e valor, ex.: dict<string, i64>");
        {
            dict_type->type_params.push_back(parseType());
            consume(TokenType::COMMA, "Esperado ',' entre tipos do dict");
            dict_type->type_params.push_back(parseType());
            consume(TokenType::OP_GREATER, "Esperado '>' após tipos do dict");
        }
        return dict_type;

    } else if (match(TokenType::TYPE_PAIR)) {
        // Tipo genérico: pair<K, V>
        auto pair_type = std::make_unique<Type>(Type::Kind::PAIR);
        
        // A9: '<A, B>' é obrigatório
        consume(TokenType::OP_LESS,
                "Esperado '<' após 'pair': informe os dois tipos, ex.: pair<string, i64>");
        {
            pair_type->type_params.push_back(parseType());
            consume(TokenType::COMMA, "Esperado ',' entre tipos do pair");
            pair_type->type_params.push_back(parseType());
            consume(TokenType::OP_GREATER, "Esperado '>' após tipos do pair");
        }
        return pair_type;

    } else if (checkQualified() || check(TokenType::IDENTIFIER)) {
        // Tipo customizado: nome de uma classe definida pelo usuário
        //   Ex: Pilha p;  →  type = CUSTOM("Pilha")
        // C5: tipo de um módulo importado: tx.Pessoa p;
        auto custom = std::make_unique<Type>(Type::Kind::CUSTOM,
                                             checkQualified() ? parseQualifiedName()
                                                              : advance().lexeme);
        // N5: struct genérico, Par[i32, string] (num tipo, '[' não tem outro significado)
        if (match(TokenType::LBRACKET)) {
            if (check(TokenType::RBRACKET)) {
                error("Esperado ao menos um tipo entre os colchetes, ex.: " + custom->name +
                      "[i32]", peek());
                throw ParseError("tipo genérico sem tipos", peek());
            }
            do { custom->type_params.push_back(parseType()); } while (match(TokenType::COMMA));
            consume(TokenType::RBRACKET, "Esperado ']' após os tipos de '" + custom->name + "'");
        }
        return custom;
    } else {
        if (type_token.type == TokenType::KW_RESERVADA) {
            error(reservadaParaOFuturo(type_token.lexeme) + ": o tipo ainda não existe (por enquanto, use i64)",
                  type_token);
            throw ParseError("Tipo inválido", type_token);
        }
        error("Esperado tipo válido");
        throw ParseError("Tipo inválido", type_token);
    }
    
    return std::make_unique<Type>(kind);
}

// ============================================================================
// EXPRESSION PARSING
// Precedência crescente:
    // assignment       : =
    // logical_or       : ||
    // logical_and      : &&
    // equality         : == !=
    // comparison       : < <= > >=
    // term             : + -
    // factor           : * / %
    // unary            : ! -
    // primary          : literals, identifiers, calls, member access
// ============================================================================

ExprPtr Parser::parseEmbedded(const std::string& codigo, const Token& origem, int coluna,
                              const std::set<std::string>& apelidos,
                              const std::function<void(std::vector<Token>&)>& troca) {
    Lexer lexer(codigo, origem.file_id);
    std::vector<Token> toks = lexer.tokenize();
    for (Token& t : toks) {   // o texto do printf fica numa linha só
        t.line   = origem.line;
        t.column = origem.column + coluna + t.column - 1;
    }
    for (const Token& t : toks)
        if (t.type == TokenType::UNKNOWN)
            throw ParseError("Caractere inválido '" + t.lexeme + "'", t);
    if (troca) troca(toks);
    Parser p(std::move(toks));
    p.silencioso = true;
    p.module_aliases = apelidos;
    ExprPtr e = p.parseExpression();
    if (!p.isAtEnd())
        throw ParseError("Esperado o fim da expressão (sobrou '" + p.peek().lexeme + "')", p.peek());
    return e;
}

// Limite de aninhamento (ver Parser::profundidade). Programas reais ficam muito
// abaixo; sem limite, 400 mil parênteses derrubavam o processo sem mensagem.
constexpr int MAX_ANINHAMENTO = 2000;

// Níveis acrescentados por uma função do parser; descontados ao sair (também
// quando um ParseError atravessa). O excesso é relatado como os demais erros
// de sintaxe (error) antes de lançar — senão sumia em silêncio.
struct Niveis {
    Parser& p;
    int     n = 0;
    explicit Niveis(Parser& parser) : p(parser) {}
    ~Niveis() noexcept { p.profundidade -= n; }
    Niveis(const Niveis&)            = delete;
    Niveis& operator=(const Niveis&) = delete;
    void mais(const Token& onde) {
        ++n;
        if (++p.profundidade <= MAX_ANINHAMENTO) return;
        const std::string msg = "Código aninhado demais: mais de " + std::to_string(MAX_ANINHAMENTO) +
                                " níveis (parênteses, operadores encadeados ou blocos uns dentro dos "
                                "outros). Divida em partes menores, com variáveis ou funções";
        p.error(msg, onde);
        p.aninhamento_excedido = true;   // daqui em diante a análise só termina
        throw ParseError(msg, onde);
    }
};

// começa o encadeamento de expressões
ExprPtr Parser::parseExpression() {
    Niveis nv{*this};
    nv.mais(peek());
    return parseElseExpr();
}

// Q1b: valor else alternativa — a precedência mais baixa; a else b else c é a else (b else c).
// O ternário, (condição) ? a else b, fica no mesmo nível: o ramo falso é outra expressão desse
// nível (associa à direita), o verdadeiro é um `ou` (um else de opcional ali vai entre parênteses)
ExprPtr Parser::parseElseExpr() {
    const std::size_t inicio = current;
    ExprPtr expr = parseLogicalOrExpr();
    if (check(TokenType::QUESTION)) return parseTernario(std::move(expr), inicio);
    if (!match(TokenType::KW_ELSE)) return expr;
    Token else_tok = previous();
    Niveis nv{*this};
    nv.mais(else_tok);
    if (check(TokenType::LBRACE))   // valor else { ...; yield v; }
        return std::make_unique<ElseExpr>(else_tok, std::move(expr), parseBlockStatement());
    ExprPtr alternativa = parseElseExpr();
    return std::make_unique<ElseExpr>(else_tok, std::move(expr), std::move(alternativa));
}

// (condição) ? se_verdade else se_falso. `inicio` é o primeiro token da condição: ela precisa ser
// um grupo entre parênteses, inteiro (o '(' do início fecha logo antes do '?')
ExprPtr Parser::parseTernario(ExprPtr condicao, std::size_t inicio) {
    const Token interrogacao = advance();
    auto falha = [&](const std::string& msg, const Token& onde) {
        error(msg, onde);
        throw ParseError(msg, onde);
    };
    bool grupo = tokens[inicio].type == TokenType::LPAREN;
    if (grupo) {
        int prof = 0;
        for (std::size_t i = inicio; i + 1 < current; ++i) {   // até o token antes do '?'
            if (tokens[i].type == TokenType::LPAREN) ++prof;
            else if (tokens[i].type == TokenType::RPAREN && --prof == 0 && i + 2 < current) grupo = false;
        }
    }
    if (!grupo)
        falha("A condição do ternário vai entre parênteses: (condição) ? valor else outro", interrogacao);
    Niveis nv{*this};
    nv.mais(interrogacao);
    ExprPtr se_verdade = parseLogicalOrExpr();
    if (check(TokenType::COLON))
        falha("O ternário da Cinza separa os dois valores com else, não com ':': (condição) ? valor else "
              "outro", peek());
    if (check(TokenType::QUESTION))
        falha("Um ternário no lugar do valor verdadeiro vai entre parênteses: (a) ? ((b) ? x else y) else z",
              peek());
    if (!check(TokenType::KW_ELSE))
        falha("Esperado 'else' depois do valor verdadeiro do ternário: (condição) ? valor else outro", peek());
    advance();
    // `else {` abre sempre um bloco (o do opcional); no ternário não há bloco, e um par ou dict
    // literal depois do else vai entre parênteses, para a leitura não depender do que veio antes
    if (check(TokenType::LBRACE)) {
        const Token chave = peek();
        error("Depois do else do ternário, um par ou dict literal vai entre parênteses: (condição) ? a else "
              "({1, 2}); 'else {' abre um bloco", chave);
        pulaBloco();   // a análise segue depois do literal, sem um segundo erro dentro dele
        return std::make_unique<TernaryExpr>(interrogacao, std::move(condicao), std::move(se_verdade),
                                             std::make_unique<NullExpr>(chave));
    }
    ExprPtr se_falso = parseElseExpr();
    return std::make_unique<TernaryExpr>(interrogacao, std::move(condicao), std::move(se_verdade),
                                         std::move(se_falso));
}

// r: a || b
ExprPtr Parser::parseLogicalOrExpr() {
    Niveis nv{*this};   // um nível por operador da cadeia
    ExprPtr expr = parseLogicalAndExpr();
    
    while (match(TokenType::OP_OR)) {
        Token op_token = previous();
        nv.mais(op_token);
        ExprPtr right = parseLogicalAndExpr();
        expr = std::make_unique<BinaryExpr>(op_token, std::move(expr), 
                                           TokenType::OP_OR, std::move(right));
    }
    
    return expr;
}

// r: a && b
ExprPtr Parser::parseLogicalAndExpr() {
    Niveis nv{*this};   // um nível por operador da cadeia
    ExprPtr expr = parseEqualityExpr();
    
    while (match(TokenType::OP_AND)) {
        Token op_token = previous();
        nv.mais(op_token);
        ExprPtr right = parseEqualityExpr();
        expr = std::make_unique<BinaryExpr>(op_token, std::move(expr), 
                                           TokenType::OP_AND, std::move(right));
    }
    
    return expr;
}

// r: (a == b) , (a != b)
ExprPtr Parser::parseEqualityExpr() {
    Niveis nv{*this};   // um nível por operador da cadeia
    ExprPtr expr = parseComparisonExpr();
    
    while (match({TokenType::OP_EQUAL, TokenType::OP_NOT_EQUAL})) {
        Token op_token = previous();
        nv.mais(op_token);
        ExprPtr right = parseComparisonExpr();
        expr = std::make_unique<BinaryExpr>(op_token, std::move(expr), 
                                           op_token.type, std::move(right));
    }
    
    return expr;
}

// r: (a < b) , (a <= b) , (a > b) , (a>= b)
ExprPtr Parser::parseComparisonExpr() {
    Niveis nv{*this};   // um nível por operador da cadeia
    ExprPtr expr = parseTermExpr();
    
    while (match({TokenType::OP_LESS, TokenType::OP_LESS_EQUAL, 
                  TokenType::OP_GREATER, TokenType::OP_GREATER_EQUAL})) {
        Token op_token = previous();
        nv.mais(op_token);
        ExprPtr right = parseTermExpr();
        expr = std::make_unique<BinaryExpr>(op_token, std::move(expr), 
                                           op_token.type, std::move(right));
    }
    
    return expr;
}

// r: (a + b) , (a - b)
ExprPtr Parser::parseTermExpr() {
    Niveis nv{*this};   // um nível por operador da cadeia
    ExprPtr expr = parseFactorExpr();
    
    while (match({TokenType::OP_PLUS, TokenType::OP_MINUS})) {
        Token op_token = previous();
        nv.mais(op_token);
        ExprPtr right = parseFactorExpr();
        expr = std::make_unique<BinaryExpr>(op_token, std::move(expr), 
                                           op_token.type, std::move(right));
    }
    
    return expr;
}

// r: (a * b) , (a / b) , (a % b)
ExprPtr Parser::parseFactorExpr() {
    Niveis nv{*this};   // um nível por operador da cadeia
    ExprPtr expr = parseUnaryExpr();
    
    while (match({TokenType::OP_MULTIPLY, TokenType::OP_DIVIDE, TokenType::OP_MODULO})) {
        Token op_token = previous();
        nv.mais(op_token);
        ExprPtr right = parseUnaryExpr();
        expr = std::make_unique<BinaryExpr>(op_token, std::move(expr), 
                                           op_token.type, std::move(right));
    }
    
    return expr;
}

// r: -1, -a, -somar(), !value, !a, !f()
ExprPtr Parser::parseUnaryExpr() {
    // A5: '-' seguido de literal inteiro vira um literal negativo antes da
    // checagem de faixa, para que -9223372036854775808 (INT64_MIN) seja válido
    if (check(TokenType::OP_MINUS) && peekNext().type == TokenType::INTEGER_LITERAL) {
        advance();                       // '-'
        Token tok = advance();           // literal
        std::int64_t v = tok.int_needs_minus ? tok.value.int_value   // já é INT64_MIN
                                             : -tok.value.int_value;
        return parsePostfixExpr(std::make_unique<LiteralExpr>(tok, v));
    }

    if (match({TokenType::OP_NOT, TokenType::OP_MINUS})) {
        Token op_token = previous();
        Niveis nv{*this};
        nv.mais(op_token);
        ExprPtr operand = parseUnaryExpr();
        return std::make_unique<UnaryExpr>(op_token, op_token.type, std::move(operand));
    }
    
    return parsePostfixExpr(parsePrimaryExpr());
}

// Q7: um tipo embutido (i32, string, list...): depois de '<' nunca é uma comparação
static bool ehTipoEmbutido(TokenType t) {
    switch (t) {
        case TokenType::TYPE_I32: case TokenType::TYPE_I64: case TokenType::TYPE_F32: case TokenType::TYPE_F64:
        case TokenType::TYPE_STRING: case TokenType::TYPE_BOOL: case TokenType::TYPE_LIST:
        case TokenType::TYPE_DICT: case TokenType::TYPE_PAIR:
            return true;
        default:
            return false;
    }
}

// r: LiteralExpr(IdentifierExpr(2)), LiteralExpr(true), LiteralExpr(2.3), parseCallExpr()
ExprPtr Parser::parsePrimaryExpr() {
    // Literais booleanos
    if (match(TokenType::KW_TRUE)) {
        return std::make_unique<LiteralExpr>(previous(), true);
    }
    if (match(TokenType::KW_FALSE)) {
        return std::make_unique<LiteralExpr>(previous(), false);
    }
    if (match(TokenType::KW_NULL)) {   // Q1b
        return std::make_unique<NullExpr>(previous());
    }
    
    
    // cast<T>(valor): conversão explícita entre i32, i64, f32, f64 e string
    if (match(TokenType::KW_CAST)) {
        Token cast_tok = previous();
        consume(TokenType::OP_LESS, "Esperado '<' após 'cast': escreva cast<T>(valor), ex.: cast<f64>(n)");
        TypePtr alvo = parseType();
        consume(TokenType::OP_GREATER, "Esperado '>' após o tipo de 'cast'");
        consume(TokenType::LPAREN, "Esperado '(' após cast<T>: escreva cast<T>(valor)");
        ExprPtr valor = parseExpression();
        consume(TokenType::RPAREN, "Esperado ')' após o valor de 'cast'");
        return std::make_unique<CastExpr>(cast_tok, std::move(alvo), std::move(valor));
    }

    // Tipo usado como valor, para comparar com type(x):
    //   type(n) == i64    type(l) == list<i64>
    if (check(TokenType::TYPE_I32) || check(TokenType::TYPE_I64) || check(TokenType::TYPE_F32)|| check(TokenType::TYPE_F64) ||
        check(TokenType::TYPE_STRING) || check(TokenType::TYPE_BOOL) ||
        check(TokenType::TYPE_LIST) || check(TokenType::TYPE_DICT) ||
        check(TokenType::TYPE_PAIR)) {
        Token tok = peek();
        return std::make_unique<TypeLiteralExpr>(tok, parseType());
    }

    // Instanciação de objeto:  new Pessoa("Jose", 22, 3.4)
    if (match(TokenType::KW_NEW)) {
        return parseNewExpr();
    }

    // self: o objeto atual dentro de um método (A10/B5). É palavra reservada;
    // vira um IdentifierExpr "self", que o semântico e o compilador tratam à parte.
    if (match(TokenType::KW_SELF)) {
        return std::make_unique<IdentifierExpr>(previous(), "self");
    }
    
    // Literais numéricos
    if (match(TokenType::INTEGER_LITERAL)) {
        Token tok = previous();
        if (tok.int_needs_minus) {
            std::string msg = "Literal inteiro '" + tok.lexeme + "' fora do intervalo de i64 "
                              "(-9223372036854775808 a 9223372036854775807)";
            error(msg, tok);
            throw ParseError(msg, tok);
        }
        return std::make_unique<LiteralExpr>(tok, tok.value.int_value);
    }
    if (match({TokenType::F32_LITERAL, TokenType::F64_LITERAL})) {
        Token tok = previous();
        auto lit = std::make_unique<LiteralExpr>(tok, tok.value.double_value);
        lit->f32 = tok.type == TokenType::F32_LITERAL;
        return lit;
    }
    
    // Literais de string
    if (match(TokenType::STRING_LITERAL)) {
        Token tok = previous();
        return std::make_unique<LiteralExpr>(tok, tok.lexeme);
    }
    
    // Lista
    if (check(TokenType::LBRACKET)) {
        return parseListLiteral();
    }
    
    // '{' pode ser:
    //   - dict literal: {{...}}  -> primeiro token apos '{' e '{'
    //   - pair literal: {a, b}   -> dois valores separados por virgula
    //
    // '{}' vazio e PROIBIDO: para declarar sem valor, omita o inicializador.
    //   CORRETO: dict<str, i64> d;
    //   ERRADO:  dict<str, i64> d = {};
    if (check(TokenType::LBRACE)) {
        size_t saved_pos = current;
        advance(); // consome '{'

        if (check(TokenType::RBRACE)) {
            Token brace_token = previous();
            error("Inicializador vazio '{}' não é permitido. "
                  "Para declarar sem valor, omita o inicializador: 'dict<K,V> nome;'",
                  brace_token);
            advance();   // Q7: o '}' também, para a análise seguir sem erros em cascata
            throw ParseError("Inicializador vazio proibido", brace_token);
        }

        if (check(TokenType::LBRACE)) {
            // dict literal: comeca com '{{'
            current = saved_pos;
            return parseDictLiteral();
        }

        // pair literal: {expr, expr}
        current = saved_pos;
        return parsePairLiteral();
    }
    
    // Identificador ou chamada de função
    // v2.00 #10: TYPE_VAR removido daqui — 'var' não é uma expressão primária
    // C5: nome qualificado por um módulo importado: tx.soma(1) ou tx.PI
    if (checkQualified()) {
        Token name_token = peek();
        std::string name = parseQualifiedName();
        name_token.lexeme = name;
        if (checkGenericCall()) return parseGenericCall(name_token);   // u.f[i32](...)
        if (match(TokenType::LPAREN)) {
            std::vector<ExprPtr> arguments;
            if (!check(TokenType::RPAREN)) {
                do {
                    arguments.push_back(parseExpression());
                } while (match(TokenType::COMMA));
            }
            consume(TokenType::RPAREN, "Esperado ')' após argumentos");
            return std::make_unique<CallExpr>(name_token, name, std::move(arguments));
        }
        return std::make_unique<IdentifierExpr>(name_token, name);
    }

    if (match(TokenType::IDENTIFIER)) {   // C6: print é nativa, não palavra-chave
        Token name_token = previous();
        
        // Verifica se é chamada de função
        if (check(TokenType::LPAREN)) {
            return parseCallExpr();
        }
        if (checkGenericCall()) return parseGenericCall(name_token);   // f[i32](...)
        // Q7: f<i32>(...) (Rust, Java, C#, C++): um tipo embutido logo depois de '<' nunca é uma
        // comparação válida
        if (check(TokenType::OP_LESS) && current + 1 < tokens.size() && ehTipoEmbutido(tokens[current + 1].type)) {
            const Token onde = advance();   // '<': lê os tipos e segue, sem erro em cascata
            const std::string texto = textoEntreAngulos();
            if (check(TokenType::LPAREN)) {
                error("Os tipos de uma chamada genérica vão entre colchetes: " + name_token.lexeme + "[" + texto +
                      "](...)", onde);
                return parseCallExpr();
            }
            // Caixa<i32> c = ...: a declaração de uma variável de um struct ou classe genérica
            error("Os tipos de um struct ou de uma classe genérica vão entre colchetes: " + name_token.lexeme +
                  "[" + texto + "]", onde);
            while (!check(TokenType::SEMICOLON) && !check(TokenType::RBRACE) && !isAtEnd()) advance();
            return std::make_unique<IdentifierExpr>(name_token, name_token.lexeme);
        }
        
        return std::make_unique<IdentifierExpr>(name_token, name_token.lexeme);
    }

    // v2.00 #10: captura explícita de 'var' em contexto de expressão
    if (check(TokenType::TYPE_VAR)) {
        error("'var' não pode ser usado como expressão. "
              "'var' é apenas um marcador de inferência em declarações.", peek());
        throw ParseError("'var' inválido em expressão", peek());
    }
    
    // Expressão entre parênteses
    if (match(TokenType::LPAREN)) {
        ExprPtr expr = parseExpression();
        consume(TokenType::RPAREN, "Esperado ')' após expressão");
        return expr;
    }
    
    // Q7: fn(...) { ... } como valor (a função anônima, a lambda): relata uma vez e pula ela toda
    if (check(TokenType::KW_FN)) {
        const Token onde = peek();
        error("A Cinza não tem funções anônimas (lambdas) nem funções como valor: declare a função no "
              "nível de cima e chame-a pelo nome. Para passar um comportamento adiante, use um objeto "
              "de uma classe que cumpre uma interface", onde);
        advance();
        pulaParenteses();
        while (!check(TokenType::LBRACE) && !check(TokenType::SEMICOLON) && !isAtEnd()) advance();
        pulaBloco();
        throw ParseError("função anônima", onde);
    }

    // Q7: o que outras linguagens têm e a Cinza não: ++ e -- (x += 1) e ** (Math.pow)
    auto colados = [](const Token& a, const Token& b) {
        return a.end_line == b.line && a.end_column == b.column;
    };
    const Token& aqui = peek();
    const bool tem_anterior = current > 0;
    const bool tem_dois = current > 1;
    if ((aqui.type == TokenType::OP_PLUS &&
         ((tem_anterior && previous().type == TokenType::OP_PLUS && colados(previous(), aqui)) ||
          (current + 1 < tokens.size() && tokens[current + 1].type == TokenType::OP_PLUS &&
           colados(aqui, tokens[current + 1])))) ||
        (tem_dois && previous().type == TokenType::OP_MINUS && tokens[current - 2].type == TokenType::OP_MINUS &&
         colados(tokens[current - 2], previous()))) {
        error("A Cinza não tem '++' nem '--': escreva x += 1 (ou x -= 1)", aqui);
        throw ParseError("++ ou --", aqui);
    }
    if (aqui.type == TokenType::OP_MULTIPLY && tem_anterior && previous().type == TokenType::OP_MULTIPLY &&
        colados(previous(), aqui)) {
        error("A Cinza não tem o operador de potência ('**'): use Math.pow(base, expoente), em ponto "
              "flutuante (Math.pow(2.ff, 10.ff))", aqui);
        throw ParseError("**", aqui);
    }
    // Q7 (apêndice E): um else que não segue o '}' de um if
    if (aqui.type == TokenType::KW_ELSE) {
        error("'else' sem 'if': ele vem logo depois do '}' de um if (confira se sobrou um '}' ou um ';' "
              "antes dele)", aqui);
        throw ParseError("else sem if", aqui);
    }
    if (aqui.type == TokenType::KW_RESERVADA) {
        error(reservadaParaOFuturo(aqui.lexeme) + ": ela ainda não tem uso (como tipo, por enquanto, use i64)",
              aqui);
        throw ParseError("palavra reservada", aqui);
    }
    error("Esperado expressão");
    throw ParseError("Expressão inválida", peek());
}

// r: CallExpr(token, fname, [arguments])   ->   chamada de função
ExprPtr Parser::parseCallExpr() {
    Token name_token = previous();
    std::string func_name = name_token.lexeme;
    
    consume(TokenType::LPAREN, "Esperado '(' após nome da função");
    
    std::vector<ExprPtr> arguments;
    
    if (!check(TokenType::RPAREN)) {
        do {
            arguments.push_back(parseExpression());
        } while (match(TokenType::COMMA));
    }
    
    consume(TokenType::RPAREN, "Esperado ')' após argumentos");
    
    return std::make_unique<CallExpr>(name_token, func_name, std::move(arguments));
}


// N1: o '[' atual fecha num ']' seguido de '('? Então é uma chamada genérica,
// f[i32](...): funções não são valores, então o resultado de um índice nunca pode
// ser chamado e `x[...](` não tem outro significado. O ';' e as chaves encerram a
// procura (não aparecem entre os tipos).
bool Parser::checkGenericCall() const {
    if (!check(TokenType::LBRACKET)) return false;
    int nivel = 0;
    for (size_t i = current; i < tokens.size(); ++i) {
        switch (tokens[i].type) {
            case TokenType::LBRACKET: ++nivel; break;
            case TokenType::RBRACKET:
                if (--nivel == 0)
                    return i + 1 < tokens.size() && tokens[i + 1].type == TokenType::LPAREN;
                break;
            case TokenType::SEMICOLON: case TokenType::LBRACE: case TokenType::RBRACE:
            case TokenType::END_OF_FILE:
                return false;
            default: break;
        }
    }
    return false;
}

// N1: f[tipo, tipo](argumentos), com o '[' como token atual
ExprPtr Parser::parseGenericCall(const Token& name_token) {
    Token abre = advance();   // '['
    if (check(TokenType::RBRACKET)) {
        error("Esperado ao menos um tipo entre os colchetes da chamada genérica, ex.: " +
              name_token.lexeme + "[i32](...)", peek());
        throw ParseError("chamada genérica sem tipos", peek());
    }
    // O conteúdo precisa ser uma lista de tipos. Se não for (l[0](2)), é um índice
    // chamado como função: um erro só, com a explicação, em vez do "esperado tipo".
    const size_t inicio = current;
    const bool silencioso_antes = silencioso, erros_antes = has_errors;
    silencioso = true;
    std::vector<TypePtr> tipos;
    bool sao_tipos = true;
    try {
        do { tipos.push_back(parseType()); } while (match(TokenType::COMMA));
        sao_tipos = check(TokenType::RBRACKET);
    } catch (const ParseError&) {
        sao_tipos = false;
    }
    silencioso = silencioso_antes;
    has_errors = erros_antes;
    if (!sao_tipos) {
        current = inicio;
        error("O resultado de um índice não pode ser chamado: funções não são valores. "
              "Entre colchetes, antes de '(', só podem vir tipos (chamada genérica, ex.: " +
              name_token.lexeme + "[i32](...))", abre);
        throw ParseError("índice chamado como função", abre);
    }
    advance();   // ']'
    consume(TokenType::LPAREN, "Esperado '(' após os tipos da chamada genérica");
    std::vector<ExprPtr> arguments;
    if (!check(TokenType::RPAREN)) {
        do {
            arguments.push_back(parseExpression());
        } while (match(TokenType::COMMA));
    }
    consume(TokenType::RPAREN, "Esperado ')' após argumentos");
    auto call = std::make_unique<CallExpr>(name_token, name_token.lexeme, std::move(arguments));
    call->type_args = std::move(tipos);
    return call;
}

// Q7: o texto entre '<' e '>' (a '<' já consumida), como o leitor o escreveria: "string, i32"
std::string Parser::textoEntreAngulos() {
    std::string texto;
    int nivel = 1;
    while (!isAtEnd() && !check(TokenType::LPAREN) && !check(TokenType::LBRACE) &&
           !check(TokenType::SEMICOLON)) {
        if (check(TokenType::OP_LESS)) ++nivel;
        if (check(TokenType::OP_GREATER) && --nivel == 0) { advance(); break; }
        texto += peek().lexeme == "," ? std::string(", ") : peek().lexeme;
        advance();
    }
    return texto;
}

std::vector<Token> Parser::anguloNaDeclaracao(const std::string& palavra, const std::string& nome,
                                              const std::string& corpo) {
    const Token onde = advance();   // '<'
    std::vector<Token> nomes;
    for (size_t i = current; i < tokens.size() && tokens[i].type != TokenType::OP_GREATER &&
                             tokens[i].type != TokenType::LBRACE && tokens[i].type != TokenType::LPAREN; ++i)
        if (tokens[i].type == TokenType::IDENTIFIER) nomes.push_back(tokens[i]);
    const std::string texto = textoEntreAngulos();
    error("Os parâmetros de tipo vão entre colchetes, não entre '<' e '>': " + palavra + " " + nome + "[" +
          (texto.empty() ? std::string("T") : texto) + "] " + corpo, onde);
    return nomes;
}

// N1: fn f[T, U] — só nomes, pelo menos um
std::vector<Token> Parser::parseTypeParams(bool em_struct) {
    advance();   // '['
    std::vector<Token> params;
    if (check(TokenType::RBRACKET)) {
        error(std::string("Esperado ao menos um parâmetro de tipo entre os colchetes, ex.: ") +
              (em_struct ? "struct Nome[T] { T valor; }" : "fn nome[T](T x)"), peek());
        throw ParseError("lista de parâmetros de tipo vazia", peek());
    }
    do {
        params.push_back(consume(TokenType::IDENTIFIER,
            "Esperado o nome de um parâmetro de tipo (um identificador, ex.: T): entre os "
            "colchetes da declaração só vêm nomes; os tipos concretos vêm na chamada"));
        // Q7: T: Comparable (Rust, Swift), T extends X (Java, TypeScript)
        if (check(TokenType::COLON) || (check(TokenType::IDENTIFIER) && peek().lexeme == "extends")) {
            error("A Cinza não tem restrições nos parâmetros de tipo ('" + params.back().lexeme +
                  (check(TokenType::COLON) ? std::string(": ") : std::string(" extends ")) + "...'): o corpo é "
                  "conferido em cada uso, com o tipo concreto. Escreva só o nome: [" + params.back().lexeme + "]",
                  peek());
            while (!check(TokenType::COMMA) && !check(TokenType::RBRACKET) && !isAtEnd()) advance();
        }
    } while (match(TokenType::COMMA));
    consume(TokenType::RBRACKET, "Esperado ']' após os parâmetros de tipo");
    return params;
}

// N1: enum e error não são genéricos (desde o Q1a, as funções do nível superior, os structs, as
// classes e as interfaces são). Relata e pula a lista, para a análise seguir sem erros em cascata.
void Parser::recusaParametrosTipo(const std::string& oque) {
    if (!check(TokenType::LBRACKET)) return;
    error(oque + " não aceita parâmetros de tipo: só funções do nível superior, structs, classes e "
          "interfaces podem ser genéricos (fn nome[T](...), struct Nome[T] { ... }, class Nome[T] "
          "{ ... })", peek());
    int nivel = 0;
    do {
        if (check(TokenType::LBRACKET)) ++nivel;
        else if (check(TokenType::RBRACKET)) --nivel;
        advance();
    } while (nivel > 0 && !isAtEnd());
}

// r: NewExpr(class: Pessoa, args: ["Jose", 22, 3.4])
//    Sintaxe:  new NomeClasse(arg1, arg2, ...)
//    Só válido no contexto de classes — verificado pelo semântico
ExprPtr Parser::parseNewExpr() {
    Token new_token = previous(); // já consumiu 'new'

    // C5: new apelido.Classe(...)
    std::string class_name;
    if (checkQualified()) {
        class_name = parseQualifiedName();
    } else {
        class_name = consume(TokenType::IDENTIFIER, "Esperado nome da classe após 'new'").lexeme;
    }

    // N5: new Par[i32, string](...) — os tipos de um struct genérico
    std::vector<TypePtr> type_args;
    if (match(TokenType::LBRACKET)) {
        if (check(TokenType::RBRACKET)) {
            error("Esperado ao menos um tipo entre os colchetes, ex.: new " + class_name +
                  "[i32](...)", peek());
            throw ParseError("new genérico sem tipos", peek());
        }
        do { type_args.push_back(parseType()); } while (match(TokenType::COMMA));
        consume(TokenType::RBRACKET, "Esperado ']' após os tipos de '" + class_name + "'");
    } else if (check(TokenType::OP_LESS)) {   // Q7: new Caixa<i32>(...) (Java, C#, C++)
        const Token onde = advance();
        const std::string texto = textoEntreAngulos();
        error("Os tipos de um struct ou de uma classe genérica vão entre colchetes: new " + class_name + "[" +
              (texto.empty() ? std::string("T") : texto) + "](...)" +
              (texto.empty() ? std::string(" (sem o '<>' do Java: os tipos são sempre escritos)") : std::string()),
              onde);
    }

    consume(TokenType::LPAREN, "Esperado '(' após nome da classe em 'new'");

    // N5: um argumento pode vir com o nome do campo (new Ponto(y: 4)); a mistura e o
    // uso fora de struct são conferidos no semântico
    std::vector<ExprPtr>     arguments;
    std::vector<std::string> nomes;
    std::vector<Token>       nome_tokens;
    bool algum_nome = false;
    if (!check(TokenType::RPAREN)) {
        do {
            if (check(TokenType::IDENTIFIER) && peekNext().type == TokenType::COLON) {
                nome_tokens.push_back(advance());
                nomes.push_back(nome_tokens.back().lexeme);
                advance();   // ':'
                algum_nome = true;
            } else {
                nome_tokens.push_back(peek());
                nomes.emplace_back();
            }
            arguments.push_back(parseExpression());
        } while (match(TokenType::COMMA));
    }

    consume(TokenType::RPAREN, "Esperado ')' após argumentos do construtor");

    auto novo = std::make_unique<NewExpr>(new_token, class_name, std::move(arguments));
    novo->type_args = std::move(type_args);
    if (algum_nome) {
        novo->arg_names       = std::move(nomes);
        novo->arg_name_tokens = std::move(nome_tokens);
    }
    return novo;
}

// Encadeia acesso a membros (.key, .value), índices ([0], ["chave"]) e métodos (.add(...))
//Verifica e classifica a expressão como chamada de método, acesso a membro ou acesso por índice
ExprPtr Parser::parsePostfixExpr(ExprPtr expr) {    
    while (true) {
        if (match(TokenType::DOT)) {
            // Acesso a membro ou chamada de método
            Token dot_token = previous();           
            Token member_token = consume(TokenType::IDENTIFIER, 
                                        "Esperado nome do membro/método após '.'");
            
            if (check(TokenType::LPAREN)) {
                // É chamada de método: objeto.metodo(args)
                advance(); // consome '('
                
                std::vector<ExprPtr> arguments;
                if (!check(TokenType::RPAREN)) {
                    do {
                        arguments.push_back(parseExpression());
                    } while (match(TokenType::COMMA));
                }
                consume(TokenType::RPAREN, "Esperado ')' após argumentos do método");
                
                expr = std::make_unique<MethodCallExpr>(dot_token, std::move(expr),
                                                        member_token.lexeme,
                                                        std::move(arguments));
            } else {
                // É acesso a membro: objeto.membro
                expr = std::make_unique<MemberAccessExpr>(dot_token, std::move(expr), 
                                                          member_token.lexeme);
            }
        } else if (match(TokenType::LBRACKET)) {
            // Acesso por índice ou chave: lista[0] ou dict["chave"]; com ':' é
            // fatia de string: s[ini:fim:passo], cada parte opcional
            Token bracket_token = previous();
            // N5: depois de um nome, o conteúdo pode ser uma lista de tipos: struct genérico
            // escrito como valor (type(x) == Par[i32, string]). Com mais de um tipo, ou um
            // que não começa por nome (i32, list<T>), só pode ser tipo; com um nome só
            // (Caixa[Ponto], l[i]), o semântico decide pelo que o nome é
            TypePtr como_tipo;
            if (expr->node_kind == NodeKind::Identifier) {
                const size_t inicio = current;
                const bool silencioso_antes = silencioso, erros_antes = has_errors;
                const std::string erro_antes = primeiro_erro;
                const Token erro_tok_antes = primeiro_erro_tok;
                silencioso = true;
                std::vector<TypePtr> tipos;
                bool sao_tipos = true;
                try {
                    do { tipos.push_back(parseType()); } while (match(TokenType::COMMA));
                    sao_tipos = check(TokenType::RBRACKET);
                } catch (const ParseError&) {
                    sao_tipos = false;
                }
                silencioso        = silencioso_antes;
                has_errors        = erros_antes;
                primeiro_erro     = erro_antes;
                primeiro_erro_tok = erro_tok_antes;
                if (sao_tipos) {
                    auto* id = static_cast<IdentifierExpr*>(expr.get());
                    auto t = std::make_unique<Type>(Type::Kind::CUSTOM, id->name);
                    t->token       = id->token;
                    t->type_params = std::move(tipos);
                    if (t->type_params.size() > 1 || tokens[inicio].type != TokenType::IDENTIFIER) {
                        advance();   // ']'
                        expr = std::make_unique<TypeLiteralExpr>(id->token, std::move(t));
                        continue;
                    }
                    como_tipo = std::move(t);
                }
                current = inicio;
            }
            ExprPtr index;
            if (!check(TokenType::COLON)) index = parseExpression();
            if (match(TokenType::COLON)) {
                ExprPtr fim, passo;
                if (!check(TokenType::COLON) && !check(TokenType::RBRACKET)) fim = parseExpression();
                if (match(TokenType::COLON) && !check(TokenType::RBRACKET)) passo = parseExpression();
                consume(TokenType::RBRACKET, "Esperado ']' após a fatia");
                expr = std::make_unique<SliceExpr>(bracket_token, std::move(expr), std::move(index),
                                                   std::move(fim), std::move(passo));
                continue;
            }
            consume(TokenType::RBRACKET, "Esperado ']' após índice/chave");

            Token nome_tok = expr->token;
            auto acesso = std::make_unique<IndexAccessExpr>(bracket_token, std::move(expr),
                                                            std::move(index));
            if (como_tipo)
                acesso->como_tipo = std::make_unique<TypeLiteralExpr>(nome_tok, std::move(como_tipo));
            expr = std::move(acesso);
        } else {
            break;
        }
    }
    
    return expr;
}

// r: ListLiteralExpr([elements])
ExprPtr Parser::parseListLiteral() {
    Token bracket_token = advance(); // consome '['

    // '[]' vazio é PROIBIDO: para declarar sem valor, omita o inicializador.
    //   CORRETO: list<str> names;
    //   ERRADO:  list<str> names = [];
    if (check(TokenType::RBRACKET)) {
        error("Inicializador vazio '[]' não é permitido. "
              "Para declarar sem valor, omita o inicializador: 'list<T> nome;'",
              bracket_token);
        advance();   // Q7: o ']' também, para a análise seguir sem erros em cascata
        throw ParseError("Inicializador vazio proibido", bracket_token);
    }

    std::vector<ExprPtr> elements;
    do {
        elements.push_back(parseExpression());
    } while (match(TokenType::COMMA));

    consume(TokenType::RBRACKET, "Esperado ']' apos elementos da lista");

    return std::make_unique<ListLiteralExpr>(bracket_token, std::move(elements));
}

// r: PairLiteralExpr {expr, expr}   →   usado em: casas.add({"casa22", 34});
ExprPtr Parser::parsePairLiteral() {
    Token brace_token = advance(); // consome '{'
    
    ExprPtr first = parseExpression();
    // Q7: {"a": 1}, o dict do Python e do JSON: a forma da Cinza, e o literal pulado inteiro
    if (check(TokenType::COLON)) {
        const Token onde = peek();
        error("Um dict se escreve com pares entre chaves, separados por vírgula: {{\"a\", 1}, {\"b\", 2}}; "
              "não há a forma {chave: valor}", onde);
        int nivel = 1;   // dentro do '{' deste literal
        while (!isAtEnd() && nivel > 0) {
            if (check(TokenType::LBRACE)) ++nivel;
            else if (check(TokenType::RBRACE)) --nivel;
            advance();
        }
        throw ParseError("dict no estilo {chave: valor}", onde);
    }
    consume(TokenType::COMMA, "Esperado ',' entre os dois valores do pair");
    ExprPtr second = parseExpression();
    consume(TokenType::RBRACE, "Esperado '}' após o par {key, value}");
    
    return std::make_unique<PairLiteralExpr>(brace_token, std::move(first), std::move(second));
}

// r: DictLiteralExpr<str, i64>{{...}, {...}}
ExprPtr Parser::parseDictLiteral() {
    Token brace_token = advance(); // consome primeiro '{'
    
    std::vector<std::pair<ExprPtr, ExprPtr>> pairs;
    
    if (!check(TokenType::RBRACE)) {
        do {
            consume(TokenType::LBRACE, "Esperado '{' antes do par chave-valor");
            
            ExprPtr key = parseExpression();
            consume(TokenType::COMMA, "Esperado ',' entre chave e valor");
            ExprPtr value = parseExpression();
            
            consume(TokenType::RBRACE, "Esperado '}' após par chave-valor");
            
            pairs.push_back({std::move(key), std::move(value)});
            
        } while (match(TokenType::COMMA));
    }
    
    consume(TokenType::RBRACE, "Esperado '}' após dicionário");
    
    return std::make_unique<DictLiteralExpr>(brace_token, std::move(pairs));
}

// ============================================================================
// STATEMENT PARSING
// ============================================================================

// começa o encadeamento de instruções (statements)
StmtPtr Parser::parseStatement() {
    Niveis nv{*this};   // instruções umas dentro das outras (blocos, else if)
    try {
        nv.mais(peek());
        if (match(TokenType::KW_YIELD)) {   // Q1b: yield valor; — no bloco de um else
            Token tok = previous();
            ExprPtr valor = parseExpression();
            consume(TokenType::SEMICOLON, "Esperado ';' após o valor do yield");
            return std::make_unique<YieldStmt>(tok, std::move(valor));
        }
        // A8: fn e class só no nível superior (fn também dentro de class).
        // Antes, uma fn aninhada era aceita e nunca registrada.
        if (block_depth > 0 && check(TokenType::KW_EXTERN)) {   // Q15
            const Token ext = advance();
            error("'extern fn' só existe no nível superior de um arquivo (o contrato de uma extensão em C++)", ext);
            throw ParseError("extern num bloco", ext);
        }
        if (block_depth > 0 && (check(TokenType::KW_FN) || check(TokenType::KW_CLASS) ||
                                check(TokenType::KW_STRUCT) || check(TokenType::KW_ERROR) ||
                                check(TokenType::KW_ENUM) || check(TokenType::KW_INTERFACE))) {
            Token decl_token = peek();
            const bool is_fn = decl_token.type == TokenType::KW_FN;
            std::string nome = peekNext().type == TokenType::IDENTIFIER
                               ? " '" + peekNext().lexeme + "'" : "";
            const std::string tipo = is_fn ? "Função"
                                   : decl_token.type == TokenType::KW_CLASS  ? "Classe"
                                   : decl_token.type == TokenType::KW_STRUCT ? "Struct"
                                   : decl_token.type == TokenType::KW_ENUM   ? "Enum"
                                   : decl_token.type == TokenType::KW_INTERFACE ? "Interface"
                                                                             : "Declaração de erro";
            error(tipo + nome +
                  " declarada dentro de um bloco: '" + decl_token.lexeme +
                  "' só é permitido no nível superior" +
                  (is_fn ? " (ou como método dentro de 'class')" : "") +
                  ". Mova a declaração para fora.", decl_token);
            // Lê a declaração inteira e a descarta: o erro já foi registrado e
            // o parser continua no ponto certo, sem erros em cascata (A9)
            if (is_fn) parseFunctionDeclaration();
            else if (decl_token.type == TokenType::KW_CLASS)  parseClassDeclaration();
            else if (decl_token.type == TokenType::KW_STRUCT) parseStructDeclaration();
            else if (decl_token.type == TokenType::KW_ENUM)   parseEnumDeclaration();
            else if (decl_token.type == TokenType::KW_INTERFACE) parseInterfaceDeclaration();
            else parseErrorDeclaration();
            return nullptr;
        }

        // Função
        if (check(TokenType::KW_FN)) {
            return parseFunctionDeclaration();
        }

        // Declaração de classe
        if (check(TokenType::KW_CLASS)) {
            return parseClassDeclaration();
        }

        // C3: declaração de struct
        if (check(TokenType::KW_STRUCT)) {
            return parseStructDeclaration();
        }

        if (check(TokenType::KW_ENUM)) return parseEnumDeclaration();
        if (check(TokenType::KW_INTERFACE)) return parseInterfaceDeclaration();

        // C4: error Nome;  /  try ... except ... finally  /  throw expr;
        if (check(TokenType::KW_ERROR)) return parseErrorDeclaration();
        if (check(TokenType::KW_TRY))   return parseTryStatement();
        if (match(TokenType::KW_THROW)) {
            Token throw_token = previous();
            ExprPtr value = parseExpression();
            consume(TokenType::SEMICOLON, "Esperado ';' após 'throw'");
            return std::make_unique<ThrowStmt>(throw_token, std::move(value));
        }

        // const — deve preceder um tipo
        if (check(TokenType::KW_CONST)) {
            return parseVarDeclStatement();
        }

        // Declaração de variável (começa com tipo primitivo ou composto)
        if (check(TokenType::TYPE_I32) || check(TokenType::TYPE_I64) || check(TokenType::TYPE_F32) || check(TokenType::TYPE_F64) ||
            check(TokenType::TYPE_STRING) || check(TokenType::TYPE_BOOL) ||
            check(TokenType::TYPE_LIST) || check(TokenType::TYPE_DICT) ||
            check(TokenType::TYPE_PAIR) ||
            check(TokenType::TYPE_VAR)) {
            return parseVarDeclStatement();
        }

        // void x; — void não é tipo de variável (Q1e)
        if (check(TokenType::TYPE_VOID)) {
            error("'void' só é usado como tipo de retorno de função (-> void); não há variável "
                  "nem valor do tipo void", peek());
            throw ParseError("void como tipo de variável", peek());
        }

        // Q7: raise (Python, Ruby) no lugar do throw
        if (check(TokenType::IDENTIFIER) && peek().lexeme == "raise" && current + 1 < tokens.size() &&
            tokens[current + 1].type == TokenType::IDENTIFIER) {
            const Token onde = peek();
            error("A Cinza escreve 'throw', não 'raise': throw ValueError(\"mensagem\");", onde);
            while (!check(TokenType::SEMICOLON) && !check(TokenType::RBRACE) && !isAtEnd()) advance();
            match(TokenType::SEMICOLON);
            return std::make_unique<BlockStmt>(onde, std::vector<StmtPtr>{});
        }

        // Q7 (apêndice C): foreach (C#, PHP) no lugar do for
        if (check(TokenType::IDENTIFIER) && (peek().lexeme == "foreach" || peek().lexeme == "for_each") &&
            current + 1 < tokens.size() && tokens[current + 1].type == TokenType::LPAREN) {
            const Token onde = advance();
            error("A Cinza escreve 'for', não '" + onde.lexeme + "': for (T x in colecao) { ... }", onde);
            pulaParenteses();
            pulaBloco();
            return std::make_unique<BlockStmt>(onde, std::vector<StmtPtr>{});
        }

        // Q7: final (Java, Dart) no lugar do const; let e val (JavaScript, Rust, Swift, Kotlin,
        // Scala) no lugar de uma declaração com tipo
        if (check(TokenType::IDENTIFIER) && current + 1 < tokens.size()) {
            const Token onde = peek();
            const Token& prox = tokens[current + 1];
            const bool tipo_depois = prox.type == TokenType::TYPE_I32 || prox.type == TokenType::TYPE_I64 ||
                                     prox.type == TokenType::TYPE_F32 || prox.type == TokenType::TYPE_F64 ||
                                     prox.type == TokenType::TYPE_STRING || prox.type == TokenType::TYPE_BOOL ||
                                     prox.type == TokenType::TYPE_VAR || prox.type == TokenType::TYPE_LIST ||
                                     prox.type == TokenType::TYPE_DICT || prox.type == TokenType::TYPE_PAIR ||
                                     prox.type == TokenType::IDENTIFIER;
            std::string msg;
            if (onde.lexeme == "final" && tipo_depois)
                msg = "A Cinza escreve 'const', não 'final': const i32 x = 1;";
            else if ((onde.lexeme == "let" || onde.lexeme == "val") && prox.type == TokenType::IDENTIFIER &&
                     current + 2 < tokens.size() &&
                     (tokens[current + 2].type == TokenType::OP_ASSIGN || tokens[current + 2].type == TokenType::COLON ||
                      prox.lexeme == "mut"))
                msg = "A Cinza não tem '" + onde.lexeme + "': declare com o tipo (i32 x = 1;), com var "
                      "(var x = 1;), ou com const para um valor que não muda (const i32 x = 1;)";
            if (!msg.empty()) {
                error(msg, onde);
                while (!check(TokenType::SEMICOLON) && !check(TokenType::RBRACE) && !isAtEnd()) advance();
                match(TokenType::SEMICOLON);
                return std::make_unique<BlockStmt>(onde, std::vector<StmtPtr>{});
            }
        }

        // Declaração de variável de tipo customizado: NomeClasse variavel;
        // C5: tipo de módulo, tx.Pessoa p; N5: struct genérico, Par[i32, string] p
        if (checkCustomTypeDecl()) {
            return parseVarDeclStatement();
        }
        
        // If
        if (check(TokenType::KW_IF)) {
            return parseIfStatement();
        }
        
        // While
        if (check(TokenType::KW_WHILE)) {
            return parseWhileStatement();
        }
        
        // For
        if (check(TokenType::KW_FOR)) {
            return parseForStatement();
        }
        
        // Return
        if (check(TokenType::KW_RETURN)) {
            return parseReturnStatement();
        }

        // C2: break; / continue;
        if (match({TokenType::KW_BREAK, TokenType::KW_CONTINUE})) {
            Token tok = previous();
            consume(TokenType::SEMICOLON, "Esperado ';' após '" + tok.lexeme + "'");
            if (tok.type == TokenType::KW_BREAK) return std::make_unique<BreakStmt>(tok);
            return std::make_unique<ContinueStmt>(tok);
        }
        
        // Bloco
        if (check(TokenType::LBRACE)) {
            return parseBlockStatement();
        }
        
        // Atribuição ou expressão
        return parseAssignmentOrExprStatement();
        
    } catch (const ParseError& e) {
        synchronize();
        return nullptr;
    }
}

// r: [const] tipo nome = expr;
StmtPtr Parser::parseVarDeclStatement() {
    bool is_const = false;
    if (match(TokenType::KW_CONST)) {
        is_const = true;
    }

    TypePtr type = parseType();
    
    Token name_token = consume(TokenType::IDENTIFIER, "Esperado nome da variável");
    std::string var_name = name_token.lexeme;

    // list<T> e dict<K,V> podem ser declarados sem inicializador (nascem vazios); Q1b: T?
    // nasce null
    bool can_omit_init = (type->kind == Type::Kind::LIST ||
                          type->kind == Type::Kind::DICT || type->kind == Type::Kind::OPTIONAL);

    ExprPtr initializer = nullptr;
    if (match(TokenType::OP_ASSIGN)) {
        initializer = parseExpression();
    } else if (!can_omit_init) {
        // Todos os outros tipos exigem inicializador.
        // Somente list<T> e dict<K,V> podem omitir o inicializador (nascem vazios).
        std::string suggestion;
        std::string extra_note;
        switch (type->kind) {
            case Type::Kind::I32:
            case Type::Kind::I64:     suggestion = "= 0";              break;
            case Type::Kind::F32:     suggestion = "= 0.0f";           break;
            case Type::Kind::F64:     suggestion = "= 0.0ff";          break;
            case Type::Kind::BOOL:    suggestion = "= false";          break;
            case Type::Kind::STRING:  suggestion = "= \"\"";           break;
            case Type::Kind::VAR:
                suggestion = "= <valor>";
                extra_note = " ('var' exige inicializador: o tipo é inferido a partir do valor inicial)";
                break;
            case Type::Kind::PAIR:    suggestion = "= {<a>, <b>}";     break;
            case Type::Kind::CUSTOM:
                suggestion = "= new " + type->name + "(...)";          break;
            default:                  suggestion = "= <valor>";        break;
        }
        error(
            "'" + var_name + "'" + " deve ser inicializado na declaração" + extra_note + ". "
            "Somente list<T> e dict<K,V> (que nascem vazios) e um opcional T? (que nasce null) "
            "podem omitir o inicializador. "
            "Use: " + (is_const ? "const " : "") + type->toString() +
            " " + var_name + " " + suggestion + ";",
            name_token);
        throw ParseError("Declaração sem inicializador", name_token);
    }
    
    consume(TokenType::SEMICOLON, "Esperado ';' após declaração de variável");
    
    return std::make_unique<VarDeclStmt>(name_token, std::move(type),
                                         var_name, std::move(initializer), is_const);
}

// B5: o que pode ficar à esquerda de '=': variável, campo ou índice
static bool isLValue(const Expr* expr) {
    return expr->node_kind == NodeKind::Identifier   ||
           expr->node_kind == NodeKind::MemberAccess ||
           expr->node_kind == NodeKind::IndexAccess;
}

// r: variavel = (1 + 2 * 3);   somar();   m[i][j] = v;   obj.campo = v;
// B5: lê o lado esquerdo como expressão; se vier '=', ele precisa ser um lvalue
StmtPtr Parser::parseAssignmentOrExprStatement() {
    Token start_token = peek();
    ExprPtr expr = parseExpression();

    // C1: =, +=, -=, *=, /=, %=
    if (match({TokenType::OP_ASSIGN, TokenType::OP_PLUS_ASSIGN, TokenType::OP_MINUS_ASSIGN,
               TokenType::OP_MULTIPLY_ASSIGN, TokenType::OP_DIVIDE_ASSIGN,
               TokenType::OP_MODULO_ASSIGN})) {
        Token op_token = previous();
        if (!isLValue(expr.get())) {
            error("O lado esquerdo de '" + op_token.lexeme + "' não é atribuível: use uma "
                  "variável (x), um campo (obj.campo) ou um índice (lista[i]).", start_token);
            throw ParseError("Alvo de atribuição inválido", op_token);
        }
        ExprPtr value = parseExpression();
        consume(TokenType::SEMICOLON, "Esperado ';' após atribuição");
        return std::make_unique<AssignStmt>(start_token, std::move(expr),
                                            op_token.type, std::move(value));
    }

    // Q7: elif, switch e do/while, escritos como em outras linguagens, chegam aqui como uma
    // chamada (ou um nome) seguida de um bloco
    if (check(TokenType::LBRACE)) {
        std::string nome;
        if (expr->node_kind == NodeKind::Identifier) nome = static_cast<IdentifierExpr*>(expr.get())->name;
        else if (expr->node_kind == NodeKind::Call) nome = static_cast<CallExpr*>(expr.get())->function_name;
        std::string msg;
        if (nome == "elif" || nome == "elsif" || nome == "elseif")
            msg = "A Cinza escreve 'else if', não '" + nome + "': } else if (condição) { ... }";
        else if ((nome == "switch" || nome == "match" || nome == "when") && expr->node_kind == NodeKind::Call)
            msg = "A Cinza não tem " + nome + ": use if / else if (ou um dict, para associar valores)";
        else if (nome == "do" && expr->node_kind == NodeKind::Identifier)
            msg = "A Cinza não tem do/while: use while (true) { ...; if (not condição) { break; } }";
        if (!msg.empty()) {
            pulaBloco();
            if (nome == "do" && match(TokenType::KW_WHILE)) {   // o "while (cond);" do fim
                pulaParenteses();
                match(TokenType::SEMICOLON);
            }
            return construcaoDeFora(msg, start_token);
        }
    }

    // Expressão statement
    consume(TokenType::SEMICOLON, "Esperado ';' após expressão");
    return std::make_unique<ExprStmt>(start_token, std::move(expr));
}

// r: if(condition) {...} else {...}
StmtPtr Parser::parseIfStatement() {
    Token if_token = advance(); // consome 'if'
    
    consume(TokenType::LPAREN, "Esperado '(' após 'if': a condição vai entre parênteses, if (x > 0) { ... }");
    // Q1b: if (T nome = opcional)
    TypePtr decl_type;
    Token   decl_tok;
    if (checkDeclaracaoNaCondicao()) {
        decl_type = parseType();
        decl_tok  = consume(TokenType::IDENTIFIER, "Esperado o nome da variável");
        consume(TokenType::OP_ASSIGN, "Esperado '=' depois do nome da variável");
    }
    ExprPtr condition = parseExpression();
    consume(TokenType::RPAREN, "Esperado ')' após condição do if");
    
    // v2.00 #1: bloco obrigatório
    if (!check(TokenType::LBRACE)) {
        error("Bloco '{...}' obrigatório após 'if'. Corpos sem bloco não são permitidos na Cinza.", peek());
        throw ParseError("Bloco obrigatório", peek());
    }
    StmtPtr then_branch = parseBlockStatement();
    
    StmtPtr else_branch = nullptr;
    if (match(TokenType::KW_ELSE)) {
        // v2.00 #1: bloco obrigatório no else também
        if (!check(TokenType::LBRACE) && !check(TokenType::KW_IF)) {
            error("Bloco '{...}' obrigatório após 'else'. Use 'else if' ou 'else {...}'.", peek());
            throw ParseError("Bloco obrigatório", peek());
        }
        if (check(TokenType::KW_IF)) {
            else_branch = parseIfStatement(); // else if encadeado OK
        } else {
            else_branch = parseBlockStatement();
        }
    }
    
    auto se = std::make_unique<IfStmt>(if_token, std::move(condition),
                                       std::move(then_branch), std::move(else_branch));
    if (decl_type) {
        se->decl_type  = std::move(decl_type);
        se->decl_name  = decl_tok.lexeme;
        se->decl_token = decl_tok;
    }
    return se;
}

// Q1b: depois do '(' de um if ou while, uma declaração (tipo nome =) e não uma expressão: o
// tipo (primitivo, var, list<...>, dict<...>, pair<...>, um nome, apelido.Nome, Nome[...]), um '?'
// opcional, o nome e '=' — assim if (i32 == type(x)) continua sendo uma expressão
bool Parser::checkDeclaracaoNaCondicao() const {
    size_t i = current;
    auto tipo = [&](size_t k) { return k < tokens.size() ? tokens[k].type : TokenType::END_OF_FILE; };
    const TokenType t0 = tipo(i);
    const bool primitivo = t0 == TokenType::TYPE_I32 || t0 == TokenType::TYPE_I64 || t0 == TokenType::TYPE_F32 ||
                           t0 == TokenType::TYPE_F64 || t0 == TokenType::TYPE_STRING || t0 == TokenType::TYPE_BOOL ||
                           t0 == TokenType::TYPE_VAR;
    if (primitivo) {
        ++i;
    } else if (t0 == TokenType::TYPE_LIST || t0 == TokenType::TYPE_DICT || t0 == TokenType::TYPE_PAIR) {
        ++i;
        if (tipo(i) != TokenType::OP_LESS) return false;
        int nivel = 0;
        for (; i < tokens.size(); ++i) {
            if (tipo(i) == TokenType::OP_LESS) ++nivel;
            else if (tipo(i) == TokenType::OP_GREATER && --nivel == 0) break;
            else if (tipo(i) == TokenType::RPAREN || tipo(i) == TokenType::SEMICOLON || tipo(i) == TokenType::LBRACE)
                return false;
        }
        ++i;
    } else if (t0 == TokenType::IDENTIFIER) {
        ++i;
        if (tipo(i) == TokenType::DOT && tipo(i + 1) == TokenType::IDENTIFIER) i += 2;   // apelido.Nome
        if (tipo(i) == TokenType::LBRACKET) {   // Nome[tipos]
            int nivel = 0;
            for (; i < tokens.size(); ++i) {
                if (tipo(i) == TokenType::LBRACKET) ++nivel;
                else if (tipo(i) == TokenType::RBRACKET && --nivel == 0) break;
                else if (tipo(i) == TokenType::RPAREN || tipo(i) == TokenType::SEMICOLON || tipo(i) == TokenType::LBRACE)
                    return false;
            }
            ++i;
        }
    } else {
        return false;
    }
    if (tipo(i) == TokenType::QUESTION) ++i;
    return tipo(i) == TokenType::IDENTIFIER && tipo(i + 1) == TokenType::OP_ASSIGN;
}

// r: while(condition) {...}
StmtPtr Parser::parseWhileStatement() {
    Token while_token = advance(); // consome 'while'
    
    consume(TokenType::LPAREN, "Esperado '(' após 'while': a condição vai entre parênteses, while (x > 0) { ... }");
    // Q1b: while (T nome = opcional)
    TypePtr decl_type;
    Token   decl_tok;
    if (checkDeclaracaoNaCondicao()) {
        decl_type = parseType();
        decl_tok  = consume(TokenType::IDENTIFIER, "Esperado o nome da variável");
        consume(TokenType::OP_ASSIGN, "Esperado '=' depois do nome da variável");
    }
    ExprPtr condition = parseExpression();
    consume(TokenType::RPAREN, "Esperado ')' após condição do while");
    
    // v2.00 #1: bloco obrigatório
    if (!check(TokenType::LBRACE)) {
        error("Bloco '{...}' obrigatório após 'while'. Corpos sem bloco não são permitidos.", peek());
        throw ParseError("Bloco obrigatório", peek());
    }
    StmtPtr body = parseBlockStatement();
    
    auto enquanto = std::make_unique<WhileStmt>(while_token, std::move(condition), std::move(body));
    if (decl_type) {
        enquanto->decl_type  = std::move(decl_type);
        enquanto->decl_name  = decl_tok.lexeme;
        enquanto->decl_token = decl_tok;
    }
    return enquanto;
}

// r: for(type in iterable) {...}
StmtPtr Parser::parseForStatement() {
    Token for_token = advance(); // consome 'for'
    
    consume(TokenType::LPAREN, "Esperado '(' após 'for': for (i32 x in lista) { ... }");
    
    // Aceita tipo explícito (i64, string, etc), 'var' ou identificador direto
    std::string iterator_name;
    TypePtr type;
    
    // Verifica se começa com um tipo (primitivo, composto ou customizado)
    if (check(TokenType::TYPE_I32) || check(TokenType::TYPE_I64) || check(TokenType::TYPE_F32) || check(TokenType::TYPE_F64) ||
        check(TokenType::TYPE_STRING) || check(TokenType::TYPE_BOOL) ||
        check(TokenType::TYPE_LIST) || check(TokenType::TYPE_DICT) ||
        check(TokenType::TYPE_PAIR) ||
        check(TokenType::TYPE_VAR) ||
        // tipo customizado: NomeClasse (IDENTIFIER seguido de IDENTIFIER); C5: tipo de
        // módulo, for (fm.Forma f in l); N5: for (Par[i32, string] p in l)
        checkCustomTypeDecl()) {
        
        // Consome o tipo
        type = parseType();
        
        // Agora espera o nome do iterador
        iterator_name = consume(TokenType::IDENTIFIER, "Esperado nome do iterador após tipo").lexeme;
        
    } else if (!(check(TokenType::IDENTIFIER) && current + 1 < tokens.size() &&
                 tokens[current + 1].type == TokenType::OP_ASSIGN)) {
        error("Esperado tipo do iterador no for");
        throw ParseError("For inválido", peek());
    }

    // Q7: for (i32 i = 0; i < n; i += 1) e for (i = 0; ...): o for de três partes do C
    if (check(TokenType::OP_ASSIGN) || check(TokenType::SEMICOLON) ||
        (check(TokenType::IDENTIFIER) && iterator_name.empty())) {
        const Token onde = peek();
        int nivel = 1;   // dentro do '(' do for
        while (!isAtEnd() && nivel > 0) {
            if (check(TokenType::LPAREN)) ++nivel;
            else if (check(TokenType::RPAREN)) --nivel;
            advance();
        }
        pulaBloco();
        return construcaoDeFora("O for da Cinza percorre uma coleção: for (i32 i in range(0, n)) { ... }. "
                                "Não há o for de três partes do C (inicialização; condição; passo)", onde);
    }
    
    consume(TokenType::KW_IN, "Esperado 'in' no for");
    
    ExprPtr iterable = parseExpression();
    
    consume(TokenType::RPAREN, "Esperado ')' após for");
    
    // v2.00 #1: bloco obrigatório
    if (!check(TokenType::LBRACE)) {
        error("Bloco '{...}' obrigatório após 'for'. Corpos sem bloco não são permitidos.", peek());
        throw ParseError("Bloco obrigatório", peek());
    }
    StmtPtr body = parseBlockStatement();
    
    return std::make_unique<ForStmt>(for_token, std::move(type), iterator_name, 
                                     std::move(iterable), std::move(body));
}

// r: return; returna expr;
StmtPtr Parser::parseReturnStatement() {
    Token return_token = advance(); // consome 'return'
    
    ExprPtr value = nullptr;
    if (!check(TokenType::SEMICOLON)) {
        value = parseExpression();
    }
    
    consume(TokenType::SEMICOLON, "Esperado ';' após return");
    
    return std::make_unique<ReturnStmt>(return_token, std::move(value));
}

// r: {...}
StmtPtr Parser::parseBlockStatement() {
    // A9: consume em vez de advance — antes, 'fn f() -> i64 return 1;'
    // engolia o 'return' como se fosse '{'
    Token brace_token = consume(TokenType::LBRACE, "Esperado '{' para abrir o bloco");

    DepthGuard block_guard{block_depth};   // A8
    DepthGuard brace_guard{brace_depth};   // A9
    
    std::vector<StmtPtr> statements;
    
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        StmtPtr stmt = parseStatement();
        if (stmt) {
            statements.push_back(std::move(stmt));
        }
    }
    
    // Q7 (apêndice E): o arquivo acabou com o bloco aberto: diz qual '{' ficou sem o '}'
    // (relatado no último token do arquivo, onde o leitor procura, e não na linha vazia do fim)
    if (isAtEnd()) {
        const std::string m = "Falta um '}': o '{' da linha " + std::to_string(brace_token.line) +
                              " não foi fechado até o fim do arquivo";
        const Token onde = current > 0 ? previous() : peek();
        error(m, onde);
        throw ParseError(m, onde);
    }
    consume(TokenType::RBRACE, "Esperado '}' após bloco");

    return std::make_unique<BlockStmt>(brace_token, std::move(statements));
}

// r: fn fname([parameters]) -> type : default -> void
StmtPtr Parser::parseFunctionDeclaration(bool metodo, bool externa) {
    const size_t inicio = current;   // N1: a declaração genérica guarda os próprios tokens
    Token fn_token = advance(); // consome 'fn'

    Token name_token = consume(TokenType::IDENTIFIER, "Esperado nome da função");
    std::string func_name = name_token.lexeme;

    // N1: fn nome[T, U](...)
    std::vector<Token> type_params;
    if (check(TokenType::LBRACKET)) {
        if (metodo) {
            error("Métodos não podem ser genéricos: só funções do nível superior "
                  "(fn nome[T](...)). Use uma função genérica que recebe o objeto.", peek());
            parseTypeParams();   // lida e descartada: a análise segue
        } else {
            type_params = parseTypeParams();
        }
    }

    // Q7: fn maior<T>(...) (Rust, C#, TypeScript): os colchetes da Cinza
    if (check(TokenType::OP_LESS)) {
        const Token onde = peek();
        std::string nomes;
        advance();
        while (!check(TokenType::OP_GREATER) && !check(TokenType::LPAREN) && !isAtEnd()) {
            if (check(TokenType::IDENTIFIER)) nomes += (nomes.empty() ? "" : ", ") + peek().lexeme;
            advance();
        }
        match(TokenType::OP_GREATER);
        error("Os parâmetros de tipo vão entre colchetes, não entre '<' e '>': fn " + name_token.lexeme + "[" +
              (nomes.empty() ? std::string("T") : nomes) + "](...)", onde);
    }

    consume(TokenType::LPAREN, "Esperado '(' após nome da função");
    
    std::vector<Parameter> parameters = parseParameterList();
    
    consume(TokenType::RPAREN, "Esperado ')' após parâmetros");
    
    // Tipo de retorno (opcional, default é void)
    TypePtr return_type = std::make_unique<Type>(Type::Kind::VOID);
    bool return_const = false;
    if (match(TokenType::OP_ARROW)) {
        // Q8: -> const T, o retorno só para ler (o semântico confere o resto)
        return_const = match(TokenType::KW_CONST);
        Token type_token = peek();
        return_type = parseType();
        // A7: sem 'var' no retorno
        if (containsVar(return_type.get())) {
            error("'var' não é permitido como tipo de retorno de '" + func_name +
                  "'. Declare o tipo explicitamente, ex.: '-> i64'.", type_token);
            throw ParseError("'var' inválido em retorno", type_token);
        }
    }
    
    // Corpo da função. Q15: uma extern fn não tem corpo (a implementação é da extensão em C++):
    // termina em ';', e o body fica um bloco vazio
    StmtPtr body;
    if (externa) {
        if (!type_params.empty())
            error("Uma extern fn não pode ser genérica: a extensão em C++ implementa uma assinatura só",
                  name_token);
        if (check(TokenType::LBRACE)) {
            error("Uma extern fn não tem corpo: a implementação é a da extensão em C++. Termine a "
                  "declaração com ';'", peek());
            pulaBloco();
        } else {
            consume(TokenType::SEMICOLON, "Esperado ';' no fim da extern fn (ela não tem corpo)");
        }
        body = std::make_unique<BlockStmt>(fn_token, std::vector<StmtPtr>{});
    } else {
        body = parseBlockStatement();
    }

    auto fn = std::make_unique<FunctionDecl>(fn_token, func_name, std::move(parameters),
                                             std::move(return_type), std::move(body));
    fn->return_const = return_const;
    fn->is_extern = externa;
    if (!type_params.empty() && !externa) {
        fn->type_params = std::move(type_params);
        fn->fonte.assign(tokens.begin() + static_cast<std::ptrdiff_t>(inicio),
                         tokens.begin() + static_cast<std::ptrdiff_t>(current));
    }
    return fn;
}

// r: [Parameter{type, name, token, is_const}, ...]
std::vector<Parameter> Parser::parseParameterList() {
    std::vector<Parameter> parameters;
    
    if (!check(TokenType::RPAREN)) {
        do {
            // Parâmetro const: const i64 x
            bool param_const = false;
            if (match(TokenType::KW_CONST)) {
                param_const = true;
            }
            Token   type_token = peek();
            TypePtr param_type = parseType();
            Token param_name_token = consume(TokenType::IDENTIFIER, 
                                             "Esperado nome do parâmetro");
            // A7: sem 'var' em parâmetros (o corpo precisa ser checado uma vez só)
            if (containsVar(param_type.get())) {
                error("'var' não é permitido em parâmetros ('" + param_name_token.lexeme +
                      "'). Use um tipo explícito, ex.: 'fn f(i64 " +
                      param_name_token.lexeme + ")'.", type_token);
                throw ParseError("'var' inválido em parâmetro", type_token);
            }
            // Q7: fn f(i32 x = 1): não há valor padrão; relata e pula o valor, para seguir
            if (check(TokenType::OP_ASSIGN)) {
                error("A Cinza não tem valor padrão nos parâmetros: todo argumento é passado na "
                      "chamada (para variações, declare funções com nomes diferentes)", peek());
                int nivel = 0;
                while (!isAtEnd() && !(nivel == 0 && (check(TokenType::COMMA) || check(TokenType::RPAREN)))) {
                    if (check(TokenType::LPAREN) || check(TokenType::LBRACKET)) ++nivel;
                    else if (check(TokenType::RPAREN) || check(TokenType::RBRACKET)) --nivel;
                    advance();
                }
            }
            parameters.emplace_back(std::move(param_type), param_name_token.lexeme, 
                                   param_name_token, param_const);
        } while (match(TokenType::COMMA));
    }
    
    return parameters;
}

// ============================================================================
// CLASS DECLARATION PARSING
//
// Gramática:
//   classDecl  = 'class' IDENTIFIER '{' classMember* '}'
//
//   classMember = fieldDecl      →  campo privado
//               | fnDecl         →  método privado
//               | pubBlock        →  bloco público
//
//   fieldDecl  = type IDENTIFIER ( '=' expr )? ';'
//     ↳ sem '=' só é permitido para list<T> e dict<K,V> (nascem vazios implicitamente)
//     ↳ todos os outros tipos exigem '=' com valor explícito
//   pubBlock   = 'pub' '{' fnDecl* '}'
//
// Exemplos:
//   class Pilha {
//       i64 topo = 0;               ← campo privado (inicializador obrigatório)
//       list<i64> dados;            ← campo privado (nasce vazio implicitamente)
//
//       pub {
//           fn push(i64 x) -> void { ... }
//           fn pop()       -> i64  { ... }
//       }
//   }
// ============================================================================

StmtPtr Parser::parseClassDeclaration(bool externa) {
    const size_t inicio = current;   // Q1a: a classe genérica guarda os próprios tokens
    Token class_token = advance(); // consome 'class'

    Token name_token = consume(TokenType::IDENTIFIER,
                                "Esperado nome da classe após 'class'");
    std::string class_name = name_token.lexeme;
    std::vector<Token> type_params;   // Q1a: class Pilha[T]
    if (check(TokenType::LBRACKET) && externa) {   // Q15
        error("Uma extern class não pode ser genérica: a extensão em C++ implementa um tipo só", peek());
        parseTypeParams(true);
    } else if (check(TokenType::LBRACKET)) type_params = parseTypeParams(true);
    else if (check(TokenType::OP_LESS)) type_params = anguloNaDeclaracao("class", class_name, "{ ... }");

    // class X : Forma, Desenhavel — interfaces cumpridas
    std::vector<std::string> interfaces;
    std::vector<Token>       interface_tokens;
    std::vector<std::vector<TypePtr>> interface_args;
    if (match(TokenType::COLON)) {
        do {
            Token t = peek();
            if (checkQualified()) {
                t.lexeme = parseQualifiedName();
            } else {
                t = consume(TokenType::IDENTIFIER, "Esperado o nome de uma interface após ':'");
            }
            interfaces.push_back(t.lexeme);
            interface_tokens.push_back(t);
            std::vector<TypePtr> args;   // Q1a: Comparavel[Nota]
            if (match(TokenType::LBRACKET)) {
                do { args.push_back(parseType()); } while (match(TokenType::COMMA));
                consume(TokenType::RBRACKET, "Esperado ']' após os tipos da interface");
            }
            interface_args.push_back(std::move(args));
        } while (match(TokenType::COMMA));
    }

    // Q7: class B extends A (Java), class B implements I
    if (check(TokenType::IDENTIFIER) && (peek().lexeme == "extends" || peek().lexeme == "implements" ||
                                         peek().lexeme == "inherits")) {
        const Token onde = peek();
        if (onde.lexeme == "implements")
            error("A Cinza escreve as interfaces que a classe cumpre depois de ':': class " + class_name +
                  " : Interface { ... }", onde);
        else
            error("A Cinza não tem herança: para reaproveitar código, use composição (um campo com um objeto da "
                  "outra classe); para polimorfismo, interfaces (class " + class_name + " : Interface { ... })", onde);
        while (!check(TokenType::LBRACE) && !isAtEnd()) advance();
    }
    consume(TokenType::LBRACE, "Esperado '{' após nome da classe");
    DepthGuard class_brace_guard{brace_depth};   // A9

    std::vector<ClassDecl::Field>        fields;    
    std::unique_ptr<ClassDecl::Constructor> ctor;   // nullptr → sem construtor
    std::vector<StmtPtr>                 priv_methods;
    std::vector<StmtPtr>                 pub_methods;

    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        try {
            // ── bloco pub { fn ... } ──────────────────────────────────────
            if (check(TokenType::KW_PUB)) {
                advance(); // consome 'pub'
                consume(TokenType::LBRACE, "Esperado '{' após 'pub'");
                DepthGuard pub_brace_guard{brace_depth};   // A9

                while (!check(TokenType::RBRACE) && !isAtEnd()) {
                    if (check(TokenType::KW_FN)) {
                        pub_methods.push_back(parseFunctionDeclaration(true, externa));

                    // um campo dentro do pub { } (achado num programa real, U1): a mensagem diz a
                    // regra e o caminho, em vez de só "esperado fn"
                    } else if (checkFieldStart()) {
                        error("Uma classe não tem campos públicos: declare o campo fora do bloco pub { } (ele fica "
                              "privado) e dê acesso a ele por um método; para dados sem comportamento, use um "
                              "struct, em que todos os campos são públicos", peek());
                        synchronize();

                    // ── construtor: NomeClasse(params) { body } ──────────
                    //    IDENTIFIER seguido de '(' dentro do pub{} onde
                    //    o identificador bate com o nome da classe
                    } else if (check(TokenType::IDENTIFIER)) {
                        Token ctor_tok = peek();

                        if (ctor_tok.lexeme == class_name) {
                            // É um construtor

                            if (ctor) {
                                error("A classe '" + class_name +
                                      "' já possui um construtor", ctor_tok);
                            }

                            advance(); // consome o nome da classe
                            if (check(TokenType::LBRACKET)) {   // N1
                                error("Construtores não podem ser genéricos: só funções do "
                                      "nível superior (fn nome[T](...))", peek());
                                parseTypeParams();
                            }
                            consume(TokenType::LPAREN,
                                    "Esperado '(' após nome do construtor");

                            auto ctor_params = parseParameterList();     // parametros do construtor

                            consume(TokenType::RPAREN,
                                    "Esperado ')' após parâmetros do construtor");

                            StmtPtr ctor_body;   // corpo do construtor (Q15: na extern class, nenhum)
                            if (externa) {
                                if (check(TokenType::LBRACE)) {
                                    error("O construtor de uma extern class não tem corpo: a implementação é a "
                                          "da extensão em C++. Termine-o com ';'", peek());
                                    pulaBloco();
                                } else {
                                    consume(TokenType::SEMICOLON,
                                            "Esperado ';' no fim do construtor da extern class (ele não tem corpo)");
                                }
                                ctor_body = std::make_unique<BlockStmt>(ctor_tok, std::vector<StmtPtr>{});
                            } else {
                                ctor_body = parseBlockStatement();
                            }

                            ctor = std::make_unique<ClassDecl::Constructor>(
                                       std::move(ctor_params),
                                       std::move(ctor_body),
                                       ctor_tok);
                        } else {
                            error("Identificador '" + ctor_tok.lexeme +
                                  "' inválido dentro de pub{} — "
                                  "esperado 'fn' ou construtor '" +
                                  class_name + "()'", ctor_tok);
                            synchronize();
                        }
                    } else if (check(TokenType::KW_PUB) && current + 1 < tokens.size() &&
                               tokens[current + 1].type == TokenType::KW_FN) {
                        // Q7: pub fn dentro do pub { }: o método já é público; segue sem cascata
                        error("Dentro do bloco pub { }, os métodos já são públicos: escreva só 'fn " +
                              (current + 2 < tokens.size() ? tokens[current + 2].lexeme : std::string("nome")) +
                              "(...)'", peek());
                        advance();
                    } else {
                        error("Esperado 'fn' ou construtor dentro do bloco pub");
                        synchronize();
                    }
                }

                consume(TokenType::RBRACE, "Esperado '}' para fechar bloco pub");

            // ── Q15: a extern class só tem o bloco pub (sem campos, sem métodos privados) ──
            } else if (externa) {
                error("Uma extern class não tem campos nem métodos privados: o construtor e os métodos vão no "
                      "pub { }, sem corpo (o estado do objeto fica no C++)", peek());
                synchronize();
            // ── método privado: fn fora do pub{} ─────────────────────────
            } else if (check(TokenType::KW_FN)) {
                priv_methods.push_back(parseFunctionDeclaration(true));

            // ── campo da classe: tipo nome; ou tipo nome = expr; ──────────
            //    O tipo pode ser primitivo, composto, ou customizado (IDENTIFIER)
            } else if (checkFieldStart()) {

                fields.push_back(parseFieldDeclaration());

            } else if (check(TokenType::TYPE_VOID)) {   // Q1e
                error("'void' só é usado como tipo de retorno de função (-> void); um campo não pode ser "
                      "void", peek());
                synchronize();
            } else {
                // Q7: os modificadores de Java, C# e C++, e o construtor fora do pub
                const Token& t = peek();
                std::string msg;
                if (t.type == TokenType::IDENTIFIER) {
                    const std::string& w = t.lexeme;
                    if (w == "public")
                        msg = "Não há 'public': os métodos públicos e o construtor vão no bloco pub { ... }";
                    else if (w == "private" || w == "protected")
                        msg = "Não há '" + w + "': os campos são sempre privados, e um método fora do bloco pub { ... } "
                              "é privado";
                    else if (w == "static")
                        msg = "Não há membros 'static': o que é da classe, e não de cada objeto, fica no nível de cima, "
                              "como uma função ou um const";
                    else if (w == "abstract" || w == "virtual" || w == "override" || w == "final")
                        msg = "Não há '" + w + "': a Cinza não tem herança, e o polimorfismo é pelas interfaces";
                    else if (w == class_name && current + 1 < tokens.size() &&
                             tokens[current + 1].type == TokenType::LPAREN)
                        msg = "O construtor de '" + class_name + "' fica no bloco pub: pub { " + class_name +
                              "(...) { ... } }";
                }
                if (!msg.empty()) error(msg, t);
                else error("Membro de classe inválido: esperado campo, 'fn' ou 'pub'");
                synchronize();
            }

        } catch (const ParseError&) {
            synchronize();
        }
    }

    consume(TokenType::RBRACE, "Esperado '}' para fechar a classe");

    auto classe = std::make_unique<ClassDecl>(class_token, class_name,
                                       std::move(fields),
                                       std::move(ctor),
                                       std::move(priv_methods),
                                       std::move(pub_methods));
    classe->is_extern        = externa;
    classe->interfaces       = std::move(interfaces);
    classe->interface_tokens = std::move(interface_tokens);
    classe->interface_args   = std::move(interface_args);
    if (!type_params.empty()) {
        classe->type_params = std::move(type_params);
        classe->fonte.assign(tokens.begin() + static_cast<std::ptrdiff_t>(inicio),
                             tokens.begin() + static_cast<std::ptrdiff_t>(current));
    }
    return classe;
}

// Início de um campo: tipo primitivo/composto, ou tipo customizado
// (IDENTIFIER seguido de IDENTIFIER). Usado por class e struct (C3).
bool Parser::checkFieldStart() const {
    return check(TokenType::TYPE_I32) || check(TokenType::TYPE_I64) || check(TokenType::TYPE_F32)|| check(TokenType::TYPE_F64) ||
           check(TokenType::TYPE_STRING) || check(TokenType::TYPE_BOOL)    ||
           check(TokenType::TYPE_LIST)   || check(TokenType::TYPE_DICT)    ||
           check(TokenType::TYPE_PAIR)   || check(TokenType::TYPE_VAR)     ||
           checkCustomTypeDecl();
}

// Tipo customizado seguido do nome da variável: `Pilha p`, `tx.Pessoa p` (C5) ou, N5,
// `Par[i32, string] p` / `tx.Par[i32] p`. No começo de uma instrução, `l[0] = 5;` continua
// sendo índice: depois do ']' não vem um nome.
bool Parser::checkCustomTypeDecl() const {
    size_t i = current;
    if (checkQualified()) i += 3;
    else if (check(TokenType::IDENTIFIER)) i += 1;
    else return false;
    if (i < tokens.size() && tokens[i].type == TokenType::LBRACKET) {
        int nivel = 0;
        for (; i < tokens.size(); ++i) {
            const TokenType t = tokens[i].type;
            if (t == TokenType::LBRACKET) ++nivel;
            else if (t == TokenType::RBRACKET && --nivel == 0) break;
            else if (t == TokenType::SEMICOLON || t == TokenType::LBRACE ||
                     t == TokenType::RBRACE || t == TokenType::END_OF_FILE) return false;
        }
        ++i;   // depois do ']'
    }
    if (i < tokens.size() && tokens[i].type == TokenType::QUESTION) ++i;   // Q1b: No? prox
    return i < tokens.size() && tokens[i].type == TokenType::IDENTIFIER;
}

// Campo de class ou struct:  tipo nome;  ou  tipo nome = expr;
// C3: extraído de parseClassDeclaration para ser usado também por struct.
// N5: no struct, qualquer campo pode ficar sem valor inicial (é informado na criação)
ClassDecl::Field Parser::parseFieldDeclaration(bool em_struct) {
    Token   field_tok = peek();
    TypePtr field_type = parseType();
    Token   field_name = consume(TokenType::IDENTIFIER, "Esperado nome do campo");

    // A7: 'var' só em declaração local e no iterador do for
    if (containsVar(field_type.get())) {
        error("'var' não é permitido no campo '" + field_name.lexeme +
              "'. Declare o tipo explicitamente, ex.: 'i32 " +
              field_name.lexeme + " = 0;'.", field_tok);
        throw ParseError("'var' inválido em campo", field_tok);
    }

    // list<T> e dict<K,V> podem ser declarados sem inicializador
    // Q1a: num struct e numa classe, um campo sem valor inicial é obrigatório (informado na
    // criação, ou atribuído pelo construtor); list, dict e T? nascem vazios. Só var exige o valor
    (void)em_struct;
    bool field_can_omit = field_type->kind != Type::Kind::VAR;

    ExprPtr initializer = nullptr;
    if (match(TokenType::OP_ASSIGN)) {
        initializer = parseExpression();
    } else if (!field_can_omit) {
        // Todos os outros tipos de campo exigem inicializador.
        // Somente list<T> e dict<K,V> podem omitir o inicializador (nascem vazios).
        std::string suggestion;
        std::string extra_note;
        switch (field_type->kind) {
            case Type::Kind::I64:     suggestion = "= 0";          break;
            case Type::Kind::F64: suggestion = "= 0.0";        break;
            case Type::Kind::BOOL:    suggestion = "= false";      break;
            case Type::Kind::STRING:  suggestion = "= \"\"";       break;
            case Type::Kind::VAR:
                suggestion = "= <valor>";
                extra_note = " ('var' exige inicializador: o tipo é inferido a partir do valor inicial)";
                break;
            case Type::Kind::PAIR:    suggestion = "= {<a>, <b>}"; break;
            case Type::Kind::CUSTOM:
                suggestion = "= new " + field_type->name + "(...)";break;
            default:                  suggestion = "= <valor>";    break;
        }
        error(
            "Campo '" + field_name.lexeme + "' deve ser inicializado na declaração" + extra_note + ". "
            "Somente list<T> e dict<K,V> (que nascem vazios) e um opcional T? (que nasce null) "
            "podem omitir o inicializador. "
            "Use: " + field_type->toString() + " " +
            field_name.lexeme + " " + suggestion + ";",
            field_name);
        throw ParseError("Campo sem inicializador", field_name);
    }

    consume(TokenType::SEMICOLON,
            "Esperado ';' após declaração de campo");

    return ClassDecl::Field(std::move(field_type), field_name.lexeme,
                            std::move(initializer), field_tok);
}

// interface Forma { fn area() -> f64; fn escala(f64 f); }
StmtPtr Parser::parseInterfaceDeclaration() {
    const size_t inicio = current;   // Q1a: a interface genérica guarda os próprios tokens
    Token iface_token = advance();   // consome 'interface'
    Token name_token  = consume(TokenType::IDENTIFIER,
                                "Esperado o nome da interface, ex.: interface Forma { ... }");
    std::vector<Token> type_params;   // Q1a: interface Comparavel[T]
    if (check(TokenType::LBRACKET)) type_params = parseTypeParams(true);
    else if (check(TokenType::OP_LESS)) type_params = anguloNaDeclaracao("interface", name_token.lexeme, "{ ... }");
    // Q7 (apêndice C): interface B : A, interface B extends A (Java, TypeScript)
    if (check(TokenType::COLON) || (check(TokenType::IDENTIFIER) && peek().lexeme == "extends")) {
        error("Uma interface não estende outra: a classe declara todas as que cumpre (class C : " +
              name_token.lexeme + ", Outra { ... })", peek());
        throw ParseError("interface que estende outra", peek());
    }
    consume(TokenType::LBRACE, "Esperado '{' após o nome da interface");
    DepthGuard guard{brace_depth};
    std::vector<InterfaceDecl::Method> metodos;
    bool membro_invalido = false;   // Q7: já relatado; a interface "vazia" não é um erro a mais
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        if (!check(TokenType::KW_FN)) {
            error("Uma interface só tem assinaturas de métodos: fn nome(parâmetros) -> tipo;",
                  peek());
            membro_invalido = true;
            // Q7: pula o membro inteiro (um campo, um "default fn ..."), sem erros em cascata
            while (!check(TokenType::SEMICOLON) && !check(TokenType::RBRACE) && !isAtEnd()) {
                if (check(TokenType::LBRACE)) { pulaBloco(); continue; }
                advance();
            }
            match(TokenType::SEMICOLON);
            continue;
        }
        InterfaceDecl::Method m;
        m.token = advance();   // 'fn'
        m.name  = consume(TokenType::IDENTIFIER, "Esperado o nome do método").lexeme;
        if (check(TokenType::LBRACKET)) {   // N1; Q1e: a mensagem da assinatura
            error("Uma assinatura de interface não pode ser genérica: os parâmetros de tipo vão na "
                  "interface (interface Nome[T] { fn " + m.name + "(T x); })", peek());
            parseTypeParams();
        }
        consume(TokenType::LPAREN, "Esperado '(' após o nome do método");
        m.parameters = parseParameterList();
        consume(TokenType::RPAREN, "Esperado ')' após os parâmetros");
        m.return_type = std::make_unique<Type>(Type::Kind::VOID);
        if (match(TokenType::OP_ARROW)) {
            m.return_const = match(TokenType::KW_CONST);   // Q8: -> const T
            m.return_type = parseType();
        }
        if (check(TokenType::LBRACE)) {   // Q7: o corpo é relatado e pulado, sem erros em cascata
            error("Esperado ';' após a assinatura: na interface o método não tem corpo", peek());
            pulaBloco();
        } else {
            consume(TokenType::SEMICOLON, "Esperado ';' após a assinatura: na interface o método não "
                                          "tem corpo");
        }
        metodos.push_back(std::move(m));
    }
    consume(TokenType::RBRACE, "Esperado '}' ao fim da interface");
    if (metodos.empty() && !membro_invalido) {
        error("A interface '" + name_token.lexeme + "' precisa de pelo menos um método.", name_token);
        throw ParseError("interface vazia", name_token);
    }
    auto in = std::make_unique<InterfaceDecl>(iface_token, name_token.lexeme, std::move(metodos));
    if (!type_params.empty()) {
        in->type_params = std::move(type_params);
        in->fonte.assign(tokens.begin() + static_cast<std::ptrdiff_t>(inicio),
                         tokens.begin() + static_cast<std::ptrdiff_t>(current));
    }
    return in;
}

// enum Cor { Vermelho, Verde, Azul }
StmtPtr Parser::parseEnumDeclaration() {
    Token enum_token = advance();   // consome 'enum'
    Token name_token = consume(TokenType::IDENTIFIER,
                               "Esperado o nome do enum, ex.: enum Cor { Vermelho, Verde }");
    recusaParametrosTipo("enum");   // N1
    consume(TokenType::LBRACE, "Esperado '{' após o nome do enum");
    std::vector<std::string> membros;
    std::vector<Token>       tokens_membros;
    if (check(TokenType::RBRACE)) {
        error("O enum '" + name_token.lexeme + "' precisa de pelo menos um valor.", peek());
        throw ParseError("enum vazio", peek());
    }
    bool com_numero = false;   // Q7: a mensagem do "Vermelho = 1" sai uma vez por enum
    do {
        Token m = consume(TokenType::IDENTIFIER, "Esperado o nome de um valor do enum");
        membros.push_back(m.lexeme);
        tokens_membros.push_back(m);
        // Q7: enum Cor { Vermelho = 1 } (o enum do C, do C# e do Java com valores)
        if (check(TokenType::OP_ASSIGN)) {
            if (!com_numero)
                error("Os valores de um enum são só nomes, sem número por trás: escreva enum " + name_token.lexeme +
                      " { " + m.lexeme + ", ... } (para associar um número a cada valor, use um dict<" +
                      name_token.lexeme + ", i32>)", peek());
            com_numero = true;
            while (!check(TokenType::COMMA) && !check(TokenType::RBRACE) && !isAtEnd()) advance();
        }
    } while (match(TokenType::COMMA));
    consume(TokenType::RBRACE, "Esperado '}' ao fim do enum (os valores são separados por ',')");
    return std::make_unique<EnumDecl>(enum_token, name_token.lexeme, std::move(membros),
                                      std::move(tokens_membros));
}

// C4: error Nome;
StmtPtr Parser::parseErrorDeclaration() {
    Token error_token = advance();   // consome 'error'
    Token name_token  = consume(TokenType::IDENTIFIER,
                                "Esperado o nome do tipo de erro, ex.: error SaldoInsuficiente;");
    recusaParametrosTipo("error");   // N1
    consume(TokenType::SEMICOLON, "Esperado ';' após a declaração de erro");
    return std::make_unique<ErrorDecl>(error_token, name_token.lexeme);
}

// C4: try { ... } except (Tipo nome) { ... } ... [finally { ... }]
StmtPtr Parser::parseTryStatement() {
    Token try_token = advance();   // consome 'try'

    auto bloco = [&](const std::string& depois) -> StmtPtr {
        if (!check(TokenType::LBRACE)) {
            error("Bloco '{...}' obrigatório após '" + depois + "'.", peek());
            throw ParseError("Bloco obrigatório", peek());
        }
        return parseBlockStatement();
    };

    StmtPtr body = bloco("try");

    // Q7: catch (Java, C#, JavaScript) e rescue (Ruby): a mensagem diz o nome da Cinza, e a
    // cláusula é pulada inteira (um erro só)
    if (check(TokenType::IDENTIFIER) && (peek().lexeme == "catch" || peek().lexeme == "rescue")) {
        const Token onde = peek();
        error("A Cinza escreve 'except', não '" + onde.lexeme + "': except (ValueError e) { ... }", onde);
        while (check(TokenType::IDENTIFIER) && (peek().lexeme == "catch" || peek().lexeme == "rescue")) {
            advance();
            pulaParenteses();
            pulaBloco();
        }
        if (match(TokenType::KW_FINALLY)) bloco("finally");
        return std::make_unique<BlockStmt>(onde, std::vector<StmtPtr>{});
    }

    std::vector<ExceptClause> handlers;
    while (match(TokenType::KW_EXCEPT)) {
        Token except_token = previous();
        consume(TokenType::LPAREN, "Esperado '(' após 'except', ex.: except (ValueError e)");
        Token type_tok = peek();
        if (checkQualified()) type_tok.lexeme = parseQualifiedName();   // C5
        else type_tok = consume(TokenType::IDENTIFIER,
                                "Esperado o tipo do erro, ex.: except (ValueError e)");
        Token var_tok  = consume(TokenType::IDENTIFIER,
                                 "Esperado o nome do erro, ex.: except (ValueError e)");
        consume(TokenType::RPAREN, "Esperado ')' após 'except (Tipo nome'");
        handlers.push_back({type_tok.lexeme, var_tok.lexeme, except_token, bloco("except")});
    }

    StmtPtr finally_block = nullptr;
    if (match(TokenType::KW_FINALLY)) finally_block = bloco("finally");

    if (handlers.empty() && !finally_block) {
        error("'try' precisa de pelo menos um 'except' ou um 'finally'.", try_token);
        throw ParseError("try incompleto", try_token);
    }

    return std::make_unique<TryStmt>(try_token, std::move(body), std::move(handlers),
                                     std::move(finally_block));
}

// C3: struct Nome { campos... }  — só campos, sem métodos e sem bloco pub
StmtPtr Parser::parseStructDeclaration() {
    const size_t inicio = current;   // N5: o struct genérico guarda os próprios tokens
    Token struct_token = advance(); // consome 'struct'

    Token name_token = consume(TokenType::IDENTIFIER,
                               "Esperado nome do struct após 'struct'");
    std::vector<Token> type_params;   // N5: struct Par[A, B]
    if (check(TokenType::LBRACKET)) type_params = parseTypeParams(true);
    else if (check(TokenType::OP_LESS)) type_params = anguloNaDeclaracao("struct", name_token.lexeme, "{ ... }");

    if (check(TokenType::COLON)) {   // Q7: struct Q : Forma
        error("Um struct não cumpre interfaces: ele só tem campos, e uma interface exige métodos. Use uma "
              "class", peek());
        while (!check(TokenType::LBRACE) && !isAtEnd()) advance();
    }
    consume(TokenType::LBRACE, "Esperado '{' após nome do struct");
    DepthGuard struct_brace_guard{brace_depth};   // A9

    std::vector<ClassDecl::Field> fields;

    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        try {
            if (check(TokenType::KW_FN) || check(TokenType::KW_PUB)) {
                error("struct '" + name_token.lexeme + "' só pode ter campos: métodos e o "
                      "bloco 'pub' não são permitidos em struct (todos os campos já são "
                      "públicos). Use 'class' se precisar de métodos.", peek());
                // Q7: pula o método (ou o bloco pub) inteiro, para não virar um segundo erro, falso
                while (!check(TokenType::LBRACE) && !check(TokenType::RBRACE) && !isAtEnd()) advance();
                pulaBloco();
                continue;
            }
            if (checkFieldStart()) {
                fields.push_back(parseFieldDeclaration(true));
            } else if (check(TokenType::TYPE_VOID)) {   // Q1e
                error("'void' só é usado como tipo de retorno de função (-> void); um campo não pode ser "
                      "void", peek());
                synchronize();
            } else {
                error("Membro de struct inválido: esperado um campo (tipo nome = valor;)");
                synchronize();
            }
        } catch (const ParseError&) {
            synchronize();
        }
    }

    consume(TokenType::RBRACE, "Esperado '}' para fechar o struct");

    auto st = std::make_unique<StructDecl>(struct_token, name_token.lexeme, std::move(fields));
    if (!type_params.empty()) {
        st->type_params = std::move(type_params);
        st->fonte.assign(tokens.begin() + static_cast<std::ptrdiff_t>(inicio),
                         tokens.begin() + static_cast<std::ptrdiff_t>(current));
    }
    return st;
}

// ============================================================================
// MAIN PARSE METHOD
// ============================================================================

Program Parser::parse() {
    std::vector<StmtPtr> statements;

    // Q1f: module a.b; — antes de tudo
    std::vector<std::string> module_path;
    Token module_token{};
    if (check(TokenType::KW_MODULE)) {
        try {
            module_token = advance();
            module_path.push_back(consume(TokenType::IDENTIFIER,
                                          "Esperado o nome do módulo após 'module', ex.: module util.texto;").lexeme);
            while (match(TokenType::DOT))
                module_path.push_back(consume(TokenType::IDENTIFIER, "Esperado nome após '.' no nome do módulo").lexeme);
            consume(TokenType::SEMICOLON, "Esperado ';' após o nome do módulo");
        } catch (const ParseError&) {
            synchronize();
        }
    }

    // C5: imports vêm antes de tudo (o parser precisa dos apelidos)
    std::vector<ImportDecl> imports;
    while (check(TokenType::KW_IMPORT) || checkImportDeOutraLinguagem()) {
        try {
            if (!check(TokenType::KW_IMPORT)) {   // Q7: from x import y, using x, require x
                const Token onde = peek();
                // o caminho do módulo (até o import do from, ou o ';') e o último trecho dele, o apelido
                std::string mod, ultimo;
                for (size_t i = current + 1; i < tokens.size() && tokens[i].type != TokenType::KW_IMPORT &&
                                             tokens[i].type != TokenType::SEMICOLON; ++i) {
                    mod += tokens[i].lexeme;
                    if (tokens[i].type == TokenType::IDENTIFIER) ultimo = tokens[i].lexeme;
                }
                importDeOutraForma("A Cinza escreve 'import " + mod + ";', e usa os nomes do módulo pelo apelido: " +
                                   ultimo + ".Nome", onde);
                continue;
            }
            ImportDecl d = parseImport();
            if (!d.path.empty()) imports.push_back(std::move(d));
        } catch (const ParseError&) {
            synchronize();
        }
    }
    // Q7: um import fora do lugar ainda dá o apelido às linhas de cima, que senão dariam erros em
    // cascata antes do erro do import
    {
        int nivel = 0;
        for (size_t i = current; i < tokens.size(); ++i) {
            if (tokens[i].type == TokenType::LBRACE) ++nivel;
            else if (tokens[i].type == TokenType::RBRACE) --nivel;
            else if (nivel == 0 && tokens[i].type == TokenType::KW_IMPORT) {
                std::string apelido;
                size_t j = i + 1;
                while (j < tokens.size() && tokens[j].type != TokenType::SEMICOLON) {
                    if (tokens[j].type == TokenType::IDENTIFIER) apelido = tokens[j].lexeme;
                    ++j;
                }
                if (!apelido.empty()) module_aliases.insert(apelido);
            }
        }
    }
    
    while (!isAtEnd()) {
        try {
            if (check(TokenType::KW_IMPORT)) {
                error("'import' deve vir no início do arquivo, antes das declarações.", peek());
                while (!check(TokenType::SEMICOLON) && !isAtEnd()) advance();   // Q7: só o import
                match(TokenType::SEMICOLON);
                continue;
            }
            if (check(TokenType::KW_MODULE)) {   // Q1f
                error("'module' vem antes de tudo no arquivo (antes dos imports), e só uma vez.", peek());
                throw ParseError("module fora do início", peek());
            }

            // Q7 (apêndice C): uma função ou uma classe declarada como em outras linguagens
            if (std::string msg = declaracaoDeOutraLinguagem(); !msg.empty()) {
                error(msg, peek());
                throw ParseError("declaração de outra linguagem", peek());
            }

            // C5: pub no nível superior exporta a declaração do módulo
            bool is_pub = false;
            // Q7: export (JavaScript, TypeScript), public (Java, C#): o pub da Cinza, e a declaração segue
            if (check(TokenType::IDENTIFIER) && (peek().lexeme == "export" || peek().lexeme == "public") &&
                current + 1 < tokens.size() &&
                (tokens[current + 1].type == TokenType::KW_FN || tokens[current + 1].type == TokenType::KW_CLASS ||
                 tokens[current + 1].type == TokenType::KW_STRUCT || tokens[current + 1].type == TokenType::KW_ENUM ||
                 tokens[current + 1].type == TokenType::KW_INTERFACE || tokens[current + 1].type == TokenType::KW_ERROR ||
                 tokens[current + 1].type == TokenType::KW_CONST)) {
                error("A Cinza escreve 'pub', não '" + peek().lexeme + "': pub " + tokens[current + 1].lexeme + " ...",
                      peek());
                advance();
                is_pub = true;
            } else if (match(TokenType::KW_PUB)) {
                is_pub = true;
                if (!check(TokenType::KW_FN) && !check(TokenType::KW_CLASS) &&
                    !check(TokenType::KW_STRUCT) && !check(TokenType::KW_ERROR) &&
                    !check(TokenType::KW_ENUM) && !check(TokenType::KW_INTERFACE) &&
                    !check(TokenType::KW_CONST) && !check(TokenType::KW_EXTERN)) {
                    error("'pub' no nível superior só vale antes de fn, class, struct, enum, "
                          "interface, error, const ou extern.", peek());
                    throw ParseError("pub inválido", peek());
                }
            }

            // Q15: extern fn f(...) -> T; — a assinatura de uma função da extensão em C++
            if (check(TokenType::KW_EXTERN)) {
                const Token ext = advance();
                if (!check(TokenType::KW_FN) && !check(TokenType::KW_CLASS)) {
                    error("'extern' só vale antes de fn ou class: extern fn nome(...) -> tipo; ou extern class "
                          "Nome { pub { ... } }", ext);
                    throw ParseError("extern sem fn", ext);
                }
                StmtPtr fn = check(TokenType::KW_CLASS) ? parseClassDeclaration(true)
                                                        : parseFunctionDeclaration(false, true);
                fn->is_pub = is_pub;
                statements.push_back(std::move(fn));
                continue;
            }

            StmtPtr stmt = parseStatement();
            if (!stmt) continue;
            stmt->is_pub = is_pub;

            // Fase 2.5: o nível superior é declarativo (program = declaration*).
            // Não há variáveis globais mutáveis nem comandos soltos: o programa
            // começa em fn main().
            auto* var = dynamic_cast<VarDeclStmt*>(stmt.get());
            if (var && !var->is_const) {
                error("Variável global '" + var->name + "' precisa ser 'const': não há "
                      "variáveis globais mutáveis. Use 'const' ou mova a declaração "
                      "para dentro de 'fn main()'.", var->token);
            } else if (!var &&
                       stmt->node_kind != NodeKind::FunctionDecl &&
                       stmt->node_kind != NodeKind::ClassDecl &&
                       stmt->node_kind != NodeKind::StructDecl &&
                       stmt->node_kind != NodeKind::EnumDecl &&
                       stmt->node_kind != NodeKind::InterfaceDecl &&
                       stmt->node_kind != NodeKind::ErrorDecl) {
                error("Comando solto no nível superior: aqui só são permitidas "
                      "declarações (fn, class, struct, enum, interface, error, const). Mova-o para dentro de 'fn main()'.",
                      stmt->token);
            } else {
                statements.push_back(std::move(stmt));
            }
        } catch (const ParseError& e) {
            // Erro já foi reportado, continuar
            synchronize();
        }
    }
    
    Program program(std::move(statements));
    program.imports = std::move(imports);
    program.module_path  = std::move(module_path);
    program.module_token = module_token;
    return program;
}

// Q7: from x import y (Python), using x (C#), require x (Ruby): no lugar do import
bool Parser::checkImportDeOutraLinguagem() const {
    if (!check(TokenType::IDENTIFIER) || current + 1 >= tokens.size() ||
        tokens[current + 1].type != TokenType::IDENTIFIER)
        return false;
    const std::string& w = peek().lexeme;
    if (w == "from") {
        for (size_t i = current + 1; i < tokens.size() && tokens[i].type != TokenType::SEMICOLON; ++i)
            if (tokens[i].type == TokenType::KW_IMPORT) return true;
        return false;
    }
    if (w == "using" || w == "require") {
        size_t i = current + 2;
        while (i + 1 < tokens.size() && tokens[i].type == TokenType::DOT &&
               tokens[i + 1].type == TokenType::IDENTIFIER)
            i += 2;
        return i < tokens.size() && tokens[i].type == TokenType::SEMICOLON;
    }
    return false;
}

std::string Parser::declaracaoDeOutraLinguagem() const {
    if (current + 1 >= tokens.size()) return "";
    const Token& t  = tokens[current];
    const Token& t1 = tokens[current + 1];
    const Token* t2 = current + 2 < tokens.size() ? &tokens[current + 2] : nullptr;
    const bool nome_e_parenteses = t1.type == TokenType::IDENTIFIER && t2 && t2->type == TokenType::LPAREN;
    const std::string& w = t.lexeme;
    // def f(...) (Python, Ruby), function (JavaScript, PHP), func (Go, Swift), fun (Kotlin)
    if (t.type == TokenType::IDENTIFIER && (w == "def" || w == "function" || w == "func" || w == "fun") &&
        nome_e_parenteses)
        return "A Cinza declara funções com fn: fn " + t1.lexeme + "(...) { ... }";
    if (t.type == TokenType::IDENTIFIER && w == "async" &&
        (t1.type == TokenType::KW_FN || t1.lexeme == "function" || t1.lexeme == "def"))
        return "A Cinza não tem async: as funções rodam uma de cada vez (não há concorrência na linguagem)";
    if (t.type == TokenType::IDENTIFIER && t1.type == TokenType::KW_CLASS) {
        if (w == "abstract")
            return "Não há classe abstrata: para um contrato sem implementação, use uma interface "
                   "(interface Forma { fn area() -> f64; })";
        if (w == "sealed" || w == "open" || w == "final" || w == "data" || w == "partial" || w == "static")
            return "Não há '" + w + "' antes de class: a Cinza não tem herança, e uma classe se declara só "
                   "com class Nome { ... }";
    }
    // void main(), int soma(...), Ponto cria(...): o tipo antes do nome, como em C, C++, Java e C#
    if (nome_e_parenteses) {
        if (t.type == TokenType::TYPE_VOID)
            return "A Cinza declara funções com fn: fn " + t1.lexeme + "(...) { ... } (sem retorno, o tipo "
                   "não se escreve)";
        std::string tipo;
        switch (t.type) {
            case TokenType::TYPE_I32: case TokenType::TYPE_I64: case TokenType::TYPE_F32:
            case TokenType::TYPE_F64: case TokenType::TYPE_STRING: case TokenType::TYPE_BOOL:
                tipo = w; break;
            case TokenType::IDENTIFIER:
                tipo = w == "int" ? "i32" : w == "long" ? "i64" : w == "float" ? "f32" :
                       w == "double" ? "f64" : w == "boolean" ? "bool" : w == "String" ? "string" : w;
                break;
            default: break;
        }
        if (!tipo.empty())
            return "A Cinza declara funções com fn, e o tipo de retorno vem depois: fn " + t1.lexeme +
                   "(...) -> " + tipo + " { ... }";
    }
    return "";
}

void Parser::importDeOutraForma(const std::string& msg, const Token& onde) {
    error(msg, onde);
    // o apelido que o leitor quis: o último nome do caminho (antes do import, no from), ou o do as
    std::string apelido, apelido_as;
    bool depois_do_as = false, depois_do_import = false;
    while (!check(TokenType::SEMICOLON) && !isAtEnd() && peek().line == onde.line) {
        const Token& t = peek();
        if (t.type == TokenType::KW_AS) {
            depois_do_as = true;
        } else if (t.type == TokenType::KW_IMPORT) {
            depois_do_import = true;
        } else if (t.type == TokenType::IDENTIFIER) {
            if (depois_do_as) apelido_as = t.lexeme;
            else if (!depois_do_import && t.lexeme != "cinza" && t.lexeme != onde.lexeme) apelido = t.lexeme;
        } else if (t.type == TokenType::STRING_LITERAL) {   // "util/texto.cinza" → texto
            std::string s;
            for (char c : t.lexeme) if (c != '"') s += c;
            if (auto b = s.find_last_of("/\\"); b != std::string::npos) s = s.substr(b + 1);
            if (auto q = s.find('.'); q != std::string::npos) s = s.substr(0, q);
            if (!s.empty()) apelido = s;
        }
        advance();
    }
    match(TokenType::SEMICOLON);
    const std::string& a = apelido_as.empty() ? apelido : apelido_as;
    if (!a.empty()) module_aliases.insert(a);
}

// C5: import a.b.c [as x];
ImportDecl Parser::parseImport() {
    Token import_token = advance();   // consome 'import'
    ImportDecl decl;
    decl.token = import_token;
    // Q7: import ./x, import ../x, import "x.cinza"
    if (check(TokenType::DOT) || check(TokenType::OP_DIVIDE) || check(TokenType::STRING_LITERAL)) {
        importDeOutraForma("O import parte da raiz do projeto, com '.' entre as pastas e sem a extensão: "
                           "import util.texto; (não há import relativo, com ./ ou ../, nem o caminho entre aspas)",
                           peek());
        return decl;
    }
    decl.path.push_back(consume(TokenType::IDENTIFIER,
                                "Esperado o nome do módulo após 'import', ex.: import util.texto;").lexeme);
    while (match(TokenType::DOT)) {
        if (check(TokenType::OP_MULTIPLY)) {   // Q7: import x.* (Java, Python)
            const Token onde = peek();
            importDeOutraForma("Não há import de tudo ('*'): importe o módulo (import " + decl.path[0] +
                               ";) e use os nomes pelo apelido (" + decl.path.back() + ".Nome)", onde);
            module_aliases.insert(decl.path.back());
            return decl;
        }
        decl.path.push_back(consume(TokenType::IDENTIFIER,
                                    "Esperado nome após '.' no caminho do módulo").lexeme);
    }
    if (check(TokenType::OP_DIVIDE)) {   // Q7: import util/texto
        importDeOutraForma("O caminho do import separa as pastas com '.', não com '/': import util.texto;", peek());
        return decl;
    }
    decl.alias = decl.path.back();
    if (match(TokenType::KW_AS))
        decl.alias = consume(TokenType::IDENTIFIER, "Esperado o apelido após 'as'").lexeme;
    consume(TokenType::SEMICOLON, "Esperado ';' após o import");

    if (module_aliases.count(decl.alias)) {
        // Q7: sem a exceção, que fazia o synchronize pular o import seguinte (e os usos dele davam
        // erros em cascata)
        error("Apelido de módulo '" + decl.alias + "' repetido: use 'as' para dar outro nome.",
              import_token);
        return decl;
    }
    module_aliases.insert(decl.alias);
    return decl;
}

// C5: `apelido.nome`, com apelido vindo de um import deste arquivo
bool Parser::checkQualified() const {
    return check(TokenType::IDENTIFIER) && module_aliases.count(peek().lexeme) &&
           current + 2 < tokens.size() &&
           tokens[current + 1].type == TokenType::DOT &&
           isWord(tokens[current + 2]);
}

// C6: depois de `apelido.` vale também palavra-chave (Random.i32, Random.f64):
// ali não há ambiguidade, só pode ser um nome do módulo
bool Parser::isWord(const Token& tok) {
    if (tok.type == TokenType::IDENTIFIER) return true;
    const std::string& l = tok.lexeme;
    if (l.empty() || !(std::isalpha(static_cast<unsigned char>(l[0])) || l[0] == '_')) return false;
    for (unsigned char c : l)
        if (!std::isalnum(c) && c != '_') return false;
    return true;
}

std::string Parser::parseQualifiedName() {
    std::string alias = advance().lexeme;
    advance();   // '.'
    return alias + "." + advance().lexeme;
}

StmtPtr Parser::parseGenericCopy(std::vector<Token> tokens, const std::set<std::string>& apelidos,
                                 std::string& erro, Token& erro_tok) {
    Parser p(std::move(tokens));
    p.module_aliases = apelidos;
    p.silencioso     = true;
    StmtPtr fn;
    try {
        // N5: a cópia de um struct genérico começa por 'struct'; Q1a: a de uma classe, por 'class'
        fn = p.check(TokenType::KW_STRUCT) ? p.parseStructDeclaration()
           : p.check(TokenType::KW_CLASS)  ? p.parseClassDeclaration()
           : p.check(TokenType::KW_INTERFACE) ? p.parseInterfaceDeclaration()
                                           : p.parseFunctionDeclaration(false);
    } catch (const ParseError& e) {
        if (p.primeiro_erro.empty()) { p.primeiro_erro = e.what(); p.primeiro_erro_tok = e.error_token; }
    }
    if (!fn || p.has_errors || !p.isAtEnd()) {
        erro     = p.primeiro_erro.empty() ? "a declaração não termina no '}' do corpo"
                                           : p.primeiro_erro;
        erro_tok = p.primeiro_erro.empty() ? p.peek() : p.primeiro_erro_tok;
        return nullptr;
    }
    return fn;
}

} // namespace cinza
