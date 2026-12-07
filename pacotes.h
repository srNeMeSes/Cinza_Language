#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace cinza::pacotes {

// ============================================================================
// PACOTES (Q10) — o czm.mod, o czm.lock, o cache e os comandos add/remove/get
//
// Um pacote é um projeto (uma pasta com czm.mod) num repositório git, pedido por uma tag semver
// (requer github.com/ana/json v1.2.0), ou uma pasta no disco (requer ../minha_lib). O
// `cinza get` escolhe uma versão de cada pacote git — a maior pedida na mesma major (seleção
// mínima, como no Go; majors diferentes são erro) —, baixa as que faltam pelo git instalado para
// o cache do usuário e grava o czm.lock (a versão, o commit e o hash do conteúdo de cada uma). A
// compilação só lê o czm.lock e o cache: nunca acessa a rede.
// ============================================================================

// Uma linha 'requer' do czm.mod
struct Requer {
    std::string origem;   // ../caminho (local) ou a URL do repositório (git)
    std::string versao;   // git: a tag (v1.2.0); local: vazio
    std::string nome;     // o 'as nome' (vazio: o nome declarado no czm.mod do pacote)
    bool        local = true;
    bool        nativo = false;   // Q15: a marca 'nativo' no fim da linha (o consentimento ao código C++)
    int         linha = 0;
};

// O czm.mod lido
struct Manifesto {
    std::string         nome;     // projeto nome (vazio: não declarado)
    std::string         nativo;   // Q15: 'nativo geo' — a extensão em C++ dos extern deste projeto
    int                 linha_nativo = 0;
    std::vector<Requer> requer;
};

// Lê o texto de um czm.mod; false com a mensagem e a linha do erro
bool leManifesto(const std::string& texto, Manifesto& m, std::string& erro, int& linha);

// Uma linha do czm.lock: o pacote git escolhido
struct Travado {
    std::string origem, versao, commit, hash;
};

// Lê o czm.lock da raiz do projeto (sem o arquivo: vazio e true)
bool leLock(const std::string& raiz, std::vector<Travado>& out, std::string& erro, int& linha);

// Q15, fase 5: a extensão de um pacote git com código nativo, numa plataforma — o pacote
// .tar.gz do release (`binario`, com o hash dele) ou a fonte compilada pelo cinza get (`fonte`)
struct TravadoNativo {
    std::string origem, versao, plataforma, modo, hash;
};
bool leLockNativos(const std::string& raiz, std::vector<TravadoNativo>& out, std::string& erro, int& linha);
// A pasta nativa de um pacote git no cache (ao lado da do pacote, fora do hash dele): a pasta da
// extensão, com a biblioteca e o que ela traz
std::string pastaNativaNoCache(const std::string& origem, const std::string& versao);
// "sha256-<hex>" do conteúdo de um arquivo (vazio se não existir)
std::string hashDoArquivo(const std::string& caminho);

// ── Revisão bruta, item 9: a extensão é uma pasta (extensoes/DESENHO.md 6.5) ──

// Os arquivos de uma pasta, em ordem do caminho relativo (com '/'): os links de arquivo são
// seguidos, os de pasta não. O cinzac copia exatamente estes, e a impressão é feita deles
struct ArquivoDaPasta {
    std::string   relativo, caminho;
    std::uintmax_t tamanho = 0;
    std::int64_t  instante = 0;   // instanteDoArquivo (plataforma.h)
};
std::vector<ArquivoDaPasta> arquivosDaPasta(const std::string& pasta);
// A impressão de uma pasta: "pasta-<hex>" do caminho, do tamanho e do instante de cada arquivo
// (vazio se a pasta não existir). Não lê o conteúdo: a pasta pode ter GB (o libtorch), e o cache
// do cinza e o selo a conferem a cada compilação
std::string impressaoDaPasta(const std::string& pasta);
// O selo que o cinza get grava ao lado da pasta nativa (<pasta>.selo): de onde ela veio (o hash
// do pacote do czm.lock, ou "fonte") e a impressão dela na instalação. Confere se as duas batem
bool seloConfere(const std::string& pasta, const std::string& origem);
// Um nome de entrada de um pacote (com '/'): relativo, sem '..', só ASCII visível e sem o que o
// Windows não aceita num nome de arquivo; false com o motivo
bool nomeDeEntradaValido(const std::string& nome, std::string& motivo);
// O pacote `arquivo` (relativo a `trabalho`): pelo tar do sistema, a lista das entradas é
// conferida antes de extrair — só arquivos e pastas comuns, com nomes válidos, sem repetição (nem
// pela caixa) — e, com `para` (relativo a `trabalho`, uma pasta que ainda não existe), extraído
// nela e conferido de novo no disco (nenhum link), com a biblioteca `nome`.dll/.so na raiz
bool conferePacote(const std::string& trabalho, const std::string& arquivo, std::string& erro);
bool extraiPacote(const std::string& trabalho, const std::string& arquivo, const std::string& para,
                  const std::string& nome, std::string& erro);

// A pasta do cache (CINZA_PACOTES, ou ~/.cinza/pacotes) e a de um pacote nele
std::string pastaDoCache();
std::string pastaNoCache(const std::string& origem, const std::string& versao);

// O hash do conteúdo de uma pasta (todos os arquivos, em ordem, menos .git): "sha256-<hex>"
std::string hashDaPasta(const std::string& pasta);

// Q13: o SHA-256 de um texto, em hexadecimal (o cache dos programas do cinza)
std::string sha256Hex(const std::string& dados);

// "v1.2.0" → {1, 2, 0}; false se não for uma tag semver
bool versao(const std::string& tag, int v[3]);

// Os comandos (args a partir do nome do comando); devolvem o código de saída
int comandoGet(const std::vector<std::string>& args);
int comandoAdd(const std::vector<std::string>& args);
int comandoRemove(const std::vector<std::string>& args);

} // namespace cinza::pacotes
