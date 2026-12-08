# Como contribuir com a Cinza

Obrigado pelo interesse. A Cinza está na fase de prévia (0.x): a linguagem ainda pode mudar antes da
1.0, e o retorno de quem a usa é o que mais ajuda agora. Este guia diz como reportar, como propor e
como mandar uma mudança.

## Reportar um defeito

Abra uma [issue](../../issues/new/choose) com o modelo **Defeito**. O que torna um relato útil:

- **o menor programa que mostra o problema** — de preferência, um arquivo só, sem pacotes;
- **a saída esperada e a obtida** (e a mensagem de erro inteira, se houver);
- **onde acontece**: pelo `cinza` (sem otimização), pelo `cinzac -O2`, ou nos dois. **Os dois
  discordarem é sempre um defeito** — a mesma entrada tem de dar a mesma saída e os mesmos erros;
- a versão (`cinza --version`) e o sistema (Windows ou Linux).

Uma **mensagem de erro que não ajudou** a achar o problema também é um defeito: use o modelo
**Mensagem de erro**. As mensagens da Cinza dizem o que fazer, e uma que não diz deve ser
melhorada.

Uma falha de **segurança** não vai numa issue pública: veja o [SECURITY.md](SECURITY.md).

## Propor um recurso

Use o modelo **Proposta**. A pergunta que toda proposta precisa responder: **isso cabe numa
linguagem disciplinada e explícita?** Um recurso não entra só porque outra linguagem o tem. Algumas
ausências são decisões, e não vão mudar — herança, funções como valor e closures, `null` fora do
opcional, sobrecarga de funções e de operadores, valores padrão de parâmetro, variáveis globais que
mudam, conversões implícitas entre inteiro e ponto flutuante, reflexão. O porquê de cada uma está no
[livro](livro/README.md); a alternativa da Cinza também.

Uma mudança na linguagem passa pela [especificação](spec/README.md): uma proposta boa diz como a
regra ficaria escrita nela, com um exemplo do que passa e do que vira erro.

## Mandar uma mudança

1. **Compile** a partir do código-fonte, seguindo o [guia de instalação](INSTALAR.md#do-código-fonte)
   (um compilador C++20 com `#embed` — GCC 15 ou Clang 19 em diante — e o LLVM 20).
2. **Rode a suíte** antes e depois da mudança:

   ```console
   $ make && make cinzac
   $ make test        # a suíte pelo cinza (sem otimização)
   $ make test-llvm   # a mesma suíte pelo cinzac em -O2
   ```

3. **Toda correção vem com um teste** em `tests/` — um programa `.cinza` com as linhas
   `// expect:` (a saída) ou `// expect-error:` (um trecho da mensagem de erro) — que falha antes da
   correção e passa depois. O [`tests/README.md`](tests/README.md) explica o formato.
4. **A documentação anda junto:** uma mudança na linguagem atualiza a spec (os exemplos dela com
   `// expect` também são testes); uma mudança que o livro mostra atualiza o capítulo. Os exemplos
   do livro rodam na suíte: se um deixar de valer, ela acusa.
5. **O texto é em português**: os comentários do código, as mensagens de erro, a documentação e as
   mensagens dos commits. O README tem uma versão em inglês.
6. Abra o pull request. O CI roda a suíte no Windows e no Linux (GCC e Clang), também com o
   AddressSanitizer e o UndefinedBehaviorSanitizer; o pull request só entra com tudo verde.

## Onde estão as coisas

| Pasta ou arquivo | O quê |
|------------------|-------|
| `lexer.cpp`, `parser.cpp`, `semantic.cpp` | o front-end: léxico, sintaxe, tipos |
| `llvm/` | a tradução para a CIR e para o LLVM, a runtime (`cinzart`) e o `cinzac` |
| `operacoes.cpp`, `stdlib.cpp`, `natives.cpp` | as regras de execução e a biblioteca padrão |
| `lsp/` | o servidor de linguagem (`cinza --lsp`) |
| `extensoes/` | a ABI e o SDK das extensões em C++ |
| `editor/vscode/` | a extensão do VS Code |
| `spec/`, `livro/` | a especificação e o livro |
| `tests/` | a suíte (`tests/run_tests.py`) |

As notas de desenho — [`llvm/DESENHO.md`](llvm/DESENHO.md) e
[`extensoes/DESENHO.md`](extensoes/DESENHO.md) — explicam o porquê das decisões do compilador e das
extensões.

## Convivência

Este projeto segue o [Código de Conduta](CODE_OF_CONDUCT.md). Ao participar, você concorda com ele.

## Licença

Ao contribuir, você concorda que a sua contribuição seja distribuída sob a [licença MIT](LICENSE)
do projeto.
