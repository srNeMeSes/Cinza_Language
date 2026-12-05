# 20. Arquivos, ambiente e processos

**Objetivos.** Ao fim deste capítulo você sabe:

- ler e gravar arquivos de texto, inteiros ou por linhas, e tratar a falha (`IOError`);
- trabalhar com pastas e caminhos;
- ler os argumentos da linha de comando e as variáveis de ambiente;
- rodar outro programa, sem shell, e montar um utilitário de linha de comando.

**Pré-requisitos.** Os capítulos 7 (listas), 11 (o opcional) e 14 (erros).

---

Um programa de verdade conversa com o mundo de fora: lê e grava arquivos, recebe argumentos de quem
o chama, consulta o ambiente, roda outros programas. Na Cinza, cada um desses é um módulo da
biblioteca — `Files`, `Env` e `Process` —, e todos seguem duas regras: **cada função faz a operação
inteira** (não há arquivo "aberto" para fechar depois), e **toda falha é um erro**, nunca um valor
que finge ser resposta.

## 20.1 Ler e gravar

```cinza
import Files;

fn main() {
  Files.write("notas.txt", "primeira linha\nsegunda linha\n");
  Files.append_line("notas.txt", "terceira");
  print(Files.lines("notas.txt"));
  print(Files.read("notas.txt").size(), "caracteres");
}
```

```saida
["primeira linha", "segunda linha", "terceira"]
38 caracteres
```

- `Files.write(caminho, texto)` grava o arquivo, **substituindo** o que havia; `Files.append(caminho,
  texto)` acrescenta no fim.
- `Files.read(caminho)` devolve o conteúdo inteiro; `Files.lines(caminho)`, a lista das linhas, sem
  o fim de linha.
- `Files.write_lines(caminho, linhas)` grava cada linha seguida de `\n`; `Files.append_line`
  acrescenta uma.

Um caminho relativo parte da pasta em que o programa foi executado — não da pasta do arquivo
`.cinza`.

> **Por quê?** Em C, Python ou Java, um arquivo se abre, se usa e se fecha — e o esquecido aberto
> segura o arquivo, perde o que não foi gravado ou esgota os recursos do sistema (por isso existem o
> `with` do Python e o `try-with-resources` do Java). Na Cinza não há o que fechar: cada função abre,
> faz tudo e fecha. O preço é o arquivo inteiro passar pela memória — para os arquivos de um programa
> comum, nenhum.

## 20.2 Quando algo falha: `IOError`

Um arquivo que não existe, uma pasta sem permissão, um disco cheio — toda falha lança `IOError`,
com uma mensagem que diz o quê e onde:

```cinza sumiu.cinza
import Files;

fn main() {
  print(Files.read("sumiu.txt"));
}
```

```erro
sumiu.cinza:4:9: IOError: não foi possível abrir 'sumiu.txt' para leitura
```

Um programa que deve continuar trata o erro como qualquer outro (capítulo 14):

```cinza
import Files;

fn main() {
  try {
    print(Files.read("sumiu.txt"));
  } except (IOError e) {
    print("não deu:", e.message);
  }
}
```

```saida
não deu: não foi possível abrir 'sumiu.txt' para leitura
```

Nada falha em silêncio: apagar o que não existe, apagar uma pasta com conteúdo pela função de
arquivos, copiar por cima de um arquivo sem pedir — tudo é `IOError`:

```cinza
import Files;

fn main() {
  Files.write("a.txt", "a");
  Files.make_dir("pasta");
  Files.write("pasta/b.txt", "b");
  for (i32 i in range(0, 4)) {
    try {
      if (i == 0) {
        Files.delete("nada.txt");
      }
      if (i == 1) {
        Files.delete_dir("pasta");
      }
      if (i == 2) {
        Files.copy("a.txt", "pasta/b.txt", false);
      }
      if (i == 3) {
        Files.delete("pasta");
      }
    } except (IOError e) {
      print(e.message);
    }
  }
}
```

```saida
não existe: 'nada.txt'
a pasta não está vazia (use delete_tree): 'pasta'
o destino já existe: 'pasta/b.txt'
é uma pasta (use delete_dir ou delete_tree): 'pasta'
```

`Files.exists(caminho)` pergunta antes, quando a ausência é um caso normal — como no programa do
capítulo, em que a primeira execução ainda não tem o arquivo.

## 20.3 Linhas, caracteres e bytes

`Files.lines` aceita os dois fins de linha (`\n` do Linux e `\r\n` do Windows), e o `\n` do fim do
arquivo não vira uma linha vazia:

```cinza
import Files;

fn main() {
  Files.write("windows.txt", "um\r\ndois\r\n");
  print(Files.lines("windows.txt"));
  Files.write("vazio.txt", "");
  print(Files.lines("vazio.txt"));
}
```

```saida
["um", "dois"]
[]
```

Os textos são gravados em UTF-8, então o tamanho do **arquivo** é em bytes, e o do **texto**, em
caracteres — o `ç` e o `ã` ocupam dois bytes cada:

```cinza
import Files;

fn main() {
  Files.write("a.txt", "ação");
  print("ação".size(), Files.size("a.txt"), Files.read_bytes("a.txt"));
}
```

```saida
4 6 [97, 195, 167, 195, 163, 111]
```

`Files.read_bytes` e `Files.write_bytes` leem e gravam os bytes como números de 0 a 255, para os
formatos que não são texto.

## 20.4 Pastas e caminhos

```cinza
import Files;

fn main() {
  Files.make_dir("dados/2026");
  Files.write("dados/2026/jan.txt", "1");
  Files.write("dados/2026/fev.txt", "2");
  Files.write("dados/leia.md", "x");
  print(Files.list_dir("dados"), Files.list_dir("dados/2026"));
  print(Files.is_dir("dados"), Files.is_file("dados/leia.md"), Files.exists("dados/mar.txt"));
  string p = Files.join("dados/2026", "jan.txt");
  print(p, Files.name(p), Files.extension(p), Files.parent(p));
  Files.delete_tree("dados");
  print(Files.exists("dados"));
}
```

```saida
["2026", "leia.md"] ["fev.txt", "jan.txt"]
true true false
dados/2026/jan.txt jan.txt .txt dados/2026
false
```

- `make_dir` cria a pasta e as intermediárias; `list_dir` dá os nomes em ordem alfabética.
- `delete` apaga um arquivo; `delete_dir`, uma pasta vazia; `delete_tree`, uma pasta e tudo dentro
  dela — três funções, para o que apaga muito não ser um acidente. Um atalho de pasta dentro dela
  (um link simbólico ou, no Windows, uma junção) é apagado sem entrar nele: o que ele aponta fica.
- `join`, `name`, `extension` e `parent` só mexem no texto do caminho, sem consultar o disco, e usam
  `/` em qualquer sistema (o Windows também aceita).

## 20.5 Os argumentos da linha de comando

A `main` pode receber os argumentos escritos depois do nome do programa, como uma lista de textos:

<!-- args: add comprar pão -->
```cinza
fn main(list<string> args) {
  print(args.size(), args);
}
```

```console
$ cinza prog.cinza add comprar pão
```

```saida
3 ["add", "comprar", "pão"]
```

Cada argumento é um texto: um número chega como `"3"` e se converte com `Convert.to_i32` (seção
11.8). O terminal separa os argumentos nos espaços; para um argumento com espaço, aspas
(`cinza prog.cinza "comprar pão"`).

O código de saída diz a quem chamou se deu certo: `0` é sucesso, qualquer outro é falha. Um programa
de linha de comando que recebe argumentos errados mostra o uso e sai com um código diferente de zero:

<!-- exit: 2 -->
```cinza
fn main(list<string> args) {
  if (args.size() == 0) {
    print("uso: prog <nome>");
    exit(2);
  }
  print("olá,", args[0]);
}
```

```saida
uso: prog <nome>
```

## 20.6 O ambiente

As variáveis de ambiente se leem com `Env.get`, que devolve `string?` — a variável pode não existir:

<!-- env: CINZA_TEMA=escuro -->
```cinza
import Env;

fn main() {
  string tema = Env.get("CINZA_TEMA") else "claro";
  print(tema, Env.get("CINZA_NAO_EXISTE"));
}
```

```saida
escuro null
```

`Env.all()` dá todas, num `dict<string, string>`. E o ambiente é **só para ler**:

```cinza ambiente.cinza
import Env;

fn main() {
  Env.set("X", "1");
}
```

```erro
ambiente.cinza:4:3: SemanticError: 'set' não existe no módulo 'Env': o ambiente é só para ler (mudá-lo seria um estado global); um valor para outro programa vai como argumento (Process.run)
```

> **Por quê?** Uma variável de ambiente que o programa muda é uma variável global, que qualquer
> função lê e qualquer função altera — o que a Cinza não tem (capítulo 1). O valor que outro
> programa precisa vai para ele como argumento, à vista.

## 20.7 Rodar outro programa

`Process.run(programa, argumentos)` roda um programa e devolve o código de saída dele; a saída do
programa vai direto para o terminal. `Process.capture` devolve também o que ele escreveu, num
`pair<i32, string>`:

```cinza
import Process;
import Strings;

fn main() {
  pair<i32, string> r = Process.capture("git", ["--version"]);
  print(r.first, Strings.starts_with(r.second, "git version"));
}
```

```saida
0 true
```

**Sem shell.** O programa e os argumentos vão como estão: um argumento com espaço é um argumento só,
e `*`, `|`, `>`, `$HOME` e `%PATH%` são só caracteres. Não há como um texto vindo do usuário virar
um comando a mais (a *injeção de comando* do `system` do C e do `os.system` do Python), e o programa
roda igual em todo sistema. O que só existe no shell — um `dir`, um pipe, um script `.bat` — se pede
explicitamente ao shell: `Process.run("cmd", ["/c", "dir"])`.

O programa é procurado nas pastas do `PATH` (no Windows, também na pasta do seu executável e nas do
sistema), **nunca na pasta atual**: um `git.exe` deixado na pasta de um projeto baixado não roda no
lugar do `git` de verdade. Para rodar um programa da pasta atual, diga onde ele está:
`Process.run("./ferramenta")`.

Um programa que não existe é `IOError`:

```cinza roda.cinza
import Process;

fn main() {
  Process.run("programa_que_nao_existe", ["a"]);
}
```

```erro
roda.cinza:4:3: IOError: 'run': não foi possível executar 'programa_que_nao_existe'
```

## 20.8 Os nomes de outras linguagens

| Em outras linguagens | Na Cinza |
|----------------------|----------|
| `open(...)` / `with open(...) as f`, `fopen`, `File.ReadAllText` | `Files.read`, `Files.lines` |
| `f.write(...)`, `fprintf` | `Files.write`, `Files.append` |
| `os.listdir`, `os.path.join`, `Path` | `Files.list_dir`, `Files.join` |
| `sys.argv`, `argv` do C | `fn main(list<string> args)` (sem o nome do programa) |
| `os.environ`, `getenv` | `Env.get` (só para ler) |
| `os.system`, `system("...")`, `exec` | `Process.run(programa, [argumentos])`, sem shell |
| `subprocess.run(..., capture_output=True)` | `Process.capture` |
| `sys.exit(n)`, `System.exit(n)` | `exit(n)` |

O compilador aponta os mais comuns:

```cinza abre.cinza
fn main() {
  string s = open("x.txt");
}
```

```erro
abre.cinza:2:14: SemanticError: Função 'open' não declarada: a Cinza não abre arquivos; cada função do módulo Files faz a operação inteira: Files.read(caminho), Files.lines(caminho), Files.write(caminho, texto) (com import Files;)
```

```cinza sistema.cinza
fn main() {
  system("dir");
}
```

```erro
sistema.cinza:2:3: SemanticError: Função 'system' não declarada: a Cinza não roda comandos pelo shell. Para rodar um programa: Process.run(programa, [argumentos]) (com import Process;); para esperar o Enter no fim do programa: pause()
```

E um módulo da biblioteca usado sem o `import`:

```cinza le.cinza
fn main() {
  print(Files.read("x.txt"));
}
```

```erro
le.cinza:2:9: SemanticError: 'Files' é um módulo da biblioteca, e precisa ser importado: comece o arquivo com import Files;
```

## Programa do capítulo: as tarefas num arquivo

A versão 12 do `tarefas` vira um utilitário de linha de comando: as tarefas ficam num arquivo de
texto, `tarefas.txt`, uma por linha, e cada execução faz um comando — `lista`, `add <título>` ou
`fim <título>` — e grava o arquivo de volta.

```text
[x] comprar pão
[ ] estudar a Cinza
```

<!-- projeto: tarefas_arquivo -->
<!-- args: add lavar o carro -->
```cinza tarefas.cinza
// tarefas.cinza — versão 12: as tarefas num arquivo de texto, os comandos na linha de comando
import Files;
import Strings;

const string ARQUIVO = "tarefas.txt";

struct Tarefa {
  string titulo;
  bool feita = false;
}

fn carrega() -> list<Tarefa> {
  list<Tarefa> r;
  if (not Files.exists(ARQUIVO)) {
    return r;
  }
  for (string linha in Files.lines(ARQUIVO)) {
    if (Strings.starts_with(linha, "[x] ")) {
      r.add(new Tarefa(linha[4:], true));
    } else if (Strings.starts_with(linha, "[ ] ")) {
      r.add(new Tarefa(linha[4:], false));
    }
  }
  return r;
}

fn grava(const list<Tarefa> tarefas) {
  list<string> linhas;
  for (Tarefa t in tarefas) {
    string marca = "[ ] ";
    if (t.feita) {
      marca = "[x] ";
    }
    linhas.add(marca + t.titulo);
  }
  Files.write_lines(ARQUIVO, linhas);
}

fn main(list<string> args) {
  if (args.size() == 0) {
    print("uso: tarefas lista | add <título> | fim <título>");
    exit(2);
  }
  string comando = args[0];
  string titulo = "";
  for (i32 i in range(1, args.size())) {
    if (i > 1) {
      titulo += " ";
    }
    titulo += args[i];
  }

  try {
    list<Tarefa> tarefas = carrega();
    if (comando == "add") {
      tarefas.add(new Tarefa(titulo: titulo));
    } else if (comando == "fim") {
      for (i32 i in range(0, tarefas.size())) {
        if (tarefas[i].titulo == titulo) {
          tarefas[i].feita = true;
        }
      }
    } else if (comando != "lista") {
      print("comando desconhecido:", comando);
      exit(2);
    }
    grava(tarefas);
    for (Tarefa t in tarefas) {
      string marca = "[ ]";
      if (t.feita) {
        marca = "[x]";
      }
      print(marca, t.titulo);
    }
  } except (IOError e) {
    print("não foi possível usar o arquivo:", e.message);
    exit(1);
  }
}
```

```console
$ cinza tarefas.cinza add lavar o carro
```

```saida
[x] comprar pão
[ ] estudar a Cinza
[ ] lavar o carro
```

Cada execução parte do arquivo que a anterior gravou:

```console
$ cinza tarefas.cinza fim estudar a Cinza
[x] comprar pão
[x] estudar a Cinza
[ ] lavar o carro
$ cinza tarefas.cinza
uso: tarefas lista | add <título> | fim <título>
```

Repare em:

- **O título é o resto dos argumentos**, juntado de volta com espaços: `add lavar o carro` dá o
  comando `add` e o título `lavar o carro`, sem precisar de aspas.
- **A primeira execução** não tem arquivo: `carrega` pergunta com `Files.exists` e começa com a lista
  vazia — a ausência aqui é normal, não um erro.
- **O formato é texto puro**, uma tarefa por linha: dá para ler e editar o arquivo à mão. Uma linha
  que não começa com `[ ] ` ou `[x] ` é ignorada. (O capítulo 22 grava o mesmo em JSON.)
- **Os códigos de saída**: `2` para o uso errado, `1` para o arquivo que não pôde ser lido ou
  gravado, `0` para o resto — um script que chama o `tarefas` sabe o que aconteceu.
- `grava` recebe as tarefas num parâmetro `const` (capítulo 15): ela só lê a lista.

## Resumo

- `Files.read`, `lines`, `write`, `append`, `write_lines`, `append_line`: cada uma faz a operação
  inteira; não há arquivo aberto.
- Toda falha de arquivo, pasta ou processo é `IOError`, com a mensagem; `Files.exists` pergunta
  antes, quando faltar é normal.
- `make_dir`, `list_dir` (em ordem), `delete`, `delete_dir`, `delete_tree`; `join`, `name`,
  `extension` e `parent` só mexem no texto do caminho.
- `fn main(list<string> args)` recebe os argumentos; `exit(n)` dá o código de saída.
- `Env.get(nome)` devolve `string?`, e o ambiente é só para ler.
- `Process.run` e `Process.capture` rodam um programa sem shell: os argumentos vão como estão.

## Exercícios

1. Escreva um `conta.cinza` que recebe o nome de um arquivo nos argumentos e mostra quantas linhas,
   palavras e caracteres ele tem (o `wc` do Unix).
2. Escreva um `cabeca.cinza` que recebe o nome de um arquivo e mostra as três primeiras linhas. Se o
   arquivo não puder ser lido, mostre uma mensagem e saia com o código 1.
3. Mostre os arquivos `.txt` de uma pasta, com o tamanho em bytes de cada um.
4. Leia a variável de ambiente `IDIOMA` (padrão `pt`) e cumprimente em português ou em inglês.
5. Acrescente ao `tarefas` da versão 12 o comando `limpa`, que remove as tarefas já feitas.

As soluções estão em [`solucoes/20-arquivos.md`](solucoes/20-arquivos.md).

## Na spec

- `Files`, `Env` e `Process`: [6.2](../spec/06-biblioteca.md)
- A `main` com os argumentos: [4.2](../spec/04-declaracoes.md)
- `exit`: [6.1](../spec/06-biblioteca.md)
