# Soluções do capítulo 24

[Voltar ao capítulo](../24-compiladores.md)

## Exercício 1

```console
$ cinza meu.cinza > cvm.txt
$ cinzac meu.cinza -o meu.exe
$ ./meu.exe > nativo.txt
$ diff cvm.txt nativo.txt
```

(No Windows, `fc cvm.txt nativo.txt` no lugar do `diff`.) As duas saídas são iguais — se não forem,
é um defeito da Cinza, e o programa mínimo que mostra a diferença é um ótimo relato.

O "olá, mundo" e um programa seu de algumas centenas de linhas têm quase o mesmo tamanho: pouco
mais de 1 MB. O espaço é da runtime (as listas, os textos, a biblioteca inteira) e da biblioteca do
C++, que vão em todo executável; o código do seu programa acrescenta pouco. Com `--depuracao`, os
símbolos e a informação para um depurador entram também, e o executável passa de 1,5 MB.

## Exercício 2

```cinza laco.cinza
fn main() {
  i32 soma = 0;
  for (i32 i in range(1, 11)) {
    soma += i;
  }
  print(soma);
}
```

```saida
55
```

```console
$ cinza --bytecode laco.cinza
fn main  (0 parâmetros, 6 registradores)
  0000  LOADI32    r0, 0
  0001  LOADI32    r2, 1
  0002  LOADI32    r3, 11
  0003  LOADINT    r4, 1
  0004  RANGEPREP  r2                   ; iterador em r1
  0005  FORRANGE   r2, -> 0008
  0006  ADD_I32    r0, r0, r1
  0007  JMP        -> 0005
  0008  MOVE       r2, r0
  0009  CALLNATIVE r2, print, 1
  0010  RETVOID

55
```

O laço são as instruções 5 a 7: `FORRANGE` avança o `i` (no registrador `r1`) e, quando o `range`
acaba, salta para a 8; `ADD_I32` é o `soma += i`; `JMP` volta ao começo. O `range` não vira uma lista:
`RANGEPREP` prepara o início (`r2`), o fim (`r3`) e o passo (`r4`), e o `FORRANGE` conta (capítulo 4).

## Exercício 3

```cinza
import Lists;
import Time;

fn main() {
  list<i32> l;
  dict<i32, bool> d;
  for (i32 i in range(0, 1000000)) {
    l.add(i);
    d.add({i, true});
  }
  i64 t0 = Time.clock();
  bool na_lista = Lists.contains(l, 999999);
  i64 t1 = Time.clock();
  bool no_dict = d.has(999999);
  i64 t2 = Time.clock();
  print(na_lista, no_dict, t1 - t0 >= t2 - t1);
}
```

```saida
true true true
```

A lista confere elemento por elemento até achar — um milhão de comparações para o último. O
dicionário calcula onde a chave estaria (o *hash*) e vai direto lá: o tempo não cresce com o
tamanho. Neste computador, a busca na lista levou alguns milissegundos, e no dicionário, menos de
um. Para "isto está na coleção?" repetido muitas vezes, um `dict` (ou uma lista ordenada e uma
busca binária).

## Exercício 4

<!-- env: CINZA_GC_STATS=1 -->
```cinza
class Ponto {
  i32 x = 0;
}

fn main() {
  for (i32 i in range(0, 100000)) {
    Ponto p = new Ponto();
  }
  print("cem mil pontos");
}
```

```saida
cem mil pontos
[gc] liberados em ciclos: 0, contêineres vivos: 0
```

Nenhum: cada `Ponto` foi liberado pela contagem de referências, na hora em que a variável `p`
recebeu o próximo (ou saiu do laço) — antes de o coletor de ciclos sequer olhar. O coletor só
trabalha com o que a contagem não resolve: os ciclos. "Contêineres vivos: 0" diz que, no fim,
nada ficou para trás.
