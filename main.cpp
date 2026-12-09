#include "lexer.h"
#include "parser.h"
#include "ast.h"
#include "semantic.h"
#include "module_loader.h"
#include "plataforma.h"
#include "versao.h"
#include "formatador.h"
#include "pacotes.h"       // Q10: cinza add/remove/get
#include "lsp/servidor.h"
#include "rodar.h"         // Q13: o backend único (o cinzac, num cache)
#include "extensao_cmd.h"  // Q15: cinza ext init / build
#include <cctype>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <new>

using namespace cinza;

// Função para ler arquivo
// Binário, como os módulos (o léxico trata \r\n), e com o nome em UTF-8
std::string readFile(const std::string& filename) {
    std::ifstream file(caminhoUtf8(filename), std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Erro ao abrir arquivo: " + filename);
    }

    // A12: lê o arquivo inteiro de uma vez (antes: linha a linha, com uma
    // concatenação por linha e um '\n' a mais no fim)
    std::ostringstream content;
    content << file.rdbuf();
    return content.str();
}

// Função auxiliar para converter TokenType em string legível
std::string tokenTypeToString(TokenType type) {
    switch (type) {
        case TokenType::INTEGER_LITERAL: return "INTEGER_LITERAL";
        case TokenType::STRING_LITERAL: return "STRING_LITERAL";
        case TokenType::F32_LITERAL: return "F32_LITERAL";
        case TokenType::F64_LITERAL: return "F64_LITERAL";
        case TokenType::IDENTIFIER: return "IDENTIFIER";
        
        case TokenType::KW_FN: return "KW_FN";
        case TokenType::KW_RETURN: return "KW_RETURN";
        case TokenType::KW_IF: return "KW_IF";
        case TokenType::KW_ELSE: return "KW_ELSE";
        case TokenType::KW_WHILE: return "KW_WHILE";
        case TokenType::KW_FOR: return "KW_FOR";
        case TokenType::KW_IN: return "KW_IN";
        case TokenType::KW_TRUE: return "KW_TRUE";
        case TokenType::KW_FALSE: return "KW_FALSE";
        case TokenType::KW_CLASS: return "KW_CLASS";
        case TokenType::KW_STRUCT: return "KW_STRUCT";
        case TokenType::KW_ENUM:   return "KW_ENUM";
        case TokenType::KW_INTERFACE: return "KW_INTERFACE";
        case TokenType::KW_PUB:   return "KW_PUB";
        case TokenType::KW_NEW:   return "KW_NEW";
        case TokenType::KW_CONST: return "KW_CONST";
        case TokenType::KW_SELF:  return "KW_SELF";
        case TokenType::KW_NULL:  return "KW_NULL";
        case TokenType::KW_YIELD: return "KW_YIELD";
        case TokenType::KW_MODULE: return "KW_MODULE";
        case TokenType::KW_EXTERN: return "KW_EXTERN";
        case TokenType::KW_RESERVADA: return "KW_RESERVADA";
        
        case TokenType::TYPE_I32: return "TYPE_I32";
        case TokenType::TYPE_I64: return "TYPE_I64";
        case TokenType::TYPE_F32: return "TYPE_F32";
        case TokenType::TYPE_F64: return "TYPE_F64";
        case TokenType::TYPE_STRING: return "TYPE_STRING";
        case TokenType::TYPE_BOOL: return "TYPE_BOOL";
        case TokenType::TYPE_VOID: return "TYPE_VOID";
        case TokenType::TYPE_DICT: return "TYPE_DICT";
        case TokenType::TYPE_LIST: return "TYPE_LIST";
        case TokenType::TYPE_VAR: return "TYPE_VAR";
        case TokenType::TYPE_PAIR: return "TYPE_PAIR";
        
        case TokenType::OP_PLUS: return "OP_PLUS";
        case TokenType::OP_MINUS: return "OP_MINUS";
        case TokenType::OP_MULTIPLY: return "OP_MULTIPLY";
        case TokenType::OP_DIVIDE: return "OP_DIVIDE";
        case TokenType::OP_MODULO: return "OP_MODULO";
        case TokenType::OP_ASSIGN: return "OP_ASSIGN";
        case TokenType::OP_EQUAL: return "OP_EQUAL";
        case TokenType::OP_NOT_EQUAL: return "OP_NOT_EQUAL";
        case TokenType::OP_LESS: return "OP_LESS";
        case TokenType::OP_LESS_EQUAL: return "OP_LESS_EQUAL";
        case TokenType::OP_GREATER: return "OP_GREATER";
        case TokenType::OP_GREATER_EQUAL: return "OP_GREATER_EQUAL";
        case TokenType::OP_AND: return "OP_AND";
        case TokenType::OP_OR: return "OP_OR";
        case TokenType::OP_NOT: return "OP_NOT";
        case TokenType::OP_ARROW: return "OP_ARROW";
        case TokenType::OP_PLUS_ASSIGN:     return "OP_PLUS_ASSIGN";
        case TokenType::OP_MINUS_ASSIGN:    return "OP_MINUS_ASSIGN";
        case TokenType::OP_MULTIPLY_ASSIGN: return "OP_MULTIPLY_ASSIGN";
        case TokenType::OP_DIVIDE_ASSIGN:   return "OP_DIVIDE_ASSIGN";
        case TokenType::OP_MODULO_ASSIGN:   return "OP_MODULO_ASSIGN";
        case TokenType::KW_BREAK:           return "KW_BREAK";
        case TokenType::KW_CONTINUE:        return "KW_CONTINUE";
        case TokenType::KW_TRY:             return "KW_TRY";
        case TokenType::KW_EXCEPT:          return "KW_EXCEPT";
        case TokenType::KW_FINALLY:         return "KW_FINALLY";
        case TokenType::KW_THROW:           return "KW_THROW";
        case TokenType::KW_ERROR:           return "KW_ERROR";
        case TokenType::KW_IMPORT:          return "KW_IMPORT";
        case TokenType::KW_AS:              return "KW_AS";
        case TokenType::KW_CAST:            return "KW_CAST";
        
        case TokenType::LPAREN: return "LPAREN";
        case TokenType::RPAREN: return "RPAREN";
        case TokenType::LBRACE: return "LBRACE";
        case TokenType::RBRACE: return "RBRACE";
        case TokenType::LBRACKET: return "LBRACKET";
        case TokenType::RBRACKET: return "RBRACKET";
        case TokenType::COMMA: return "COMMA";
        case TokenType::SEMICOLON: return "SEMICOLON";
        case TokenType::DOT: return "DOT";
        case TokenType::COLON: return "COLON";
        case TokenType::QUESTION: return "QUESTION";
        
        case TokenType::END_OF_FILE: return "END_OF_FILE";
        case TokenType::UNKNOWN: return "UNKNOWN";
    }
    // sem default no switch: um token novo sem nome aqui é um aviso do compilador (-Wswitch), e não
    // um UNKNOWN_TYPE em silêncio no --tokens (revisão depois da seção S, achado T2)
    return "UNKNOWN_TYPE";
}

// Função para imprimir tokens formatados
void printTokens(const std::vector<Token>& tokens, bool verbose = false) {
    if (!verbose) {
        //std::cout << "✓ Análise léxica concluída: " << tokens.size() - 1 << " tokens gerados\n";
        return;
    }
    
    std::cout << "\n" << std::string(80, '=') << "\n";
    std::cout << "ANÁLISE LÉXICA - LINGUAGEM CINZA\n";
    std::cout << std::string(80, '=') << "\n\n";
    
    std::cout << std::left 
              << std::setw(5) << "Ln" 
              << std::setw(5) << "Col" 
              << std::setw(25) << "Tipo"
              << std::setw(30) << "Lexema"
              << "Valor"
              << "\n";
    std::cout << std::string(80, '-') << "\n";
    
    for (const auto& token : tokens) {
        if (token.type == TokenType::END_OF_FILE) {
            //std::cout << "\n" << std::string(80, '-') << "\n";
            //td::cout << "FIM DA ANÁLISE - Total de tokens: " << tokens.size() - 1 << "\n";
            //std::cout << std::string(80, '=') << "\n";
            break;
        }
        
        std::cout << std::left 
                  << std::setw(5) << token.line
                  << std::setw(5) << token.column;
        
        std::cout << std::setw(25) << tokenTypeToString(token.type);
        
        std::string displayLexeme = token.lexeme;
        if (displayLexeme.length() > 28) {
            displayLexeme = displayLexeme.substr(0, 25) + "...";
        }
        std::cout << std::setw(30) << ("'" + displayLexeme + "'");
        
    // Remove BOOL_LITERAL dos casos (v2.00 #16 - não existe mais)
    switch (token.type) {
            case TokenType::INTEGER_LITERAL:
                std::cout << token.value.int_value;
                break;
            case TokenType::F32_LITERAL:
            case TokenType::F64_LITERAL:
                std::cout << token.value.double_value;
                break;
            case TokenType::KW_TRUE:
            case TokenType::KW_FALSE:
                std::cout << (token.value.bool_value ? "true" : "false");
                break;
            default:
                break;
        }
        
        std::cout << "\n";
    }
}

// A10: exceção C++ inesperada nunca chega crua ao usuário
void reportInternalError(const std::string& detalhe) {
    std::cerr << "\n✗ Erro interno do compilador: " << detalhe << "\n"
              << "  Isso é um bug do Cinza, não do seu programa. Por favor, reporte-o\n"
              << "  junto com o arquivo .cinza que causou o erro.\n";
}

void printHelp() {
    std::cout << "Cinza - roda um programa (compilado pelo cinzac, num cache) e as ferramentas da linguagem\n\n";
    std::cout << "Uso:\n";
    std::cout << "  cinza [opções] <arquivo.cinza> [argumentos para main...]\n\n";
    std::cout << "Opções:\n";
    std::cout << "  --tokens, -t     Exibe tokens detalhados\n";
    std::cout << "  --ast, -a        Exibe a árvore sintática (AST)\n";
    std::cout << "  --version        Mostra a versão da linguagem e do cinza\n";
    std::cout << "  fmt [--check] arquivo...  Formata os arquivos (o estilo da Cinza; --check só confere)\n";
    std::cout << "  init [pasta]     Cria o czm.mod: a pasta vira a raiz de um projeto (os imports partem dela)\n";
    std::cout << "  add <url> [versão] [as nome] [--nativo]   Adiciona um pacote git ao czm.mod (sem versão: a\n"
                 "                   última tag; --nativo: aceita o código C++ de um pacote com extensão)\n";
    std::cout << "  add <./caminho> [as nome]      Adiciona uma dependência local\n";
    std::cout << "  remove <nome>    Tira a dependência do czm.mod\n";
    std::cout << "  get              Escolhe as versões, baixa os pacotes git para o cache e grava o czm.lock\n";
    std::cout << "  ext init <nome>  Cria um projeto de extensão em C++ (o contrato, o C++ pelo SDK, um teste)\n";
    std::cout << "  ext build        Compila o C++ do projeto da extensão em nativo/ (o compilador do sistema;\n"
                 "                   sem os símbolos, a menos que se peça --depuracao)\n";
    std::cout << "  ext build --empacotar <versão>\n"
                 "                   E empacota a pasta nativo/ em dist/, para o release do pacote\n";
    std::cout << "  --lsp            O servidor de linguagem (LSP), pela entrada e saída padrão\n";
    std::cout << "  --help, -h       Exibe esta ajuda\n\n";
    std::cout << "Exemplo:\n";
    std::cout << "  cinza --ast exemplo.cinza\n";
    std::cout << "  cinza prog.cinza a b     (main(list<string> args) recebe [\"a\", \"b\"])\n\n";
    std::cout << "O executável fica no cache (~/.cinza/cache, ou a pasta de CINZA_CACHE) e roda de novo sem\n";
    std::cout << "compilar enquanto nenhum arquivo do programa mudar. O cinzac fica ao lado do cinza (ou em\n";
    std::cout << "CINZA_CINZAC); para gerar o executável e entregar: cinzac -O2 prog.cinza -o prog\n\n";
}

static int principal(int argc, char* argv[]);

// Q1f: cinza init [pasta] — cria o czm.mod, o marcador da raiz do projeto; Q10: com o nome do
// projeto (o da pasta, se for um nome válido) e a versão da linguagem
static int iniciaProjeto(const std::vector<std::string>& args) {
    namespace fs = std::filesystem;
    if (args.size() > 3) {
        std::cerr << "Uso: cinza init [pasta]\n";
        return 2;
    }
    const fs::path pasta = caminhoUtf8(args.size() == 3 ? args[2] : ".");
    std::error_code ec;
    if (!fs::is_directory(pasta, ec)) {
        std::cerr << "cinza init: a pasta '" << textoCaminho(pasta) << "' não existe\n";
        return 1;
    }
    const fs::path arquivo = pasta / "czm.mod";
    if (fs::exists(arquivo, ec)) {
        std::cerr << "cinza init: '" << textoCaminho(arquivo) << "' já existe: a pasta já é a raiz de um projeto\n";
        return 1;
    }
    std::string nome = textoCaminho(fs::absolute(pasta, ec).lexically_normal().filename());
    if (nome.empty()) nome = textoCaminho(fs::absolute(pasta, ec).lexically_normal().parent_path().filename());
    bool valido = !nome.empty() && (std::isalpha(static_cast<unsigned char>(nome[0])) || nome[0] == '_');
    for (char c : nome) valido = valido && (std::isalnum(static_cast<unsigned char>(c)) || c == '_');
    const std::string versao = CINZA_VERSAO;
    std::ofstream out(arquivo, std::ios::binary);
    out << "// czm.mod: esta pasta é a raiz de um projeto Cinza (os imports partem dela)\n";
    // revisão bruta, item 32: um nome de pasta que não é um nome de projeto (meu-app, 2024, ação)
    // fica de fora, com o aviso e a linha comentada no czm.mod — o projeto principal pode ficar sem
    // nome, mas um pacote precisa dele (ou de um 'as' em quem o usa)
    if (valido) out << "projeto " << nome << "\n";
    else out << "// projeto nome   (o nome da pasta, '" << nome << "', não é um nome de projeto: letras, dígitos e _)\n";
    out << "cinza " << versao.substr(0, versao.rfind('.')) << "\n";
    if (!out) {
        std::cerr << "cinza init: não foi possível criar '" << textoCaminho(arquivo) << "'\n";
        return 1;
    }
    std::cout << "projeto criado: " << textoCaminho(arquivo) << "\n";
    if (!valido)
        std::cerr << "cinza init: aviso: o nome da pasta ('" << nome << "') não é um nome de projeto (letras, dígitos "
                     "e _, sem começar por dígito): o czm.mod ficou sem 'projeto'. Para um programa, tudo bem; para "
                     "um pacote, escreva 'projeto nome' nele\n";
    return 0;
}

// Q6: cinza fmt [--check] arquivo... | cinza fmt -   (o formatador, formatador.h)
//   arquivos: reescreve os que mudam e mostra os nomes; --check: só mostra, e sai com 1 se algum
//   precisa ser formatado; -: lê a entrada e escreve o resultado na saída (para o editor)
static int formatar(const std::vector<std::string>& args) {
    bool conferir = false;
    std::vector<std::string> arquivos;
    for (std::size_t i = 2; i < args.size(); ++i) {
        if (args[i] == "--check") conferir = true;
        else arquivos.push_back(args[i]);
    }
    if (arquivos.empty()) {
        std::cerr << "Uso: cinza fmt [--check] arquivo.cinza...   |   cinza fmt -  (entrada → saída)\n";
        return 1;
    }
    int codigo = 0;
    for (const std::string& a : arquivos) {
        std::string fonte;
        if (a == "-") {
            entradaESaidaBinarias();   // os fins de linha passam como estão
            std::cout.flush();
            std::ostringstream s;
            s << std::cin.rdbuf();
            fonte = s.str();
        } else {
            std::ifstream f(caminhoUtf8(a), std::ios::binary);
            if (!f) {
                std::cerr << a << ": não foi possível abrir o arquivo\n";
                codigo = 1;
                continue;
            }
            std::ostringstream s;
            s << f.rdbuf();
            fonte = s.str();
        }
        std::string saida, erro;
        if (!formata(fonte, saida, erro)) {
            std::cerr << a << ": " << erro << "\n";
            codigo = 1;
            continue;
        }
        if (a == "-") {
            std::cout << saida;
            continue;
        }
        if (saida == fonte) continue;
        std::cout << a << "\n";
        if (conferir) {
            codigo = 1;
            continue;
        }
        std::ofstream f(caminhoUtf8(a), std::ios::binary | std::ios::trunc);
        f << saida;
        if (!f) {
            std::cerr << a << ": não foi possível gravar o arquivo\n";
            codigo = 1;
        }
    }
    return codigo;
}

// A6/Q4: a pilha de 64 MB em todo sistema (plataforma.h)
#ifdef _WIN32
// Revisão bruta, item 20: o CRT de alguns MinGW-w64 (o do winlibs) expande curingas nos argumentos
// ("*" virava a lista de arquivos da pasta e um "?" sem par sumia) — sem shell, um argumento vai
// como está (spec 6.2 e 7.4), como nos programas que o cinzac gera
extern "C" {
int _dowildcard = 0;
}
#endif

int main(int argc, char* argv[]) { return comPilhaGrande(principal, argc, argv); }

static int principal(int argc, char* argv[]) {
    // A12: iostreams sem sincronizar com stdio (o programa não usa printf).
    // cerr continua "tied" a cout, então a saída do programa sai antes de
    // qualquer mensagem de erro.
    std::ios::sync_with_stdio(false);

    // UTF-8 no console e, no Windows, sem a janela de relatório de erro (P2): se o
    // processo cair, termina na hora em vez de ficar preso segurando o cinza.exe
    preparaConsole();
    // Revisão bruta, item 3: o cinzac, o programa compilado, o git e o curl morrem com o cinza
    vinculaFilhos();

    if (argc < 2) {
        printHelp();
        return 1;
    }
    
    // Parse argumentos
    // Fase 2.5: opções do cinza vêm ANTES do arquivo; tudo o que vem
    // depois dele vai para main(list<string> args)
    std::string filename;
    std::vector<std::string> program_args;
    bool show_tokens = false;
    bool show_ast = false; // por padrão NÃO mostra AST

    // Em UTF-8 também no Windows: o nome do arquivo e o que vai para main(args)
    const std::vector<std::string> argumentos = argumentosUtf8(argc, argv);
    if (argumentos.size() > 1 && argumentos[1] == "fmt") return formatar(argumentos);
    if (argumentos.size() > 1 && argumentos[1] == "init") return iniciaProjeto(argumentos);   // Q1f
    if (argumentos.size() > 1 && argumentos[1] == "ext")   // Q15: as extensões em C++
        return comandoExt(std::vector<std::string>(argumentos.begin() + 2, argumentos.end()));
    if (argumentos.size() > 1 && (argumentos[1] == "add" || argumentos[1] == "remove" || argumentos[1] == "get")) {
        const std::vector<std::string> resto(argumentos.begin() + 2, argumentos.end());   // Q10
        if (argumentos[1] == "add") return pacotes::comandoAdd(resto);
        if (argumentos[1] == "remove") return pacotes::comandoRemove(resto);
        return pacotes::comandoGet(resto);
    }
    if (argumentos.size() > 1 && argumentos[1] == "--lsp") return lsp::rodaServidor();   // Q6
    for (size_t i = 1; i < argumentos.size(); i++) {
        const std::string& arg = argumentos[i];
        if (!filename.empty()) {
            program_args.push_back(arg);
            continue;
        }
        if (arg == "--help" || arg == "-h") {
            printHelp();
            return 0;
        } else if (arg == "--version") {
            std::cout << "cinza " CINZA_VERSAO "\n";
            return 0;
        } else if (arg == "--tokens" || arg == "-t") {
            show_tokens = true;
        } else if (arg == "--ast" || arg == "-a") {
            show_ast = true;
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "Erro: opção desconhecida '" << arg << "'.\n";
            printHelp();
            return 1;
        } else {
            filename = arg;
        }
    }
    
    if (filename.empty()) {
        std::cerr << "Erro: Nenhum arquivo fornecido.\n";
        printHelp();
        return 1;
    }
    
    // B6: o arquivo principal aparece nos diagnósticos como foi informado,
    // com '/' como separador (igual aos módulos)
    filename = textoCaminho(caminhoUtf8(filename));
    // Q13: o programa é compilado pelo cinzac e roda nativo; o front-end daqui só serve ao
    // --tokens e ao --ast, que mostram as fases antes de rodar
    if (!show_tokens && !show_ast) return rodaPrograma(filename, program_args);
    setMainFile(filename);

    // Arquivo inexistente é erro do usuário, não erro interno (A10)
    std::string code;
    try {
        code = readFile(filename);
    } catch (const std::exception&) {
        diagnostics().report("IOError", "não foi possível abrir o arquivo", SourceLocation{0, 0, 0});
        diagnostics().flush(std::cerr);
        return 1;
    }

    try {
        // ====================================================================
        // FASES 1 E 2: ANÁLISE LÉXICA E SINTÁTICA (principal e módulos, C5)
        // ====================================================================
        ModuleLoader loader;
        loader.on_main_tokens = [&](const std::vector<Token>& tokens) {
            printTokens(tokens, show_tokens);
        };
        if (!loader.load(filename, code)) {
            diagnostics().flush(std::cerr);   // B6: léxico, sintaxe e import
            return 1;
        }

        std::vector<Module>& modules = loader.ordered();
        Program& program = *modules.back().program;   // o principal vem por último

        // ====================================================================
        // FASE 3: ANÁLISE SEMÂNTICA
        // ====================================================================
        std::vector<ModuleUnit> units;
        for (auto& m : modules) units.push_back(ModuleUnit{m.program.get(), m.prefix, m.imports, m.native});

        SemanticAnalyzer analyzer;
        try {
            analyzer.analyze(units);
        } catch (const SemanticError& e) {
            diagnostics().report("SemanticError", e.message, e.loc, e.notes);   // B6, N2
            diagnostics().flush(std::cerr);
            return 1;
        }
        
        // ====================================================================
        // EXIBIR AST
        // ====================================================================
        if (show_ast) {
            std::cout << "\n" << std::string(80, '=') << "\n";
            std::cout << "ÁRVORE SINTÁTICA ABSTRATA (AST)\n";
            std::cout << std::string(80, '=') << "\n\n";
            std::cout << program.toString() << "\n";
            std::cout << std::string(80, '=') << "\n";
        }
        
        return rodaPrograma(filename, program_args);
    } catch (const std::bad_alloc&) {
        // memória esgotada não é bug do compilador: o programa pediu mais do que há
        std::cout.flush();
        std::cerr << "Erro fatal: memória insuficiente para continuar o programa\n";
        return 1;
    } catch (const std::exception& e) {
        // A10: erros da linguagem (léxico, sintaxe, semântica, runtime) já foram
        // tratados acima; qualquer outra exceção C++ (bad_variant_access,
        // out_of_range, ...) é bug do próprio compilador
        reportInternalError(e.what());
        return 1;
    } catch (...) {
        reportInternalError("exceção desconhecida");
        return 1;
    }
    
    return 0;
}
