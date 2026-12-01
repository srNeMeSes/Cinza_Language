# Soluções do capítulo 22

[Voltar ao capítulo](../22-regex-e-json.md)

## Exercício 1

```cinza
import Regex;

fn email_valido(string s) -> bool {
  return Regex.matches(s, "[^@\\s]+@[^@\\s]+\\.[^@\\s]+");
}

fn main() {
  for (string e in ["ana@exemplo.com", "bia@exemplo", "caio exemplo@x.com", "@x.com", "davi@sub.exemplo.com.br"]) {
    print(e, email_valido(e));
  }
}
```

```saida
ana@exemplo.com true
bia@exemplo false
caio exemplo@x.com false
@x.com false
davi@sub.exemplo.com.br true
```

`[^@\s]+` é "um ou mais caracteres que não são `@` nem espaço"; o `matches` exige que o padrão case
o texto inteiro. É uma conferência de formato, não de existência: um endereço válido no formato
pode não existir, e o padrão completo do e-mail é bem mais complicado que isso.

## Exercício 2

```cinza
import Regex;

fn main() {
  string texto = "comprei 3 maçãs, 12 ovos e 2 pães";
  i32 soma = 0;
  for (string n in Regex.find_all(texto, "\\d+")) {
    soma += cast<i32>(n);
  }
  print(soma);
}
```

```saida
17
```

O `cast<i32>` é seguro aqui: o padrão `\d+` garante que cada pedaço é só dígitos.

## Exercício 3

```cinza
import Regex;

fn main() {
  string texto = "Entrega em 2026-11-30; pagamento até 2026-12-05.";
  print(Regex.replace_all(texto, "(\\d{4})-(\\d{2})-(\\d{2})", "$3/$2/$1"));
}
```

```saida
Entrega em 30/11/2026; pagamento até 05/12/2026.
```

## Exercício 4

```cinza
import Json;

fn main() {
  string texto = "[{\"nome\": \"café\", \"preco\": 7.5}, {\"nome\": \"pão\", \"preco\": 12}, {\"nome\": \"leite\", \"preco\": 5.25}]";
  Json.Value produtos = Json.parse(texto);
  f64 total = 0.ff;
  string caro = "";
  f64 maior = -1.ff;
  for (Json.Value p in produtos.items()) {
    f64 preco = p.field("preco").as_f64();
    total += preco;
    if (preco > maior) {
      maior = preco;
      caro = p.field("nome").as_text();
    }
  }
  printf("total: R$ {total:.2f}; o mais caro: {caro} (R$ {maior:.2f})");
}
```

```saida
total: R$ 24.75; o mais caro: pão (R$ 12.00)
```

`as_f64` aceita o `12` sem ponto: no JSON, um número é um número. (O `as_i64` é que recusaria o
`7.5`.)

## Exercício 5

O programa fica na pasta do `tarefas` da versão 12, ao lado do `tarefas.txt`:

<!-- projeto: tarefas_arquivo -->
```cinza converte.cinza
// converte.cinza — o tarefas.txt da versão 12 vira o tarefas.json da versão 13
import Files;
import Json;
import Regex;

fn main() {
  Json.Value lista = Json.new_list();
  for (string linha in Files.lines("tarefas.txt")) {
    list<string?> g = Regex.groups(linha, "^\\[([ x])\\] (.+)$");
    if (g.size() == 0) {
      continue;   // uma linha fora do formato
    }
    Json.Value t = Json.new_object();
    t.set("titulo", Json.from_text(g[2] else ""));
    t.set("feita", Json.from_bool((g[1] else " ") == "x"));
    t.set("prioridade", Json.from_text("media"));
    lista.add(t);
  }
  Json.Value doc = Json.new_object();
  doc.set("versao", Json.from_i64(13));
  doc.set("tarefas", lista);
  Files.write("tarefas.json", doc.to_text_pretty(2) + "\n");
  print(lista.size(), "tarefas convertidas");
  print(Files.read("tarefas.json"));
}
```

```saida
2 tarefas convertidas
{
  "versao": 13,
  "tarefas": [
    {
      "titulo": "comprar pão",
      "feita": true,
      "prioridade": "media"
    },
    {
      "titulo": "estudar a Cinza",
      "feita": false,
      "prioridade": "media"
    }
  ]
}

```

Os grupos de `groups` são `string?` (um grupo pode não participar), por isso o `else` em cada um —
aqui os dois sempre participam, e o padrão `"^\\[([ x])\\] (.+)$"` garante isso. A linha vazia no
fim da saída é o `\n` que o programa gravou depois do JSON, mostrado pelo `print`.
