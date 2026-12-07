# 5. Execução

## 5.1 Valores: cópia e compartilhamento

| Tipo                                              | Na atribuição, argumento e retorno |
|---------------------------------------------------|------------------------------------|
| números, `string`, `bool`, enum, `type`  | copiado                            |
| `pair<A, B>`                                      | copiado (e imutável)               |
| `struct`                                          | copiado — **cópia rasa**           |
| `list<T>`, `dict<K, V>`                           | compartilhado (mesma coleção)      |
| objeto de `class`                                 | compartilhado (mesmo objeto)       |
| erro                                              | compartilhado (imutável)           |

**Cópia rasa** de struct: os campos são copiados um a um; um campo `list`, `dict` ou objeto
continua apontando para a mesma coleção ou objeto. Um struct guardado numa lista ou noutro struct
é alterado no lugar (`l[0].x = 1`, `q.p.x = 1`).

```cinza
struct P { i64 x = 0; list<i64> l; }
fn main() {
  list<i64> compartilhada = [1];
  P a = new P(1, compartilhada);
  P b = a;
  b.x = 2;
  b.l.add(9);
  print(a.x, b.x, a.l);
}
// expect: 1 2 [1, 9]
```

## 5.2 Ordem de avaliação

- Operandos, argumentos de chamada e elementos de literais são avaliados **da esquerda para a
  direita**. Numa chamada de método, o objeto é avaliado antes dos argumentos. Na criação de
  struct pelo nome, os valores informados vêm na ordem escrita e depois os valores iniciais dos
  campos omitidos (seção 4.7).
- `&&`/`and` e `||`/`or` avaliam o lado direito só se necessário (curto-circuito); a alternativa
  de um `else` só é avaliada se o valor for `null` (seção 3.10); do ternário, só o valor do ramo
  escolhido é avaliado, depois da condição (seção 5.3).
- Numa atribuição, primeiro são avaliadas as partes do alvo (base e índices, da esquerda para a
  direita), depois o valor; então o valor é gravado. Em `a op= b`, o alvo é avaliado **uma única
  vez**, e o valor atual do alvo é lido **depois** de avaliar `b`. Se o valor alterar o lugar de
  destino (por exemplo, outro campo do mesmo struct), essa alteração é preservada; se removê-lo,
  a gravação lança o erro correspondente (`IndexError`, `KeyError`).

```cinza
struct P { i64 x = 1; i64 y = 0; }
fn g(list<P> l) -> i64 {
  l[0].y = 7;
  l[0].x = 100;
  return 5;
}
fn main() {
  list<P> l = [new P()];
  l[0].x += g(l);
  print(l[0]);
}
// expect: P{x: 105, y: 7}
```

```cinza
fn mostra(i64 n) -> i64 {
  print(n);
  return n;
}
fn main() {
  list<i64> l = [0, 0, 0];
  l[mostra(1)] = mostra(2);
  print(mostra(3) + mostra(4));
  print(false && mostra(5) == 5);
}
// expect: 1
// expect: 2
// expect: 3
// expect: 4
// expect: 7
// expect: false
```

## 5.3 Operadores

### Aritméticos: `+ - * / %`

- Os dois lados são da mesma família (seção 3.1): o mais estreito é promovido antes da conta e
  o resultado tem o tipo mais largo (`i32 + i64` é `i64`). Inteiro com ponto flutuante é erro de
  compilação.
- `/` entre inteiros **trunca em direção a zero** (`-7 / 2` é `-3`); o sinal de `%` segue o
  dividendo (`-7 % 2` é `-1`).
- Divisão ou resto por zero entre inteiros lança `ZeroDivisionError`.
- Resultado inteiro fora da faixa do tipo (`i32` ou `i64`; inclusive `-x` e `x / -1` com o
  menor valor) lança `OverflowError`. Já `x % -1` é sempre `0`, que cabe na faixa.
- Ponto flutuante: divisão por zero (inclusive `0.ff / 0.ff`) lança `ZeroDivisionError`, e um
  resultado além do maior valor finito do tipo lança `OverflowError` — infinito e NaN não existem
  na Cinza (seção 3.1). Resultado pequeno demais vira `0`. `%` só existe entre inteiros.
- `-` unário vale para números; `+` também concatena textos (abaixo).

A divisão entre inteiros é inteira: `cast<f64>(7 / 2)` dá `3`; para a divisão real, converta
antes: `cast<f64>(7) / 2.ff` dá `3.5`.

```cinza
fn main() {
  print(7 / 2, -7 / 2, 7 % 3, -7 % 2, 7.0ff / 2.ff, 7.5f / 3.f, cast<f64>(7) / 2.ff);
}
// expect: 3 -3 1 -1 3.5 2.5 3.5
```

```cinza
fn main() {
  i64 grande = 9223372036854775807;
  try { grande += 1; } except (OverflowError e) { print(e.kind); }
  try { print(1 / 0); } except (ZeroDivisionError e) { print(e.message); }
}
// expect: OverflowError
// expect: divisão por zero
```

### Concatenação

`+` com uma `string` de um lado e uma `string` ou qualquer primitivo do outro concatena, usando a
forma textual da seção 5.4. Coleções e objetos não se concatenam.

```cinza
fn main() {
  print("a" + 1 + 2, 1 + 2 + "a", "x" + true, "v" + 2.5ff);
}
// expect: a12 3a xtrue v2.5
```

### Comparação: `< <= > >=`

Entre números da mesma família (seção 3.1; `i32` com `i64` vale, inteiro com ponto flutuante não)
ou entre textos (ordem lexicográfica dos bytes UTF-8, ou seja, dos code points). Outros tipos não
se comparam por ordem.

### Igualdade: `== !=`

Os dois lados precisam ser do mesmo tipo, ou números da mesma família (`1 == cast<i64>(1)` é
`true`; `1 == 1.ff` é erro de compilação). `-0.ff == 0.ff` é `true`.

| Tipo                                  | Igualdade                                  |
|---------------------------------------|--------------------------------------------|
| primitivos, enum, `type`              | por valor                                  |
| `list`, `dict`, `pair`, `struct`      | estrutural (mesmos elementos/campos)       |
| objeto de classe, interface, erro     | identidade (o mesmo objeto)                |
| opcional (`T?`)                       | `null` só é igual a `null`; com valor, a do `T` |

### Lógicos: `&& || !` (e `and or not`)

Só sobre `bool`.

### Ternário: `(condição) ? a else b`

A condição, entre parênteses, é um `bool` (um `bool?` não serve: a ausência se resolve antes).
Se ela é `true`, o resultado é `a`; senão, `b` — e só o valor escolhido é avaliado. Os dois
valores precisam existir (uma chamada `void` não é valor; para escolher entre duas ações, um
`if`/`else`). O tipo do resultado segue a regra dos elementos de uma lista (seção 3.3): com um
tipo esperado em que os dois cabem (o da variável, do parâmetro, do retorno), é ele — `i64 x =
(c) ? 1 else 2;`, `i32? v = (c) ? n else null;`; sem ele, o tipo comum: o mesmo nos dois, ou o
mais largo da mesma família (`i32` e `i64` dão `i64`); entre famílias, um `cast<T>`. Um `const`
passa pelo ternário: o resultado que pode ser um `const` só vai para um `const` (seção 3.9). Com a
condição e os dois valores constantes, o ternário é uma expressão constante (vale num `const`
global).

```cinza
const bool DEPURA = false;
const i32 LIMITE = (DEPURA) ? 10 else 1000;

fn sinal(i32 n) -> string {
  return (n < 0) ? "negativo" else (n == 0) ? "zero" else "positivo";
}

fn main() {
  list<i32> l = [1, 2];
  i32 i = 5;
  var y = (i > 3) ? i else 10000000000;
  print(LIMITE, sinal(-3), sinal(0), (i < l.size()) ? l[i] else -1, y, type(y));
}
// expect: 1000 negativo zero -1 5 i64
```

```cinza
fn main() {
  i32 n = 5;
  string s = n > 3 ? "grande" : "pequeno";
}
// expect-error: 3:20: SyntaxError: A condição do ternário vai entre parênteses: (condição) ? valor else outro
```

### Atribuição composta: `+= -= *= /= %=`

`a op= b` equivale a `a = a op b` com `a` avaliado uma vez. O resultado precisa caber no tipo de
`a`: com `i32 x` e `i64 y`, `x += y;` é erro, porque `i32 + i64` dá `i64`.

## 5.4 Forma textual dos valores

É a forma usada por `print`, pela concatenação, por `format` e por `cast<string>`.

| Valor          | Forma                                                                  |
|----------------|------------------------------------------------------------------------|
| `i32`, `i64`   | dígitos decimais: `-42`                                                |
| `f32`, `f64`   | os dígitos da menor forma que volta ao mesmo número **no próprio tipo**: `3.14`, `0.1` (`0.1f` também sai `0.1`); com o expoente decimal de -4 a 15, a forma decimal (`100000`, `0.0001`; valor inteiro sem `.0`: `4`); fora disso, a científica, com o expoente com sinal e pelo menos dois dígitos (`1e-05`, `1.5e+16`, `1e+24`) — a regra do `repr` do Python; `-0` |
| `string`       | o próprio texto; dentro de coleções, entre aspas e escapado (`"a\"b"`, `"c\nd"`, `"\\"`, `\t`, `\r`; outro caractere de controle, `\u00XX`) |
| `bool`         | `true`, `false`                                                        |
| `list`         | `[1, 2]`, `["a", "b"]`                                                 |
| `dict`         | `{"b": 2, "a": 1}`, na ordem de inserção                               |
| `pair`         | `{1, "x"}`                                                             |
| `struct`       | `Ponto{x: 1, y: 2}`                                                    |
| objeto         | `<Pessoa object>`                                                      |
| erro           | `ValueError: mensagem`                                                 |
| enum           | `Cor.Verde`                                                            |
| tipo           | `i64`, `list<i64>`, `Ponto`                                            |

Um tipo declarado num **módulo importado** aparece com o nome do módulo, nesta forma e em tudo o
que mostra um tipo — `type(x)`, o `e.kind` de um erro, as mensagens de erro: `util.Ponto{x: 1}`,
`<util.Pessoa object>`, `util.Cor.Verde`, `Json.Value`, `list<util.Ponto>`. Assim dois módulos com
tipos de mesmo nome nunca se confundem. Um tipo do arquivo principal aparece só pelo nome.

Um struct pode conter a si mesmo por uma lista ou um dict (`s.filhos.add(s)`, seção 4.7). Na forma
textual, uma lista ou um dict que reaparece dentro de si mesmo sai como `[...]` ou `{...}`; e a
igualdade (seção 5.3) termina também nesses valores: o mesmo valor é igual a si mesmo, e dois
valores com a mesma estrutura, mesmo em ciclo, são iguais.

```cinza
struct Ponto { i64 x = 0; i64 y = 0; }
fn main() {
  print(123456.789ff, 4.0ff, 1.0ff / 4.ff, [1, 2], ["a"], {{"b", 2}, {"a", 1}}, {1, "x"}, new Ponto(1, 2));
}
// expect: 123456.789 4 0.25 [1, 2] ["a"] {"b": 2, "a": 1} {1, "x"} Ponto{x: 1, y: 2}
```

## 5.5 Instruções

### `if` / `else`

A condição precisa ser `bool`. `else if` encadeia. Com uma declaração, `if (T nome = opcional)`,
o primeiro bloco roda quando o opcional tem valor, com ele em `nome`; senão, o `else` (seção
3.10).

### `while`

Repete o bloco enquanto a condição (`bool`) for verdadeira. Com uma declaração,
`while (T nome = opcional)`, a cada volta o opcional é avaliado de novo, e o laço termina no
primeiro `null` (seção 3.10).

### `for`

```
for (tipo nome in iteravel) { ... }
```

| Iterável       | Cada volta recebe                                   |
|----------------|-----------------------------------------------------|
| `list<T>`      | um elemento, do primeiro ao último                  |
| `dict<K, V>`   | um `pair<K, V>`, na ordem de inserção               |
| `string`       | um caractere (code point UTF-8), como `string`      |

Os elementos são **copiados no início** do laço: alterar a coleção dentro do corpo não muda as
voltas. O tipo do iterador precisa aceitar o elemento (ou ser `var`); `for (i64 x in
lista_de_i32)` alarga cada elemento.

```cinza
fn main() {
  list<i64> l = [1, 2];
  for (i64 v in l) { l.add(v * 10); }
  print(l);
  for (string c in "ação") { print(c); }
}
// expect: [1, 2, 10, 20]
// expect: a
// expect: ç
// expect: ã
// expect: o
```

### `break` e `continue`

Só dentro de um laço; afetam o laço mais interno. Não podem sair de um bloco `finally`.

### `return`

Encerra a função. Numa função `void`, `return;` (sem valor); nas demais, `return valor;`. Uma
função com tipo de retorno precisa **retornar em todos os caminhos**: um caminho garante o
retorno se termina em `return` ou `throw`, se é um `if`/`else` com os dois ramos garantindo, um
`try` com o bloco e todos os `except` garantindo, ou um `while (true)` sem `break` que o encerre.

### Código inalcançável

Uma instrução depois de outra que **sempre sai do bloco** é erro de compilação. Sempre saem:
`return`, `throw`, `exit(...)`, `break`, `continue`, um `if`/`else` com os dois ramos saindo, um
`while (true)` sem `break` e um `try` com o bloco e todos os `except` saindo.

```cinza
fn f() -> i64 {
  return 1;
  print("nunca");
}
fn main() { print(f()); }
// expect-error: Código inalcançável
```

## 5.6 Exceções

### `throw`

`throw expressao;` lança um erro; a expressão precisa ser um erro (`ValueError("x")`, um erro
capturado...). Lançar de novo um erro capturado (`throw e;`) preserva o tipo, a mensagem, a
posição e o stack trace originais.

### `try` / `except` / `finally`

```
try { ... }
except (ValueError e) { ... }
except (Error e) { ... }
finally { ... }
```

- Um erro no bloco `try` vai para o **primeiro** `except` cujo tipo é o do erro, ou `Error` (que
  captura qualquer erro). Por isso `except (Error ...)` precisa ser o último, e repetir um tipo é
  erro. Sem `except` correspondente, o erro continua subindo.
- A variável do `except` existe só no bloco dele.
- O `finally` **sempre roda**: depois do fluxo normal, de um `return`, `break` ou `continue`
  dentro do `try` ou `except`, de um erro não capturado e de um erro lançado dentro do próprio
  `except`. Depois dele, o fluxo pendente continua (o erro sobe, o `return` acontece).
- Um erro lançado dentro do próprio `finally` **substitui** o fluxo pendente: o erro que estava
  subindo se perde (ou o `return` não acontece), e o erro novo sobe no lugar dele. `exit` conta
  como um erro que nenhum `except` captura (capítulo 6, `exit`): chamado dentro de um `finally`, ele
  substitui o fluxo pendente; e um erro lançado num `finally` que roda por causa de um `exit`
  substitui o `exit`. Como `return`, `break` e `continue` não podem sair de um `finally`, esses
  são os únicos jeitos de um `finally` mudar o fluxo pendente.
- `return`, `break` e `continue` não podem sair de um `finally`.

```cinza
fn divide(i64 a, i64 b) -> i64 {
  try {
    return a / b;
  } except (ZeroDivisionError e) {
    print("capturado:", e.message);
    return 0;
  } finally {
    print("finally");
  }
}
fn main() {
  print(divide(10, 2));
  print(divide(1, 0));
}
// expect: finally
// expect: 5
// expect: capturado: divisão por zero
// expect: finally
// expect: 0
```

```cinza
fn f() -> i32 {
  try { throw ValueError("primeiro"); }
  finally { throw IndexError("segundo"); }
}
fn g() -> i32 {
  try { return 1; }
  finally { throw KeyError("no lugar do return"); }
}
fn main() {
  try { f(); } except (Error e) { print(e.kind, e.message); }
  try { print(g()); } except (Error e) { print(e.kind, e.message); }
}
// expect: IndexError segundo
// expect: KeyError no lugar do return
```

```cinza
fn main() {
  try { throw ValueError("original"); }
  finally {
    print("no finally");
    exit(4);
  }
}
// expect: no finally
// expect-exit: 4
```

```cinza
fn main() {
  try { exit(3); }
  finally { throw KeyError("no lugar do exit"); }
}
// expect-error: KeyError: no lugar do exit
```

### Campos de um erro

`e.kind` (tipo, `string`), `e.message` (`string`), `e.line` e `e.column` (`i32`, a posição onde
o erro surgiu). São somente leitura.

### Erro não capturado

Termina o programa com código 1 e mostra o erro no formato do capítulo 7, seguido do stack trace
(da chamada mais interna para fora).

## 5.7 Coleções em execução

- Índice de `list` é um inteiro (`i32` ou `i64`; ponto flutuante é erro de compilação). Um literal
  negativo como índice é erro de compilação; um índice
  negativo ou além do fim, em runtime, lança `IndexError`.
- Ler `d[k]` com uma chave que não existe lança `KeyError`. `d[k] = v` **só atualiza** uma chave
  existente (com chave nova, `KeyError`); para inserir, use `d.add({k, v})`, que também substitui
  o valor se a chave já existir.

| `list<T>`          | Efeito                                                      |
|--------------------|-------------------------------------------------------------|
| `l.size()`         | número de elementos (`i32`)                                 |
| `l.add(x)`         | acrescenta `x` ao fim                                       |
| `l.remove(i)`      | remove o elemento do índice `i` (`IndexError` se inválido); os seguintes descem uma posição (custo proporcional a quantos vêm depois) |
| `l.has(i)`         | `true` se `i` é um índice válido                            |

| `dict<K, V>`       | Efeito                                                      |
|--------------------|-------------------------------------------------------------|
| `d.size()`         | número de entradas (`i32`)                                  |
| `d.add({k, v})`    | insere ou substitui                                         |
| `d.remove(k)`      | remove a chave (`KeyError` se não existir)                  |
| `d.has(k)`         | `true` se a chave existe                                    |
| `d.keys()`         | `list<K>` das chaves, na ordem de inserção                  |
| `d.values()`       | `list<V>` dos valores, na mesma ordem                       |

| `string`           | Efeito                                                      |
|--------------------|-------------------------------------------------------------|
| `s.size()`         | número de caracteres (code points UTF-8), não de bytes (`i32`) |
| `s[i]`             | o caractere do índice `i`, como `string`; `i` negativo conta do fim (`s[-1]` é o último); fora do tamanho, `IndexError` |
| `s[ini:fim]`       | o trecho de `ini` até `fim` (exclusive); `ini` omitido é `0`, `fim` omitido é o tamanho |
| `s[ini:fim:passo]` | de `passo` em `passo`; passo negativo anda para trás (`s[::-1]` inverte); passo `0` lança `ValueError` |

O `size()` de uma lista, de um dict e de um texto é `i32`: um tamanho acima de 2.147.483.647 lança
`OverflowError` em vez de chegar ao programa.

Índices e fatias contam **caracteres** e aceitam negativos, que contam do fim. As fatias **não**
ajustam limites: com passo positivo, `ini` e `fim` precisam ficar entre `0` e o tamanho, com
`ini ≤ fim` (o fim pode ser a posição depois do último caractere); com passo negativo, simétrico:
`ini` precisa ser um índice válido e `fim` pode ir até a posição antes do primeiro caractere
(`-tamanho - 1`), com `ini ≥ fim` — `s[-1:-7:-1]` inverte uma string de 6. Omitidos: do começo ao
fim (ou do último ao primeiro). Fora disso, `IndexError`.

Strings são **imutáveis**: `s[i] = ...` é erro de compilação. Índices negativos e fatias valem só
para `string`; em `list` o índice continua não-negativo e a fatia é `Lists.slice`.

As demais funções de texto e de lista estão nos módulos `Strings` e `Lists` (capítulo 6).

```cinza
fn main() {
  dict<string, i64> d = {{"a", 1}};
  d.add({"b", 2});
  d["a"] = 10;
  print(d, d.keys(), "ação".size());
  try { d["z"] = 0; } except (KeyError e) { print(e.kind); }
  string s = "coração";
  print(s[0], s[-1], s[2:5], s[:3], s[4:], s[::-1]);
  try { print(s[2:10]); } except (IndexError e) { print(e.kind); }
}
// expect: {"a": 10, "b": 2} ["a", "b"] 4
// expect: KeyError
// expect: c o raç cor ção oãçaroc
// expect: IndexError
```

## 5.8 Recursão

Cada chamada de função, método ou construtor ocupa um nível de profundidade. Acima de **2000**
níveis, a chamada lança `StackOverflowError` (capturável), em vez de travar o programa.

## 5.9 Memória

A memória é gerenciada automaticamente: um valor deixa de existir quando nada mais o alcança,
inclusive objetos que se referenciam em ciclo. O programa não observa quando isso acontece (não
há destrutores).
