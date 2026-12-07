# 22. Expressões regulares e JSON

**Objetivos.** Ao fim deste capítulo você sabe:

- procurar, extrair, trocar e dividir textos com expressões regulares;
- explicar por que nenhum padrão trava um programa Cinza, e o que isso custa;
- ler, montar e gravar JSON com o `Json.Value`;
- guardar os dados de um programa num arquivo JSON e lê-los de volta.

**Pré-requisitos.** Os capítulos 6 (textos), 11 (o opcional), 14 (erros) e 20 (arquivos).

---

Dois formatos aparecem em quase todo programa que lida com texto: os **padrões** — "um número de
quatro dígitos, um traço, dois dígitos..." — e o **JSON**, o formato em que os programas trocam dados.
O módulo `Regex` cuida do primeiro; o `Json`, do segundo.

## 22.1 Um padrão

```cinza
import Regex;

fn main() {
  string data = "2026-11-30";
  print(Regex.matches(data, "\\d{4}-\\d{2}-\\d{2}"), Regex.matches("hoje é " + data, "\\d{4}-\\d{2}-\\d{2}"));
  print(Regex.contains("hoje é " + data, "\\d{4}"), Regex.find("hoje é " + data, "\\d"), Regex.find("sem números", "\\d"));
  print(Regex.find_all("a1 b22 c333", "\\d+"), Regex.count("banana", "an"));
}
```

```saida
true false
true 7 null
["1", "22", "333"] 2
```

- `matches(s, padrao)` é `true` se o padrão casa o texto **inteiro**; `contains`, se casa em algum
  lugar.
- `find` devolve a posição da primeira ocorrência, ou `null` (um `i32?`, capítulo 11).
- `find_all` devolve as ocorrências; `count`, quantas são.

Como em `Strings`, o texto vem primeiro e o padrão depois, e as posições contam **caracteres**: o `é`
de "hoje é" conta um.

**A barra dobrada.** O padrão `\d` (um dígito) se escreve `"\\d"` numa string da Cinza, porque a
barra é o começo de um escape (`\n`, `\t`). Com uma barra só, o compilador avisa:

```cinza digito.cinza
import Regex;

fn main() {
  print(Regex.contains("a1", "\d"));
}
```

```erro
digito.cinza:4:30: LexicalError: Escape desconhecido '\d' em string. Escapes válidos: \n, \t, \r, \\ e \". Num padrão do Regex, a barra se escreve dobrada: "\\d"
```

## 22.2 A sintaxe

| Padrão | Casa |
|--------|------|
| `a`, `ç`, `\.`, `\*` | o próprio caractere (pontuação com `\` antes é literal) |
| `.` | qualquer caractere, menos a quebra de linha |
| `[abc]`, `[a-z]`, `[^0-9]` | um caractere da classe (com `^`, fora dela) |
| `\d`, `\w`, `\s` | um dígito; uma letra (inclusive as acentuadas), dígito ou `_`; um espaço |
| `\D`, `\W`, `\S` | o contrário de cada um |
| `*`, `+`, `?` | zero ou mais, um ou mais, zero ou um — o máximo possível |
| `{n}`, `{n,m}` | exatamente `n`, de `n` a `m` |
| `*?`, `+?` | o mínimo possível |
| `a\|b` | `a` ou `b` |
| `(...)`, `(?<nome>...)`, `(?:...)` | grupo; grupo com nome; grupo sem captura |
| `^`, `$`, `\b` | o começo do texto, o fim, a borda de uma palavra |
| `(?i)` no começo | sem diferenciar maiúsculas |

```cinza
import Regex;

fn main() {
  print(Regex.find_all("ação e reação", "\\w+"), Regex.matches("AÇÃO", "(?i)ação"), Regex.find("café", "é"));
}
```

```saida
["ação", "e", "reação"] true 3
```

A sintaxe completa está na spec (seção 6.2).

## 22.3 Grupos

Os parênteses marcam pedaços do que casou. `groups` devolve a ocorrência inteira e os grupos, numa
`list<string?>`: um grupo que não participou é `null`.

```cinza
import Regex;

fn main() {
  print(Regex.groups("tel: 11-9876", "(\\d+)-(\\d+)"));
  print(Regex.groups("ab", "(a)(x)?(b)"));
  print(Regex.groups("nada", "\\d"));
  print(Regex.named("30/11/2026", "(?<dia>\\d+)/(?<mes>\\d+)/(?<ano>\\d+)"));
  print(Regex.groups_all("a=1, b=2", "(\\w)=(\\d)"));
}
```

```saida
["11-9876", "11", "9876"]
["ab", "a", null, "b"]
[]
{"dia": "30", "mes": "11", "ano": "2026"}
[["a=1", "a", "1"], ["b=2", "b", "2"]]
```

- O elemento `[0]` é a ocorrência inteira; o `[1]`, o primeiro grupo; e assim por diante.
- Sem ocorrência, a lista vem vazia (`[]`).
- `named` devolve os grupos com nome num `dict`, e `groups_all` faz o mesmo que `groups` para cada
  ocorrência.

## 22.4 Trocar e dividir

```cinza
import Regex;

fn main() {
  print(Regex.replace_all("João e Maria", "(\\w+) e (\\w+)", "$2 e $1"));
  print(Regex.replace_all("2026-11-30", "(?<a>\\d+)-(?<m>\\d+)-(?<d>\\d+)", "${d}/${m}/${a}"));
  print(Regex.replace_first("a a a", "a", "b"), Regex.replace_all("custa 10", "\\d+", "$$$0"));
  print(Regex.split("a, b;c  ,d", "\\s*[,;]\\s*"), Regex.escape("1+1=2?"));
}
```

```saida
Maria e João
30/11/2026
b a a custa $10
["a", "b", "c", "d"] 1\+1=2\?
```

- No texto de troca, `$1` é o grupo 1, `${nome}` o grupo com nome, `$0` a ocorrência inteira, e `$$`
  um `$`.
- `split` divide nos pedaços que casam: aqui, qualquer vírgula ou ponto e vírgula, com os espaços
  em volta.
- `escape` transforma um texto num padrão que casa só ele mesmo — para procurar um texto que o
  usuário digitou, sem que um `+` ou um `?` dele vire parte do padrão.

Um padrão errado é `ValueError`, com a posição:

```cinza padrao.cinza
import Regex;

fn main() {
  print(Regex.is_valid("a(b"), Regex.is_valid("a(b)"));
  print(Regex.contains("x", "a(b"));
}
```

```saida
false true
```

```erro
padrao.cinza:5:9: ValueError: 'contains': padrão inválido: '(' sem o ')' correspondente (na posição 1 de 'a(b')
```

## 22.5 Nenhum padrão trava

Na maioria das linguagens — Python, JavaScript, Java, C#, Perl —, o motor de expressões regulares
experimenta caminhos e **volta atrás** quando um falha. Com certos padrões, o número de caminhos
cresce exponencialmente: `(a+)+b` num texto de trinta `a` sem nenhum `b` pode levar minutos, e com
cem mil `a`, não termina. É o *ReDoS*, um ataque conhecido: um texto enviado por alguém trava o
servidor que o confere.

O motor da Cinza segue o RE2 (do Google): a busca leva tempo **proporcional ao tamanho do texto**,
para qualquer padrão.

```cinza
import Regex;
import Strings;
import Time;

fn main() {
  string texto = Strings.repeat("a", 100000);
  i64 antes = Time.clock();
  bool achou = Regex.contains(texto, "(a+)+b");
  i64 ms = Time.clock() - antes;
  print(achou, ms < 2000);
}
```

```saida
false true
```

O preço: o que exige voltar atrás não existe — a referência a um grupo dentro do padrão (`(a)\1`, "o
mesmo texto de novo") e o *lookaround* (`(?=...)`, `(?<=...)`). Um padrão com eles é `ValueError`:

```cinza volta.cinza
import Regex;

fn main() {
  print(Regex.contains("aa", "(a)\\1"));
}
```

```erro
volta.cinza:4:9: ValueError: 'contains': padrão inválido: escape desconhecido '\1' (na posição 4 de '(a)\1')
```

> **Por quê?** Um padrão que trava o programa com o texto errado é uma falha de segurança esperando
> o texto errado chegar. A Cinza preferiu perder duas construções raras a ter um caso em que uma
> conferência de formato derruba o programa. O que elas faziam se escreve em duas etapas: os grupos
> com `groups`, e a comparação com um `if`.

## 22.6 Ler JSON

```cinza
import Json;

fn main() {
  Json.Value v = Json.parse("{\"nome\": \"Ana\", \"idade\": 30, \"notas\": [9.5, 8], \"chefe\": null}");
  print(v.field("nome").as_text(), v.field("idade").as_i64(), v.field("notas").size(), v.field("notas").at(0).as_f64());
  print(v.keys(), v.field("chefe").is_null(), v.get("email"));
  print(v.field("notas").kind(), v.field("nome").kind() == Json.Kind.Text);
}
```

```saida
Ana 30 2 9.5
["nome", "idade", "notas", "chefe"] true null
Json.Kind.List true
```

Todo valor JSON é um `Json.Value`, e o tipo dele é um `Json.Kind`: `Null`, `Bool`, `Number`,
`Text`, `List` ou `Object`.

- **Num objeto**, `field(chave)` é o valor de uma chave que **precisa existir** (sem ela,
  `KeyError`), e `get(chave)` é o de uma que **pode faltar** — um `Json.Value?`.
- **Numa lista**, `at(i)` é o elemento e `items()` a lista inteira; `size()` serve aos dois.
- **Para sair do JSON**, `as_text`, `as_i64`, `as_f64` e `as_bool` dão o valor de um tipo da Cinza.
  `keys()` dá as chaves, na ordem em que estão no texto.

O `null` do JSON é um **dado**, e é diferente do `null` do opcional: `v.field("chefe")` existe e é o
`null` do JSON (`is_null()` é `true`), enquanto `v.get("email")` é o `null` do opcional — a chave
nem está lá. Para o campo que pode faltar, o `if` com declaração do capítulo 11:

```cinza
import Json;

fn main() {
  Json.Value v = Json.parse("{\"nome\": \"Ana\"}");
  string email = "(sem e-mail)";
  if (Json.Value e = v.get("email")) {
    email = e.as_text();
  }
  print(email);
}
```

```saida
(sem e-mail)
```

## 22.7 Montar e gravar

```cinza
import Json;

fn main() {
  Json.Value p = Json.new_object();
  p.set("nome", Json.from_text("Ana"));
  p.set("idade", Json.from_i64(30));
  Json.Value tags = Json.new_list();
  tags.add(Json.from_text("cliente"));
  tags.add(Json.from_bool(true));
  p.set("tags", tags);
  p.set("chefe", Json.null_value());
  print(p.to_text());
  print(p.to_text_pretty(2));
}
```

```saida
{"nome":"Ana","idade":30,"tags":["cliente",true],"chefe":null}
{
  "nome": "Ana",
  "idade": 30,
  "tags": [
    "cliente",
    true
  ],
  "chefe": null
}
```

`to_text()` dá o JSON compacto, numa linha; `to_text_pretty(recuo)`, o legível, com um item por
linha. Para gravar, `Files.write(caminho, v.to_text_pretty(2))`. Um `Json.Value` é um objeto de
classe: o `print(v)` mostraria `<Value object>`; o texto JSON vem do `to_text`.

Por ser um objeto, um valor guardado num objeto ou numa lista **não é copiado** (capítulo 12): mudar
a lista depois aparece no objeto que a guarda.

```cinza
import Json;

fn main() {
  Json.Value lista = Json.new_list();
  Json.Value obj = Json.new_object();
  obj.set("itens", lista);
  lista.add(Json.from_i64(1));
  print(obj.to_text());
}
```

```saida
{"itens":[1]}
```

## 22.8 Quando o JSON não é o esperado

Um texto que não é JSON é `ValueError`, com a linha e a coluna do problema:

```cinza corrompido.cinza
import Json;

fn main() {
  Json.Value v = Json.parse("{\"a\": 1,\n \"b\": }");
}
```

```erro
ValueError: Json.parse: caractere inesperado '}' (linha 2, coluna 7)
    em main (corrompido.cinza:4)
```

E ler um valor como o tipo errado, ou um campo que não existe, também é erro:

```cinza idade.cinza
import Json;

fn main() {
  Json.Value v = Json.parse("{\"idade\": 30}");
  print(v.field("idade").as_text());
}
```

```erro
idade.cinza:5:25: ValueError: Json: 'as_text' de um valor número (é para texto)
    em Value.confere (<biblioteca>/Json.cinza:65)
    em Value.as_text (<biblioteca>/Json.cinza:141)
    em main (idade.cinza:5)
```

O `Json` é escrito na própria Cinza, como um módulo comum. Um erro que surge dentro dele aponta a
linha do **seu** programa (`idade.cinza:5:25`, a chamada do `as_text`), e as linhas de dentro do
`Json` (`<biblioteca>/Json.cinza`) ficam no stack trace, para quem quiser ver o caminho todo.

Um programa que lê um arquivo JSON de fora trata esses erros com `try`: o `ValueError` do texto
mal formado e o `KeyError` do campo que falta — o programa do capítulo faz isso.

## 22.9 Os nomes de outras linguagens

| Em outras linguagens | Na Cinza |
|----------------------|----------|
| `re.match`, `re.fullmatch`, `Pattern.matches` | `Regex.matches` (o texto inteiro), `Regex.contains` |
| `re.search`, `str.search` | `Regex.find` (a posição), `Regex.groups` |
| `re.findall`, `str.match(/.../g)` | `Regex.find_all` |
| `re.sub`, `str.replace(/.../g, ...)` | `Regex.replace_all` |
| `re.compile(...)` | não há: o padrão é o texto |
| `\1` no texto de troca | `$1` |
| `json.loads`, `JSON.parse` | `Json.parse` |
| `json.dumps`, `JSON.stringify` | `v.to_text()`, `v.to_text_pretty(2)` |
| `obj["nome"]`, `obj.get("nome")` | `v.field("nome")`, `v.get("nome")` |

O compilador aponta os mais comuns:

```cinza busca.cinza
import Regex;

fn main() {
  print(Regex.match("abc", "a"));
}
```

```erro
busca.cinza:4:9: SemanticError: 'match' não existe no módulo 'Regex': o texto inteiro casa com Regex.matches(s, padrao); um trecho dele, com Regex.contains(s, padrao)
```

```cinza texto.cinza
import Json;

fn main() {
  print(JSON.parse("1").to_text());
}
```

```erro
texto.cinza:4:9: SemanticError: Variável 'JSON' não declarada: o módulo foi importado como 'Json' (Json.nome)
```

## Programa do capítulo: as tarefas em JSON

A versão 13 do `tarefas` troca o arquivo de texto da versão 12 por um JSON — com um campo novo, a
prioridade. O arquivo de antes, com uma tarefa ainda sem o campo:

```text
{
  "versao": 13,
  "tarefas": [
    {"titulo": "comprar pão", "feita": true, "prioridade": "alta"},
    {"titulo": "estudar a Cinza", "feita": false}
  ]
}
```

<!-- projeto: tarefas_json -->
<!-- args: add lavar o carro -->
```cinza tarefas.cinza
// tarefas.cinza — versão 13: as tarefas num arquivo JSON
import Files;
import Json;

const string ARQUIVO = "tarefas.json";

struct Tarefa {
  string titulo;
  bool feita = false;
  string prioridade = "media";
}

fn carrega() -> list<Tarefa> {
  list<Tarefa> r;
  if (not Files.exists(ARQUIVO)) {
    return r;
  }
  Json.Value doc = Json.parse(Files.read(ARQUIVO));
  for (Json.Value t in doc.field("tarefas").items()) {
    string prioridade = "media";   // um arquivo antigo pode não ter o campo
    if (Json.Value p = t.get("prioridade")) {
      prioridade = p.as_text();
    }
    r.add(new Tarefa(t.field("titulo").as_text(), t.field("feita").as_bool(), prioridade));
  }
  return r;
}

fn grava(const list<Tarefa> tarefas) {
  Json.Value lista = Json.new_list();
  for (Tarefa t in tarefas) {
    Json.Value o = Json.new_object();
    o.set("titulo", Json.from_text(t.titulo));
    o.set("feita", Json.from_bool(t.feita));
    o.set("prioridade", Json.from_text(t.prioridade));
    lista.add(o);
  }
  Json.Value doc = Json.new_object();
  doc.set("versao", Json.from_i64(13));
  doc.set("tarefas", lista);
  Files.write(ARQUIVO, doc.to_text_pretty(2) + "\n");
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
      print(marca, t.titulo, "(" + t.prioridade + ")");
    }
  } except (IOError e) {
    print("não foi possível usar o arquivo:", e.message);
    exit(1);
  } except (Error e) {
    // um JSON mal formado (ValueError) ou sem um campo obrigatório (KeyError)
    printf("{ARQUIVO} inválido: {e.message}");
    exit(1);
  }
}
```

```console
$ cinza tarefas.cinza add lavar o carro
```

```saida
[x] comprar pão (alta)
[ ] estudar a Cinza (media)
[ ] lavar o carro (media)
```

E o arquivo gravado, agora com a prioridade em todas:

```text
{
  "versao": 13,
  "tarefas": [
    {
      "titulo": "comprar pão",
      "feita": true,
      "prioridade": "alta"
    },
    {
      "titulo": "estudar a Cinza",
      "feita": false,
      "prioridade": "media"
    },
    {
      "titulo": "lavar o carro",
      "feita": false,
      "prioridade": "media"
    }
  ]
}
```

Repare em:

- **`field` para o que precisa existir, `get` para o que pode faltar**: o título e o "feita" são
  obrigatórios; a prioridade, que os arquivos antigos não têm, vem do `get`, com o padrão `media`.
- **O arquivo antigo é atualizado de graça**: lido com o padrão, gravado com o campo.
- **A versão no arquivo** (`"versao": 13`) deixa uma versão futura do programa saber o que está
  lendo.
- **Um arquivo corrompido não derruba o programa**: o `except (Error e)` pega o `ValueError` do
  JSON mal formado e o `KeyError` do campo que falta, e o programa diz qual foi o problema e sai com
  o código 1. O `except (IOError e)` vem antes, para o arquivo que não pôde ser lido.

## Resumo

- `Regex.matches` (o texto inteiro), `contains`, `find` (um `i32?`), `find_all`, `count`; o padrão
  numa string leva a barra dobrada (`"\\d"`).
- `groups` (os grupos, com `null` para o que não participou), `named`, `groups_all`;
  `replace_all` com `$1` e `${nome}`; `split`; `escape` para um texto literal.
- O motor é linear: nenhum padrão trava; não há `\1` nem lookaround.
- `Json.parse` lê; `field` (precisa existir) e `get` (um `Json.Value?`); `as_text`, `as_i64`,
  `as_f64`, `as_bool`; o `null` do JSON é um dado.
- `new_object`, `new_list`, `set`, `add`, `from_text`...; `to_text` e `to_text_pretty`. Os valores
  são objetos: guardar não copia.
- Texto mal formado é `ValueError`, com a linha e a coluna; um campo que falta no `field`,
  `KeyError`.

## Exercícios

1. Escreva `fn email_valido(string s) -> bool` com um padrão simples (algo, `@`, algo, `.`, algo,
   sem espaços) e teste-a numa lista de endereços.
2. Some todos os números inteiros que aparecem num texto como `"comprei 3 maçãs, 12 ovos e 2
   pães"`.
3. Troque todas as datas no formato `2026-11-30` de um texto pelo formato `30/11/2026`.
4. Leia um JSON com uma lista de produtos (`[{"nome": ..., "preco": ...}, ...]`) e mostre o total e
   o produto mais caro.
5. Escreva um programa que converte o `tarefas.txt` da versão 12 (`[x] título` por linha) para o
   `tarefas.json` da versão 13.

As soluções estão em [`solucoes/22-regex-e-json.md`](solucoes/22-regex-e-json.md).

## Na spec

- `Regex` e `Json`: [6.2](../spec/06-biblioteca.md)
- O opcional e o `if` com declaração: [3.10](../spec/03-tipos.md)
