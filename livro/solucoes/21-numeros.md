# Soluções do capítulo 21

[Voltar ao capítulo](../21-numeros.md)

## Exercício 1

```cinza hipotenusa.cinza
import Math;

fn hip_sqrt(f64 a, f64 b) -> f64 {
  return Math.sqrt(a * a + b * b);
}

fn hip_hypot(f64 a, f64 b) -> f64 {
  return Math.hypot(a, b);
}

fn main() {
  print(hip_sqrt(3.ff, 4.ff), hip_hypot(3.ff, 4.ff), Math.is_close(hip_sqrt(3.ff, 4.ff), hip_hypot(3.ff, 4.ff)));
  f64 grande = Math.pow(10.ff, 200.ff);
  print(hip_hypot(grande, grande));
  print(hip_sqrt(grande, grande));
}
```

```saida
5 5 true
1.414213562373095e+200
```

```erro
hipotenusa.cinza:4:22: OverflowError: 1e+200 * 1e+200 excede a faixa de f64
```

Para números comuns as duas dão o mesmo. Com números enormes, `a * a` passa do maior `f64` no meio
da conta — e a Cinza para ali, com `OverflowError`, em vez de seguir com um infinito. O `hypot`
calcula sem elevar ao quadrado direto, e não estoura: é para isso que ele existe.

## Exercício 2

```cinza
import Math;

fn main() {
  f64 soma = 0.ff;
  for (i32 i in range(0, 100)) {
    soma += 0.01ff;
  }
  print(soma, soma == 1.ff, Math.is_close(soma, 1.ff));
  i64 centavos = 0;
  for (i32 i in range(0, 100)) {
    centavos += 1;
  }
  f64 reais = cast<f64>(centavos) / 100.ff;
  printf("{centavos} centavos = R$ {reais:.2f}");
}
```

```saida
1.0000000000000007 false true
100 centavos = R$ 1.00
```

Cem vezes `0.01` acumulam o erro de cada um: o resultado não é `1`, e o `==` diz isso. Em centavos,
num `i64`, a conta é exata; só na hora de mostrar o valor vira reais.

## Exercício 3

```cinza
import Math;

fn media_arredondada(const list<f64> l) -> f64 {
  f64 soma = 0.ff;
  for (f64 x in l) {
    soma += x;
  }
  return Math.round_to(soma / cast<f64>(l.size()), 2);
}

fn main() {
  f64 m = media_arredondada([8.ff, 8.1ff, 8.2ff]);
  print(m);
  printf("{m:.2f}");
  print(media_arredondada([7.5ff, 8.25ff, 9.ff]));
}
```

```saida
8.1
8.10
8.25
```

`round_to` arredonda o **número**, e o número `8.10` é o mesmo que `8.1` — o `print` o mostra sem
o zero. As casas fixas são uma questão de **escrita**, e quem escreve é o formato `{m:.2f}`.

## Exercício 4

```cinza
import Lists;
import Random;

fn sorteia(i64 semente) -> list<i32> {
  Random.seed(semente);
  list<i32> r;
  for (i32 i in range(0, 10)) {
    r.add(Random.i32(1, 100));
  }
  return r;
}

fn main() {
  list<i32> a = sorteia(2026);
  list<i32> b = sorteia(2026);
  print(a == b, a.size());
  list<string> nomes = ["ana", "bia", "caio", "davi", "eva"];
  list<string> copia = Lists.copy(nomes);
  Random.shuffle(copia);
  print(Lists.sorted(copia) == Lists.sorted(nomes), copia.size());
}
```

```saida
true 10
true 5
```

O `shuffle` embaralha **no lugar** — por isso a cópia: a lista original continua em ordem. Ordenadas,
as duas são iguais: o embaralhamento só muda as posições.

## Exercício 5

<!-- args: ff 16 -->
```cinza bases.cinza
import Convert;

fn main(list<string> args) {
  if (args.size() != 2) {
    print("uso: bases <número> <base de 2 a 36>");
    exit(2);
  }
  i64 base = Convert.to_i64(args[1]) else 0;
  if (base < 2 or base > 36) {
    print("a base vai de 2 a 36");
    exit(2);
  }
  try {
    i64 n = Convert.from_base(args[0], base);
    print("binário:    ", Convert.to_binary(n));
    print("octal:      ", Convert.to_octal(n));
    print("hexadecimal:", Convert.to_hex(n));
    print("decimal:    ", n);
  } except (ValueError e) {
    print(e.message);
    exit(1);
  }
}
```

```console
$ cinza bases.cinza ff 16
```

```saida
binário:     11111111
octal:       377
hexadecimal: ff
decimal:     255
```

Com um dígito que não existe na base (`cinza bases.cinza 19 2`), o `from_base` lança `ValueError`, e
o programa mostra `'19' não é um número válido na base 2` e sai com o código 1.
