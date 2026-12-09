**A terceira prévia pública da linguagem Cinza: as extensões prontas para as bibliotecas.** Esta
versão prepara a Cinza para o seu ecossistema. O SDK das extensões em C++ foi revisado antes de
escrevermos as primeiras bibliotecas nativas — a primeira delas é o [CinzaNet](https://github.com/srNeMeSes/cinzanet),
HTTP para a Cinza —, o livro ganhou um capítulo sobre bibliotecas e frameworks em C++, e o
repositório ganhou o que uma comunidade precisa para participar.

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
- **Um compilador, pelo LLVM.** O `cinzac` gera um executável nativo; o `cinza` compila pelo mesmo
  `cinzac` (sem o otimizador), guarda o executável num cache e o roda — de novo, sem compilar,
  enquanto nenhum arquivo do programa mudar.

```cinza
struct Tarefa {
  string titulo;
  bool feita = false;
}

fn main() {
  list<Tarefa> tarefas = [new Tarefa(titulo: "estudar a Cinza"),
                          new Tarefa(titulo: "pagar a luz", feita: true)];
  for (Tarefa t in tarefas) {
    string marca = (t.feita) ? "[x]" else "[ ]";
    printf("{marca} {t.titulo}");
  }
}
```

## O que há de novo nesta versão

- **As extensões, revisadas para as bibliotecas:**
  - os inteiros do C++ com a faixa conferida na fronteira: um `uint32_t` vira `i64`, um `size_t`
    também, e um valor que não cabe é um erro com o valor e a faixa — antes, um número errado em
    silêncio;
  - os bytes: `std::vector<uint8_t>` ↔ `list<i32>` de 0 a 255 (um corpo HTTP binário);
  - um objeto que pode faltar (`std::optional<std::unique_ptr<T>>` → `Nome?`) e uma lista de
    objetos novos (`std::vector<std::unique_ptr<T>>` → `list<Nome>`);
  - a **receita** do pacote, `cpp/opcoes.txt`: as opções do compilador de que a extensão precisa,
    por plataforma, que viajam com o pacote (o `cinza get` as usa ao compilar a fonte);
  - o SDK não colide mais com as macros do `windows.h`;
  - a mensagem de um erro do C++ que não é UTF-8 mantém o texto.
- **O `print` aparece antes de toda espera**, também com a saída num arquivo ou num pipe: um
  servidor que imprime a porta e espera a próxima requisição mostra a linha na hora (o buffer é
  esvaziado antes do `Time.sleep`, do `input`, do `Process` e de cada chamada a uma extensão).
- **O servidor de linguagem junta as mudanças** antes de analisar: digitando rápido num projeto
  grande, o "passar o mouse" responde em décimos de segundo, não em segundos.
- **O livro:** o capítulo 28, *Bibliotecas e frameworks em C++* — o caminho de uma chamada, a ABI em
  C, a posse dos valores, o custo da fronteira e como desenhar um framework.
- **A comunidade:** o guia de contribuição, o código de conduta, a política de segurança (com o
  relato privado) e os modelos de issue.

## Mudanças incompatíveis desta versão

- **`big` é uma palavra reservada**, para um tipo futuro: o inteiro de precisão arbitrária. Um
  programa que usava `big` como nome escolhe outro. Reservada antes da 1.0, ela pode virar o tipo em
  qualquer 1.x sem quebrar nada.
- **Nas extensões:** um parâmetro ou retorno `uint32_t`, `uint64_t` ou `size_t` passa a ser `i64` no
  contrato (era `i32` ou `i64` sem conferência); `char`, `long` no Windows e um retorno `T&` de uma
  classe registrada não compilam mais, com o motivo. Recompile as extensões com o SDK novo.

## O que mudou na 0.10.0

- **O operador ternário:** `(condição) ? valor else outro` — a condição entre parênteses, e o
  `else` da Cinza no lugar do `:` (o `c ? a : b` do C é um erro, com a forma certa na mensagem). Só
  o ramo escolhido é avaliado.
- **Extensões em C++.** Uma biblioteca em C++ implementa funções e classes para a Cinza, declaradas
  num contrato com `extern fn` e `extern class` e usadas com `import`, como qualquer módulo.
  - O SDK em C++17 (`cinza/extensao.hpp`, só cabeçalhos) deduz as assinaturas pelos tipos C++,
    converte os valores e transforma as exceções em erros da Cinza (`cz::Erro` vira um `error` do
    contrato; o resto, `ExtensionError`). Por baixo, uma ABI em C.
  - `cinza ext init` cria o projeto; `cinza ext build` o compila com o compilador do sistema;
    `cinza ext build --empacotar <versão>` cria o pacote do release.
  - A extensão é a pasta `nativo/` inteira: a biblioteca e as dependências dela (as DLLs ou `.so`
    de uma biblioteca de terceiros), que viajam com o programa. A partida confere cada assinatura
    contra o contrato antes da `main`.
  - Um pacote com código nativo só entra com a palavra `nativo` no `requer` (`cinza add ...
    --nativo`): a escolha de confiar fica escrita no projeto. O `cinza get` baixa o pacote da
    plataforma no release do pacote (conferindo o hash e cada entrada) ou compila a fonte.
  - Sem limite de funções por extensão; listas atravessam a fronteira em lote.
- **Um compilador só:** a máquina virtual saiu. O `cinza` compila pelo `cinzac` num cache
  (`~/.cinza/cache`); a mesma saída, os mesmos erros e o mesmo stack trace do executável que você
  entrega.
- **O livro** ganhou dois capítulos: *Extensões em C++* (27) e *Bibliotecas e frameworks em C++*
  (28) — o caminho de uma chamada, a ABI, a posse dos valores, o custo da fronteira e como desenhar
  um framework com um núcleo em C++ e a API em Cinza.

## Mudanças incompatíveis da 0.10.0

Decididas na revisão, para a linguagem ficar mais difícil de quebrar:

- **Texto que não é UTF-8 válido é recusado** onde entra: no código-fonte (erro léxico no byte), no
  `Files.read`/`lines`, no `input`, no `Process.capture`, no `Env` e nos argumentos da `main`
  (`ValueError`, sem troca silenciosa por `�`). Para ler um arquivo em outra codificação:
  `Convert.from_bytes(bytes, "windows-1252")` (ou `"iso-8859-1"`, `"utf-8"`) e
  `Convert.to_bytes(texto, codificacao)`.
- **Um tipo privado numa assinatura `pub`** é erro: um parâmetro, um retorno ou um campo público
  com um tipo que quem importa não enxerga (também dentro de `list<Segredo>`).
- **Uma chave repetida na construção de um dict** é erro: na compilação, quando se vê; na execução,
  quando só aparece rodando. Gravar depois numa chave existente continua valendo.
- **Um texto dentro de uma coleção sai entre aspas e com escapes** no `print`, no `cast<string>` e na
  interpolação: `["Olá\nMundo", "a"]`. O texto sozinho continua como é.
- **Os nomes de tipo de um módulo saem qualificados** no `type`, no `print` e nas mensagens:
  `modulos.geom.Ponto`, `Json.Kind.List`.
- **O `StackOverflowError` aponta a chamada** que passou do limite (a declaração da função aparece
  como informação a mais).
- **O `import` confere a caixa** de cada trecho do caminho também no Windows: `import Util` não acha
  `util.cinza` em sistema nenhum.
- **O índice negativo de uma lista** dá a mesma mensagem na leitura e na escrita (`índice -1 fora dos
  limites (tamanho: 2)`); e o `size()` acima de 2.147.483.647 é `OverflowError`.
- Um `czm.mod` com `cinza 0.10` é recusado pela 0.9.0: um projeto que usa o ternário ou as extensões
  deve declarar a versão nova.

## Mais seguro e mais rápido (0.10.0)

- **Segurança:** o `Files.delete_tree` não atravessa mais junções e links (apagava o conteúdo do
  destino); o `Process` e as ferramentas nunca rodam um programa da pasta atual, e um `.bat` ou `.cmd`
  não roda; o `cinzac` recusa uma saída (`-o`) que seja um arquivo de entrada; os processos filhos
  morrem com o `cinza`; o `cinza get` recusa um pacote com caminhos para fora da pasta, links ou
  arquivos especiais; a extensão do VS Code só aceita o `cinza.caminho` das configurações do usuário.
- **Correção:** um struct que contém a si mesmo (por uma lista) não derruba mais o `print` nem trava o
  `==`; o servidor de linguagem não cai com uma mensagem malformada; os argumentos com caracteres de
  qualquer alfabeto chegam inteiros à `main` no Windows.
- **Desempenho:** o índice e as fatias de um texto não percorrem o texto inteiro (80 mil caracteres:
  de 12 s para 7 ms); `l.remove(0)` e o `insert` movem os elementos em bloco; os dicts e as listas
  atravessam a fronteira das extensões sem custo quadrático.
- **Qualidade:** a suíte (mais de 2.200 programas) roda a cada mudança no Windows e no Linux, também
  com o AddressSanitizer e o UndefinedBehaviorSanitizer; o fuzzer rodou 15 mil programas mutantes sem
  achar defeito.

## Os arquivos

| Arquivo | Para |
|---------|------|
| `cinza-0.11.0-windows-x64.zip` | Windows 10 e 11, x64 |
| `cinza-0.11.0-linux-x64.tar.gz` | Linux x86-64, qualquer distribuição |
| `cinza-language-*.vsix` | a extensão do VS Code (*Extensões → … → Instalar do VSIX*) |
| `cinza-livro.pdf` | o livro |

Descompacte o pacote em qualquer pasta e ponha a pasta `bin/` no `PATH` — não é preciso instalar
mais nada: o `cinzac` leva o LLVM, o ligador e as bibliotecas que os programas usam. O
`INSTALAR.md` de cada pacote tem o passo a passo de cada sistema e as opções dos dois comandos.
Para escrever extensões, é preciso um compilador de C++ (GCC, Clang ou MSVC).

```console
$ cinza programa.cinza            # compila (no cache) e roda
$ cinzac programa.cinza -o prog   # gera o executável para entregar (-O2 para otimizar)
```

## O que ainda pode mudar

A linguagem passou pela revisão completa que a 1.0 pedia. O próximo passo é a candidata a 1.0: um
período sem mudanças incompatíveis, e a compatibilidade da 1.x escrita na especificação. Até lá, uma
mudança incompatível ainda pode acontecer — avisada aqui, com o motivo. O texto das mensagens de
erro e o desempenho podem mudar em qualquer versão. A ABI das extensões também é experimental até a
1.0: uma versão nova da Cinza pode pedir que as extensões sejam recompiladas.

## O que fica de fora — de propósito

Herança, funções como valor e closures, `null` fora do opcional, sobrecarga (de funções e de
operadores), valores padrão de parâmetro, variáveis globais mutáveis, conversões implícitas entre
inteiro e ponto flutuante, reflexão. Cada ausência tem o seu porquê no livro, e a alternativa da
Cinza. Uma proposta para acrescentar algo é bem-vinda, mas passa por uma pergunta: isso cabe numa
linguagem disciplinada e explícita? Um recurso não entra só porque outra linguagem o tem.

## O que ainda não há

- Concorrência (threads, `async`): os programas rodam numa linha só (uma extensão em C++ pode usar
  threads por dentro).
- Outras plataformas além de Windows x64 e Linux x86-64.
- A documentação em inglês (por enquanto, só o README).

## Como dar retorno

Pelas **issues** do repositório. O que mais ajuda nesta prévia:

- **um defeito**, com o menor programa que o mostra, a saída esperada e a obtida — e se acontece sem
  ou com o `-O2` (os dois discordarem é sempre um defeito);
- **uma mensagem de erro** que não ajudou a achar o problema;
- **um programa de verdade** que você escreveu — ou uma extensão —, e o que foi difícil ou estranho
  no caminho.

A Cinza é distribuída sob a licença MIT.
