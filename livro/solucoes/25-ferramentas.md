# Soluções do capítulo 25

[Voltar ao capítulo](../25-ferramentas.md)

## Exercício 1

```console
$ cinza fmt --check meu.cinza
meu.cinza
$ echo $?
1
$ cinza fmt meu.cinza
meu.cinza
$ cinza fmt --check meu.cinza
$ echo $?
0
```

(No PowerShell, `$LASTEXITCODE` no lugar do `$?`.) Mudam os espaços (em volta dos operadores, depois
das vírgulas, entre `if` e `(`) e o recuo; não mudam as quebras de linha, os comentários, os nomes
nem nada que o programa faça. Rodado de novo, o `fmt` não muda mais nada.

## Exercício 2

```cinza
import Math;
import Time;

error TesteFalhou;

fn exige(bool ok, string nome) {
  if (not ok) {
    throw TesteFalhou(nome);
  }
}

fn mais_um_mes(i64 t) -> i64 {
  i64 ano = Time.year(t);
  i64 mes = Time.month(t) + 1;
  if (mes == 13) {
    mes = 1;
    ano += 1;
  }
  i64 dia = Math.min(Time.day(t), Time.days_in_month(ano, mes));
  return Time.make(ano, mes, dia, Time.hour(t), Time.minute(t), Time.second(t));
}

fn data(i64 t) -> string {
  return Time.format(t, "dd/MM/yyyy");
}

fn main() {
  exige(data(mais_um_mes(Time.make(2026, 3, 10))) == "10/04/2026", "um mês comum");
  exige(data(mais_um_mes(Time.make(2026, 1, 31))) == "28/02/2026", "o fim de janeiro");
  exige(data(mais_um_mes(Time.make(2026, 12, 15))) == "15/01/2027", "dezembro");
  exige(data(mais_um_mes(Time.make(2028, 1, 31))) == "29/02/2028", "janeiro de um ano bissexto");
  print("4 testes, todos passaram");
}
```

```saida
4 testes, todos passaram
```

Os testes comparam o texto da data (`dd/MM/yyyy`), não o instante: assim valem em qualquer fuso, e a
mensagem de uma falha seria legível.

## Exercício 3

<!-- exit: 1 -->
```cinza
class Testes {
  i32 total = 0;
  i32 falhas = 0;

  pub {
    fn confere(bool ok, string nome) {
      total += 1;
      if (not ok) {
        falhas += 1;
        print("FALHOU:", nome);
      }
    }

    fn iguais(i64 obtido, i64 esperado, string nome) {
      total += 1;
      if (obtido != esperado) {
        falhas += 1;
        printf("FALHOU: {nome}: obtido {obtido}, esperado {esperado}");
      }
    }

    fn resumo() -> i32 {
      printf("{total} testes, {falhas} falharam");
      return falhas;
    }
  }
}

fn main() {
  Testes ts = new Testes();
  ts.iguais(2 + 3, 5, "soma");
  ts.iguais(2 + 3, 6, "soma errada de propósito");
  if (ts.resumo() > 0) {
    exit(1);
  }
}
```

```saida
FALHOU: soma errada de propósito: obtido 5, esperado 6
2 testes, 1 falharam
```

Mostrar os dois valores economiza a investigação: "obtido 5, esperado 6" já diz se o erro está no
código ou no teste.

## Exercício 4

No `.vscode/tasks.json` do projeto, uma tarefa a mais, no grupo `test` como padrão:

```text
{
  "label": "Cinza: testes",
  "type": "process",
  "command": "cinza",
  "args": ["testes.cinza"],
  "options": { "cwd": "${workspaceFolder}" },
  "problemMatcher": "$cinza",
  "group": { "kind": "test", "isDefault": true }
}
```

**Terminal → Executar Tarefa de Teste** roda os testes (e pode ganhar um atalho em *Atalhos de
Teclado*, procurando "Executar Tarefa de Teste"). O `cwd` na raiz do projeto é o mesmo de
`cinza testes.cinza` no terminal; um erro de compilação nos testes, com o `$cinza`, vai para o
painel Problemas.
