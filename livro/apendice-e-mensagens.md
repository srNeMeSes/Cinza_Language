# Apêndice E. Mensagens de erro

As mensagens mais comuns de cada fase, cada uma num programa pequeno, com o que ela quer dizer e
como resolver. Todas as mensagens daqui são as de verdade: a suíte de testes roda cada exemplo.

## E.1 Como ler uma mensagem

```text
prog.cinza:2:12: SyntaxError: Esperado ';' após declaração de variável (token: 'print')
```

- **`prog.cinza:2:12`** — o arquivo, a linha e a coluna (contando caracteres, a partir de 1).
- **`SyntaxError`** — o tipo, que diz a fase.
- O resto é a mensagem; na sintaxe, o `(token: ...)` mostra o que o compilador achou no lugar.

As fases, na ordem em que o compilador as roda:

| Tipo | Fase | O que relata |
|------|------|--------------|
| `LexicalError` | ler os caracteres | todos os do arquivo |
| `SyntaxError` | ler a estrutura | os que encontrar (ele tenta seguir depois de cada um) |
| `ImportError` | achar os módulos | o primeiro |
| `SemanticError` | conferir tipos e nomes | o primeiro |
| `IndexError`, `ValueError`... | executar | o primeiro que ninguém capturar, com o stack trace |

Com qualquer erro de compilação, nada do programa roda, e o `cinza` sai com o código 1. **Corrija o
primeiro erro e compile de novo**: os seguintes muitas vezes são consequência dele (capítulo 25).

## E.2 Léxico

**Um acento num nome.** Os nomes usam só letras sem acento; os acentos ficam nos textos e nos
comentários.

```cinza
fn main() {
  i32 ação = 1;
}
```

```erro
prog.cinza:2:7: LexicalError: Identificadores não podem conter 'ç' (em 'ação'). Use apenas letras sem acento (a-z, A-Z), dígitos e '_'.
```

**Um número com ponto e sem a precisão.** Um número com casas leva o sufixo do tipo: `f` (`f32`)
ou `ff` (`f64`).

```cinza
fn main() {
  print(1.5);
}
```

```erro
prog.cinza:2:9: LexicalError: Literal '1.5' sem a precisão: escreva 1.5f (f32) ou 1.5ff (f64)
```

**O texto sem as aspas do fim.**

```cinza
fn main() {
  print("olá);
}
```

```erro
prog.cinza:2:9: LexicalError: String não terminada
```

**Um caractere que a Cinza não usa.** `@`, `$`, `#`, `^`, `~`... fora de um texto ou de um
comentário. Os mais comuns vêm com a explicação:

```cinza
# meu programa
fn main() {}
```

```erro
prog.cinza:1:1: LexicalError: Caractere inesperado: '#': os comentários da Cinza começam com //
```

**O comentário de bloco.** Não existe: cada linha se comenta com `//`.

```cinza
fn main() {
  /* desligado por enquanto
  print(1); */
}
```

```erro
prog.cinza:2:3: LexicalError: A Cinza não tem comentário de bloco (/* ... */): comente cada linha com //
```

## E.3 Sintaxe

**O `;` que falta.** O erro aparece no **fim da linha** que ficou sem ele — e o `token` é o que veio
na linha seguinte:

```cinza
fn main() {
  i32 x = 1
  print(x);
}
```

```erro
prog.cinza:2:12: SyntaxError: Esperado ';' após declaração de variável (token: 'print')
```

**O `}` que falta.** Quando o arquivo acaba com um bloco aberto, a mensagem diz a linha do `{` que
não fechou. Aqui o `}` da linha 4 fechou o `if`, e o da `main` faltou:

```cinza
fn main() {
  if (true) {
    print(1);
}
```

```erro
prog.cinza:4:1: SyntaxError: Falta um '}': o '{' da linha 1 não foi fechado até o fim do arquivo
```

O recuo ajuda a achar qual: o `cinza fmt` recua cada bloco, e o que ficar torto mostra onde o `}`
falta.

**O `)` que falta.**

```cinza
fn main() {
  print((1 + 2);
}
```

```erro
prog.cinza:2:16: SyntaxError: Esperado ')' após argumentos (token: ';')
```

**A condição sem parênteses, o corpo sem chaves.**

```cinza
fn main() {
  i32 x = 1;
  if x > 0 {
    print(x);
  }
}
```

```erro
SyntaxError: Esperado '(' após 'if': a condição vai entre parênteses, if (x > 0) { ... }
```

**Um `else` solto.** O `else` vem logo depois do `}` do `if`; um `;` entre os dois separa o `if`
do `else`:

```cinza
fn main() {
  i32 x = 1;
  if (x > 0) {
    print("positivo");
  };
  else {
    print("não");
  }
}
```

```erro
SyntaxError: 'else' sem 'if': ele vem logo depois do '}' de um if
```

**Uma instrução fora de uma função.** No nível de cima só há declarações; o programa começa na
`main`.

```cinza
print("oi");

fn main() {}
```

```erro
prog.cinza:1:1: SyntaxError: Comando solto no nível superior: aqui só são permitidas declarações (fn, class, struct, enum, interface, error, const). Mova-o para dentro de 'fn main()'.
```

**Uma variável global.** Fora das funções, só `const` (capítulo 15).

```cinza
i32 contador = 0;

fn main() {}
```

```erro
SyntaxError: Variável global 'contador' precisa ser 'const': não há variáveis globais mutáveis.
```

**Uma variável sem valor inicial.** Só a lista, o dicionário e o opcional nascem sem `=`.

```cinza
fn main() {
  i32 total;
}
```

```erro
SyntaxError: 'total' deve ser inicializado na declaração.
Use: i32 total = 0;
```

**Uma forma de outra linguagem.** `def`, `elif`, `catch`, `++`, `switch`, o `c ? a : b`... cada uma tem
uma mensagem que diz o que usar; a lista está no apêndice C.

## E.4 Módulos

**Um `import` sem projeto.** Os módulos do programa só se importam num projeto (capítulo 18): rode
`cinza init` na pasta dele. Os módulos da biblioteca (`Math`, `Files`...) valem em qualquer lugar.

```cinza
import util;

fn main() {}
```

```erro
ImportError: 'import util': este programa não está num projeto (não há um czm.mod na pasta dele nem acima).
```

Os exemplos a seguir usam um projeto com um `util.cinza`:

<!-- projeto: erros_import -->
```cinza util.cinza
// util.cinza — um módulo com uma função pública e uma privada
module util;

pub fn dobro(i32 x) -> i32 {
  return x * 2;
}

fn segredo() -> i32 {
  return 42;
}
```

**O módulo que não existe.** O caminho do `import` parte da raiz do projeto (a pasta do `czm.mod`):

<!-- projeto: erros_import -->
<!-- variante -->
```cinza main.cinza
import utils;

fn main() {}
```

```erro
main.cinza:1:1: ImportError: módulo 'utils' não encontrado (procurado em: utils.cinza).
```

**O nome que não é `pub`.** Só o que o módulo marca com `pub` se usa de fora:

<!-- projeto: erros_import -->
<!-- variante -->
```cinza main.cinza
import util;

fn main() {
  print(util.segredo());
}
```

```erro
main.cinza:4:9: SemanticError: 'segredo' é privado no módulo 'util': declare-o com 'pub' para exportá-lo.
```

**O `module` com outro nome.** A primeira linha do arquivo diz o nome dele, que é o caminho a partir
da raiz:

<!-- projeto: erros_import -->
<!-- variante -->
<!-- roda: main.cinza -->
```cinza util.cinza
module utilidades;

pub fn dobro(i32 x) -> i32 {
  return x * 2;
}
```

```erro
util.cinza:1:1: ImportError: o arquivo 'util.cinza' declara 'module utilidades;', mas o nome dele é 'util'
```

**Um módulo da biblioteca sem o `import`.**

```cinza
fn main() {
  print(Math.sqrt(4.ff));
}
```

```erro
prog.cinza:2:9: SemanticError: 'Math' é um módulo da biblioteca, e precisa ser importado: comece o arquivo com import Math;
```

**O import circular.** Dois módulos que se importam um ao outro: `a.cinza → b.cinza → a.cinza`. O
que os dois usam vai para um terceiro módulo, que ambos importam.

## E.5 Semântico

**O tipo que não casa.** O valor precisa ser do tipo declarado; a mensagem sugere a conversão:

```cinza
fn main() {
  i32 x = "10";
}
```

```erro
prog.cinza:2:7: SemanticError: Tipo incompatível na declaração de 'x': declarado 'i32', mas atribuído 'string'. Converta com cast<i32>(valor)
```

O mesmo vale de um `i64` para um `i32` (o valor poderia não caber) e na volta de uma função
("Tipo de retorno incompatível").

**Inteiro com ponto flutuante.** As duas famílias não se misturam numa conta (capítulo 2):

```cinza
fn main() {
  i32 a = 1;
  f64 b = 2.5ff;
  print(a + b);
}
```

```erro
SemanticError: Operador '+' entre 'i32' e 'f64': inteiro e ponto flutuante não se misturam. Converta um dos lados com cast<T>(valor), ex.: cast<f64>(n)
```

**Texto com número.** Também não se comparam:

```cinza
fn main() {
  string idade = "30";
  print(idade > 18);
}
```

```erro
SemanticError: Comparação '>' não é suportada entre 'string' e 'i32': um texto e um número não se comparam; converta um dos lados (cast<i32>(texto), ou cast<string>(numero))
```

**O opcional sem resolver.** `input` devolve `string?`, porque a entrada pode acabar. Antes de usar
o valor, resolva a falta (capítulo 11):

```cinza
fn main() {
  string nome = input("nome: ");
}
```

```erro
SemanticError: Tipo incompatível na declaração de 'nome': declarado 'string', mas atribuído 'string?'. O valor é opcional ('string?'): resolva a ausência antes, com else (ex.: valor else padrão) ou com if (T v = valor) { ... }
```

A forma mais curta: `string nome = input("nome: ") else "";`.

**O número de argumentos.**

```cinza
fn soma(i32 a, i32 b) -> i32 {
  return a + b;
}

fn main() {
  print(soma(1));
}
```

```erro
prog.cinza:6:9: SemanticError: Número de argumentos errado em 'soma': esperados 2 argumento(s), mas recebeu 1
```

**O caminho sem `return`.** Uma função que devolve um valor precisa devolver em todos os caminhos:

```cinza
fn sinal(i32 x) -> string {
  if (x >= 0) {
    return "positivo";
  }
}

fn main() {}
```

```erro
SemanticError: Função 'sinal' não retorna em todos os caminhos de execução
```

Aqui falta o caso de `x` negativo: um `return` depois do `if`, ou um `else`.

**O nome que não existe — ou que já saiu de cena.** Uma variável vale do ponto em que é declarada
até o `}` do bloco dela:

```cinza
fn main() {
  if (true) {
    i32 y = 1;
  }
  print(y);
}
```

```erro
prog.cinza:5:9: SemanticError: Variável 'y' não declarada
```

**O `const` alterado.**

```cinza
fn main() {
  const i32 limite = 10;
  limite = 20;
}
```

```erro
SemanticError: Constante 'limite' não pode ser reatribuída.
```

**O campo privado.** Os campos de uma classe só se usam pelos métodos dela (capítulo 12):

```cinza
class Conta {
  i64 saldo = 0;
}

fn main() {
  Conta c = new Conta();
  print(c.saldo);
}
```

```erro
SemanticError: Campo 'saldo' é privado na classe 'Conta' e não pode ser acessado externamente
```

O caminho é um método público que devolva o saldo (`fn saldo_atual() -> i64`).

**A interface que a classe não cumpre.** Cada método da interface precisa estar na classe, com a
mesma assinatura (capítulo 13):

```cinza
interface Forma {
  fn area() -> f64;
}

class Quadrado : Forma {
  f64 lado = 1.ff;
}

fn main() {}
```

```erro
SemanticError: A classe 'Quadrado' declara ': Forma', mas não tem o método area() -> f64.
```

**O campo do struct que faltou.** Um campo sem valor inicial é obrigatório na criação (capítulo 9):

```cinza
struct Ponto {
  i32 x;
  i32 y;
}

fn main() {
  Ponto p = new Ponto(x: 1);
}
```

```erro
SemanticError: Na criação de 'Ponto', falta o campo obrigatório 'y' (ele não tem valor inicial)
```

**A condição que não é `bool`.** Um número não vale como verdadeiro ou falso:

```cinza
fn main() {
  i32 x = 1;
  if (x) {
    print(x);
  }
}
```

```erro
SemanticError: Condição do 'if' deve ser 'bool', mas recebeu 'i32'
```

Escreva a comparação: `if (x != 0)`.

**O código que nunca roda.** Depois de um `return` (ou `break`, `throw`...) no mesmo bloco:

```cinza
fn f() -> i32 {
  return 1;
  print("fim");
}

fn main() {}
```

```erro
SemanticError: Código inalcançável: esta instrução nunca é executada
```

**Sem `main`.**

```cinza
fn ajuda() {}
```

```erro
SemanticError: Função 'main' não encontrada: todo programa começa por ela.
```

## E.6 Execução

Um erro que acontece com o programa rodando vem com o **stack trace** (a pilha de chamadas): da
chamada onde o erro aconteceu (em cima) até a `main` (embaixo). Leia de cima para baixo para achar
onde, e de baixo para cima para entender como o programa chegou lá.

**O índice fora da lista.** Os índices vão de `0` a `size() - 1`:

```cinza
fn main() {
  list<i32> l = [1, 2, 3];
  print(l[3]);
}
```

```erro
prog.cinza:3:10: IndexError: índice 3 fora dos limites (tamanho: 3)
    em main (prog.cinza:3)
```

**A chave que não existe.** `d[k]` exige a chave; para o que pode faltar, `Dicts.get(d, k)`, que
devolve um opcional (capítulo 8):

```cinza
fn main() {
  dict<string, i32> idades = {{"ana", 30}};
  print(idades["bia"]);
}
```

```erro
prog.cinza:3:15: KeyError: chave 'bia' não encontrada no dicionário
```

**O texto que não é número.** `cast<i32>` lança `ValueError`; `Convert.to_i32` devolve `null`
(capítulo 21):

```cinza
fn main() {
  i32 n = cast<i32>("12a");
}
```

```erro
prog.cinza:2:11: ValueError: cast<i32>("12a"): não é um número inteiro (só sinal e dígitos)
```

**A divisão por zero.** Também em ponto flutuante (não há infinito na Cinza). Aqui a pilha mostra as
duas chamadas:

```cinza
fn divide(i32 a, i32 b) -> i32 {
  return a / b;
}

fn main() {
  print(divide(1, 0));
}
```

```erro
prog.cinza:2:12: ZeroDivisionError: divisão por zero
    em divide (prog.cinza:2)
    em main (prog.cinza:6)
```

**O número que não cabe.** Uma conta que passa da faixa do tipo é erro, nunca um valor errado em
silêncio:

```cinza
fn main() {
  i32 x = 2147483647;
  x += 1;
}
```

```erro
prog.cinza:3:3: OverflowError: 2147483647 + 1 excede a faixa de i32 (-2147483648 a 2147483647)
```

Se o número cresce tanto, o tipo é `i64`.

**A recursão sem fim.** Mais de 2000 chamadas aninhadas; a pilha mostra as 10 mais internas, o
número das omitidas e a de fora:

```cinza
fn conta(i64 n) -> i64 {
  return conta(n + 1);
}

fn main() {
  print(conta(0));
}
```

```erro
StackOverflowError: profundidade máxima de chamadas (2000) excedida ao chamar 'conta' (declarada em prog.cinza:1)
... (1989 chamadas omitidas)
    em main (prog.cinza:6)
```

**O arquivo que não abre.**

```cinza
import Files;

fn main() {
  print(Files.read("nao_existe.txt"));
}
```

```erro
prog.cinza:4:9: IOError: não foi possível abrir 'nao_existe.txt' para leitura
```

**Um erro do próprio programa.** Um `throw` que ninguém captura aparece com o nome do erro e a
mensagem — por isso vale escrever mensagens completas (capítulo 14):

```cinza
error SaldoInsuficiente;

fn saca(i64 saldo, i64 valor) -> i64 {
  if (valor > saldo) {
    throw SaldoInsuficiente("faltam " + (valor - saldo));
  }
  return saldo - valor;
}

fn main() {
  print(saca(100, 130));
}
```

```erro
prog.cinza:5:11: SaldoInsuficiente: faltam 30
    em saca (prog.cinza:5)
    em main (prog.cinza:11)
```

Na spec: [7.1](../spec/07-erros.md) (os erros de execução), [7.2](../spec/07-erros.md) (os de
compilação) e [7.3](../spec/07-erros.md) (o formato).
