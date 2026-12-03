# Apêndice B. Precedência e associatividade

Quando uma expressão tem vários operadores, a **precedência** diz qual se aplica primeiro, e a
**associatividade** diz a ordem entre operadores do mesmo nível. Na dúvida, parênteses: eles nunca
estão errados, e o leitor agradece.

## B.1 A tabela

Do que liga mais fraco (1) ao que liga mais forte (9):

| Nível | Operadores | Associa | Exemplo | Lido como |
|-------|------------|---------|---------|-----------|
| 1 | `else` (opcional) e o ternário `(c) ? a else b` | à direita | `(p) ? 1 else (q) ? 2 else 3` | `(p) ? 1 else ((q) ? 2 else 3)` |
| 2 | `or` `\|\|` | à esquerda | `a or b and c` | `a or (b and c)` |
| 3 | `and` `&&` | à esquerda | `a and b == c` | `a and (b == c)` |
| 4 | `==` `!=` | à esquerda | `x + 1 == y` | `(x + 1) == y` |
| 5 | `<` `<=` `>` `>=` | — | `a + 1 < b * 2` | `(a + 1) < (b * 2)` |
| 6 | `+` `-` | à esquerda | `10 - 4 - 3` | `(10 - 4) - 3` |
| 7 | `*` `/` `%` | à esquerda | `1 + 2 * 3` | `1 + (2 * 3)` |
| 8 | `-` `not` `!` (unários) | à direita | `-x * 2` | `(-x) * 2` |
| 9 | `.campo` `.metodo()` `[i]` `[a:b]` chamada | à esquerda | `-l[0]` | `-(l[0])` |

Os sinônimos (`and` e `&&`, `or` e `||`, `not` e `!`) têm exatamente o mesmo nível. As comparações
(nível 5) não encadeiam: `a < b < c` é erro (abaixo).

A atribuição (`=`, `+=`, `-=`, `*=`, `/=`, `%=`) não está na tabela porque não é um operador: é uma
instrução, que não tem valor (apêndice A).

## B.2 Na prática

```cinza
fn main() {
  print(1 + 2 * 3, (1 + 2) * 3, 10 - 4 - 3, 2 * 3 % 4, -2 * 3);
  print("total: " + 1 + 2, "total: " + (1 + 2));
  print(true or false and false, (true or false) and false);
  print(not false and false, not (false and false));
}
```

```saida
7 9 3 2 -6
total: 12 total: 3
true false
false true
```

Repare em:

- **`"total: " + 1 + 2`** associa à esquerda: primeiro `"total: " + 1`, que já é texto, e depois
  `+ 2` — `total: 12`. Para somar antes, parênteses.
- **`and` liga mais forte que `or`**, como a multiplicação liga mais que a soma.
- **`not` se aplica só ao que vem logo depois**: `not false and false` é `(not false) and false`.

## B.3 O `else` liga mais fraco que tudo

O `else` de um opcional (capítulo 11) fica no nível mais baixo. Assim `x else 0 + 1` é
`x else (0 + 1)` — o `+ 1` só vale quando `x` falta:

```cinza
fn main() {
  i32? x = 5;
  i32? nada;
  print(x else 0 + 1, (x else 0) + 1, nada else 0 + 1);
  print(nada else nada else 7);
}
```

```saida
5 6 1
7
```

Para somar 1 ao resultado, os parênteses vão em volta do `else`: `(x else 0) + 1`. E vários `else`
seguidos associam à direita: o primeiro valor que existir.

O ternário (capítulo 3) fica no mesmo nível, com a mesma regra: o segundo valor vai até onde a
expressão vai. `(c) ? 1 else 2 + 3` é `(c) ? 1 else (2 + 3)`, e para somar ao resultado, parênteses
em volta do ternário inteiro:

```cinza
fn main() {
  bool c = true;
  print((c) ? 1 else 2 + 3, ((c) ? 1 else 2) + 3);
}
```

```saida
1 4
```

## B.4 Os casos que pegam desprevenido

**O `not` antes de uma comparação.** Em Python, `not x == 0` nega a comparação; na Cinza, o `not`
liga mais forte e se aplica ao `x`. Com um número, o compilador avisa:

```cinza
fn main() {
  i32 x = 3;
  if (not x == 0) {
    print("não é zero");
  }
}
```

```erro
SemanticError: Operador 'not' requer 'bool', mas recebeu 'i32'. O 'not' se aplica só ao que vem logo depois: 'not a == 1' é '(not a) == 1'; para negar a comparação, use parênteses ('not (a == 1)') ou '!='
```

**As comparações encadeadas.** `1 < x < 10` é lido `(1 < x) < 10`, que compara um `bool` com um
número:

```cinza
fn main() {
  i32 a = 1;
  print(a < 2 < 3);
}
```

```erro
SemanticError: A Cinza não encadeia comparações: 'a < b < c' compara o resultado de 'a < b' (um bool) com c. Escreva 'a < b and b < c'
```

**A atribuição encadeada.** `a = b = 0` não existe, porque a atribuição não tem valor:

```cinza
fn main() {
  i32 a = 0;
  i32 b = a = 5;
}
```

```erro
SyntaxError: Uma atribuição não é uma expressão na Cinza (não tem valor): faça a atribuição numa instrução própria
```

**O menos unário e o literal.** `-2 * 3` é `(-2) * 3`, e `-9223372036854775808` é um literal só (o
menor `i64`), embora `9223372036854775808` sozinho não caiba.

## B.5 A ordem de avaliação

A precedência diz como a expressão se agrupa; a **ordem** em que as partes rodam é sempre da
esquerda para a direita — os operandos, os argumentos de uma chamada, os elementos de uma lista. E
`and` e `or` **param cedo**: se o lado esquerdo já decide, o direito não roda. É o que torna segura
uma conferência como esta:

```cinza
fn main() {
  list<i32> vazia;
  if (vazia.size() > 0 and vazia[0] == 1) {
    print("começa com 1");
  } else {
    print("não começa com 1");
  }
}
```

```saida
não começa com 1
```

Sem a parada cedo, `vazia[0]` lançaria `IndexError`.

Na spec: [2.4](../spec/02-gramatica.md) (a gramática e a tabela), [5.2](../spec/05-execucao.md) (a
ordem de avaliação) e [5.3](../spec/05-execucao.md) (os operadores).
