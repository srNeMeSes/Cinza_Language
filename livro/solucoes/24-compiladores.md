# Soluções do capítulo 24

[Voltar ao capítulo](../24-compiladores.md)

## Exercício 1

```console
$ cinza meu.cinza > sem.txt
$ cinzac -O2 meu.cinza -o meu.exe
$ ./meu.exe > com.txt
$ diff sem.txt com.txt
```

(No Windows, `fc sem.txt com.txt` no lugar do `diff`.) As duas saídas são iguais — se não forem, é
um defeito da Cinza, e o programa mínimo que mostra a diferença é um ótimo relato.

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
$ cinzac --emit-cir laco.cinza
nativa N0 = print

fn F0 cz:::main() -> void
  slot s0: i32
  slot s1: i64
  slot s2: i32
b0:
  grava s0, i32 0   ; 2:7
  confere.passo i64 1   ! erro1   ; 3:17
  grava s1, i64 1   ; 3:3
  br para3   ; 3:3
erro1:
  ret.erro   ; 1:1
saida2:
  ret   ; 1:1
para3:
  t0: i64 = carrega s1   ; 3:3
  t1: bool = cmp.ge t0, i64 11   ; 3:3
  brc t1, fimpara5, corpo4   ; 3:3
corpo4:
  t2: i32 = conv t0   ! erro1   ; 3:3
  grava s2, t2   ; 3:3
  t3: i64 = passo.range i32 t0, i64 1, i64 11   ; 3:3
  grava s1, t3   ; 3:3
  t4: i32 = carrega s2   ; 4:13
  t5: i32 = carrega s0   ; 4:5
  t6: i32 = add t5, t4   ! erro1   ; 4:5
  grava s0, t6   ; 4:5
  br para3   ; 3:3
fimpara5:
  t7: i32 = carrega s0   ; 6:9
  t8: valor = embrulha t7   ; 6:9
  t9: valor = call.nativa N0(t8)   ! erro1   ; 6:3
  br saida2   ; 1:11
```

O laço são os blocos `para3` e `corpo4`. Em `para3`, o contador (o slot `s1`) é comparado com o
fim, 11: chegou, salta para `fimpara5`; senão, segue para o corpo. Em `corpo4`, o contador vira o
`i` (`s2`), `passo.range` calcula o próximo, e o `add` é o `soma += i` — com o `! erro1`, a
conferência do estouro. `br para3` volta ao começo. O `range` não vira uma lista: o compilador
conta direto (capítulo 4). `soma` (`s0`) é um `i32` em todo o caminho, sem pergunta de tipo ao
rodar.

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
