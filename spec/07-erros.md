# 7. Erros e diagnósticos

## 7.1 Erros de runtime

Todo erro de runtime tem um **tipo**. `Error` é a raiz: `except (Error e)` captura qualquer erro.
Os tipos embutidos:

| Tipo                 | Quando a linguagem o lança |
|----------------------|----------------------------|
| `Error`              | raiz; erros sem categoria própria |
| `ValueError`         | valor inválido para a operação: `range` com passo 0, `cast<T>` de texto inválido, `Strings.split`/`replace` com separador vazio, `Math.sqrt`/`log`/`asin`/`pow` fora do domínio, `Random.i32(a, b)` com `a > b`, texto de fora que não é UTF-8 válido (`Files.read`, `input`...), chave repetida num literal de dicionário |
| `IndexError`         | índice de lista negativo ou além do fim, `remove` inválido, `Strings.substr` e `Lists.slice` fora dos limites, `Random.choice` de lista vazia |
| `KeyError`           | leitura ou atualização (`d[k] = v`) de chave inexistente, `remove` de chave inexistente |
| `ZeroDivisionError`  | `/` ou `%` por zero (inteiro ou ponto flutuante, inclusive `0.ff / 0.ff`); `Math.pow(0, negativo)` |
| `OverflowError`      | resultado inteiro fora da faixa do tipo (`i32` ou `i64`); `cast<T>` para um tipo em que o valor não cabe; `Math.abs` do menor inteiro; `floor`/`ceil`/`round` fora de `i64`; resultado de ponto flutuante além do maior valor finito (`f32` ou `f64`: infinito não existe); `Math.exp`/`pow` grande demais; `Lists.sum` que estoura |
| `IOError`            | falha ao abrir, ler ou gravar em `Files`; programa que não existe em `Process` (o fim da entrada em `input` não é erro: `null`) |
| `StackOverflowError` | mais de 2000 chamadas aninhadas |
| `TypeError`          | não é lançado pela linguagem (toda conferência de tipo é na compilação); existe para uso com `throw` |
| `ExtensionError`     | uma falha numa extensão em C++ que não é um `error` declarado no contrato, e o contrato que não confere com a extensão na partida (seção 4.12) |

Novos tipos de erro são declarados com `error Nome;` (seção 4.10) e também são filhos de `Error`.

```cinza
error SaldoInsuficiente;
fn saca(i64 saldo, i64 valor) -> i64 {
  if (valor > saldo) { throw SaldoInsuficiente("faltam " + (valor - saldo)); }
  return saldo - valor;
}
fn main() {
  try {
    print(saca(100, 30));
    print(saca(100, 130));
  } except (SaldoInsuficiente e) {
    print(e.kind, e.message);
  }
}
// expect: 70
// expect: SaldoInsuficiente faltam 30
```

```cinza
fn r(i64 n) -> i64 { return r(n + 1); }
fn main() {
  try { print(r(0)); } except (StackOverflowError e) { print("capturado"); }
}
// expect: capturado
```

## 7.2 Erros de compilação

| Tipo            | Fase | Relato |
|-----------------|------|--------|
| `LexicalError`  | léxico: caractere inválido, string sem fim, escape desconhecido, literal fora da faixa, identificador com acento | todos os do arquivo, juntos |
| `SyntaxError`   | gramática | o analisador se recupera e relata os erros que encontrar |
| `ImportError`   | módulos: arquivo não encontrado, importação circular, `module` ausente ou com outro nome, nome reservado, `czm.mod` ou `czm.lock` inválido, pacote fora do lock ou do cache | o primeiro |
| `SemanticError` | tipos, nomes, regras das declarações | o primeiro |

Se houver erro de compilação, nada do programa é executado.

Mais de **2000 níveis** de aninhamento — parênteses, operadores unários, operadores de uma mesma
cadeia (`a + b + c ...`) ou instruções umas dentro das outras — é `SyntaxError`
("Código aninhado demais"), relatado uma só vez; a análise para ali. Os níveis de fora também
contam (o corpo da função, a instrução em que a expressão está): na prática, cerca de 1995
parênteses dentro de uma `main`.

```cinza
fn main() {
  i64 a = ;
  print(1;
}
// expect-error: SyntaxError: Esperado expressão
// expect-error: SyntaxError: Esperado ')' após argumentos
```

## 7.3 Formato das mensagens

Todo erro mostrado ao usuário — de compilação ou de runtime não capturado — segue o formato:

```
arquivo:linha:coluna: Tipo: mensagem
```

Sem posição (por exemplo, um arquivo que não abre): `arquivo: Tipo: mensagem`. O arquivo aparece
como foi informado na linha de comando, com `/` como separador; num erro dentro de um módulo,
aparece o caminho do módulo. Um erro que surge dentro de um módulo da biblioteca escrito em Cinza
(o `Json`) aponta a chamada, no programa, que entrou na biblioteca — a mesma posição de `e.line` e
`e.column` —, e as linhas da biblioteca (`<biblioteca>/Json.cinza`) ficam no stack trace. Linhas e colunas começam em 1, e a coluna conta **caracteres** (code
points), não bytes, como os índices de texto: numa linha com `"ação"`, o que vem depois conta o
`ç` e o `ã` como um caractere cada. É também a unidade de `e.column` (seção 5.6). Um `;` que falta
no fim de uma linha é relatado logo depois do último token dela.

Um erro de runtime não capturado vem seguido do **stack trace**, da chamada mais interna para
fora, uma por linha:

```
prog.cinza:2:36: IndexError: índice 5 fora dos limites (tamanho: 1)
    em f (prog.cinza:2)
    em main (prog.cinza:5)
```

Pilhas muito fundas mostram as 10 chamadas mais internas, uma linha `... (N chamadas omitidas)` e
a mais externa. Métodos aparecem como `Classe.metodo`, construtores como `new Classe` e cópias
de funções genéricas com os tipos, como `maior[i32]`.

Um erro de compilação dentro de uma função genérica vem seguido do **rastro dos usos**
(`em f[i32], usada em prog.cinza:9`), com a mesma regra de abreviação (seção 8.4).

```cinza
fn f(list<i64> l) -> i64 { return l[5]; }
fn main() {
  list<i64> l = [1];
  print(f(l));
}
// expect-error: IndexError: índice 5 fora dos limites (tamanho: 1)
// expect-error:     em f (
// expect-error:     em main (
```

## 7.4 Linha de comando e código de saída

```
cinza [opções] arquivo.cinza [argumentos para main...]
```

| Opção            | Efeito |
|------------------|--------|
| `--tokens`, `-t` | mostra os tokens do arquivo principal |
| `--ast`, `-a`    | mostra a árvore sintática do arquivo principal |
| `--version`      | mostra a versão da linguagem e do `cinza` |
| `--help`, `-h`   | mostra a ajuda |

O `cinza` também é o ponto de entrada das ferramentas da linguagem, cada uma por um subcomando no
lugar do arquivo:

| Subcomando | Efeito |
|------------|--------|
| `cinza fmt [--check] arquivo...` | formata os arquivos no estilo da Cinza; `--check` só confere (sai com 1 se algum mudaria); `cinza fmt -` lê a entrada e escreve o resultado |
| `cinza init [pasta]` | cria o `czm.mod`: a pasta vira a raiz de um projeto (seção 4.11) |
| `cinza add <origem> [versão] [as nome] [--nativo]` | acrescenta uma dependência ao `czm.mod` (seção 4.11) |
| `cinza remove <nome>` | tira a dependência do `czm.mod` |
| `cinza get` | escolhe as versões, baixa os pacotes git e grava o `czm.lock` |
| `cinza ext init <nome> [pasta]` | cria um projeto de extensão em C++ (seção 4.12) |
| `cinza ext build [--empacotar <versão>]` | compila a extensão em `nativo/`; com `--empacotar`, cria o pacote do release |
| `cinza --lsp` | o servidor de linguagem (LSP), pela entrada e pela saída padrão |

O executável de um programa fica num cache (`~/.cinza/cache`, ou a pasta de `CINZA_CACHE`) e roda
de novo sem compilar enquanto nenhum arquivo dele mudar; o `cinzac` gera o executável para
entregar (`cinzac -O2 prog.cinza -o prog`).

As opções vêm **antes** do arquivo; tudo o que vem depois dele vai para `main(list<string> args)`,
mesmo que comece com `-`.

O código de saída é **0** quando a `main` termina normalmente, **1** em qualquer erro de
compilação ou erro de runtime não capturado, e o código pedido quando o programa chama
`exit(codigo)` (capítulo 6).
