**A prévia pública da linguagem Cinza.** A linguagem está completa o bastante para escrever
programas de verdade — e ainda pode mudar antes da 1.0. Este é o momento de experimentar, quebrar e
dizer o que achou.

## O que é a Cinza

Uma linguagem de tipos estáticos, **disciplinada**: o que pode ser conferido antes de rodar é
conferido na compilação, e o que sobra para a execução é um erro com tipo e mensagem, nunca um valor
errado em silêncio.

- **`null` só onde o tipo diz.** Um `string` é sempre um texto; o que pode faltar é um `string?`, e
  o compilador exige que a ausência seja resolvida antes do uso (`nome else "anônimo"`).
- **Nenhuma conta mente.** Um inteiro que estoura, uma divisão por zero (também em ponto flutuante:
  não há infinito nem NaN), um índice fora da lista ou um `cast` que não cabe param o programa no
  lugar exato, com a conta na mensagem. Inteiros e números com casas não se misturam sem um `cast`
  escrito.
- **O que um trecho faz está escrito nele.** Sem herança (interfaces e composição), sem funções
  guardadas em variáveis nem closures (um comportamento se passa num objeto), sem variáveis globais
  que mudam, sem sobrecarga nem valores padrão escondidos.
- **`const` que vale.** Um parâmetro `const` é a garantia de que a função não altera o que recebe —
  por qualquer caminho, em qualquer profundidade.
- **Dois compiladores, um comportamento.** `cinza` roda na hora, numa máquina virtual; `cinzac` gera
  um executável nativo pelo LLVM. A mesma saída, os mesmos erros, o mesmo stack trace — a suíte de
  testes inteira roda nos dois a cada mudança.

```cinza
struct Tarefa {
  string titulo;
  bool feita = false;
}

fn main() {
  list<Tarefa> tarefas = [new Tarefa(titulo: "estudar a Cinza"),
                          new Tarefa(titulo: "pagar a luz", feita: true)];
  for (Tarefa t in tarefas) {
    string marca = "[ ]";
    if (t.feita) {
      marca = "[x]";
    }
    printf("{marca} {t.titulo}");
  }
}
```

## O que vem nesta versão

- **A linguagem:** `i32`, `i64`, `f32`, `f64`, textos em UTF-8 (contando caracteres, não bytes),
  listas, dicionários na ordem de inserção, pares, structs (valores), classes (objetos), enums,
  interfaces, o opcional `T?`, erros com tipo (`try`/`except`/`finally`), `const` somente leitura
  (com o retorno `-> const T`, novo nesta versão), genéricos em funções, structs, classes e
  interfaces, conferidos em cada uso.
- **Módulos e pacotes:** um arquivo é um módulo, `pub` exporta, o projeto tem um `czm.mod`; os
  pacotes vêm de repositórios git, por tag, com as versões travadas no `czm.lock` (`cinza add`,
  `cinza get`).
- **A biblioteca:** `Strings`, `Lists`, `Dicts`, `Math`, `Random`, `Convert`, `Files`, `Env`,
  `Process` (sem shell), `Regex` (com tempo linear para qualquer padrão: nenhum padrão trava o
  programa), `Json` e `Time`.
- **As ferramentas:** o formatador (`cinza fmt`), a extensão do VS Code (os erros enquanto você
  digita, o tipo ao passar o mouse, ir para a definição, completar), e mensagens de erro que dizem o
  que fazer — inclusive para o que se escreve como em outras linguagens (`def`, `elif`, `catch`,
  `++`, `int`, `console.log`...).
- **O executável:** roda sem a Cinza instalada, sem DLL nem dependência; no Linux, estático. Um
  "olá, mundo" tem cerca de 1,2 MB (`--depuracao` mantém os símbolos para um depurador).
- **A documentação, em português:** o livro *A linguagem Cinza* (prefácio, 26 capítulos, 7
  apêndices e as soluções dos exercícios; em PDF nesta página) e a especificação completa. Todo
  programa com saída mostrada no livro e na spec roda na suíte de testes, nos dois compiladores.

## Os arquivos

| Arquivo | Para |
|---------|------|
| `cinza-0.9.0-windows-x64.zip` | Windows 10 e 11, x64 |
| `cinza-0.9.0-linux-x64.tar.gz` | Linux x86-64, qualquer distribuição |
| `cinza-language-*.vsix` | a extensão do VS Code (*Extensões → … → Instalar do VSIX*) |
| `cinza-livro.pdf` | o livro |

Descompacte o pacote em qualquer pasta e ponha a pasta `bin/` no `PATH` — não é preciso instalar
mais nada: o `cinzac` leva o LLVM, o ligador e as bibliotecas que os programas usam. O
`INSTALAR.md` de cada pacote tem o passo a passo de cada sistema e as opções dos dois comandos.

```console
$ cinza programa.cinza            # roda na hora
$ cinzac programa.cinza -o prog   # gera o executável (-O2 para otimizar)
```

## O que ainda pode mudar

Antes da 1.0 a linguagem passa por uma **revisão completa**, e uma mudança incompatível ainda pode
acontecer — avisada aqui, com o motivo. O texto das mensagens de erro e o desempenho também podem
mudar. A partir da 1.0, a compatibilidade passa a ser uma promessa escrita na especificação.

## O que fica de fora — de propósito

Herança, funções como valor e closures, `null` fora do opcional, sobrecarga, valores padrão de
parâmetro, variáveis globais mutáveis, conversões implícitas entre inteiro e ponto flutuante,
reflexão. Cada ausência tem o seu porquê no livro, e a alternativa da Cinza. Uma proposta para
acrescentar algo é bem-vinda, mas passa por uma pergunta: isso cabe numa linguagem disciplinada e
explícita? Um recurso não entra só porque outra linguagem o tem.

## O que ainda não há

- Concorrência (threads, `async`): os programas rodam numa linha só.
- Outras plataformas além de Windows x64 e Linux x86-64.
- A documentação em inglês (por enquanto, só o README).

## Como dar retorno

Pelas **issues** do repositório. O que mais ajuda nesta prévia:

- **um defeito**, com o menor programa que o mostra, a saída esperada e a obtida — e se acontece no
  `cinza`, no `cinzac` ou nos dois (os dois discordarem é sempre um defeito);
- **uma mensagem de erro** que não ajudou a achar o problema;
- **um programa de verdade** que você escreveu, e o que foi difícil ou estranho no caminho.

A Cinza é distribuída sob a licença MIT.
