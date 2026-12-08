# Apêndice C. Palavras reservadas

## C.1 As palavras-chave

Estas 34 palavras têm um papel fixo na linguagem e não podem ser nome de nada:

| Para | Palavras |
|------|----------|
| declarar | `fn` `struct` `class` `enum` `interface` `error` `const` `pub` `extern` |
| módulos | `module` `import` `as` |
| decidir e repetir | `if` `else` `while` `for` `in` `break` `continue` `return` `yield` |
| erros | `try` `except` `finally` `throw` |
| valores e objetos | `true` `false` `null` `self` `new` `cast` |
| lógica | `and` `or` `not` |

## C.2 Os nomes de tipo

Também reservados:

```text
i32  i64  f32  f64  string  str  bool  void  var  list  dict  pair
```

Usar uma palavra reservada como nome é erro, com a palavra na mensagem:

```cinza
fn main() {
  i32 class = 1;
}
```

```erro
SyntaxError: Esperado nome da variável: 'class' é uma palavra reservada e não pode ser usada como nome; escolha outro
```

## C.3 Reservada para o futuro: `big`

Uma palavra é reservada sem ter uso ainda: **`big`**. Ela está guardada para uma versão futura da
Cinza — um **inteiro de precisão arbitrária**, que cresce o quanto o número precisar, sem nunca
estourar, como o `int` do Python. Ele ficaria no topo da família dos inteiros, e a regra de sempre
continuaria valendo: a promoção não perde nada (`i32` → `i64` → `big`).

Por que reservar agora? A partir da 1.0, a Cinza promete que um programa que compila continua
compilando. Transformar em palavra reservada um nome que hoje é válido — uma variável chamada `big`
— quebraria essa promessa. Reservada antes, a palavra pode virar um tipo em qualquer versão 1.x sem
quebrar nada.

Por enquanto, `big` não serve de nome nem de tipo:

```cinza
fn main() {
  i64 big = 1;
}
```

```erro
SyntaxError: Esperado nome da variável: 'big' é uma palavra reservada para uma versão futura da Cinza (o inteiro de precisão arbitrária), e não pode ser usada como nome; escolha outro
```

Para números maiores que os de um `i64` (até 9.223.372.036.854.775.807), não há ainda um tipo na
linguagem: uma extensão em C++ (capítulos 27 e 28) pode trazer uma biblioteca de números grandes.

## C.4 Os sinônimos

| Palavra | É o mesmo que |
|---------|---------------|
| `and` | `&&` |
| `or` | `\|\|` |
| `not` | `!` |
| `str` | `string` |

São sinônimos exatos: mesmo significado e mesma precedência. O livro usa `and`, `or`, `not` e
`string`; escolha uma forma e mantenha-a no projeto.

```cinza
fn main() {
  str s = "cinza";
  string t = s;
  print(type(s), true && !false, true and not false, false || true, false or true);
}
```

```saida
string true true true true
```

## C.5 As embutidas não são reservadas

`print`, `printf`, `format`, `input`, `range`, `type`, `exit` e `pause` são **funções**, disponíveis
sem `import` (capítulo 5). Não são palavras reservadas: uma função do programa com o mesmo nome tem
precedência — e passa a valer no arquivo inteiro:

```cinza
fn type(i32 x) -> string {
  return "meu type";
}

fn main() {
  print(type(1));
}
```

```saida
meu type
```

Funciona, mas confunde quem lê: prefira outro nome.

## C.6 Depois do apelido de um módulo

Logo depois de `apelido.`, uma palavra reservada vale como nome. É o que permite as funções do
`Random` com o nome do tipo que devolvem:

```cinza
import Random;

fn main() {
  i32 d = Random.i32(1, 6);
  print(d >= 1 and d <= 6);
}
```

```saida
true
```

## C.7 Os nomes são ASCII

Um nome (de variável, função, tipo...) usa só letras sem acento, dígitos e `_`, e não começa com
dígito. Acentos ficam nos textos e nos comentários:

```cinza
fn main() {
  i32 ação = 1;
}
```

```erro
LexicalError: Identificadores não podem conter 'ç' (em 'ação'). Use apenas letras sem acento (a-z, A-Z), dígitos e '_'.
```

## C.8 Palavras de outras linguagens

Estas palavras **não existem** na Cinza. O compilador as reconhece e diz o que usar no lugar:

| Escrito | Na Cinza |
|---------|----------|
| `def`, `function`, `func`, `fun`, `void f()`, `int f()` | `fn f()`, `fn f() -> i32` |
| `let`, `val`, `auto` | o tipo (`i32 x = 1;`) ou `var` |
| `final` | `const` |
| `public`, `export` | `pub` |
| `private`, `protected` | nada: os campos são privados, e os métodos fora do `pub { }` também |
| `static` | uma função ou um `const` no nível de cima |
| `this` | `self` |
| `extends`, `super`, `abstract` | não há herança: interfaces e composição |
| `implements` | `class A : Interface` |
| `elif`, `elseif` | `else if` |
| `switch`, `match` | `if` / `else if`, ou um `dict` |
| `do ... while` | `while (true)` com `break` |
| `foreach` | `for (T x in colecao)` |
| `catch` | `except` |
| `raise` | `throw` |
| `nil`, `None` | `null`, só num tipo opcional (`T?`) |
| `int`, `long`, `float`, `double`, `boolean`, `char` | `i32`, `i64`, `f32`, `f64`, `bool`, `string` |
| `async` | não há concorrência na linguagem |
| `len(x)` | `x.size()` |
| `println`, `console.log` | `print` |
| `typeof(x)` | `type(x)` |

E também não existem, com uma mensagem que diz o que usar: o ternário do C, `a ? b : c` (o da
Cinza é `(a) ? b else c`), os operadores `++` e `--`, o `for` de três partes do C, os valores padrão dos parâmetros e as funções anônimas.

Uma mensagem dessas, por exemplo:

```cinza
def soma(i32 a, i32 b) {
  return a + b;
}

fn main() {}
```

```erro
SyntaxError: A Cinza declara funções com fn: fn soma(...) { ... }
```

Na spec: [1.3](../spec/01-lexico.md) (os nomes) e [1.4](../spec/01-lexico.md) (as palavras
reservadas).
