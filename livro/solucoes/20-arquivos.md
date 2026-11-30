# Soluções do capítulo 20

[Voltar ao capítulo](../20-arquivos.md)

Os programas destas soluções estão na pasta `livro/exemplos/arquivos_ex`, com um poema e uma pasta
de notas para eles lerem.

## Exercício 1

<!-- projeto: arquivos_ex -->
<!-- args: poema.txt -->
```cinza conta.cinza
// conta.cinza — linhas, palavras e caracteres de um arquivo (o wc do Unix)
import Files;
import Strings;

fn main(list<string> args) {
  if (args.size() != 1) {
    print("uso: conta <arquivo>");
    exit(2);
  }
  string texto = Files.read(args[0]);
  i32 palavras = 0;
  for (string linha in Files.lines(args[0])) {
    for (string p in Strings.split(linha, " ")) {
      if (p != "") {
        palavras += 1;
      }
    }
  }
  print(Files.lines(args[0]).size(), palavras, texto.size(), args[0]);
}
```

```console
$ cinza conta.cinza poema.txt
```

```saida
4 17 97 poema.txt
```

As palavras são os pedaços entre espaços que não ficam vazios (dois espaços seguidos dariam um
pedaço vazio). O `wc` do Unix mostraria `100` no lugar do `97`: ele conta bytes, e o poema tem três
letras acentuadas, de dois bytes cada (seção 20.3).

## Exercício 2

<!-- projeto: arquivos_ex -->
<!-- args: poema.txt -->
```cinza cabeca.cinza
// cabeca.cinza — as três primeiras linhas de um arquivo
import Files;

fn main(list<string> args) {
  if (args.size() != 1) {
    print("uso: cabeca <arquivo>");
    exit(2);
  }
  try {
    list<string> linhas = Files.lines(args[0]);
    for (i32 i in range(0, linhas.size())) {
      if (i == 3) {
        break;
      }
      print(linhas[i]);
    }
  } except (IOError e) {
    print("cabeca:", e.message);
    exit(1);
  }
}
```

```saida
Minha terra tem palmeiras,
Onde canta o Sabiá;
As aves, que aqui gorjeiam,
```

Com um arquivo que não existe:

<!-- projeto: arquivos_ex -->
<!-- args: nada.txt -->
<!-- exit: 1 -->
```cinza cabeca.cinza
// cabeca.cinza — as três primeiras linhas de um arquivo
import Files;

fn main(list<string> args) {
  if (args.size() != 1) {
    print("uso: cabeca <arquivo>");
    exit(2);
  }
  try {
    list<string> linhas = Files.lines(args[0]);
    for (i32 i in range(0, linhas.size())) {
      if (i == 3) {
        break;
      }
      print(linhas[i]);
    }
  } except (IOError e) {
    print("cabeca:", e.message);
    exit(1);
  }
}
```

```saida
cabeca: não foi possível abrir 'nada.txt' para leitura
```

## Exercício 3

<!-- projeto: arquivos_ex -->
```cinza textos.cinza
// textos.cinza — os arquivos .txt de uma pasta, com o tamanho de cada um
import Files;

fn main() {
  string pasta = "notas";
  for (string nome in Files.list_dir(pasta)) {
    string caminho = Files.join(pasta, nome);
    if (Files.is_file(caminho) and Files.extension(nome) == ".txt") {
      print(nome, Files.size(caminho), "bytes");
    }
  }
}
```

```saida
compras.txt 13 bytes
lembretes.txt 35 bytes
```

`list_dir` dá só os nomes; o `join` com a pasta é que dá o caminho para consultar o disco. O
`leia.md` fica de fora pela extensão.

## Exercício 4

<!-- env: IDIOMA=en -->
```cinza
import Env;

fn main() {
  string idioma = Env.get("IDIOMA") else "pt";
  if (idioma == "en") {
    print("Hello!");
  } else {
    print("Olá!");
  }
}
```

```console
$ IDIOMA=en cinza ola.cinza
```

```saida
Hello!
```

(No PowerShell, `$env:IDIOMA = "en"` antes de rodar.) Sem a variável, o `else "pt"` dá o
português; com um idioma que o programa não conhece, também.

## Exercício 5

O comando novo monta uma lista só com as que **não** estão feitas — mais simples que remover por
índice no meio do laço, em que cada remoção muda os índices das seguintes:

<!-- projeto: tarefas_arquivo -->
<!-- variante -->
<!-- args: limpa -->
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
    print("uso: tarefas lista | add <título> | fim <título> | limpa");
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
    } else if (comando == "limpa") {
      list<Tarefa> restantes;
      for (Tarefa t in tarefas) {
        if (not t.feita) {
          restantes.add(t);
        }
      }
      tarefas = restantes;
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

```saida
[ ] estudar a Cinza
```

Do arquivo com `[x] comprar pão` e `[ ] estudar a Cinza`, sobra a pendente.
