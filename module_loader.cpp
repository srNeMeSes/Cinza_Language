#include <cctype>
#include "module_loader.h"
#include "biblioteca.h"
#include "parser.h"
#include "source_files.h"
#include "plataforma.h"   // caminhos em UTF-8
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace cinza {

namespace {

std::string canonico(const fs::path& path) {
    std::error_code ec;
    fs::path c = fs::weakly_canonical(path, ec);
    return textoCaminho(ec ? fs::absolute(path) : c);
}

std::vector<ArquivoLido>& lidos() {   // Q13: o manifesto do cache do cinza (module_loader.h)
    static std::vector<ArquivoLido> v;
    return v;
}

// Q13: um arquivo procurado e não achado
void registraAusente(const fs::path& path) { lidos().push_back({canonico(path), ""}); }

bool lerArquivo(const fs::path& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return false;
    std::ostringstream content;
    content << file.rdbuf();
    out = content.str();
    lidos().push_back({canonico(path), pacotes::sha256Hex(out)});
    return true;
}

// Q10: o caminho para as mensagens: relativo à pasta atual quando der
std::string paraMostrar(const fs::path& p) {
    std::error_code ec;
    if (p.is_relative()) return textoCaminho(p.lexically_normal());
    fs::path rel = p.lexically_relative(fs::current_path(ec));
    if (!rel.empty() && rel.native().find(fs::path("..").native()) != 0) return textoCaminho(rel);
    return textoCaminho(p.lexically_normal());
}

} // namespace

void ModuleLoader::importError(const std::string& msg, const Token& tok) {
    diagnostics().report("ImportError", msg, tok.loc());   // B6
}

size_t ModuleLoader::nativeIndex(const NativeModule& nm) {
    const std::string chave = "<nativo>:" + nm.name;
    if (auto it = indices.find(chave); it != indices.end()) return it->second;
    Module mod;
    mod.canonical = chave;
    mod.display   = nm.name;
    mod.prefix    = nm.name;
    mod.program   = std::make_unique<Program>();
    mod.native    = &nm;
    indices[chave] = modules.size();
    modules.push_back(std::move(mod));
    return modules.size() - 1;
}

bool ModuleLoader::load(const std::string& main_path, const std::string& main_code) {
    raiz = projectRoot(main_path);
    size_t projeto = SEM_PROJETO;
    if (!raiz.empty()) {
        const long p = carregaProjeto(raiz);
        if (p < 0) return false;
        projeto = static_cast<size_t>(p);
    }
    return visit(main_path, main_path, &main_code, "", nullptr, projeto, "") >= 0;
}

// Q10: o czm.mod — uma declaração por linha, com comentários //: projeto nome, cinza 0.9,
// requer ../caminho [as nome], requer url v1.2.0 [as nome] (o leitor é o de pacotes.cpp)
long ModuleLoader::carregaProjeto(const std::string& raiz_projeto, bool do_cache) {
    const fs::path pasta = caminhoUtf8(raiz_projeto.empty() ? "." : raiz_projeto);
    const std::string canon = canonico(pasta);
    if (auto it = projeto_de.find(canon); it != projeto_de.end()) return static_cast<long>(it->second);

    Projeto proj;
    proj.raiz     = raiz_projeto;
    proj.do_cache = do_cache;
    const fs::path arquivo = pasta / "czm.mod";
    const std::string mostrado = paraMostrar(arquivo);
    proj.file_id = registerSourceFile(mostrado);
    auto erro = [&](const std::string& msg, int linha) {
        diagnostics().report("ImportError", msg, {proj.file_id, linha, 1});
        return -1L;
    };
    std::string texto;
    if (!lerArquivo(arquivo, texto)) return erro("não foi possível ler '" + mostrado + "'", 1);
    pacotes::Manifesto m;
    std::string msg;
    int linha = 0;
    if (!pacotes::leManifesto(texto, m, msg, linha)) return erro(msg, linha);
    proj.nome   = m.nome;
    proj.nativo = m.nativo;
    for (const auto& r : m.requer) {
        Dependencia d;
        d.origem = r.origem;
        d.versao = r.versao;
        d.nome   = r.nome;
        d.local  = r.local;
        d.nativo = r.nativo;
        d.linha  = r.linha;
        if (do_cache && d.local)
            return erro("um pacote git não pode ter dependências locais ('" + d.origem +
                        "'): fora da máquina do autor, o caminho não existe", d.linha);
        proj.deps.push_back(std::move(d));
    }

    const size_t idx = projetos.size();
    projetos.push_back(std::move(proj));
    projeto_de[canon] = idx;   // antes das dependências: um pacote que volta a este não lê de novo
    const int file_id = projetos[idx].file_id;
    auto erroDep = [&](const std::string& msg, int linha) {
        diagnostics().report("ImportError", msg, {file_id, linha, 1});
        return -1L;
    };

    for (size_t k = 0; k < projetos[idx].deps.size(); ++k) {
        const Dependencia d = projetos[idx].deps[k];
        fs::path raiz_dep;
        std::string versao_git;   // Q15: a do czm.lock
        std::error_code ec;
        if (d.local) {
            raiz_dep = (pasta / caminhoUtf8(d.origem)).lexically_normal();
            if (!fs::is_regular_file(raiz_dep / "czm.mod", ec))
                return erroDep("a dependência '" + d.origem + "' não é um projeto: não há '" +
                               paraMostrar(raiz_dep / "czm.mod") + "'", d.linha);
        } else {
            const std::string p = pastaGit(d, file_id, &versao_git);
            if (p.empty()) return -1;
            raiz_dep = caminhoUtf8(p);
        }
        const long sub = carregaProjeto(textoCaminho(raiz_dep), !d.local);
        if (sub < 0) return -1;
        if (!d.local) {   // Q15: a pasta nativa de um pacote git, no cache
            projetos[static_cast<size_t>(sub)].origem = d.origem;
            projetos[static_cast<size_t>(sub)].versao = versao_git;
        }
        // Q15: o código nativo só entra com a marca 'nativo' na linha do requer (o consentimento,
        // à vista no czm.mod); a marca de um pacote cobre as dependências nativas que ele marcou
        const std::string& ext = projetos[static_cast<size_t>(sub)].nativo;
        if (!ext.empty() && !d.nativo)
            return erroDep("a dependência '" + d.origem + "' tem código nativo (a extensão em C++ '" + ext +
                           "'), que roda com todos os privilégios do programa: para aceitá-lo, acrescente "
                           "'nativo' no fim desta linha (requer " + d.origem +
                           (d.local ? "" : " " + d.versao) + " nativo)", d.linha);
        if (ext.empty() && d.nativo)
            return erroDep("a dependência '" + d.origem + "' não tem código nativo: tire o 'nativo' desta linha",
                           d.linha);
        std::string nome = d.nome.empty() ? projetos[static_cast<size_t>(sub)].nome : d.nome;
        if (nome.empty())
            return erroDep("a dependência '" + d.origem + "' não declara o nome no czm.mod dela ('projeto nome'): "
                           "declare-o lá, ou dê um aqui com 'as nome'", d.linha);
        if (findNativeModule(nome) || fonteDaBiblioteca(nome))
            return erroDep("o pacote '" + nome + "' tem o nome de um módulo da biblioteca padrão: dê outro com 'as'",
                           d.linha);
        for (size_t j = 0; j < k; ++j)
            if (projetos[idx].deps[j].nome == nome)
                return erroDep("dois pacotes com o nome '" + nome + "' (linhas " +
                               std::to_string(projetos[idx].deps[j].linha) + " e " + std::to_string(d.linha) +
                               "): dê outro nome a um deles com 'as'", d.linha);
        // Q7: a mensagem mostra o que existe de fato (antes, 'tarefas/colecao' para o arquivo colecao.cinza)
        const bool pasta_igual   = fs::exists(pasta / caminhoUtf8(nome), ec);
        const bool arquivo_igual = fs::exists(pasta / caminhoUtf8(nome + ".cinza"), ec);
        registraAusente(pasta / caminhoUtf8(nome));   // Q13: se aparecer, o pacote fica ambíguo
        registraAusente(pasta / caminhoUtf8(nome + ".cinza"));
        if (pasta_igual || arquivo_igual)
            return erroDep("o nome do pacote '" + nome + "' é também " +
                           (pasta_igual ? std::string("uma pasta") : std::string("um arquivo")) + " do projeto ('" +
                           paraMostrar(pasta / caminhoUtf8(pasta_igual ? nome : nome + ".cinza")) +
                           "'): um import não saberia qual dos dois; dê outro nome ao pacote com 'as'", d.linha);
        projetos[idx].deps[k].nome    = nome;
        projetos[idx].deps[k].projeto = static_cast<size_t>(sub);
    }
    return static_cast<long>(idx);
}

// Q10: uma dependência git na compilação: a versão vem do czm.lock do projeto principal (escolhida
// pelo cinza get entre todos os pedidos), a pasta do cache do usuário, e o conteúdo precisa ter o
// hash gravado no lock. Nada é baixado aqui: o que faltar, o cinza get resolve.
std::string ModuleLoader::pastaGit(const Dependencia& d, int file_id, std::string* versao) {
    auto erro = [&](const std::string& msg) {
        diagnostics().report("ImportError", msg, {file_id, d.linha, 1});
        return std::string();
    };
    if (!lock_lido) {
        lock_lido = true;
        // Q13: o czm.lock entra no manifesto do cache (quem o interpreta é o pacotes::leLock)
        {
            const fs::path arq_lock =
                caminhoUtf8(projetos.front().raiz.empty() ? "." : projetos.front().raiz) / "czm.lock";
            std::string conteudo;
            if (!lerArquivo(arq_lock, conteudo)) registraAusente(arq_lock);
        }
        std::string msg;
        int linha = 0;
        if (!pacotes::leLock(projetos.front().raiz, lock, msg, linha)) {
            const fs::path arq =
                caminhoUtf8(projetos.front().raiz.empty() ? "." : projetos.front().raiz) / "czm.lock";
            diagnostics().report("ImportError", msg, {registerSourceFile(paraMostrar(arq)), linha, 1});
            lock.clear();
            return "";
        }
    }
    const pacotes::Travado* t = nullptr;
    for (const auto& x : lock)
        if (x.origem == d.origem) t = &x;
    if (!t) return erro("a dependência '" + d.origem + "' " + d.versao + " não está no czm.lock: rode 'cinza get'");
    int pedida[3], travada[3];
    pacotes::versao(d.versao, pedida);
    if (!pacotes::versao(t->versao, travada) || travada[0] != pedida[0] ||
        std::lexicographical_compare(travada, travada + 3, pedida, pedida + 3))
        return erro("o czm.lock tem '" + d.origem + "' " + t->versao + ", e aqui se pede " + d.versao +
                    ": o czm.lock está desatualizado; rode 'cinza get'");
    const std::string pasta = pacotes::pastaNoCache(t->origem, t->versao);
    std::error_code ec;
    if (!fs::is_regular_file(caminhoUtf8(pasta) / "czm.mod", ec))
        return erro("o pacote '" + d.origem + "' " + t->versao + " não está no cache (" + pasta +
                    "): rode 'cinza get'");
    if (pacotes::hashDaPasta(pasta) != t->hash)
        return erro("o conteúdo de '" + d.origem + "' " + t->versao + " no cache (" + pasta +
                    ") não confere com o hash do czm.lock: o cache foi alterado, ou a tag foi movida no "
                    "repositório; apague a pasta e rode 'cinza get'");
    if (versao) *versao = t->versao;
    return pasta;
}

// Sobe a partir da pasta do arquivo principal até achar um czm.mod (o marcador
// do projeto, por enquanto vazio). Q1f: sem marcador, não há projeto (vazio): o
// programa é de um arquivo só e importa só os módulos nativos.
// Caminho principal relativo dá raiz relativa à pasta atual, para as mensagens
// mostrarem "tests/modulos/geom.cinza" como antes.
std::string ModuleLoader::projectRoot(const std::string& main_path) {
    std::error_code ec;
    const fs::path principal = caminhoUtf8(main_path);
    fs::path pasta = fs::absolute(principal, ec).parent_path();
    fs::path achada;
    for (fs::path p = pasta; !p.empty(); p = p.parent_path()) {
        if (fs::is_regular_file(p / "czm.mod", ec)) { achada = p; break; }
        registraAusente(p / "czm.mod");   // Q13: um czm.mod criado aqui mudaria a raiz
        if (p == p.parent_path()) break;   // chegou à raiz do disco
    }
    if (achada.empty()) return "";   // Q1f: sem projeto
    if (principal.is_relative()) {
        fs::path rel = achada.lexically_relative(fs::current_path(ec));
        if (!rel.empty()) return textoCaminho(rel);
    }
    return textoCaminho(achada);
}

std::string ModuleLoader::resolve(const std::vector<std::string>& partes, const std::string& raiz_projeto,
                                  std::string& tentado) const {
    fs::path rel;
    for (const auto& parte : partes) rel /= caminhoUtf8(parte);
    rel += ".cinza";
    const fs::path raiz = caminhoUtf8(raiz_projeto.empty() ? "." : raiz_projeto);
    const fs::path cand = (raiz / rel).lexically_normal();
    tentado = paraMostrar(cand);
    outra_caixa.clear();
    // item 11: cada trecho com a caixa exata do disco, nos dois sistemas (o Windows acharia o arquivo
    // com outra caixa, o Linux não): procura o nome exato e, na falta dele, um com outra caixa — só
    // para a mensagem dizer qual é
    auto minusculas = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    fs::path real = raiz;
    bool igual = true, achou = true;
    for (const fs::path& trecho : rel) {
        const std::string t = textoCaminho(trecho);
        fs::path exato, parecido;
        std::error_code ei;
        for (auto it = fs::directory_iterator(real, ei); !ei && it != fs::directory_iterator(); it.increment(ei)) {
            const fs::path nome = it->path().filename();
            const std::string n = textoCaminho(nome);
            if (n == t) { exato = nome; break; }
            if (parecido.empty() && minusculas(n) == minusculas(t)) parecido = nome;
        }
        if (!exato.empty()) {
            real /= exato;
        } else if (!parecido.empty()) {
            real /= parecido;
            igual = false;
        } else {
            achou = false;
            break;
        }
    }
    std::error_code ec;
    if (achou && fs::is_regular_file(real, ec)) {
        if (igual) return tentado;
        outra_caixa = paraMostrar(real.lexically_normal());
        return "";
    }
    registraAusente(cand);   // Q13: import Math; com um Math.cinza criado depois seria erro
    return "";
}

long ModuleLoader::visit(const std::string& path, const std::string& display,
                         const std::string* code, const std::string& prefix,
                         const Token* import_tok, size_t projeto, const std::string& nome_esperado) {
    // Q3: um módulo da biblioteca em Cinza tem o caminho "<biblioteca>/Nome.cinza", fora do disco
    const bool da_biblioteca = path.rfind("<biblioteca>/", 0) == 0;
    const std::string canon = da_biblioteca ? path : canonico(caminhoUtf8(path));

    auto est = estados.find(canon);
    if (est != estados.end()) {
        if (est->second == Estado::Pronto) return static_cast<long>(indices[canon]);
        // Visitando: import circular. Cadeia desde o módulo repetido.
        std::string cadeia;
        bool dentro = false;
        for (const auto& [c, d] : pilha) {
            if (c == canon) dentro = true;
            if (dentro) cadeia += d + " → ";
        }
        cadeia += display;
        importError("import circular: " + cadeia, *import_tok);
        return -1;
    }

    // Dois arquivos diferentes com o mesmo caminho de import (em pastas
    // distintas) não podem dividir o prefixo dos nomes
    std::string pref = prefix;
    if (!pref.empty()) {
        for (int n = 2; prefixos_usados.count(pref) && prefixos_usados[pref] != canon; ++n)
            pref = prefix + "#" + std::to_string(n);
        prefixos_usados[pref] = canon;
    }

    // Fase 7: arquivo do usuário com o nome de um módulo nativo (ou da biblioteca, Q3) é erro
    const std::string stem = textoCaminho(caminhoUtf8(path).stem());
    if (!da_biblioteca && (findNativeModule(stem) || fonteDaBiblioteca(stem))) {
        const std::string msg = "o arquivo '" + display + "' tem o nome do módulo " +
                                (findNativeModule(stem) ? "nativo" : "da biblioteca") + " '" + stem +
                                "'; renomeie o arquivo";
        if (import_tok) importError(msg, *import_tok);
        else diagnostics().report("ImportError", msg, SourceLocation{0, 0, 0});
        return -1;
    }

    std::string lido;
    if (!code) {
        if (!lerArquivo(caminhoUtf8(path), lido)) {
            importError("não foi possível ler o módulo '" + display + "'", *import_tok);
            return -1;
        }
        code = &lido;
    }

    Module mod;
    mod.canonical = canon;
    mod.display   = display;
    mod.prefix    = pref;
    mod.file_id   = import_tok ? registerSourceFile(display) : 0;

    // Léxico
    Lexer lexer(*code, mod.file_id);
    std::vector<Token> tokens = lexer.tokenize();
    bool has_lex_errors = false;
    for (const auto& tok : tokens) {
        if (tok.type == TokenType::UNKNOWN) {
            diagnostics().report("LexicalError", tok.lexeme, tok.loc());   // B6
            has_lex_errors = true;
        }
    }
    if (has_lex_errors) return -1;
    if (!import_tok && on_main_tokens) on_main_tokens(tokens);

    // Sintaxe
    Parser parser(std::move(tokens));
    mod.program = std::make_unique<Program>(parser.parse());
    if (parser.hasErrors()) return -1;   // B6: já estão em diagnostics()

    // Q1f: o nome declarado (module a.b;) é o caminho pelo qual o arquivo é importado; o
    // principal não precisa declarar, mas se declarar, vale o caminho dele a partir da raiz
    {
        std::string declarado;
        for (const auto& parte : mod.program->module_path) declarado += (declarado.empty() ? "" : ".") + parte;
        std::string esperado = nome_esperado;
        if (!import_tok) {
            esperado.clear();
            if (!declarado.empty() && projeto != SEM_PROJETO) {
                std::error_code ec;
                fs::path rel = fs::absolute(caminhoUtf8(path), ec)
                                   .lexically_relative(fs::absolute(caminhoUtf8(projetos[projeto].raiz), ec));
                rel.replace_extension();
                for (const auto& parte : rel) esperado += (esperado.empty() ? "" : ".") + textoCaminho(parte);
            }
        }
        if (import_tok && declarado.empty()) {
            importError("o arquivo '" + display + "' é importado como '" + prefix + "', mas não declara o nome: "
                        "comece-o com 'module " + esperado + ";'", *import_tok);
            return -1;
        }
        if (!declarado.empty() && !esperado.empty() && declarado != esperado) {
            importError("o arquivo '" + display + "' declara 'module " + declarado + ";', mas o nome dele é '" +
                        esperado + "' (o caminho a partir da raiz do projeto dele): troque para 'module " + esperado +
                        ";'", mod.program->module_token);
            return -1;
        }
    }

    // Q15: cada extern fn liga-se à extensão em C++ do projeto do arquivo (o 'nativo' do czm.mod)
    for (const auto& s : mod.program->statements) {
        FunctionDecl* fn = s->node_kind == NodeKind::FunctionDecl ? static_cast<FunctionDecl*>(s.get()) : nullptr;
        ClassDecl* cls = s->node_kind == NodeKind::ClassDecl ? static_cast<ClassDecl*>(s.get()) : nullptr;
        if (!(fn && fn->is_extern) && !(cls && cls->is_extern)) continue;
        const std::string ext = projeto == SEM_PROJETO ? std::string() : projetos[projeto].nativo;
        if (ext.empty()) {
            diagnostics().report("SemanticError",
                                 std::string(fn ? "'extern fn " + fn->name : "'extern class " + cls->class_name) +
                                     "' só existe num projeto com uma extensão em C++: declare-a no czm.mod do "
                                     "projeto (nativo nome); a biblioteca fica em nativo/nome" +
                                     extensaoDaBiblioteca() + ", ao lado do czm.mod",
                                 s->token.loc());
            return -1;
        }
        if (fn) fn->biblioteca = ext;
        if (cls) {   // os métodos levam a biblioteca também (a chamada vai pela ponte)
            cls->biblioteca = ext;
            for (const auto& mt : cls->pub_methods)
                if (mt->node_kind == NodeKind::FunctionDecl) static_cast<FunctionDecl*>(mt.get())->biblioteca = ext;
        }
        const Projeto& pr = projetos[projeto];
        if (!pr.do_cache) {
            registraBiblioteca(ext, pr.raiz);
            continue;
        }
        // Q15, fase 5: num pacote git, a extensão que o cinza get preparou (o pacote do release,
        // conferido pelo hash do czm.lock; ou a fonte compilada), na pasta nativa do cache. Revisão
        // bruta, item 9: a pasta confere com o selo que o get gravou (de onde veio e a impressão dela)
        const std::string pasta = pacotes::pastaNativaNoCache(pr.origem, pr.versao);
        const std::string arq = textoCaminho(caminhoUtf8(pasta) / (ext + extensaoDaBiblioteca()));
        std::vector<pacotes::TravadoNativo> nat;
        std::string erro_lock;
        int linha_lock = 0;
        pacotes::leLockNativos(projetos.front().raiz, nat, erro_lock, linha_lock);
        const pacotes::TravadoNativo* t = nullptr;
        for (const auto& x : nat)
            if (x.origem == pr.origem && x.versao == pr.versao && x.plataforma == plataformaDaBiblioteca()) t = &x;
        std::error_code ec_arq;
        const std::string falta =
            !t ? "o czm.lock não tem a biblioteca dela para " + plataformaDaBiblioteca()
            : !fs::is_regular_file(caminhoUtf8(arq), ec_arq) ? "a biblioteca não está no cache (" + arq + ")"
            : !pacotes::seloConfere(pasta, t->modo == "fonte" ? "fonte" : t->hash)
                ? "a pasta dela no cache (" + pasta + ") não confere com o czm.lock (foi modificada depois do "
                  "cinza get, ou veio de outro pacote)"
                : "";
        if (!falta.empty()) {
            diagnostics().report("ImportError",
                                 "o pacote '" + pr.origem + "' " + pr.versao + " tem código nativo (a extensão '" + ext +
                                     "'), e " + falta + ": rode 'cinza get'",
                                 s->token.loc());
            return -1;
        }
        registraBiblioteca(ext, pr.raiz, pasta);
    }

    // Imports, em profundidade
    estados[canon] = Estado::Visitando;
    pilha.emplace_back(canon, display);
    for (const auto& imp : mod.program->imports) {
        std::string nome;
        for (const auto& parte : imp.path) nome += (nome.empty() ? "" : ".") + parte;

        // Q10: o primeiro trecho é uma dependência do projeto deste arquivo?
        const Dependencia* dep = nullptr;
        if (projeto != SEM_PROJETO)
            for (const auto& d : projetos[projeto].deps)
                if (d.nome == imp.path[0]) dep = &d;
        if (dep) {
            // import json; é o módulo json.cinza na raiz do pacote; import json.leitor;, leitor.cinza
            std::vector<std::string> dentro(imp.path.begin() + 1, imp.path.end());
            if (dentro.empty()) dentro.push_back(imp.path[0]);
            std::string dentro_nome;
            for (const auto& parte : dentro) dentro_nome += (dentro_nome.empty() ? "" : ".") + parte;
            std::string tentado;
            const std::string arq = resolve(dentro, projetos[dep->projeto].raiz, tentado);
            if (arq.empty()) {
                importError("o pacote '" + dep->nome + "' não tem o módulo '" + dentro_nome + "' (procurado em: " +
                            tentado + ")", imp.token);
                return -1;
            }
            const long idx = visit(arq, arq, nullptr, nome, &imp.token, dep->projeto, dentro_nome);
            if (idx < 0) return -1;
            mod.imports.emplace_back(imp.alias, static_cast<size_t>(idx));
            continue;
        }

        std::string tentado;
        const std::string achado =
            projeto == SEM_PROJETO ? std::string() : resolve(imp.path, projetos[projeto].raiz, tentado);

        // Fase 7: módulo nativo (import Math;). Um arquivo do usuário com o
        // mesmo nome no caminho de busca é erro, sem ambiguidade.
        if (imp.path.size() == 1)
            if (const NativeModule* nm = findNativeModule(imp.path[0])) {
                if (!achado.empty()) {
                    importError("o arquivo '" + achado + "' tem o nome do módulo nativo '" +
                                nm->name + "'; renomeie o arquivo", imp.token);
                    return -1;
                }
                mod.imports.emplace_back(imp.alias, nativeIndex(*nm));
                continue;
            }

        // Q3: módulo da biblioteca escrito em Cinza (import Json;), embutido no executável
        if (imp.path.size() == 1)
            if (const std::string* fonte = fonteDaBiblioteca(imp.path[0])) {
                if (!achado.empty()) {
                    importError("o arquivo '" + achado + "' tem o nome do módulo da biblioteca '" +
                                imp.path[0] + "'; renomeie o arquivo", imp.token);
                    return -1;
                }
                const std::string caminho = caminhoDaBiblioteca(imp.path[0]);
                const long idx = visit(caminho, caminho, fonte, imp.path[0], &imp.token, SEM_PROJETO, imp.path[0]);
                if (idx < 0) return -1;
                mod.imports.emplace_back(imp.alias, static_cast<size_t>(idx));
                continue;
            }

        // Q7: import math; (Python, JavaScript): o módulo da biblioteca com a maiúscula. Sem o arquivo
        // math.cinza no projeto, o erro antes falava do projeto (ou do arquivo que não existe)
        if (imp.path.size() == 1 && achado.empty()) {
            auto minusculo = [](std::string s) {
                for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                return s;
            };
            std::string certo;
            for (const NativeModule& m : nativeModules())
                if (minusculo(m.name) == minusculo(nome)) certo = m.name;
            if (certo.empty() && minusculo(nome) == "json") certo = "Json";
            if (!certo.empty()) {
                importError("'import " + nome + "': o módulo da biblioteca é '" + certo + "', com a maiúscula: import " +
                            certo + ";", imp.token);
                return -1;
            }
        }

        // Q1f: um módulo de arquivo só existe num projeto (a pasta do czm.mod)
        if (projeto == SEM_PROJETO) {
            importError("'import " + nome + "': este programa não está num projeto (não há um czm.mod na "
                        "pasta dele nem acima). Sem projeto, só se importam os módulos nativos; crie o "
                        "projeto com 'cinza init' na pasta dele", imp.token);
            return -1;
        }
        if (achado.empty() && !outra_caixa.empty()) {   // item 11
            importError("módulo '" + nome + "' não encontrado: o arquivo é '" + outra_caixa + "', com outra caixa "
                        "(maiúsculas e minúsculas contam, como no Linux); escreva o import com o nome do arquivo, "
                        "ou renomeie o arquivo", imp.token);
            return -1;
        }
        if (achado.empty()) {
            importError("módulo '" + nome + "' não encontrado (procurado em: " + tentado + "). "
                        "O caminho do import parte da raiz do projeto (a pasta do czm.mod), não "
                        "da pasta de quem importa, e o primeiro trecho não é um pacote do czm.mod", imp.token);
            return -1;
        }
        const long idx = visit(achado, achado, nullptr, nome, &imp.token, projeto, nome);
        if (idx < 0) return -1;
        mod.imports.emplace_back(imp.alias, static_cast<size_t>(idx));
    }
    pilha.pop_back();

    estados[canon] = Estado::Pronto;
    indices[canon] = modules.size();
    modules.push_back(std::move(mod));
    return static_cast<long>(modules.size() - 1);
}

const std::vector<ArquivoLido>& arquivosLidos() { return lidos(); }

const char* extensaoDaBiblioteca() {
#ifdef _WIN32
    return ".dll";
#else
    return ".so";
#endif
}

std::vector<BibliotecaNativa>& bibliotecasNativas() {
    static std::vector<BibliotecaNativa> v;
    return v;
}

void registraBiblioteca(const std::string& nome, const std::string& raiz, const std::string& pasta) {
    for (const auto& b : bibliotecasNativas())
        if (b.nome == nome) return;
    const fs::path p = pasta.empty() ? caminhoUtf8(raiz.empty() ? "." : raiz) / "nativo" : caminhoUtf8(pasta);
    bibliotecasNativas().push_back({nome, textoCaminho(p), textoCaminho(p / (nome + extensaoDaBiblioteca()))});
}

std::string plataformaDaBiblioteca() {
#ifdef _WIN32
    return "windows-x64";
#else
    return "linux-x64";
#endif
}

void limpaRegistroDaCompilacao() {
    lidos().clear();
    bibliotecasNativas().clear();
}

void registraLido(const std::string& caminho, const std::string& conteudo) {
    lidos().push_back({canonico(caminhoUtf8(caminho)), pacotes::sha256Hex(conteudo)});
}

void registraPastaLida(const std::string& pasta) {
    const std::string impressao = pacotes::impressaoDaPasta(pasta);
    if (impressao.empty()) registraAusente(caminhoUtf8(pasta));
    else lidos().push_back({canonico(caminhoUtf8(pasta)), impressao});
}

} // namespace cinza
