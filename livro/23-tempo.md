# 23. Datas e tempo

**Objetivos.** Ao fim deste capítulo você sabe:

- representar um momento como um instante, e passar dele às partes de uma data e de volta;
- escolher entre o horário local e o UTC;
- escrever e ler datas com `format` e `parse`, e fazer contas de dias;
- medir quanto tempo um trecho do programa leva.

**Pré-requisitos.** Os capítulos 2 (os inteiros), 11 (o opcional) e 20 (o ambiente).

---

Datas parecem simples até a primeira conta: o mês que tem 28 dias, o ano bissexto, o fuso horário,
o horário de verão. O módulo `Time` resolve isso com uma ideia só: um **instante** é um número, e as
datas que as pessoas leem são **visões** desse número.

## 23.1 O instante

Um instante é um `i64`: os segundos desde 1º de janeiro de 1970, à meia-noite, no UTC — o mesmo
número em qualquer computador do mundo, no mesmo momento.

```cinza
import Time;

fn main() {
  i64 t = Time.make_utc(2026, 11, 30, 14, 30, 0);
  print(t, Time.make_utc(1970, 1, 1), Time.make_utc(1969, 12, 31, 23, 59, 59));
  print(Time.format_utc(t, "dd/MM/yyyy HH:mm:ss"), Time.weekday_utc(t), Time.day_of_year_utc(t));
  print(t > Time.make_utc(2026, 1, 1), Time.now() > t);
}
```

```saida
1796049000 0 -1
30/11/2026 14:30:00 1 334
true true
```

Por ser um número, um instante se compara (`<`), se ordena, se soma e serve de chave de um `dict` —
sem nenhuma função especial. `Time.now()` é o instante atual.

> **Por quê?** Em várias linguagens, uma data é um objeto com o fuso dentro, e duas datas
> "iguais" podem não ser iguais. Um `i64` é sempre o mesmo momento: o fuso entra só quando o
> número vira texto para uma pessoa ler, ou quando o texto de uma pessoa vira número.

## 23.2 Local ou UTC

Cada função que lida com as partes de uma data tem duas versões: a comum, no **horário local** do
computador (com o horário de verão, onde houver), e a terminada em `_utc`, no **UTC**.

- **Para o que uma pessoa vê e digita** — a data de hoje, um prazo, um horário de reunião —, o
  horário local: `Time.make(2026, 11, 30)` é a meia-noite do dia 30 **aqui**.
- **Para o que se grava e se troca entre computadores** — um registro de quando algo aconteceu, um
  instante num arquivo —, o próprio instante (o `i64`), ou o UTC.

A mesma data local é um instante diferente em cada fuso: a meia-noite de 30/11 em São Paulo é três
horas depois da meia-noite de 30/11 em Londres. Mas montada e mostrada no horário local, ela é a
mesma em qualquer lugar:

```cinza
import Time;

fn main() {
  i64 t = Time.make(2026, 11, 30, 14, 30, 0);
  print(Time.format(t, "dd/MM/yyyy HH:mm"), Time.hour(t), Time.day(t), Time.weekday(t));
}
```

```saida
30/11/2026 14:30 14 30 1
```

(Os exemplos deste capítulo mostram números de instantes só com o UTC: o número de uma data local
depende do fuso de quem roda o programa.)

## 23.3 Montar e desmontar

`Time.make(ano, mes, dia[, hora, minuto, segundo])` monta; `year`, `month`, `day`, `hour`, `minute`
e `second` desmontam; `weekday` é o dia da semana (1 é segunda, 7 é domingo) e `day_of_year`, o dia
do ano.

```cinza
import Time;

fn main() {
  i64 t = Time.make(2026, 11, 30, 14, 30, 5);
  print(Time.year(t), Time.month(t), Time.day(t), Time.hour(t), Time.minute(t), Time.second(t));
  print(Time.weekday(t), Time.day_of_year(t));
}
```

```saida
2026 11 30 14 30 5
1 334
```

O mês vai de 1 a 12 (não de 0 a 11, como no `Date` do JavaScript), e uma data que não existe é
`ValueError`, com o motivo:

```cinza fevereiro.cinza
import Time;

fn main() {
  print(Time.make(2026, 2, 31));
}
```

```erro
fevereiro.cinza:4:9: ValueError: dia 31 inválido para 2/2026 (o mês tem 28 dias)
```

## 23.4 Texto: `format` e `parse`

Os campos do padrão são `yyyy` (o ano), `MM` (o mês), `dd` (o dia), `HH` (a hora, de 0 a 23), `mm`
(o minuto) e `ss` (o segundo), com dois dígitos (quatro no ano); o resto do padrão é texto.

```cinza
import Time;

fn main() {
  i64 t = Time.make(2026, 3, 7, 9, 5, 0);
  print(Time.format(t, "dd/MM/yyyy"), Time.format(t, "yyyy-MM-dd HH:mm"));
  i64 p = Time.parse("25/12/2026 18:00", "dd/MM/yyyy HH:mm");
  print(Time.format(p, "dd/MM HH:mm"), Time.format(Time.parse("2026", "yyyy"), "dd/MM/yyyy"));
}
```

```saida
07/03/2026 2026-03-07 09:05
25/12 18:00 01/01/2026
```

`parse` exige o texto **exatamente** no padrão — `"5/12/2026"`, com um dígito no dia, não serve —, e
o que o padrão não traz vale o começo (dia 1, mês 1, meia-noite):

```cinza leitura.cinza
import Time;

fn main() {
  print(Time.parse("5/12/2026", "dd/MM/yyyy"));
}
```

```erro
leitura.cinza:4:9: ValueError: '5/12/2026' não corresponde ao padrão 'dd/MM/yyyy'
```

Os campos do `strftime` de C e de Python (`"%d/%m/%Y"`) não existem na Cinza. Um `%` seguido de uma
letra é recusado, e a mensagem diz o padrão da Cinza:

```cinza data.cinza
import Time;

fn main() {
  print(Time.format(Time.make(2026, 12, 3), "%d/%m/%Y"));
}
```

```erro
data.cinza:4:9: ValueError: Time.format: o padrão '%d/%m/%Y' usa os campos do strftime (%d, %m, %Y...); na Cinza os campos são yyyy, MM, dd, HH, mm e ss: 'dd/MM/yyyy'
```

> **Cuidado.** `MM` é o mês e `mm` é o minuto: `Time.format(t, "dd/mm/yyyy")` mostra o **minuto** no
> lugar do mês, sem erro — o padrão é válido (um padrão só com minutos, `"mm:ss"`, faz sentido).

## 23.5 Contas com datas

```cinza
import Time;

fn main() {
  i64 natal = Time.make(2026, 12, 25);
  i64 hoje = Time.make(2026, 11, 30, 23, 0, 0);
  print(Time.days_between(hoje, natal), Time.days_between(natal, hoje));
  print(Time.days_between(Time.make(2026, 11, 30, 23, 0, 0), Time.make(2026, 12, 1, 1, 0, 0)));
  print(Time.format(Time.add_days(natal, 7), "dd/MM/yyyy"), Time.format(Time.add_hours(natal, -30), "dd/MM HH:mm"));
  print(Time.is_leap_year(2028), Time.is_leap_year(2100), Time.days_in_month(2026, 2), Time.days_in_month(2028, 2));
}
```

```saida
25 -25
1
01/01/2027 23/12 18:00
true false 28 29
```

- `days_between(a, b)` conta **dias de calendário**: das 23h de um dia à 1h do seguinte é um dia,
  embora só tenham passado duas horas — é a conta que uma pessoa faz ("é amanhã"). Negativo se `b`
  vem antes de `a`.
- `add_days`, `add_hours`, `add_minutes` e `add_seconds` somam (ou subtraem, com negativo).
- `is_leap_year` e `days_in_month` respondem as perguntas do calendário: 2100 não é bissexto.

Não há `add_months`: "um mês depois de 31 de janeiro" não tem uma resposta só. A função se escreve
com as partes, decidindo o que fazer com o dia que não existe:

```cinza
import Math;
import Time;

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

fn main() {
  for (i64 t in [Time.make(2026, 1, 31), Time.make(2026, 11, 30), Time.make(2026, 12, 15)]) {
    print(Time.format(t, "dd/MM/yyyy"), "->", Time.format(mais_um_mes(t), "dd/MM/yyyy"));
  }
}
```

```saida
31/01/2026 -> 28/02/2026
30/11/2026 -> 30/12/2026
15/12/2026 -> 15/01/2027
```

## 23.6 Medir quanto tempo leva

`Time.clock()` dá milissegundos de um relógio que **só avança** — não volta quando alguém acerta o
relógio do computador, nem pula no horário de verão. O número em si não significa nada; a
diferença entre duas leituras é o tempo que passou:

```cinza
import Time;

fn main() {
  i64 antes = Time.clock();
  i64 soma = 0;
  for (i64 i in range(cast<i64>(0), 3000000)) {
    soma += i;
  }
  i64 ms = Time.clock() - antes;
  print(soma, ms >= 0);
  i64 t0 = Time.clock();
  Time.sleep(50);
  print(Time.clock() - t0 >= 50);
}
```

```saida
4499998500000 true
true
```

(O exemplo não mostra os milissegundos: eles mudam a cada execução e de um computador para outro.)
`Time.sleep(ms)` espera; `Time.now()` serve para saber **quando**, e `Time.clock()`, para saber
**quanto tempo**.

## 23.7 Os nomes de outras linguagens

| Em outras linguagens | Na Cinza |
|----------------------|----------|
| `datetime.now()`, `new Date()`, `DateTime.Now` | `Time.now()` (um `i64`) |
| `time.time()`, `Date.now()`, `System.currentTimeMillis()` | `Time.now()` (segundos) |
| `datetime(2026, 11, 30)`, `new Date(2026, 10, 30)` (mês de 0 a 11!) | `Time.make(2026, 11, 30)` |
| `strftime("%d/%m/%Y")`, `toLocaleDateString` | `Time.format(t, "dd/MM/yyyy")` |
| `strptime`, `Date.parse` | `Time.parse(texto, "dd/MM/yyyy")` |
| `(b - a).days`, `timedelta(days=7)` | `Time.days_between(a, b)`, `Time.add_days(t, 7)` |
| `time.perf_counter()`, `System.nanoTime()` | `Time.clock()` (milissegundos) |
| `time.sleep(0.05)`, `Thread.sleep(50)` | `Time.sleep(50)` |

O compilador aponta os mais comuns:

```cinza hoje.cinza
import Time;

fn main() {
  print(Time.today());
}
```

```erro
hoje.cinza:4:9: SemanticError: 'today' não existe no módulo 'Time': o instante atual é Time.now() (os segundos desde 1970, um i64); as partes, Time.year(t), Time.day(t)...
```

## Programa do capítulo: os prazos das tarefas

A versão 14 do `tarefas` dá um prazo opcional a cada tarefa e mostra a situação de cada uma — feita,
atrasada, vencendo, ou quanto falta —, em ordem de prazo. O prazo fica no JSON como texto
(`"28/11/2026"`), e vira instante na leitura.

**Testar o que depende de hoje.** A situação de uma tarefa depende do dia em que o programa roda.
Para o exemplo dar sempre o mesmo resultado, o programa lê "hoje" da variável de ambiente
`TAREFAS_HOJE`, quando ela existe, e do relógio, quando não. É o jeito de testar o que depende do
tempo: o relógio entra por um lugar só, que o teste pode trocar.

O arquivo de partida:

```text
{
  "versao": 14,
  "tarefas": [
    {"titulo": "pagar a luz", "feita": false, "prioridade": "alta", "prazo": "28/11/2026"},
    {"titulo": "estudar a Cinza", "feita": false, "prioridade": "media"},
    {"titulo": "renovar a CNH", "feita": false, "prioridade": "media", "prazo": "15/01/2027"},
    {"titulo": "comprar pão", "feita": true, "prioridade": "alta", "prazo": "30/11/2026"}
  ]
}
```

<!-- projeto: tarefas_prazos -->
<!-- args: add entregar o relatório ate 02/12/2026 -->
<!-- env: TAREFAS_HOJE=30/11/2026 -->
```cinza tarefas.cinza
// tarefas.cinza — versão 14: os prazos das tarefas
import Env;
import Files;
import Json;
import Lists;
import Strings;
import Time;

const string ARQUIVO = "tarefas.json";
const string DATA = "dd/MM/yyyy";

struct Tarefa {
  string titulo;
  bool feita = false;
  string prioridade = "media";
  i64? prazo;
}

fn carrega() -> list<Tarefa> {
  list<Tarefa> r;
  if (not Files.exists(ARQUIVO)) {
    return r;
  }
  Json.Value doc = Json.parse(Files.read(ARQUIVO));
  for (Json.Value t in doc.field("tarefas").items()) {
    Tarefa x = new Tarefa(titulo: t.field("titulo").as_text(), feita: t.field("feita").as_bool());
    if (Json.Value p = t.get("prioridade")) {
      x.prioridade = p.as_text();
    }
    if (Json.Value p = t.get("prazo")) {
      x.prazo = Time.parse(p.as_text(), DATA);
    }
    r.add(x);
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
    if (i64 p = t.prazo) {
      o.set("prazo", Json.from_text(Time.format(p, DATA)));
    }
    lista.add(o);
  }
  Json.Value doc = Json.new_object();
  doc.set("versao", Json.from_i64(14));
  doc.set("tarefas", lista);
  Files.write(ARQUIVO, doc.to_text_pretty(2) + "\n");
}

// "hoje" vem da variável TAREFAS_HOJE, se existir (para testar uma data fixa); senão, do relógio
fn hoje() -> i64 {
  if (string h = Env.get("TAREFAS_HOJE")) {
    return Time.parse(h, DATA);
  }
  return Time.now();
}

fn situacao(const Tarefa t, i64 agora) -> string {
  if (t.feita) {
    return "feita";
  }
  i64 p = t.prazo else { return "sem prazo"; };
  i64 dias = Time.days_between(agora, p);
  if (dias < 0) {
    return "atrasada há " + (-dias) + " dia(s)";
  }
  if (dias == 0) {
    return "vence hoje";
  }
  return "falta(m) " + dias + " dia(s)";
}

fn main(list<string> args) {
  if (args.size() == 0) {
    print("uso: tarefas lista | add <título> [ate dd/MM/yyyy] | fim <título>");
    exit(2);
  }
  try {
    list<Tarefa> tarefas = carrega();
    string comando = args[0];
    list<string> resto = Lists.slice(args, 1, args.size());
    if (comando == "add") {
      Tarefa nova = new Tarefa(titulo: "");
      i32 fim = resto.size();
      if (resto.size() >= 2 and resto[resto.size() - 2] == "ate") {
        nova.prazo = Time.parse(resto[resto.size() - 1], DATA);
        fim = resto.size() - 2;
      }
      nova.titulo = Strings.join(Lists.slice(resto, 0, fim), " ");
      tarefas.add(nova);
    } else if (comando == "fim") {
      for (i32 i in range(0, tarefas.size())) {
        if (tarefas[i].titulo == Strings.join(resto, " ")) {
          tarefas[i].feita = true;
        }
      }
    } else if (comando != "lista") {
      print("comando desconhecido:", comando);
      exit(2);
    }
    grava(tarefas);

    // em ordem de prazo; as sem prazo no fim
    list<i64> chaves;
    for (Tarefa t in tarefas) {
      chaves.add(t.prazo else 9223372036854775807);
    }
    Lists.sort_by(tarefas, chaves);
    i64 agora = hoje();
    printf("hoje: {Time.format(agora, DATA)}");
    for (Tarefa t in tarefas) {
      string quando = "";
      if (i64 p = t.prazo) {
        quando = " até " + Time.format(p, DATA);
      }
      printf("  {t.titulo}{quando}: {situacao(t, agora)}");
    }
  } except (IOError e) {
    print("não foi possível usar o arquivo:", e.message);
    exit(1);
  } except (Error e) {
    // o JSON mal formado, um campo que falta, ou uma data fora do formato dd/MM/yyyy
    print("erro:", e.message);
    exit(1);
  }
}
```

```console
$ TAREFAS_HOJE=30/11/2026 cinza tarefas.cinza add entregar o relatório ate 02/12/2026
```

```saida
hoje: 30/11/2026
  pagar a luz até 28/11/2026: atrasada há 2 dia(s)
  comprar pão até 30/11/2026: feita
  entregar o relatório até 02/12/2026: falta(m) 2 dia(s)
  renovar a CNH até 15/01/2027: falta(m) 46 dia(s)
  estudar a Cinza: sem prazo
```

(No PowerShell, `$env:TAREFAS_HOJE = "30/11/2026"` antes do comando; sem a variável, "hoje" é a
data do computador.)

Repare em:

- **O prazo é um `i64?`**: um campo opcional do struct, que nasce `null` (capítulo 11). O `if (i64 p
  = t.prazo)` e o `t.prazo else { return "sem prazo"; }` lidam com a falta, cada um no seu lugar.
- **Os dias são de calendário**: `days_between` responde "quantos dias faltam" como uma pessoa
  responderia, sem se importar com a hora.
- **A ordem por prazo** vem do `Lists.sort_by` com uma lista de chaves — os instantes, e o maior
  `i64` para quem não tem prazo, que assim vai para o fim.
- **O título vem de volta dos argumentos**, menos o `ate <data>` do fim: `Lists.slice` separa as
  partes, e `Strings.join` as junta.
- **Uma data fora do formato** (`2/12/2026`) é um `ValueError` do `parse`, que o `except` transforma
  em mensagem e código 1, sem mexer no arquivo.

## Resumo

- Um instante é um `i64` (os segundos desde 1970, UTC): compara, ordena, soma e serve de chave.
- As partes, `make`, `format` e `parse` são locais; as `_utc` são no UTC. Grave instantes; mostre
  datas locais.
- `format(t, "dd/MM/yyyy HH:mm")` e `parse` com o texto exato; `MM` é mês e `mm` é minuto.
- `days_between` conta dias de calendário; `add_days`, `add_hours`...; `is_leap_year`,
  `days_in_month`.
- `Time.clock()` mede duração (a diferença de duas leituras); `Time.sleep(ms)` espera.
- O que depende de "hoje" se testa trocando o relógio por um valor fixo.

## Exercícios

1. Escreva `fn idade(i64 nascimento, i64 hoje) -> i64`, que dá a idade em anos completos, e teste-a
   com um aniversário que ainda não chegou neste ano.
2. Mostre o dia da semana, por extenso ("segunda", "terça"...), do seu próximo aniversário.
3. Leia uma data no formato `dd/MM/yyyy` dos argumentos e mostre-a também nos formatos `yyyy-MM-dd`
   e `MM/dd/yyyy` (o americano). Trate a data inválida com uma mensagem.
4. Escreva `fn dias_uteis(i64 a, i64 b) -> i64`, que conta os dias de segunda a sexta entre duas
   datas (sem contar feriados).
5. Meça quanto tempo leva ordenar uma lista de 100 mil números aleatórios com `Lists.sort`, e mostre
   o resultado em milissegundos.

As soluções estão em [`solucoes/23-tempo.md`](solucoes/23-tempo.md).

## Na spec

- `Time`: [6.2](../spec/06-biblioteca.md)
- `Env`: [6.2](../spec/06-biblioteca.md)
