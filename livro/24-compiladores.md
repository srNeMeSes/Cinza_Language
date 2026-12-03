# 24. Os dois compiladores

**Objetivos.** Ao fim deste capítulo você sabe:

- descrever o caminho de um programa, do texto à execução, nos dois compiladores da Cinza;
- escolher entre a CVM (`cinza`) e o executável nativo (`cinzac`), e o que muda entre os dois;
- diagnosticar um programa pelo stack trace, e espiar o que os compiladores geram;
- medir o desempenho de um programa, e saber como a memória é cuidada.

**Pré-requisitos.** O capítulo 1 (rodar um programa) e o 14 (erros).

---

Desde o capítulo 1, os programas deste livro rodaram com `cinza prog.cinza`, e o capítulo 1 também
mostrou o `cinzac`, que gera um executável. São dois compiladores para a mesma linguagem, e os dois
são permanentes: todo exemplo deste livro rodou nos dois, com a mesma saída — a suíte de testes da
Cinza confere isso a cada mudança.

## 24.1 O caminho de um programa

```text
               ┌──────────────────────── o front-end, comum aos dois ─────────────────────────┐
  prog.cinza → │ léxico (os tokens) → sintaxe (a árvore) → semântico (tipos, nomes, conferências) │
               └──────────────────────────────────────┬───────────────────────────────────────┘
                     ┌────────────────────────────────┴─────────────────────────────┐
              cinza (a CVM)                                                cinzac (o nativo)
       bytecode → máquina virtual                     CIR → LLVM IR → otimizador → objeto → lld
       (roda na hora)                                  (grava prog.exe)
```

- **O léxico** lê o texto e o divide em *tokens*: palavras-chave, nomes, números, operadores.
- **A sintaxe** monta a árvore do programa (a *AST*): as funções, os comandos, as expressões.
- **O semântico** confere tudo o que dá para conferir sem rodar: os tipos, os nomes, os `const`, os
  opcionais, os genéricos. Os erros de compilação de todos os capítulos vieram daqui.

Essas três fases são **um código só**, usado pelos dois compiladores: por isso os erros de
compilação são os mesmos, letra por letra. Depois, os caminhos se separam:

- **A CVM** traduz o programa para o **bytecode** de uma máquina virtual de registradores e o roda
  em seguida, na mesma execução.
- **O `cinzac`** traduz para a **CIR** (uma representação intermediária da Cinza), dela para o **IR
  do LLVM** — a mesma infraestrutura de compiladores do Clang, do Rust e do Swift —, que otimiza e
  gera código de máquina, e o **lld** liga tudo num executável.

O que acontece durante a execução — a lista, o dicionário, os textos, o `print`, os módulos da
biblioteca — é uma **runtime** em C++, também comum aos dois: as regras de cada operação estão num
lugar só.

## 24.2 A mesma linguagem, a mesma saída

```console
$ cinza ola.cinza
Olá!
$ cinzac ola.cinza -o ola.exe
$ ./ola.exe
Olá!
```

A garantia vale para tudo o que o programa observa: a saída, os erros de execução (o tipo, a
mensagem, a linha), o stack trace, o código de saída. Um programa que dá um resultado na CVM e outro
no nativo é um defeito de um dos dois — e a suíte existe para que isso não aconteça.

O que **pode** mudar entre os dois é o que a linguagem não promete: o tempo de execução, o tamanho
do executável, a sequência dos números aleatórios de uma semente (capítulo 21).

## 24.3 Quando usar cada um

| | CVM (`cinza`) | nativo (`cinzac`) |
|---|---|---|
| Para rodar | `cinza prog.cinza` | `cinzac prog.cinza -o prog.exe` e depois `./prog.exe` |
| Começa a rodar | na hora | depois de compilar (num programa pequeno, uma fração de segundo) |
| Velocidade | boa | de pouco a 10 vezes mais rápido (o programa do capítulo) |
| Para outra pessoa usar | ela precisa do `cinza` | o `.exe` basta, sem instalar nada |

Na prática: a **CVM durante o desenvolvimento** — escrever, rodar, corrigir, sem nenhum passo a
mais —, e o **`cinzac` para entregar** — um programa para outra pessoa, ou um que precise de toda
a velocidade.

**O executável não depende de nada.** O `cinzac` liga a runtime e as bibliotecas dentro do
arquivo: o `.exe` do Windows roda em qualquer Windows de 64 bits, e o do Linux, em qualquer Linux
x86-64, sem DLL, sem instalar a Cinza. (O preço é um tamanho mínimo de pouco mais de 1 MB, mesmo
para um "olá, mundo": a runtime e a biblioteca do C++ vão em todo executável. `--depuracao`
mantém os símbolos para um depurador, e o executável cresce.)

**`-O2`** liga o otimizador do LLVM: o programa compila um pouco mais devagar e roda mais rápido —
para entregar, use. Sem ele, compila depressa e roda sem as otimizações.

## 24.4 Diagnosticar

Um erro de execução não capturado mostra o tipo, a mensagem, o lugar e o **stack trace** — o
caminho das chamadas até ali, da mais recente para a `main` —, igual nos dois compiladores:

```cinza notas.cinza
fn nota(list<i32> notas, i32 i) -> i32 {
  return notas[i];
}

fn media_das_tres(list<i32> notas) -> i32 {
  return (nota(notas, 0) + nota(notas, 1) + nota(notas, 2)) / 3;
}

fn main() {
  print(media_das_tres([8, 9]));
}
```

```erro
notas.cinza:2:15: IndexError: índice 2 fora dos limites (tamanho: 2)
    em nota (notas.cinza:2)
    em media_das_tres (notas.cinza:6)
    em main (notas.cinza:10)
```

Lido de baixo para cima: a `main` (linha 10) chamou `media_das_tres`, que (linha 6) chamou `nota`,
que (linha 2) leu o índice 2 de uma lista de tamanho 2.

Para um comportamento estranho, rodar nos dois é um bom primeiro passo: se os dois concordam, o
problema está no programa; se discordam, achou um defeito da Cinza — e a issue com o programa
mínimo que o reproduz ajuda a corrigi-lo.

## 24.5 Por dentro

Os compiladores mostram as etapas intermediárias. É uma curiosidade — nenhum programa precisa disso
—, mas ajuda a entender o que custa o quê. Com o programa:

```cinza dobro.cinza
fn dobro(i32 x) -> i32 {
  return x * 2;
}

fn main() {
  print(dobro(21));
}
```

```saida
42
```

**O bytecode da CVM** (`cinza --bytecode`), antes da execução:

```console
$ cinza --bytecode dobro.cinza
fn dobro  (1 parâmetro, 2 registradores)
  0000  MULK_I32   r1, r0, 2
  0001  RET        r1
  0002  RETVOID

fn main  (0 parâmetros, 1 registrador)
  0000  LOADI32    r0, 21
  0001  CALL       r0, dobro, 1
  0002  CALLNATIVE r0, print, 1
  0003  RETVOID

42
```

Cada função vira uma lista de instruções sobre registradores: `MULK_I32 r1, r0, 2` multiplica o
`i32` do registrador `r0` (o `x`) pela constante 2 e guarda em `r1`. As instruções são específicas
por tipo — a CVM não pergunta, ao rodar, se o valor é inteiro: o semântico já sabe.

**A CIR do `cinzac`** (`cinzac --emit-cir`):

```console
$ cinzac --emit-cir dobro.cinza
fn F0 cz:::dobro(i32) -> i32
  slot s0: i32   ; parâmetro
  slot s1: i32
b0:
  t0: i32 = carrega s0   ; 2:10
  t1: i32 = mul t0, i32 2   ! erro1   ; 2:12
  grava s1, t1   ; 2:3
  br saida2   ; 2:3
erro1:
  ret.erro   ; 1:1
...
```

O `! erro1` depois do `mul` é a conferência do estouro (capítulo 2): se a multiplicação passar do
`i32`, a função sai pelo caminho do erro, com a posição `2:12` para a mensagem. `cinzac --emit-llvm`
mostra o passo seguinte, o IR do LLVM; com `-O2`, a `dobro` nem aparece nele: o otimizador a
colocou direto dentro da `main`.

`cinza --tokens` e `cinza --ast` mostram as duas primeiras fases: os tokens e a árvore.

## 24.6 Medir o desempenho

`Time.clock()` (capítulo 23) mede um trecho. Três regras valem para qualquer medição:

- **Meça o que importa**, num caso de tamanho real: o que leva 1 ms com 10 elementos pode levar
  minutos com um milhão.
- **Meça mais de uma vez**: o tempo varia um pouco a cada execução.
- **Meça antes de mudar o código**, e depois: o que parece lento raramente é o que é lento.

Um exemplo do que uma medição mostra — montar um texto de cem mil caracteres com `+=`, e com uma
lista e `Strings.join`:

```cinza
import Strings;
import Time;

fn main() {
  i64 t0 = Time.clock();
  string s = "";
  for (i32 i in range(0, 100000)) {
    s += "x";
  }
  i64 t1 = Time.clock();
  list<string> partes;
  for (i32 i in range(0, 100000)) {
    partes.add("x");
  }
  string j = Strings.join(partes, "");
  i64 t2 = Time.clock();
  print(s == j, t1 - t0 >= 0, t2 - t1 >= 0);
}
```

```saida
true true true
```

Neste computador, o `+=` levou uns 700 ms na CVM, e o `join`, 4 ms. Os textos são imutáveis
(capítulo 6): cada `s += "x"` copia o texto inteiro, e as cópias somam bilhões de caracteres. A
lista guarda as partes, e o `join` copia uma vez só. (O exemplo mostra só que os tempos existem:
os números mudam de um computador para outro.)

## 24.7 A memória

A Cinza cuida da memória sozinha: não há `free`, `delete` nem coletor para chamar. Cada lista, texto
ou objeto sabe quantos lugares o guardam (a **contagem de referências**), e é liberado quando o
último o solta — na hora, sem pausas.

A contagem sozinha não libera objetos que apontam uns para os outros em **ciclo** — `a` guarda `b`,
`b` guarda `a`: os dois continuam contados, mesmo que ninguém mais os alcance. Para eles, há um
**coletor de ciclos**, que roda de tempos em tempos e libera o que só se alcança por dentro do
ciclo. A variável `CINZA_GC_STATS=1` (um diagnóstico das implementações, não da linguagem) mostra o
que ele liberou:

<!-- env: CINZA_GC_STATS=1 -->
```cinza
class No {
  No? outro;
  pub {
    fn liga(No n) {
      outro = n;
    }
  }
}

fn main() {
  for (i32 i in range(0, 1000)) {
    No a = new No();
    No b = new No();
    a.liga(b);
    b.liga(a);
  }
  print("mil pares de objetos, um apontando para o outro");
}
```

```saida
mil pares de objetos, um apontando para o outro
[gc] liberados em ciclos: 2000, contêineres vivos: 0
```

**Não há destrutores.** O programa não fica sabendo quando um valor é liberado, e nada roda nesse
momento. Em C++ e em C#, um destrutor (ou um `Dispose`) costuma fechar um arquivo ou uma conexão; na
Cinza, nada fica aberto para fechar (capítulo 20: cada função de `Files` faz a operação inteira), e
o que precisa acontecer no fim vai num `finally` (capítulo 14), que roda numa hora conhecida.

## Programa do capítulo: um medidor

O mesmo trabalho em quatro partes — recursão, ordenação, dicionário e texto —, com o resultado de
cada uma e, com `--tempo`, o tempo. Os dados são calculados (não sorteados), para o resultado ser
o mesmo em qualquer execução e nos dois compiladores:

```cinza medidor.cinza
// medidor.cinza — o mesmo trabalho, medido: rode na CVM e no nativo e compare
import Lists;
import Strings;
import Time;

fn fib(i32 n) -> i64 {
  if (n < 2) {
    return cast<i64>(n);
  }
  return fib(n - 1) + fib(n - 2);
}

// um milhão de números "embaralhados" por uma conta (os mesmos em toda execução), ordenados
fn ordena() -> string {
  list<i64> l;
  for (i64 i in range(cast<i64>(0), 1000000)) {
    l.add(i * 7919 % 1000003);
  }
  Lists.sort(l);
  return l[0] + ".." + l[l.size() - 1];
}

// quantas vezes cada um de mil "nomes" aparece em meio milhão de sorteios por conta
fn conta() -> string {
  dict<string, i32> vezes;
  for (i32 i in range(0, 500000)) {
    string chave = "k" + (i * 31 % 1000);
    if (vezes.has(chave)) {
      vezes[chave] += 1;
    } else {
      vezes.add({chave, 1});
    }
  }
  return vezes.size() + " chaves, " + vezes["k7"] + " vezes cada";
}

// um texto de cem mil partes, montado numa lista e juntado no fim
fn texto() -> string {
  list<string> partes;
  for (i32 i in range(0, 100000)) {
    partes.add("x");
  }
  return Strings.join(partes, "").size() + " caracteres";
}

fn main(list<string> args) {
  bool com_tempo = args.size() == 1 and args[0] == "--tempo";
  list<string> nomes = ["fib(30), recursiva", "ordenar 1 milhão", "contar num dict", "montar um texto"];
  for (i32 i in range(0, nomes.size())) {
    i64 antes = Time.clock();
    string r = "";
    if (i == 0) {
      r = "" + fib(30);
    } else if (i == 1) {
      r = ordena();
    } else if (i == 2) {
      r = conta();
    } else {
      r = texto();
    }
    i64 ms = Time.clock() - antes;
    if (com_tempo) {
      printf("{nomes[i]:20} {r:28} {ms:6} ms");
    } else {
      printf("{nomes[i]:20} {r}");
    }
  }
}
```

```saida
fib(30), recursiva   832040
ordenar 1 milhão     0..1000002
contar num dict      1000 chaves, 500 vezes cada
montar um texto      100000 caracteres
```

Com `--tempo`, neste computador (os números do seu serão outros):

```console
$ cinza medidor.cinza --tempo
fib(30), recursiva   832040                           87 ms
ordenar 1 milhão     0..1000002                       77 ms
contar num dict      1000 chaves, 500 vezes cada      82 ms
montar um texto      100000 caracteres                 4 ms
$ cinzac -O2 medidor.cinza -o medidor.exe
$ ./medidor.exe --tempo
fib(30), recursiva   832040                            9 ms
ordenar 1 milhão     0..1000002                       49 ms
contar num dict      1000 chaves, 500 vezes cada      60 ms
montar um texto      100000 caracteres                 3 ms
```

Repare em:

- **A diferença depende do trabalho.** No `fib`, que é quase só o código do programa (chamadas e
  contas), o nativo é umas 10 vezes mais rápido. Em ordenar e no dicionário, o trabalho pesado é da
  runtime — o mesmo código C++ nos dois —, e a diferença cai para menos de 2 vezes.
- **Os resultados são os mesmos** nos dois: só o tempo muda.
- **O medidor mede cada parte separada**, com o `Time.clock()` em volta só dela.

## Resumo

- Léxico, sintaxe e semântico são comuns aos dois compiladores; depois, a CVM gera bytecode e o roda,
  e o `cinzac` passa pela CIR e pelo LLVM até um executável.
- A mesma linguagem, a mesma saída, os mesmos erros; muda o tempo e o tamanho.
- A CVM para desenvolver; o `cinzac -O2` para entregar um executável sem dependências.
- O stack trace se lê de baixo para cima; rodar nos dois ajuda a separar o defeito do programa do da
  Cinza.
- `--bytecode`, `--emit-cir` e `--emit-llvm` mostram o que os compiladores geram.
- A memória: contagem de referências e um coletor de ciclos; não há destrutores.

## Exercícios

1. Compile um programa seu com o `cinzac` e confira que a saída é a mesma da CVM. Compare o tamanho
   do executável de um "olá, mundo" com o de um programa seu: o que ocupa o espaço?
2. Rode `cinza --bytecode` num `for` que soma os números de 1 a 10, e ache as instruções do laço.
3. Meça, com `Time.clock()`, a busca de um número numa lista de um milhão (`Lists.contains`) e num
   `dict` com as mesmas chaves (`has`). Qual é mais rápida, e por quê?
4. Escreva um programa que cria cem mil objetos de uma classe sem ciclos e rode-o com
   `CINZA_GC_STATS=1`. O que o coletor de ciclos liberou? Por quê?

As soluções estão em [`solucoes/24-compiladores.md`](solucoes/24-compiladores.md).

## Na spec

- A memória: [5.9](../spec/05-execucao.md)
- A linha de comando e o código de saída: [7.4](../spec/07-erros.md)
