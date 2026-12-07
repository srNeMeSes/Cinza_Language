#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace cinza {

// Todo texto da Cinza é UTF-8 (nomes de arquivo inclusive). No Windows o
// std::filesystem trabalha em UTF-16 e a conversão de um std::string comum usa a
// página de código do sistema: um nome com acento quebrava. Estas duas passam
// sempre por UTF-8.
std::filesystem::path caminhoUtf8(const std::string& s);
std::string           textoCaminho(const std::filesystem::path& p);   // com '/'

// Argumentos da linha de comando em UTF-8 (no Windows, argv vem na página de
// código do sistema, e um acento virava bytes inválidos)
std::vector<std::string> argumentosUtf8(int argc, char* argv[]);

// Variável de ambiente em UTF-8; false se não existir
bool ambienteUtf8(const char* nome, std::string& valor);

// Console em UTF-8 e, no Windows, sem a janela de relatório de erro (P2): um
// processo que cai termina na hora, em vez de ficar preso segurando o executável.
// Usado pelo cinza e pelos programas gerados pelo cinzac (cz_inicio).
void preparaConsole();

// Por que um programa não iniciou (executa)
enum class Partida { Ok, NaoAchou, ScriptDoCmd };

// Roda um programa (args[0]) com os argumentos, sem shell, esperando o fim; devolve o código de
// saída, ou -1 se não conseguiu iniciar. Argumentos em UTF-8.
//
// Revisão bruta (2026-12-04), itens 4 e 5 — toda execução de processo passa por aqui, com uma
// regra só: um nome sem pasta é procurado na pasta do executável em execução, nas do sistema
// (Windows) e nas pastas ABSOLUTAS do PATH — nunca na pasta atual (um git.exe plantado num
// projeto não roda). No Windows o executável achado é conferido pelo nome que o próprio Windows
// usa (sem os pontos e espaços do fim, sem fluxos ::$DATA): só .exe e .com rodam; um .bat/.cmd
// (que o Windows passaria ao cmd, com as regras de shell dele) não roda.
int executaProcesso(const std::vector<std::string>& args);

// O mesmo, com o código em `codigo` (no POSIX, morto por um sinal: 128 + o sinal) e false
// só se não conseguiu iniciar o programa (o motivo em `motivo`). Com `saida`, a saída padrão
// dele vem para ela, em bytes (a entrada e a saída de erro continuam as do terminal). Usado por
// Process (Q3).
// Com `pasta`, o programa roda nela (a pasta atual dele): o tar do Windows só abre caminhos na
// página de código ANSI, então o cinza passa a ele nomes relativos (revisão bruta, item 9).
bool executa(const std::vector<std::string>& args, int& codigo, std::string* saida = nullptr,
             Partida* motivo = nullptr, const std::string& pasta = "");

// Um script do cmd (.bat ou .cmd), pelo nome como o Windows o lê (pontos e espaços do fim e um
// fluxo ::$DATA não contam): o Process o recusa em todo sistema (spec 6.2)
bool ehScriptDoCmd(const std::string& programa);

// Revisão bruta, item 3: os processos que este processo iniciar morrem com ele, também os
// descendentes deles (no Windows, um Job Object que fecha com o processo; no Linux, o filho
// recebe SIGKILL quando o pai morre). Chamado no começo do cinza e do cinzac — não nos programas
// gerados (o Process de um programa segue as regras do sistema).
void vinculaFilhos();

// No POSIX: troca este processo pelo programa (execv), sem voltar — o cinza vira o programa, e
// matar um é matar o outro. Volta (com -1) só se não conseguiu; no Windows não existe (-1).
int substituiProcesso(const std::vector<std::string>& args);

// Revisão bruta, item 1: apaga o caminho e, se for uma pasta, todo o conteúdo — sem atravessar
// links: um link simbólico ou, no Windows, uma junção (qualquer ponto de reparse) é apagado ele
// mesmo, e o que ele aponta fica intacto. Arquivos somente leitura também saem. Um caminho que
// não existe não é erro; o primeiro erro fica em `ec` (e o resto continua sendo apagado).
void apagaArvore(const std::filesystem::path& p, std::error_code& ec);

// Todas as variáveis de ambiente, (nome, valor) em UTF-8 (Env.all)
std::vector<std::pair<std::string, std::string>> ambienteTodo();

// A6/Q4: roda f(argc, argv) com uma pilha de 64 MB, para a recursão do parser e do semântico em
// programas muito aninhados (2000 níveis). No Windows ela vem do ligador (-Wl,--stack); no POSIX,
// a pilha da thread principal é a do ulimit (8 MB, em geral), e f roda numa thread com 64 MB.
int comPilhaGrande(int (*f)(int, char**), int argc, char** argv);

// A entrada e a saída padrão sem tradução de fim de linha (no Windows, o modo texto troca \n por
// \r\n): o cinza fmt - e o servidor de linguagem passam os bytes como estão (Q6)
void entradaESaidaBinarias();

// Caminho do executável em execução, em UTF-8 (o cinzac acha a libcinzart ao lado)
std::string caminhoDoExecutavel();

// Instante da última modificação do arquivo, em segundos desde 1970 UTC;
// false se não conseguir ler
bool dataModificacao(const std::filesystem::path& p, std::int64_t& segundos);

// Revisão bruta, item 9 (a extensão é uma pasta, extensoes/DESENHO.md 6.5):
// - o instante da última modificação na precisão do sistema (100 ns no Windows, ns no POSIX),
//   só para comparar — o cinza e o cinzac, compilados com bibliotecas do C++ diferentes, leem o
//   mesmo número (o file_time_type de cada uma tem outra época);
// - a cópia de um arquivo que leva a data dele (um destino somente leitura é trocado também);
// - um caminho que é um link (simbólico ou, no Windows, qualquer ponto de reparse);
// - um link de pasta: no Windows, uma junção (não exige administrador nem o modo de
//   desenvolvedor); no POSIX, um link simbólico. O alvo é guardado pelo caminho absoluto.
bool instanteDoArquivo(const std::filesystem::path& p, std::int64_t& instante);
bool copiaArquivo(const std::filesystem::path& de, const std::filesystem::path& para, std::error_code& ec);
bool ehLink(const std::filesystem::path& p);
bool criaLinkDePasta(const std::filesystem::path& link, const std::filesystem::path& alvo, std::error_code& ec);

} // namespace cinza
