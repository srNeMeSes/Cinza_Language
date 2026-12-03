# Cinza — compilador em C++20
Pipeline: Lexer → Parser → SemanticAnalyzer → um backend só, o LLVM (`cinzac prog.cinza -o
prog.exe`; llvm/DESENHO.md, seção P do REVISAO_V2.md). A CVM saiu (Q13): `cinza prog.cinza`
compila pelo cinzac num cache (rodar.cpp, CINZA_CACHE ou ~/.cinza/cache) e roda o executável;
o cinza também é o front-end das ferramentas (fmt, init, add, get, --lsp, --tokens, --ast).
As regras do runtime ficam em operacoes.cpp. Sem compatibilidade com versões antigas da
linguagem (ela está em desenvolvimento): o que muda, muda de vez.
Filosofia: disciplinada; null só no opcional T?, sem herança, sem closures.
Build: `make` (o cinza) e `make cinzac` (llvm/bin/, com a runtime/; no Windows compilado pelo
clang do CLANG64, com o LLVM e o lld estáticos)  |  Debug com sanitizers: `make debug`
Testes: `make test` (a suíte pelo cinza, em -O0) | `make test-llvm` (pelo cinzac, em -O2)
Versão: versao.h (a mesma da spec) | Pacotes: distribuicao/empacota.sh; release numa tag v<versão>
CI: .github/workflows/ci.yml (Windows e Linux, GCC e Clang; os resultados pelo gh)
Extensão do VS Code: editor/vscode (C:\cinza-vscode aponta para ela) | `make test-vscode` (a gramática)
Plano da v2 e bugs confirmados: REVISAO_V2.md | Extensões em C++ (Q15): extensoes/DESENHO.md
Especificação: spec/ (os exemplos com // expect rodam no make test; mudou a linguagem, atualize a spec)
Regras: comentários e mensagens de erro em português; não mudar a
semântica da linguagem sem perguntar; toda correção vem com um teste em tests/.