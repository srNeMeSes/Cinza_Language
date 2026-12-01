# Soluções do capítulo 23

[Voltar ao capítulo](../23-tempo.md)

## Exercício 1

```cinza
import Time;

fn idade(i64 nascimento, i64 hoje) -> i64 {
  i64 anos = Time.year(hoje) - Time.year(nascimento);
  // o aniversário deste ano ainda não chegou?
  if (Time.month(hoje) < Time.month(nascimento) or
      (Time.month(hoje) == Time.month(nascimento) and Time.day(hoje) < Time.day(nascimento))) {
    anos -= 1;
  }
  return anos;
}

fn main() {
  i64 nasc = Time.make(1990, 12, 15);
  print(idade(nasc, Time.make(2026, 12, 14)), idade(nasc, Time.make(2026, 12, 15)), idade(nasc, Time.make(2027, 1, 2)));
}
```

```saida
35 36 36
```

A diferença dos anos só vale depois do aniversário; antes dele, é um a menos. Dividir os dias por
365 erraria perto do aniversário, por causa dos anos bissextos.

## Exercício 2

O dia de hoje entra como parâmetro — assim o resultado não depende do dia em que o programa roda:

```cinza
import Time;

fn proximo_aniversario(i64 dia, i64 mes, i64 hoje) -> i64 {
  i64 t = Time.make(Time.year(hoje), mes, dia);
  if (Time.days_between(hoje, t) < 0) {
    t = Time.make(Time.year(hoje) + 1, mes, dia);
  }
  return t;
}

fn main() {
  list<string> nomes = ["segunda", "terça", "quarta", "quinta", "sexta", "sábado", "domingo"];
  i64 hoje = Time.make(2026, 11, 30);
  i64 t = proximo_aniversario(15, 3, hoje);
  print(Time.format(t, "dd/MM/yyyy"), nomes[cast<i32>(Time.weekday(t)) - 1]);
}
```

```saida
15/03/2027 segunda
```

O `weekday` vai de 1 (segunda) a 7 (domingo); a lista começa em 0, daí o `- 1`. (Quem nasceu num 29
de fevereiro precisa de mais um caso: o `make` recusa o dia nos anos que não são bissextos.)

## Exercício 3

<!-- args: 30/11/2026 -->
```cinza datas.cinza
import Time;

fn main(list<string> args) {
  if (args.size() != 1) {
    print("uso: datas dd/MM/yyyy");
    exit(2);
  }
  try {
    i64 t = Time.parse(args[0], "dd/MM/yyyy");
    print(Time.format(t, "yyyy-MM-dd"), Time.format(t, "MM/dd/yyyy"));
  } except (ValueError e) {
    print("data inválida:", e.message);
    exit(1);
  }
}
```

```saida
2026-11-30 11/30/2026
```

Com `31/02/2026`, o `parse` lança `ValueError` ("dia 31 inválido para 2/2026"), e o programa mostra a
mensagem e sai com o código 1.

## Exercício 4

```cinza
import Time;

fn dias_uteis(i64 a, i64 b) -> i64 {
  i64 n = 0;
  i64 t = a;
  while (Time.days_between(t, b) >= 0) {
    if (Time.weekday(t) <= 5) {
      n += 1;
    }
    t = Time.add_days(t, 1);
  }
  return n;
}

fn main() {
  print(dias_uteis(Time.make(2026, 11, 30), Time.make(2026, 12, 13)));
  print(dias_uteis(Time.make(2026, 12, 5), Time.make(2026, 12, 6)));
}
```

```saida
10
0
```

De segunda, 30/11, a domingo, 13/12, são duas semanas: dez dias úteis. O `days_between` no laço
conta os dias de calendário, então o resultado não muda com a hora das datas — nem no dia em que
começa ou termina o horário de verão, em que um "dia" tem 23 ou 25 horas.

## Exercício 5

```cinza
import Lists;
import Random;
import Time;

fn main() {
  list<i32> l;
  for (i32 i in range(0, 100000)) {
    l.add(Random.i32(1, 1000000));
  }
  i64 antes = Time.clock();
  Lists.sort(l);
  i64 ms = Time.clock() - antes;
  bool ordenada = true;
  for (i32 i in range(1, l.size())) {
    if (l[i - 1] > l[i]) {
      ordenada = false;
    }
  }
  print(ordenada, ms >= 0);
}
```

```saida
true true
```

No seu computador, mostre o tempo de verdade: `printf("{ms} ms")` (o exemplo mostra só `ms >= 0`
porque o tempo muda a cada execução). Meça só o que interessa: a lista é montada **antes** da primeira
leitura do relógio, e a conferência, depois da segunda.
