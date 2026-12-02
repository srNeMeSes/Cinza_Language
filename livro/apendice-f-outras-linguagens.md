# Apêndice F. Vindo de outra linguagem

Quem já programa traz hábitos — e a maioria vale na Cinza. Este apêndice mostra o que **muda**,
tema por tema, para quem vem de Python, Java, C#, C, C++, JavaScript ou Go. Não é uma tabela de
tradução linha a linha: a Cinza não tenta ser nenhuma delas, e algumas coisas ficaram de fora de
propósito. As palavras de outras linguagens, com o que usar no lugar, estão no apêndice C.

## F.1 Em uma página

- **Tipos estáticos e explícitos**: `i32 x = 1;` (ou `var x = 1;`, com o tipo vindo do valor). Tudo
  o que pode ser conferido antes de rodar é conferido na compilação.
- **Sem `null` fora do opcional**: só um `T?` pode faltar, e ele precisa ser resolvido antes do uso
  (`x else padrao`).
- **Quatro números**: `i32`, `i64`, `f32`, `f64`. Inteiro e ponto flutuante não se misturam sem
  `cast`, e uma conta que não cabe no tipo é erro, nunca um valor errado em silêncio.
- **Sem herança**: classes, interfaces e composição. Sem funções como valor nem funções anônimas: um
  comportamento se passa num objeto que cumpre uma interface.
- **Erros são exceções com tipo** (`error Nome;`, `throw`, `try`/`except`/`finally`).
- **Um arquivo é um módulo**; o que ele exporta leva `pub`; o projeto tem um `czm.mod`.
- **Dois compiladores**: `cinza` roda na hora; `cinzac` gera um executável (capítulo 24).

## F.2 Tema por tema

### Declarar

| Linguagem | Como é lá |
|-----------|-----------|
| Python, JavaScript | sem tipo: `x = 1`, `let x = 1` |
| Java, C#, C, C++ | o tipo antes: `int x = 1;` (e `var`/`auto` para inferir) |
| Go | `x := 1`, ou `var x int = 1` |

**Na Cinza**: o tipo antes, como em Java (`i32 x = 1;`), ou `var x = 1;`. Não há variável global
mutável: no nível de cima, só `const`.

### A ausência de valor

| Linguagem | Como é lá |
|-----------|-----------|
| Python | `None` cabe em qualquer variável |
| Java, C# | `null` cabe em qualquer referência (o C# avisa nos tipos anuláveis) |
| C, C++ | `NULL`/`nullptr` nos ponteiros |
| JavaScript | `null` e `undefined` |
| Go | `nil` nos ponteiros, mapas, fatias, interfaces |

**Na Cinza**: só um `T?` admite `null`, e o compilador não deixa usá-lo como `T` sem resolver. O
`else` faz o papel do `??` do C# e do JavaScript:

```cinza
fn main() {
  string? apelido;
  string nome = apelido else "sem apelido";
  print(nome);
  if (string a = apelido) {
    print("tem:", a);
  } else {
    print("não tem");
  }
}
```

```saida
sem apelido
não tem
```

### Números

| Linguagem | Inteiro que estoura | `7 / 2` | `-7 / 2` | `1 / 0.0` |
|-----------|---------------------|---------|----------|-----------|
| Python | não estoura (cresce) | `3.5` | `-3.5` (`//` dá `-4`) | erro |
| Java, C# | dá a volta em silêncio | `3` | `-3` | infinito |
| C, C++ | comportamento indefinido | `3` | `-3` | infinito |
| JavaScript | todo número é `f64` | `3.5` | `-3.5` | `Infinity` |
| Go | dá a volta em silêncio | `3` | `-3` | infinito |

**Na Cinza**: a divisão de inteiros trunca, como em Java e Go; mas o que estoura e a divisão por
zero (também em ponto flutuante) são erros:

```cinza
fn main() {
  print(7 / 2, -7 / 2, -7 % 2, 7.ff / 2.ff);
  i32 grande = 2147483647;
  try {
    grande += 1;
  } except (OverflowError e) {
    print("não coube:", e.message);
  }
}
```

```saida
3 -3 -1 3.5
não coube: 2147483647 + 1 excede a faixa de i32 (-2147483648 a 2147483647)
```

E `i32 + f64` é erro de compilação: um dos lados vira o outro com `cast<f64>(n)`. Um `i32` passa
para um `i64` sozinho, porque sempre cabe; o contrário pede `cast`.

### Textos

| Linguagem | Como é lá |
|-----------|-----------|
| Python | `str`, índices por caractere, `f"{x}"` |
| Java, C# | `String`/`string`, unidades UTF-16, `"a" + 1` vira `"a1"` |
| C | `char*` terminado em zero, bytes |
| C++ | `std::string`, bytes |
| JavaScript | unidades UTF-16; `"5" + 1` é `"51"`, `"5" - 1` é `4` |
| Go | bytes UTF-8; `len` conta bytes |

**Na Cinza**: `string`, imutável, em UTF-8, e os índices e tamanhos contam **caracteres** (`"ação"`
tem 4). `"total: " + 3` é `"total: 3"`, como em Java; só o `+` junta texto com número.
`printf("{x}")` e `format` fazem a interpolação do Python. Não há tipo de caractere: um caractere é
um texto de tamanho 1.

### Coleções

| Linguagem | Lista | Dicionário | `b = a` com uma lista |
|-----------|-------|------------|----------------------|
| Python | `list`, de qualquer coisa | `dict`, ordem de inserção | a mesma lista |
| Java, C# | `ArrayList<T>`/`List<T>` | `HashMap`/`Dictionary`, sem ordem | a mesma lista |
| C++ | `std::vector<T>` | `std::map` (ordenado), `unordered_map` | uma **cópia** |
| JavaScript | `Array`, de qualquer coisa | `Map` ou objeto | a mesma lista |
| Go | fatia `[]T` | `map[K]V`, sem ordem | a mesma fatia (com ressalvas) |

**Na Cinza**: `list<T>` e `dict<K, V>`, de um tipo só; o dicionário guarda a **ordem de inserção**,
como no Python. Lista, dicionário e objeto são **compartilhados** (`b = a` é a mesma coleção); um
`struct` é **copiado**, como em C++ e Go:

```cinza
struct Ponto {
  i32 x;
}

fn main() {
  list<i32> a = [1, 2];
  list<i32> b = a;
  b.add(3);
  print(a);
  Ponto p = new Ponto(x: 1);
  Ponto q = p;
  q.x = 2;
  print(p.x, q.x);
}
```

```saida
[1, 2, 3]
1 2
```

O `==` compara o conteúdo de listas, dicionários e structs (dois dicionários com as mesmas
entradas são iguais em qualquer ordem); de objetos de classe, se são o mesmo objeto. Uma cópia
independente de uma lista é `Lists.copy(a)`.

### Funções

| Recurso | Python | Java, C# | C++ | JavaScript | Go | Cinza |
|---------|--------|----------|-----|------------|----|-------|
| sobrecarga (mesmo nome, outros parâmetros) | não | sim | sim | não | não | não |
| valor padrão de parâmetro | sim | C#: sim | sim | sim | não | não |
| funções como valor, lambdas | sim | sim | sim | sim | sim | não |
| vários valores de retorno | tupla | não | `tuple` | array | sim | um `pair`, ou um `struct` |

Na Cinza uma função tem um nome só e recebe todos os argumentos. O que nas outras se faz passando
uma função (ordenar por uma chave, filtrar) se faz com uma lista de chaves (`Lists.sort_by`) ou com
um objeto que cumpre uma interface (capítulos 13 e 17).

### Classes e objetos

| Linguagem | Herança | Interface | Visibilidade |
|-----------|---------|-----------|--------------|
| Python | sim, múltipla | por convenção ("duck typing") | `_nome` por convenção |
| Java, C# | sim, simples | declarada (`implements`, `:`) | `public`, `private`... |
| C++ | sim, múltipla | classes abstratas | `public:`, `private:` |
| JavaScript | sim, por protótipo | por convenção | `#campo` |
| Go | não (composição) | **implícita**: basta ter os métodos | maiúscula exporta |

**Na Cinza**: sem herança; a classe **declara** as interfaces que cumpre (`class A : Forma`), como
em Java, e o compilador confere. Os campos são sempre privados; os métodos públicos e o construtor
ficam num bloco `pub { }`. O objeto atual é `self`. Um `struct` é só dados, todos públicos, sem
métodos (capítulos 9, 12 e 13).

### Erros

| Linguagem | Como é lá |
|-----------|-----------|
| Python, C#, JavaScript | exceções |
| Java | exceções, algumas obrigatórias na assinatura (`throws`) |
| C | códigos de retorno, `errno` |
| C++ | exceções, ou códigos |
| Go | o erro é um valor de retorno (`val, err := f()`), e `panic` |

**Na Cinza**: exceções com tipo, como em Python e C#: `error SaldoInsuficiente;` declara o tipo,
`throw SaldoInsuficiente("mensagem")` lança, `try`/`except`/`finally` captura. Nada na assinatura
diz o que uma função lança. O que pode faltar sem ser erro (uma busca que não acha) devolve um
opcional, não lança (capítulos 11 e 14).

### Genéricos

| Linguagem | Como é lá |
|-----------|-----------|
| Python | dicas de tipo, não conferidas ao rodar |
| Java | `<T>`, apagados na compilação |
| C# | `<T>`, guardados na execução |
| C++ | templates, conferidos em cada uso |
| Go | `[T any]`, com restrições |

**Na Cinza**: colchetes, como em Go — `fn maior[T](list<T> l) -> T`, `class Pilha[T]` — conferidos
em cada uso, como os templates do C++, com o rastro dos usos na mensagem de erro. Os tipos entre
ângulos (`list<T>`, `dict<K, V>`) são só os embutidos (capítulos 16 e 17).

### Módulos e pacotes

| Linguagem | Como é lá |
|-----------|-----------|
| Python | um arquivo é um módulo; `pip` |
| Java | pacotes por pasta; Maven, Gradle |
| C#| `namespace`; NuGet |
| C, C++ | `#include` de cabeçalhos |
| JavaScript | `import`/`export`; npm |
| Go | pacotes por pasta, `go.mod` |

**Na Cinza**: um arquivo é um módulo, com o nome na primeira linha (`module modelo.tarefa;`); o
`import` parte da raiz do projeto (a pasta do `czm.mod`, como o `go.mod`); o que se exporta leva
`pub`. Os pacotes vêm de um repositório git, numa tag (`cinza add`), com as versões travadas no
`czm.lock` (capítulos 18 e 19).

### O programa

| | Cinza |
|-|-------|
| Onde começa | `fn main()` ou `fn main(list<string> args)` (os argumentos, sem o nome do programa) |
| Código de saída | `exit(n)`; um erro não capturado sai com `1` |
| Escrever | `print(a, b)` (separados por espaço) e `printf("{a} e {b}")` |
| Ler | `input("prompt: ")`, que devolve `string?` (`null` no fim da entrada) |
| Memória | automática: nada de `free`/`delete`, e sem destrutores |

## F.3 Um programa traduzido

Contar as palavras de um texto e mostrar as mais frequentes. Em Python:

```python
texto = "o gato e o rato e o cão"
contagem = {}
for p in texto.split():
    contagem[p] = contagem.get(p, 0) + 1
for p, n in sorted(contagem.items(), key=lambda par: -par[1])[:3]:
    print(p, n)
```

Na Cinza:

```cinza
import Dicts;
import Lists;
import Strings;

fn main() {
  string texto = "o gato e o rato e o cão";
  dict<string, i32> contagem;
  for (string p in Strings.words(texto)) {
    contagem.add({p, (Dicts.get(contagem, p) else 0) + 1});
  }
  list<string> palavras = contagem.keys();
  list<i32> chaves;
  for (string p in palavras) {
    chaves.add(-contagem[p]);
  }
  Lists.sort_by(palavras, chaves);
  for (string p in Lists.slice(palavras, 0, 3)) {
    print(p, contagem[p]);
  }
}
```

```saida
o 3
e 2
gato 1
```

O que mudou:

- **Os tipos aparecem**: `dict<string, i32>`, `list<string>`. O dicionário nasce vazio sem `= {}`.
- **A chave que pode faltar** vem de `Dicts.get`, um `i32?`, resolvido com `else 0` — o
  `contagem.get(p, 0)` do Python, com o tipo dizendo que pode faltar.
- **A chave nova entra pelo `add`**, que insere ou troca. `contagem[p] = ...` só troca o valor de
  uma chave que já existe; com uma chave nova, é `KeyError` — um erro de digitação no nome da chave
  não cria uma entrada nova em silêncio.
- **Sem a lambda**: a ordem vem de uma lista de chaves na mesma posição (`Lists.sort_by`); o `-` põe
  as maiores primeiro. A ordenação é estável: no empate, fica a ordem de inserção (por isso "gato"
  vem antes de "rato").
- **`Lists.slice`** no lugar do `[:3]`, que na Cinza só existe para texto.

Na spec: a filosofia e as convenções no [README da spec](../spec/README.md).
