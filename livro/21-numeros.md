# 21. Números: `Math`, `Random` e `Convert`

**Objetivos.** Ao fim deste capítulo você sabe:

- usar as funções do `Math` e prever o tipo do resultado (a largura do argumento);
- tratar o que sai do domínio ou estoura, que é erro e nunca infinito nem NaN;
- arredondar como se espera, e comparar números de ponto flutuante;
- gerar números aleatórios reproduzíveis e converter entre bases.

**Pré-requisitos.** O capítulo 2 (as duas famílias de números) e o 14 (erros).

---

A Cinza tem duas famílias de números — os inteiros `i32` e `i64` e os de ponto flutuante `f32` e
`f64` (capítulo 2) — e três módulos para trabalhar com eles: `Math` (as contas), `Random` (o acaso)
e `Convert` (as conversões que o `cast` não faz). Em todos, a mesma regra do resto da linguagem: o
que não tem resultado é um **erro**, e nunca um valor especial que se espalha em silêncio.

## 21.1 A largura do argumento

As funções de ponto flutuante do `Math` devolvem o tipo que recebem: com um `f32`, um `f32`; com um
`f64`, um `f64`.

```cinza
import Math;

fn main() {
  print(Math.sqrt(2.f), type(Math.sqrt(2.f)));
  print(Math.sqrt(2.ff), type(Math.sqrt(2.ff)));
  i32 n = 10;
  print(Math.sqrt(cast<f64>(n)));
}
```

```saida
1.4142135 f32
1.4142135623730951 f64
3.1622776601683795
```

Um inteiro não entra onde se espera ponto flutuante — a conversão entre as famílias é sempre
escrita:

```cinza raiz.cinza
import Math;

fn main() {
  print(Math.sqrt(2));
}
```

```erro
raiz.cinza:4:9: SemanticError: Argumento 1 de 'Math.sqrt': esperado 'f32' ou 'f64', mas recebeu 'i32': inteiro não entra onde se espera ponto flutuante; escreva o literal com .ff (2.ff) ou converta com cast<f64>(n)
```

`Math.pi`, `Math.tau` (2π) e `Math.e` são `f64`. Os ângulos da trigonometria são em radianos, e
`Math.degrees` e `Math.radians` convertem:

```cinza
import Math;

fn main() {
  print(Math.pi, Math.tau, Math.e);
  print(Math.round_to(Math.sin(Math.pi / 6.ff), 10), Math.degrees(Math.pi), Math.radians(180.ff));
  print(Math.hypot(3.ff, 4.ff), Math.round_to(Math.atan2(1.ff, 1.ff), 4), Math.log_base(8.ff, 2.ff));
}
```

```saida
3.141592653589793 6.283185307179586 2.718281828459045
0.5 180 3.141592653589793
5 0.7854 3
```

(O `Math.round_to(..., 10)` no seno esconde o último dígito: `sin(π/6)` em ponto flutuante dá
`0.49999999999999994` — a seção 21.4 explica por quê.)

## 21.2 Fora do domínio, ou grande demais: erro

Raiz de negativo, logaritmo de zero, arco seno de 2: não há resultado real. Em C, C++, Java, C# e
JavaScript, essas contas devolvem `NaN` ("não é um número") ou infinito, que seguem pelas contas
seguintes sem ninguém perceber. Na Cinza — como no módulo `math` do Python — é **`ValueError`**, no
lugar da conta:

```cinza raiz_negativa.cinza
import Math;

fn main() {
  print(Math.sqrt(-1.ff));
}
```

```erro
raiz_negativa.cinza:4:9: ValueError: 'sqrt' de número negativo
```

E o que não cabe no tipo é **`OverflowError`**:

```cinza
import Math;

fn main() {
  for (i32 i in range(0, 5)) {
    try {
      if (i == 0) {
        print(Math.log(0.ff));
      }
      if (i == 1) {
        print(Math.asin(2.ff));
      }
      if (i == 2) {
        print(Math.exp(1000.ff));
      }
      if (i == 3) {
        print(Math.pow(0.ff, -1.ff));
      }
      if (i == 4) {
        print(Math.factorial(21));
      }
    } except (Error e) {
      print(e.kind + ":", e.message);
    }
  }
}
```

```saida
ValueError: 'log' só é definido para números positivos
ValueError: 'asin' só é definido de -1 a 1
OverflowError: resultado de 'exp' grande demais
ZeroDivisionError: 'pow' de 0 com expoente negativo (divisão por zero)
OverflowError: 'factorial(21)' não cabe em i64 (o máximo é 20)
```

Também o valor absoluto do menor inteiro, que não tem o positivo correspondente:

```cinza absoluto.cinza
import Math;

fn main() {
  i32 menor = -2147483647 - 1;
  print(Math.abs(menor));
}
```

```erro
absoluto.cinza:5:9: OverflowError: 'abs' do menor i32 não cabe em i32
```

> **Por quê?** Um `NaN` é contagioso: qualquer conta com ele dá `NaN`, e qualquer comparação dá
> `false` — até `x == x`. Um erro de domínio na linha 10 aparece, se aparecer, como um resultado
> estranho na linha 200. A Cinza para na linha 10, com o nome da função e o motivo (seção 3.1 da
> spec: não há infinito nem NaN).

## 21.3 Arredondar

| Função | Devolve | O que faz |
|--------|---------|-----------|
| `Math.floor(x)` | `i64` | o maior inteiro ≤ `x` (`-2.5` → `-3`) |
| `Math.ceil(x)` | `i64` | o menor inteiro ≥ `x` |
| `Math.trunc(x)` | `i64` | corta as casas, em direção ao zero (`-2.7` → `-2`) |
| `Math.round(x)` | `i64` | o inteiro mais próximo; a metade **se afasta do zero** (`2.5` → `3`, `-2.5` → `-3`) |
| `Math.round_to(x, casas)` | o tipo de `x` | arredonda para as casas decimais, com a mesma regra |

```cinza
import Math;

fn main() {
  print(Math.floor(2.7ff), Math.ceil(2.1ff), Math.trunc(-2.7ff), Math.floor(-2.5ff));
  print(Math.round(2.5ff), Math.round(-2.5ff), Math.round(0.5ff), Math.round(1.4ff));
  print(Math.round_to(2.675ff, 2), Math.round_to(1.005ff, 2), Math.round_to(2.5ff, 2), format("{2.5ff:.2f}"));
  print(type(Math.round(2.5ff)), type(Math.round_to(2.675ff, 2)));
}
```

```saida
2 3 -2 -3
3 -3 1 1
2.68 1.01 2.5 2.50
i64 f64
```

Dois detalhes que surpreendem quem vem de outras linguagens:

- **A metade se afasta do zero**, como se aprende na escola. O `round` do Python arredonda a metade
  para o par (`round(2.5)` é `2`), e o `Math.round` do JavaScript a arredonda para cima
  (`Math.round(-2.5)` é `-2`).
- **`round_to` arredonda o número como ele é escrito.** `2.675` não é exato em binário — guardado,
  ele é `2.67499999...` —, e por isso o `round(2.675, 2)` do Python dá `2.67`. A Cinza arredonda o
  `2.675` que você escreveu e vê na tela: `2.68`. O mesmo vale para o `{x:.2f}` do `printf`.

`round_to` devolve um número, e um número se mostra sem os zeros do fim (`2.5`, não `2.50`). Para
escrever com as casas fixas — dinheiro, por exemplo —, o formato do `printf`: `{x:.2f}`.

## 21.4 Comparar números de ponto flutuante

```cinza
import Math;

fn main() {
  print(0.1ff + 0.2ff, 0.1ff + 0.2ff == 0.3ff);
  print(Math.is_close(0.1ff + 0.2ff, 0.3ff));
  f64 soma = 0.ff;
  for (i32 i in range(0, 10)) {
    soma += 0.1ff;
  }
  print(soma, soma == 1.ff, Math.is_close(soma, 1.ff));
}
```

```saida
0.30000000000000004 false
true
0.9999999999999999 false true
```

`0.1` não existe em binário, assim como `1/3` não existe em decimal: o que se guarda é o número
binário mais próximo, e as contas acumulam a diferença. Não é um defeito da Cinza: é o padrão IEEE
754, o mesmo de praticamente todo processador e linguagem. A Cinza mostra o número como ele é
(`0.30000000000000004`), em vez de arredondar na hora de mostrar e esconder a diferença.

A consequência: **dois `f64` não se comparam com `==`**, a não ser em casos exatos (inteiros
pequenos, potências de 2, o zero). `Math.is_close(a, b)` compara com a tolerância do tipo — uma
diferença relativa de até 10⁻⁹ em `f64` (10⁻⁵ em `f32`).

> **Cuidado.** Para dinheiro, contas em `f64` acumulam erros de centavo. O jeito seguro é contar em
> **centavos**, num `i64`: `i64 preco = 1999;` é R$ 19,99, e as contas são exatas. Só na hora de
> mostrar o valor vira reais.

## 21.5 Inteiros

```cinza
import Math;

fn main() {
  print(Math.abs(-7), Math.sign(-3), Math.min(4, 9), Math.max(2.5ff, 1.ff), Math.clamp(15, 0, 10));
  print(Math.gcd(12, 18), Math.lcm(4, 6), Math.is_even(10), Math.factorial(10), Math.is_prime(97));
}
```

```saida
7 -1 4 2.5 10
6 12 true 3628800 true
```

`abs`, `min`, `max` e `clamp` servem às duas famílias e devolvem o tipo que recebem. Para o menor e
o maior de uma **lista**, `Lists.min` e `Lists.max` (capítulo 7).

A divisão de inteiros corta em direção ao zero, e o resto tem o sinal do dividendo, como em C, Java
e C#:

```cinza
fn main() {
  print(7 / 2, 7.ff / 2.ff, 7 % 2, -7 / 2, -7 % 2);
}
```

```saida
3 3.5 1 -3 -1
```

(No Python, `-7 // 2` é `-4` e `-7 % 2` é `1`: ele arredonda para baixo.)

## 21.6 Números aleatórios

O módulo `Random` sorteia:

| Função | Sorteia |
|--------|---------|
| `Random.i32(a, b)`, `Random.i64(a, b)` | um inteiro de `a` a `b`, **os dois inclusive** (um dado: `Random.i32(1, 6)`) |
| `Random.f64()` | um `f64` de `0` (inclusive) a `1` (exclusive) |
| `Random.f64_range(a, b)` | um `f64` de `a` a `b` (exclusive) |
| `Random.bool()`, `Random.chance(p)` | `true` com 50%, ou com probabilidade `p` |
| `Random.gauss(media, desvio)` | um número da distribuição normal |
| `Random.choice(l)`, `Random.sample(l, k)` | um elemento; `k` elementos de posições diferentes |
| `Random.shuffle(l)` | embaralha a lista, no lugar |

Os sorteios mudam a cada execução. Para repetir a mesma sequência — num teste, numa simulação que
outra pessoa precisa conferir —, `Random.seed(n)` fixa o ponto de partida:

```cinza
import Random;

fn main() {
  Random.seed(42);
  list<i32> a;
  for (i32 i in range(0, 5)) {
    a.add(Random.i32(1, 6));
  }
  Random.seed(42);
  list<i32> b;
  for (i32 i in range(0, 5)) {
    b.add(Random.i32(1, 6));
  }
  print(a == b, a.size());
}
```

```saida
true 5
```

A mesma semente dá a mesma sequência **na mesma implementação**: a sequência exata não faz parte da
especificação, e pode mudar de uma versão para outra (ou entre a CVM e o `cinzac`). Por isso o
exemplo mostra que as duas listas são iguais, e não os números.

Um dado justo, jogado 6000 vezes, dá perto de 1000 de cada face:

```cinza
import Random;

fn main() {
  list<i32> vezes = [0, 0, 0, 0, 0, 0];
  for (i32 i in range(0, 6000)) {
    i32 d = Random.i32(1, 6);
    vezes[d - 1] += 1;
  }
  i32 total = 0;
  bool todos_perto = true;
  for (i32 v in vezes) {
    total += v;
    if (v < 800 or v > 1200) {
      todos_perto = false;
    }
  }
  print(total, todos_perto);
}
```

```saida
6000 true
```

> **Cuidado.** O `Random` serve para jogos, simulações e testes, não para segredos: uma senha, um
> token ou uma chave precisam de um gerador criptográfico, que a biblioteca não tem.

## 21.7 `Convert`: o que o `cast` não faz

Texto e número se convertem com `cast<T>` (capítulo 2) — que lança `ValueError` se o texto não for
um número. O `Convert` fica com o resto:

- `Convert.to_i32(s)`, `to_i64`, `to_f32`, `to_f64` e `to_bool` devolvem um **opcional**: o valor,
  ou `null` se o texto não for aceito — a conversão que pode falhar sem erro, para o que o usuário
  digita (seção 11.8).
- As **bases**: `to_hex`, `to_binary`, `to_octal`, `to_base(n, base)` e `from_base(s, base)`, com
  os dígitos `0`–`9` e `a`–`z`, sem prefixo (`0x`, `0b`).

```cinza
import Convert;

fn main() {
  print(Convert.to_hex(255), Convert.to_binary(10), Convert.to_octal(8), Convert.to_base(35, 36));
  print(Convert.from_base("ff", 16), Convert.from_base("FF", 16), Convert.from_base("-101", 2));
  print(Convert.to_bool("true"), Convert.to_bool("sim"), Convert.to_f64("2.5"), Convert.to_i32("99999999999"));
}
```

```saida
ff 1010 10 z
255 255 -5
true null 2.5 null
```

`Convert.to_i32("99999999999")` é `null`: o texto é um número, mas não cabe num `i32`. Um dígito
que não existe na base é `ValueError`:

```cinza base.cinza
import Convert;

fn main() {
  print(Convert.from_base("12z", 10));
}
```

```erro
base.cinza:4:9: ValueError: '12z' não é um número válido na base 10
```

## 21.8 Os nomes de outras linguagens

| Em outras linguagens | Na Cinza |
|----------------------|----------|
| `import math` / `math.sqrt(x)` (Python), `Math.Sqrt` (C#) | `import Math;` / `Math.sqrt(x)` |
| `Math.PI`, `M_PI` | `Math.pi` |
| `x ** y`, `pow(x, y)` | `Math.pow(x, y)`, em ponto flutuante |
| `round(2.5)` → `2` (Python), `Math.round(-2.5)` → `-2` (JS) | `Math.round`: `3` e `-3` |
| `Math.random()`, `random.random()` | `Random.f64()` |
| `random.randint(a, b)`, `rand() % n` | `Random.i32(a, b)` (os dois inclusive) |
| `int("10")`, `parseInt("10")` | `cast<i32>("10")`, ou `Convert.to_i32("10")` |
| `hex(255)`, `bin(5)`, `int("ff", 16)` | `Convert.to_hex`, `to_binary`, `from_base` |
| `NaN`, `Infinity` | não há: `ValueError` e `OverflowError` |

O compilador reconhece os mais comuns:

```cinza modulo.cinza
import math;

fn main() {
  print(math.sqrt(2.ff));
}
```

```erro
modulo.cinza:1:1: ImportError: 'import math': o módulo da biblioteca é 'Math', com a maiúscula: import Math;
```

```cinza pi.cinza
import Math;

fn main() {
  print(Math.PI);
}
```

```erro
pi.cinza:4:9: SemanticError: 'PI' não existe no módulo 'Math': o nome é 'pi' (Math.pi)
```

```cinza aleatorio.cinza
import Math;

fn main() {
  print(Math.random());
}
```

```erro
aleatorio.cinza:4:9: SemanticError: 'random' não existe no módulo 'Math': os números aleatórios estão no módulo Random: Random.f64(), Random.i32(a, b) (com import Random;)
```

## Programa do capítulo: a tabela de um financiamento

Um financiamento com parcelas iguais (o sistema Price): a parcela fixa sai de uma fórmula com uma
potência; em cada mês, os juros incidem sobre o saldo, e o resto da parcela amortiza a dívida. O
programa recebe o valor, os juros ao mês e o número de meses pela linha de comando, com padrões
quando não recebe nada:

<!-- args: 1000 2 6 -->
```cinza financiamento.cinza
// financiamento.cinza — a tabela de um financiamento com parcelas iguais (o sistema Price)
import Convert;
import Math;
import Strings;

// a parcela fixa: valor * i / (1 - (1 + i)^-n)
fn parcela(f64 valor, f64 juros, i32 meses) -> f64 {
  if (juros == 0.ff) {
    return valor / cast<f64>(meses);
  }
  return valor * juros / (1.ff - Math.pow(1.ff + juros, -cast<f64>(meses)));
}

// o número digitado, com ponto ou com vírgula; -1 se não for um número
fn numero(string s) -> f64 {
  return Convert.to_f64(Strings.replace(s, ",", ".")) else -1.ff;
}

fn main(list<string> args) {
  // os padrões, ou os três argumentos: valor, juros ao mês (em %) e meses
  f64 valor = 1000.ff;
  f64 taxa = 2.ff;
  i32 meses = 6;
  if (args.size() == 3) {
    valor = numero(args[0]);
    taxa = numero(args[1]);
    meses = Convert.to_i32(args[2]) else 0;
  }
  if (valor <= 0.ff or taxa < 0.ff or meses < 1) {
    print("uso: financiamento <valor> <juros ao mês, em %> <meses>");
    exit(2);
  }

  f64 juros = taxa / 100.ff;
  f64 p = Math.round_to(parcela(valor, juros, meses), 2);
  printf("{meses} parcelas de R$ {p:.2f}, com juros de {taxa}% ao mês");
  print("mês    juros  amortização     saldo");
  f64 saldo = valor;
  f64 total = 0.ff;
  for (i32 m in range(1, meses + 1)) {
    f64 j = Math.round_to(saldo * juros, 2);
    f64 a = Math.round_to(p - j, 2);
    if (m == meses) {
      a = saldo;   // a última parcela acerta os centavos que os arredondamentos deixaram
    }
    saldo = Math.round_to(saldo - a, 2);
    total += j + a;
    printf("{m:3} {j:8.2f} {a:12.2f} {saldo:9.2f}");
  }
  printf("total pago: R$ {total:.2f}, dos quais R$ {total - valor:.2f} de juros");
}
```

```console
$ cinza financiamento.cinza 1000 2 6
```

```saida
6 parcelas de R$ 178.53, com juros de 2% ao mês
mês    juros  amortização     saldo
  1    20.00       158.53    841.47
  2    16.83       161.70    679.77
  3    13.60       164.93    514.84
  4    10.30       168.23    346.61
  5     6.93       171.60    175.01
  6     3.50       175.01      0.00
total pago: R$ 1071.16, dos quais R$ 71.16 de juros
```

Repare em:

- **`Math.pow` com expoente negativo**: `(1 + i)^-n` é `1 / (1 + i)^n`, a fórmula como se escreve.
- **Os centavos em cada passo**: os juros e a amortização de cada mês são arredondados com
  `round_to`, como um banco faria; a última parcela absorve a diferença que sobra (o saldo vai a
  zero exatamente).
- **`juros == 0.ff`**: comparar um `f64` com o zero exato é seguro — o zero que se escreve é o zero
  que se guarda. Sem esse caso, a fórmula dividiria por zero.
- **`numero` aceita a vírgula** (`1,5`), e um texto que não é número vira `-1`, que a conferência
  seguinte recusa com o uso. (Um `else 2.ff` direto no `Convert` trocaria um erro de digitação, em
  silêncio, pelo padrão.)
- **O formato do `printf`** alinha a tabela: `{m:3}` e `{j:8.2f}` são a largura e as casas.

## Resumo

- As funções do `Math` devolvem a largura do argumento (`f32` ou `f64`); inteiro não entra onde se
  espera ponto flutuante.
- Fora do domínio é `ValueError`; grande demais, `OverflowError`. Não há infinito nem NaN.
- `floor`, `ceil`, `trunc` e `round` devolvem `i64`; a metade se afasta do zero; `round_to`
  arredonda o número como ele é escrito; para mostrar casas fixas, `{x:.2f}`.
- `0.1 + 0.2 != 0.3` em qualquer linguagem; compare com `Math.is_close`, e conte dinheiro em
  centavos inteiros.
- `Random`: `i32(a, b)` inclui os dois; `seed` repete a sequência na mesma implementação; não serve
  para segredos.
- `Convert`: a conversão que devolve `null` em vez de erro, e as bases.

## Exercícios

1. Escreva `fn hipotenusa(f64 a, f64 b) -> f64` com `Math.sqrt` e com `Math.hypot`, e compare os
   resultados com `Math.is_close`.
2. Some `0.01ff` cem vezes e mostre o resultado, a comparação com `1.ff` por `==` e por
   `Math.is_close`. Depois some `1` cem vezes num `i64` (centavos) e mostre em reais.
3. Escreva `fn media_arredondada(const list<f64> l) -> f64` que devolve a média com duas casas, e
   use-a com `[7.5ff, 8.25ff, 9.ff]`. Mostre o resultado com `print` e com `printf` e `{:.2f}`.
4. Sorteie 10 números de 1 a 100 com uma semente fixa, duas vezes, e confirme que as duas listas são
   iguais. Depois embaralhe uma cópia de uma lista e confirme que, ordenada, ela é a original.
5. Escreva um conversor que recebe um número e uma base nos argumentos e mostra o número em binário,
   em octal, em hexadecimal e em decimal.

As soluções estão em [`solucoes/21-numeros.md`](solucoes/21-numeros.md).

## Na spec

- `Math`, `Random` e `Convert`: [6.2](../spec/06-biblioteca.md)
- As duas famílias, sem infinito nem NaN: [3.1](../spec/03-tipos.md)
- Os operadores e a divisão inteira: [5.3](../spec/05-execucao.md)
