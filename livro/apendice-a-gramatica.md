# Apêndice A. Gramática

Este apêndice traz a sintaxe inteira da Cinza, a mesma do [capítulo 2 da
spec](../spec/02-gramatica.md), com notas de leitura que apontam para os capítulos do livro. A
gramática diz o que **se escreve**; as regras de tipo (o que **faz sentido**) estão nos capítulos e
na spec. A suíte de testes confere que os blocos daqui são iguais aos da spec.

## Como ler

A notação é a EBNF:

| Notação | Significa |
|---------|-----------|
| `a = b ;` | a regra `a` é escrita como `b` |
| `"if"` | o texto exato, como aparece no programa |
| `a b` | `a` seguido de `b` |
| `a \| b` | `a` ou `b` |
| `[ a ]` | `a` é opcional (zero ou uma vez) |
| `{ a }` | `a` se repete (zero ou mais vezes) |
| `( a \| b )` | agrupa uma escolha |
| `(* ... *)` | um comentário: uma regra que a gramática sozinha não expressa |

`nome` é um identificador (só letras ASCII, dígitos e `_`, sem começar por dígito); `inteiro`,
`flutuante` e `texto` são os literais do capítulo 2 do livro.

Lendo a primeira regra: `programa = [ modulo ] { import } { declaracao } ;` — um programa é uma
declaração `module` opcional, seguida de zero ou mais `import`, seguidos de zero ou mais
declarações. Nessa ordem.

## A.1 Programa e declarações

```ebnf
programa      = [ modulo ] { import } { declaracao } ;
modulo        = "module" nome { "." nome } ";" ;        (* o nome do arquivo: seção 4.11 *)

import        = "import" nome { "." nome } [ "as" nome ] ";" ;
                (* todos os imports vêm antes de qualquer declaração *)

declaracao    = [ "pub" ] ( funcao | funcaoExterna | classe | classeExterna | struct | enum
                          | interface | erro | constGlobal ) ;

constGlobal   = "const" tipo nome "=" expressao ";" ;
                (* no nível superior só há const: não existem variáveis globais mutáveis *)

funcao        = "fn" nome [ paramsTipo ] "(" [ parametros ] ")" [ retorno ] bloco ;
                (* paramsTipo só em função do nível superior: capítulo 8 *)
retorno       = "->" [ "const" ] tipo ;     (* -> const T: o valor devolvido, só para ler; 3.9 *)
funcaoExterna = "extern" "fn" nome "(" [ parametros ] ")" [ "->" tipo ] ";" ;
                (* sem corpo: a implementação é a de uma extensão em C++; seção 4.12 *)
paramsTipo    = "[" nome { "," nome } "]" ;
parametros    = parametro { "," parametro } ;
parametro     = [ "const" ] tipo nome ;

classe        = "class" nome [ paramsTipo ] [ ":" nomeTipo { "," nomeTipo } ] "{" { membroClasse } "}" ;
                (* depois de ":" só interfaces; paramsTipo: capítulo 8 *)
membroClasse  = campo
              | funcao                                   (* método privado *)
              | "pub" "{" { funcao | construtor } "}" ;  (* métodos públicos e construtor *)
construtor    = nome "(" [ parametros ] ")" bloco ;
                (* nome igual ao da classe; no máximo um construtor *)
classeExterna = "extern" "class" nome [ ":" nomeTipo { "," nomeTipo } ]
                "{" "pub" "{" { metodoExterno | construtorExterno } "}" "}" ;
                (* sem campos: o estado fica na extensão em C++; seção 4.12 *)
metodoExterno = "fn" nome "(" [ parametros ] ")" [ "->" tipo ] ";" ;
construtorExterno = nome "(" [ parametros ] ")" ";" ;
campo         = tipo nome [ "=" expressao ] ";" ;
                (* sem "=": list<T> e dict<K, V> nascem vazios e T? nasce null; qualquer outro
                   campo é obrigatório — na classe o construtor o atribui (seção 4.6), no
                   struct ele é informado na criação (seção 4.7) *)

struct        = "struct" nome [ paramsTipo ] "{" { campo } "}" ;   (* só campos; capítulo 8 *)

enum          = "enum" nome "{" nome { "," nome } "}" ;

interface     = "interface" nome [ paramsTipo ] "{" assinatura { assinatura } "}" ;
assinatura    = "fn" nome "(" [ parametros ] ")" [ retorno ] ";" ;

erro          = "error" nome ";" ;
```

Notas:

- **A ordem do arquivo é fixa**: `module`, os `import`, as declarações. Um `import` depois de uma
  declaração é erro, com uma mensagem que diz isso (os imports: capítulo 18).
- **No nível de cima só há declarações**: funções, tipos, erros e `const`. Não há instrução solta
  nem variável global mutável — o que muda vive dentro de uma função ou de um objeto (capítulos 5
  e 15).
- **`pub`** torna a declaração visível para outros módulos (capítulo 18).
- **`paramsTipo`** são os parâmetros de tipo entre colchetes, `fn maior[T](...)` e
  `class Pilha[T]` (capítulos 16 e 17).
- **Um parâmetro não tem valor padrão**, e não há duas funções com o mesmo nome (sobrecarga)
  (capítulo 5).
- **Na classe**, os campos são sempre privados; os métodos fora do `pub { }` também. Depois de `:`
  só vêm interfaces: não há herança (capítulos 12 e 13).
- **Um campo sem `=`**: lista e dicionário nascem vazios, o opcional nasce `null`, e qualquer outro
  é obrigatório — o construtor o atribui (classe) ou quem cria o informa (struct) (capítulos 9 e 12).
- **`error Nome;`** declara um tipo de erro (capítulo 14).

## A.2 Tipos

```ebnf
tipo          = tipoSimples [ "?" ] ;                   (* T?: o opcional, seção 3.10; não há T?? *)
tipoSimples   = "i32" | "i64" | "f32" | "f64" | "string" | "str" | "bool"
              | "void"                                   (* só como tipo de retorno *)
              | "var"                                    (* só em variável local e no for *)
              | "list" "<" tipo ">"
              | "dict" "<" tipo "," tipo ">"
              | "pair" "<" tipo "," tipo ">"
              | nomeTipo ;

nomeTipo      = nome                    (* class, struct, enum, interface, erro, parâmetro de tipo *)
              | nome "." nome                            (* apelido de módulo . nome *)
              | ( nome | nome "." nome ) argsTipo ;      (* genérico: Par[i32, string], Pilha[T] *)
```

Notas:

- **`T?` tem um nível só**: `i32??` é erro (capítulo 11).
- **`str` é sinônimo exato de `string`** (apêndice C).
- **`var` só numa variável local e no `for`, e só com um tipo primitivo**: o tipo vem do valor
  (capítulo 2). Numa lista, num objeto, num parâmetro, num campo ou num retorno, o tipo é
  escrito.
- **`void` só como retorno** — e pode ser omitido: `fn f()` é `fn f() -> void`.
- **Os ângulos são dos tipos embutidos** (`list<T>`, `dict<K, V>`, `pair<A, B>`); **os colchetes,
  dos genéricos do programa** (`Par[i32, string]`, `colecao.Pilha[T]`). Trocar um pelo outro é erro,
  com a forma certa na mensagem (capítulo 17).
- **`nome.nome`** é um tipo de outro módulo, pelo apelido do import (`t.Tarefa`) (capítulo 18).

## A.3 Instruções

```ebnf
bloco         = "{" { instrucao } "}" ;

instrucao     = declVar
              | atribuicao
              | expressao ";"
              | se
              | enquanto
              | para
              | "return" [ expressao ] ";"
              | "break" ";"
              | "continue" ";"
              | tente
              | "throw" expressao ";"
              | "yield" expressao ";"                   (* só no bloco de um else: seção 3.10 *)
              | bloco ;

declVar       = [ "const" ] tipo nome [ "=" expressao ] ";" ;
                (* sem "=" só para list<T>, dict<K, V> e o opcional T? *)

atribuicao    = alvo opAtribuicao expressao ";" ;
alvo          = expressao ;
                (* precisa ser uma variável, um campo (x.campo) ou um índice (x[i]) *)
opAtribuicao  = "=" | "+=" | "-=" | "*=" | "/=" | "%=" ;

se            = "if" "(" condicao ")" bloco [ "else" ( se | bloco ) ] ;
enquanto      = "while" "(" condicao ")" bloco ;
condicao      = expressao | tipo nome "=" expressao ;
                (* a segunda forma: a expressão é um T?, e nome (o T) só existe no bloco; 3.10 *)
para          = "for" "(" tipo nome "in" expressao ")" bloco ;

tente         = "try" bloco { "except" "(" nomeTipo nome ")" bloco } [ "finally" bloco ] ;
                (* pelo menos um except ou o finally *)
```

Notas:

- **O corpo é sempre um bloco** com chaves, mesmo de uma linha só; `else if` encadeia sem chaves
  extras (capítulo 4).
- **A atribuição é uma instrução, não uma expressão**: não tem valor, e por isso `a = b = 0` e
  `if (x = 1)` não existem. Também não há `++` nem `--`: `x += 1` (capítulo 3).
- **Uma declaração sem `=`** só para lista, dicionário e opcional, que têm um "vazio" natural
  (capítulo 2).
- **A `condicao` com declaração** — `if (i32 i = achar(...))` — testa um opcional e dá o valor a
  `i` só dentro do bloco (capítulo 11):

```cinza
fn achar(list<string> l, string x) -> i32? {
  for (i32 i in range(0, l.size())) {
    if (l[i] == x) {
      return i;
    }
  }
  return null;
}

fn main() {
  if (i32 i = achar(["a", "b"], "b")) {
    print("achou em", i);
  } else {
    print("não achou");
  }
}
```

```saida
achou em 1
```

- **O `for` percorre uma coleção** (`for (i32 i in range(0, n))`); não há o `for` de três partes do
  C (capítulo 4).
- **O `try`** precisa de ao menos um `except` ou de um `finally`; cada `except` nomeia o tipo do
  erro e a variável (capítulo 14).
- **`yield`** só existe no bloco de um `else` de expressão (capítulo 11).
- **O que não existe**: `switch`, `do`/`while`, `goto`, o ternário do C `c ? a : b` (o da Cinza é
  `(c) ? a else b`). Cada um tem uma mensagem que diz o que usar no lugar.

## A.4 Expressões

```ebnf
expressao     = senao ;
senao         = ternario
              | ou [ "else" ( bloco | senao ) ] ;        (* o opcional: seção 3.10 *)
ternario      = grupo "?" ou "else" senao ;              (* seção 5.3; depois do else, não "{" *)
grupo         = "(" expressao ")" ;
ou            = e { ( "||" | "or" ) e } ;
e             = igualdade { ( "&&" | "and" ) igualdade } ;
igualdade     = comparacao { ( "==" | "!=" ) comparacao } ;
comparacao    = soma { ( "<" | "<=" | ">" | ">=" ) soma } ;
soma          = produto { ( "+" | "-" ) produto } ;
produto       = unario { ( "*" | "/" | "%" ) unario } ;
unario        = ( "-" | "!" | "not" ) unario | posfixo ;
posfixo       = primario { "." nome [ argumentos ] | "[" expressao "]" | fatia } ;
fatia         = "[" [ expressao ] ":" [ expressao ] [ ":" [ expressao ] ] "]" ;   (* só string *)

primario      = literal
              | nome [ [ argsTipo ] argumentos ]         (* variável ou chamada *)
              | nome "." nome [ [ argsTipo ] argumentos ] (* nome de módulo importado *)
              | "self"
              | "new" nomeTipo ( argumentos | camposNomeados )
              | "cast" "<" tipo ">" "(" expressao ")"   (* i32, i64, f32, f64 ou string; seção 3.1 *)
              | tipoValor
              | "(" expressao ")"
              | lista | par | dicionario ;

argumentos    = "(" [ expressao { "," expressao } ] ")" ;
camposNomeados = "(" nome ":" expressao { "," nome ":" expressao } ")" ;
                (* só na criação de struct: seção 4.7 *)
argsTipo      = "[" tipo { "," tipo } "]" ;
                (* numa expressão, só quando o "]" é seguido de "(": senão é índice ou
                   fatia; seção 8.3 *)
lista         = "[" expressao { "," expressao } "]" ;    (* não há "[]" vazio *)
par           = "{" expressao "," expressao "}" ;
dicionario    = "{" entrada { "," entrada } "}" ;        (* não há "{}" vazio *)
entrada       = "{" expressao "," expressao "}" ;
tipoValor     = ( "i32" | "i64" | "f32" | "f64" | "string" | "str" | "bool"
                | "list" | "dict" | "pair" ) …           (* um tipo escrito como valor *)
              | ( nome | nome "." nome ) argsTipo ;      (* struct genérico: seção 8.6 *)
literal       = inteiro | flutuante | texto | "true" | "false" | "null" ;   (* flutuante: 1.5f, 1.5ff *)
```

Notas:

- **Cada regra chama a seguinte**: `ou` é feita de `e`s, que são feitas de `igualdade`s, e assim
  até o `primario`. É assim que a gramática diz a precedência — quanto mais embaixo, mais forte a
  ligação. A tabela e os casos que pegam desprevenido estão no apêndice B.
- **`else` é a ligação mais fraca**: `x else 0 + 1` é `x else (0 + 1)`, e `(c) ? 1 else 2 + 3` é
  `(c) ? 1 else (2 + 3)`.
- **O ternário** (capítulo 3): a condição é um `grupo`, um parêntese inteiro; o primeiro valor é um
  `ou`, então outro ternário ou um `else` de opcional ali vai entre parênteses; o segundo encadeia
  (`(a) ? x else (b) ? y else z`). Depois do `else` do ternário não vem `{`, que abriria um bloco:
  um par ali se escreve `else ({1, 2})`.
- **`new`** cria um objeto (com os argumentos do construtor) ou um struct (com os campos pelo nome,
  `new Ponto(x: 1, y: 2)`) (capítulos 9 e 12).
- **`cast<T>(x)`** converte entre os números e para texto (capítulo 2).
- **A fatia** `s[a:b]` (e `s[a:b:passo]`) só existe em texto (capítulo 6).
- **Os argumentos de tipo numa chamada** — `primeiro[string](lista)` — quase nunca são escritos: o
  compilador os deduz dos argumentos (capítulo 16).
- **Não há `[]` nem `{}` vazios**: uma lista ou um dicionário vazio se declara sem o `=`
  (`list<i32> l;`). `{a, b}` é um par; `{{k, v}, ...}`, um dicionário (capítulos 7 e 8).
- **Um tipo escrito como valor** (`i64`, `list<i64>`, o nome de uma classe) só serve para comparar
  com `type(x)` (capítulo 10).
