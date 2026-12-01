# 26. Projeto final: o `tarefas` completo

**Objetivos.** Ao fim deste capítulo você:

- lê um programa inteiro da Cinza, de vários módulos, e sabe por que cada parte está onde está;
- vê juntos os recursos do livro: módulos, structs, enums, classes, interfaces, genéricos,
  opcionais, erros, JSON em arquivo, datas e testes;
- sabe por onde começar para estender o programa.

**Pré-requisitos.** O livro inteiro; em especial os capítulos 11 (opcionais), 12 e 13 (classes e
interfaces), 14 (erros), 16 e 17 (genéricos), 18 (módulos), 22 (JSON), 23 (datas) e 25 (testes).

---

O `tarefas` começou no capítulo 7 como uma lista de textos na memória. Ganhou structs, uma classe,
filtros genéricos, módulos, um arquivo JSON, prazos e testes, um capítulo de cada vez. Este capítulo
junta tudo numa versão final: um programa de linha de comando que você pode usar de verdade. O código
inteiro está em `livro/exemplos/tarefas_final/`, e cada execução mostrada aqui roda na suíte de
testes da Cinza.

## 26.1 O que o programa faz

```console
$ cinza main.cinza lista [todas|pendentes|urgentes|atrasadas]
$ cinza main.cinza add <título> [ate dd/MM/yyyy] [prioridade alta|media|baixa]
$ cinza main.cinza fim <título>
$ cinza main.cinza remove <título>
$ cinza main.cinza busca <trecho>
```

As tarefas ficam no `tarefas.json`, na pasta de onde o programa roda. A lista mostra cada tarefa com
a marca de feita, a prioridade, o prazo e a situação:

<!-- projeto: tarefas_final -->
```console
$ TAREFAS_HOJE=30/11/2026 cinza main.cinza lista
```

```saida
hoje: 30/11/2026
[ ] pagar a luz (alta) até 28/11/2026: atrasada há 2 dia(s)
[x] comprar pão (alta) até 30/11/2026: feita
[ ] consertar a bicicleta (baixa) até 05/12/2026: falta(m) 5 dia(s)
[ ] renovar a CNH (media) até 15/01/2027: falta(m) 46 dia(s)
[ ] estudar a Cinza (media): sem prazo
```

Como no capítulo 23, `TAREFAS_HOJE` fixa o dia de "hoje" para o exemplo dar sempre o mesmo
resultado; sem ela, "hoje" é a data do computador. (No PowerShell, `$env:TAREFAS_HOJE =
"30/11/2026"` antes do comando.)

O código de saída diz como foi: **0** deu certo, **1** o pedido não pôde ser atendido (uma tarefa
que não existe, um arquivo inválido), **2** o comando está errado (o programa mostra o uso).

## 26.2 A organização

```text
tarefas_final/
├── czm.mod              a raiz do projeto
├── main.cinza           a linha de comando: lê os argumentos, chama o resto, mostra
├── testes.cinza         os testes
├── modelo/
│   ├── tarefa.cinza     o que é uma tarefa, e as regras de uma tarefa sozinha
│   └── agenda.cinza     o conjunto das tarefas, e as regras entre elas
├── colecao.cinza        uma coleção genérica com filtros (não sabe o que é uma tarefa)
├── filtros.cinza        os filtros de tarefas
├── armazem.cinza        a agenda no arquivo JSON, e de volta
└── tarefas.json         os dados
```

Cada módulo cuida de um assunto, e os imports só descem: a `main` usa todos; o `armazem` e os
`filtros` usam o modelo; a `agenda` usa a `tarefa` e a `colecao`; a `tarefa` e a `colecao` não usam
nenhum módulo do projeto. Nenhum módulo do modelo sabe que existe um arquivo, um argumento ou um
`print` — por isso os testes conseguem usá-los sem nada disso.

A seguir, os arquivos de baixo para cima.

## 26.3 A tarefa: `modelo/tarefa.cinza`

<!-- projeto: tarefas_final -->
```cinza modelo/tarefa.cinza
// modelo/tarefa.cinza — o que é uma tarefa, e as regras de uma tarefa sozinha
module modelo.tarefa;

import Strings;

pub enum Prioridade { Baixa, Media, Alta }

pub struct Tarefa {
  string titulo;
  Prioridade prioridade = Prioridade.Media;
  bool feita = false;
  i64? prazo;
}

pub error TituloInvalido;
pub error PrioridadeInvalida;

pub const i32 TITULO_MAXIMO = 60;

// a porta de entrada de uma tarefa: o título chega sem os espaços das pontas e dentro do tamanho
pub fn nova(string titulo, Prioridade p, i64? prazo) -> Tarefa {
  string limpo = Strings.trim(titulo);
  if (limpo == "") {
    throw TituloInvalido("o título não pode ser vazio");
  }
  if (limpo.size() > TITULO_MAXIMO) {
    throw TituloInvalido("o título passa de " + TITULO_MAXIMO + " caracteres");
  }
  return new Tarefa(titulo: limpo, prioridade: p, prazo: prazo);
}

// o nome que o usuário digita e que vai para o arquivo, nos dois sentidos
pub fn prioridade_de(string nome) -> Prioridade {
  if (nome == "alta") {
    return Prioridade.Alta;
  }
  if (nome == "media") {
    return Prioridade.Media;
  }
  if (nome == "baixa") {
    return Prioridade.Baixa;
  }
  throw PrioridadeInvalida("'" + nome + "' não é uma prioridade (use alta, media ou baixa)");
}

pub fn nome_da(Prioridade p) -> string {
  if (p == Prioridade.Alta) {
    return "alta";
  }
  if (p == Prioridade.Baixa) {
    return "baixa";
  }
  return "media";
}
```

Repare em:

- **Uma porta de entrada.** Toda tarefa do programa nasce pela `nova`, venha do teclado ou do
  arquivo; assim a regra do título (sem espaços nas pontas, nem vazio, nem longo demais) vale em
  todo lugar, e é escrita uma vez só.
- **O prazo é um `i64?`**: uma tarefa pode não ter prazo, e o tipo diz isso. A `nova` recebe o
  opcional como está (`null` ou um instante).
- **O enum é só nomes** (capítulo 10). O texto que o usuário digita e que vai para o arquivo é
  traduzido nos dois sentidos por `prioridade_de` e `nome_da`; um nome desconhecido é um erro com a
  lista dos válidos.
- **Os erros são do módulo** (`TituloInvalido`, `PrioridadeInvalida`): quem chama pode tratá-los
  pelo nome, como os testes fazem.

## 26.4 A coleção: `colecao.cinza`

<!-- projeto: tarefas_final -->
```cinza colecao.cinza
// colecao.cinza — uma coleção de qualquer coisa, com filtros
module colecao;

import Lists;

pub interface Filtro[T] {
  fn aceita(T x) -> bool;
}

pub class Colecao[T] {
  list<T> itens;

  pub {
    fn poe(T x) {
      itens.add(x);
    }

    fn item(i32 i) -> T {
      return itens[i];
    }

    fn troca(i32 i, T x) {
      itens[i] = x;
    }

    fn tira(i32 i) {
      itens.remove(i);
    }

    fn tamanho() -> i32 {
      return itens.size();
    }

    // o índice do primeiro que o filtro aceita, ou null se nenhum aceita
    fn acha(Filtro[T] f) -> i32? {
      for (i32 i in range(0, itens.size())) {
        if (f.aceita(itens[i])) {
          return i;
        }
      }
      return null;
    }

    fn filtra(Filtro[T] f) -> list<T> {
      list<T> r;
      for (T x in itens) {
        if (f.aceita(x)) {
          r.add(x);
        }
      }
      return r;
    }

    // uma cópia: quem recebe não mexe na coleção por fora
    fn todos() -> list<T> {
      return Lists.copy(itens);
    }
  }
}
```

A `Colecao[T]` do capítulo 17 ganhou o que a agenda precisa: ler, trocar e tirar pela posição, e
`acha`, que devolve a posição do primeiro que o filtro aceita — ou `null`, porque "não achei" é uma
resposta possível, não um `-1` que finge ser posição. A coleção continua sem saber o que guarda: é
genérica, e as regras das tarefas ficam na agenda.

`todos` devolve uma **cópia** da lista: quem recebe pode ordená-la ou mudá-la sem mexer na coleção.

## 26.5 A agenda: `modelo/agenda.cinza`

<!-- projeto: tarefas_final -->
```cinza modelo/agenda.cinza
// modelo/agenda.cinza — as tarefas de uma pessoa, sem dois títulos iguais
module modelo.agenda;

import colecao;
import modelo.tarefa as t;

pub error TarefaRepetida;
pub error TarefaNaoEncontrada;

// aceita a tarefa de um título (privado: só a agenda procura assim)
class DeTitulo : colecao.Filtro[t.Tarefa] {
  string titulo;

  pub {
    DeTitulo(string titulo) {
      self.titulo = titulo;
    }

    fn aceita(t.Tarefa x) -> bool {
      return x.titulo == titulo;
    }
  }
}

pub class Agenda {
  colecao.Colecao[t.Tarefa] tarefas = new colecao.Colecao[t.Tarefa]();

  // a posição da tarefa do título; não achar é um erro de quem pediu
  fn posicao(string titulo) -> i32 {
    return tarefas.acha(new DeTitulo(titulo)) else {
      throw TarefaNaoEncontrada("não há tarefa '" + titulo + "'");
    };
  }

  pub {
    fn adiciona(t.Tarefa x) {
      if (tarefas.acha(new DeTitulo(x.titulo)) != null) {
        throw TarefaRepetida("já existe a tarefa '" + x.titulo + "'");
      }
      tarefas.poe(x);
    }

    fn conclui(string titulo) {
      i32 i = posicao(titulo);
      t.Tarefa x = tarefas.item(i);   // um struct: x é uma cópia
      x.feita = true;
      tarefas.troca(i, x);            // e a cópia volta para o lugar
    }

    fn remove(string titulo) {
      tarefas.tira(posicao(titulo));
    }

    fn filtra(colecao.Filtro[t.Tarefa] f) -> list<t.Tarefa> {
      return tarefas.filtra(f);
    }

    fn todas() -> list<t.Tarefa> {
      return tarefas.todos();
    }
  }
}
```

Repare em:

- **As regras entre as tarefas** ficam aqui: não há dois títulos iguais, e concluir ou remover uma
  tarefa que não existe é um erro com o título na mensagem.
- **`DeTitulo` é privada**: sem `pub`, só este módulo a enxerga. É um detalhe de como a agenda
  procura, não parte do que ela oferece.
- **`posicao` resolve o opcional com um erro**: `tarefas.acha(...) else { throw ...; }`. Quem chama
  `posicao` recebe sempre uma posição válida.
- **Um struct é copiado**: `tarefas.item(i)` devolve uma cópia da tarefa; mudar `x.feita` muda a
  cópia, e `troca` a põe de volta. Com uma classe no lugar do struct, a mudança valeria direto — mas
  a tarefa é só dados, e o struct deixa claro quando ela muda.

## 26.6 Os filtros: `filtros.cinza`

<!-- projeto: tarefas_final -->
```cinza filtros.cinza
// filtros.cinza — os filtros de tarefas
module filtros;

import Strings;
import Time;
import colecao;
import modelo.tarefa;

pub class Todas : colecao.Filtro[tarefa.Tarefa] {
  pub {
    fn aceita(tarefa.Tarefa t) -> bool {
      return true;
    }
  }
}

pub class Pendente : colecao.Filtro[tarefa.Tarefa] {
  pub {
    fn aceita(tarefa.Tarefa t) -> bool {
      return not t.feita;
    }
  }
}

pub class Urgente : colecao.Filtro[tarefa.Tarefa] {
  pub {
    fn aceita(tarefa.Tarefa t) -> bool {
      return not t.feita and t.prioridade == tarefa.Prioridade.Alta;
    }
  }
}

// pendente e com o prazo antes de hoje (o "hoje" vem de fora: o filtro não lê o relógio)
pub class Atrasada : colecao.Filtro[tarefa.Tarefa] {
  i64 hoje;

  pub {
    Atrasada(i64 hoje) {
      self.hoje = hoje;
    }

    fn aceita(tarefa.Tarefa t) -> bool {
      i64 p = t.prazo else { return false; };
      return not t.feita and Time.days_between(hoje, p) < 0;
    }
  }
}

// o trecho em qualquer parte do título, sem diferença entre maiúsculas e minúsculas
pub class Contem : colecao.Filtro[tarefa.Tarefa] {
  string trecho;

  pub {
    Contem(string trecho) {
      self.trecho = Strings.lower(trecho);
    }

    fn aceita(tarefa.Tarefa t) -> bool {
      return Strings.contains(Strings.lower(t.titulo), trecho);
    }
  }
}
```

Cada filtro é uma classe pequena que cumpre a interface `colecao.Filtro[tarefa.Tarefa]`. Os que
precisam de um dado guardam-no no construtor: `Contem` guarda o trecho já em minúsculas (uma vez,
não a cada tarefa), e `Atrasada` guarda o "hoje" — **que vem de fora**. Um filtro que chamasse
`Time.now()` daria um resultado diferente a cada dia, e nenhum teste conseguiria conferi-lo.

## 26.7 O arquivo: `armazem.cinza`

<!-- projeto: tarefas_final -->
```cinza armazem.cinza
// armazem.cinza — a agenda num arquivo JSON, e de volta
module armazem;

import Files;
import Json;
import Time;
import modelo.agenda;
import modelo.tarefa as t;

pub const string DATA = "dd/MM/yyyy";
const i64 VERSAO = 15;

pub error ArquivoInvalido;

// um arquivo que ainda não existe é uma agenda vazia; o que vem do arquivo passa pelas mesmas
// regras do que vem do teclado (t.nova e Agenda.adiciona)
pub fn carrega(string arquivo) -> agenda.Agenda {
  agenda.Agenda a = new agenda.Agenda();
  if (not Files.exists(arquivo)) {
    return a;
  }
  string texto = Files.read(arquivo);   // um IOError sai daqui como está
  try {
    Json.Value doc = Json.parse(texto);
    for (Json.Value o in doc.field("tarefas").items()) {
      i64? prazo;
      if (Json.Value p = o.get("prazo")) {
        prazo = Time.parse(p.as_text(), DATA);
      }
      t.Prioridade prioridade = t.prioridade_de(o.field("prioridade").as_text());
      t.Tarefa x = t.nova(o.field("titulo").as_text(), prioridade, prazo);
      x.feita = o.field("feita").as_bool();
      a.adiciona(x);
    }
  } except (Error e) {
    // o JSON mal formado, um campo que falta, uma data ou tarefa inválida: com o nome do arquivo
    throw ArquivoInvalido(arquivo + ": " + e.message);
  }
  return a;
}

pub fn grava(string arquivo, agenda.Agenda a) {
  Json.Value lista = Json.new_list();
  for (t.Tarefa x in a.todas()) {
    Json.Value o = Json.new_object();
    o.set("titulo", Json.from_text(x.titulo));
    o.set("feita", Json.from_bool(x.feita));
    o.set("prioridade", Json.from_text(t.nome_da(x.prioridade)));
    if (i64 p = x.prazo) {
      o.set("prazo", Json.from_text(Time.format(p, DATA)));
    }
    lista.add(o);
  }
  Json.Value doc = Json.new_object();
  doc.set("versao", Json.from_i64(VERSAO));
  doc.set("tarefas", lista);
  Files.write(arquivo, doc.to_text_pretty(2) + "\n");
}
```

O arquivo de partida do exemplo:

```text
{
  "versao": 15,
  "tarefas": [
    {"titulo": "pagar a luz", "feita": false, "prioridade": "alta", "prazo": "28/11/2026"},
    {"titulo": "estudar a Cinza", "feita": false, "prioridade": "media"},
    {"titulo": "renovar a CNH", "feita": false, "prioridade": "media", "prazo": "15/01/2027"},
    {"titulo": "comprar pão", "feita": true, "prioridade": "alta", "prazo": "30/11/2026"},
    {"titulo": "consertar a bicicleta", "feita": false, "prioridade": "baixa", "prazo": "05/12/2026"}
  ]
}
```

Repare em:

- **O que vem do arquivo passa pelas mesmas regras** do que vem do teclado: `t.nova` confere o
  título, `prioridade_de` a prioridade, e `adiciona` os títulos repetidos. Um arquivo editado à mão
  não cria uma agenda que o programa não criaria.
- **O erro diz qual arquivo.** O `try` em volta da leitura troca qualquer erro do conteúdo (o JSON
  mal formado, um campo que falta, uma data fora do formato) por um `ArquivoInvalido` com o nome do
  arquivo na frente. A leitura em si (`Files.read`) fica fora do `try`: um arquivo que não abre é
  outro problema, e chega à `main` como `IOError`.
- **A data vai como texto** `dd/MM/yyyy`, legível no arquivo e igual em qualquer fuso (capítulo 23).
- **A versão** do formato vai no arquivo: uma versão futura do programa saberia com que formato está
  lidando.

## 26.8 A linha de comando: `main.cinza`

<!-- projeto: tarefas_final -->
```cinza main.cinza
// main.cinza — tarefas, versão 15: o programa completo
import Env;
import Lists;
import Strings;
import Time;
import armazem;
import colecao;
import filtros;
import modelo.agenda;
import modelo.tarefa as t;

const string ARQUIVO = "tarefas.json";

error UsoErrado;

fn uso() {
  print("uso: tarefas lista [todas|pendentes|urgentes|atrasadas]");
  print("     tarefas add <título> [ate dd/MM/yyyy] [prioridade alta|media|baixa]");
  print("     tarefas fim <título> | remove <título> | busca <trecho>");
}

// "hoje" vem da variável TAREFAS_HOJE, se existir (para testar uma data fixa); senão, do relógio
fn hoje() -> i64 {
  if (string h = Env.get("TAREFAS_HOJE")) {
    return Time.parse(h, armazem.DATA);
  }
  return Time.now();
}

// cada lista é um filtro; quem chama não precisa saber qual classe é
fn filtro_de(string nome, i64 agora) -> colecao.Filtro[t.Tarefa] {
  if (nome == "todas") {
    return new filtros.Todas();
  }
  if (nome == "pendentes") {
    return new filtros.Pendente();
  }
  if (nome == "urgentes") {
    return new filtros.Urgente();
  }
  if (nome == "atrasadas") {
    return new filtros.Atrasada(agora);
  }
  throw UsoErrado("não conheço a lista '" + nome + "'");
}

fn situacao(const t.Tarefa x, i64 agora) -> string {
  if (x.feita) {
    return "feita";
  }
  i64 p = x.prazo else { return "sem prazo"; };
  i64 dias = Time.days_between(agora, p);
  if (dias < 0) {
    return "atrasada há " + (-dias) + " dia(s)";
  }
  if (dias == 0) {
    return "vence hoje";
  }
  return "falta(m) " + dias + " dia(s)";
}

// em ordem de prazo; as sem prazo no fim
fn mostra(list<t.Tarefa> tarefas, i64 agora) {
  if (tarefas.size() == 0) {
    print("(nenhuma)");
    return;
  }
  list<i64> chaves;
  for (t.Tarefa x in tarefas) {
    chaves.add(x.prazo else 9223372036854775807);
  }
  Lists.sort_by(tarefas, chaves);
  for (t.Tarefa x in tarefas) {
    string marca = "[ ]";
    if (x.feita) {
      marca = "[x]";
    }
    string quando = "";
    if (i64 p = x.prazo) {
      quando = " até " + Time.format(p, armazem.DATA);
    }
    printf("{marca} {x.titulo} ({t.nome_da(x.prioridade)}){quando}: {situacao(x, agora)}");
  }
}

// add <título> [ate <data>] [prioridade <p>]: as opções vêm no fim, em qualquer ordem
fn adiciona(agenda.Agenda a, list<string> resto) -> string {
  i64? prazo;
  t.Prioridade p = t.Prioridade.Media;
  i32 fim = resto.size();
  while (fim >= 2) {
    string opcao = resto[fim - 2];
    if (opcao == "ate") {
      prazo = Time.parse(resto[fim - 1], armazem.DATA);
    } else if (opcao == "prioridade") {
      p = t.prioridade_de(resto[fim - 1]);
    } else {
      break;
    }
    fim -= 2;
  }
  t.Tarefa x = t.nova(Strings.join(Lists.slice(resto, 0, fim), " "), p, prazo);
  a.adiciona(x);
  return x.titulo;
}

fn main(list<string> args) {
  try {
    if (args.size() == 0) {
      throw UsoErrado("falta o comando");
    }
    string comando = args[0];
    list<string> resto = Lists.slice(args, 1, args.size());
    string texto = Strings.join(resto, " ");
    agenda.Agenda a = armazem.carrega(ARQUIVO);
    i64 agora = hoje();
    if (comando == "lista") {
      string qual = "todas";
      if (resto.size() > 0) {
        qual = resto[0];
      }
      colecao.Filtro[t.Tarefa] f = filtro_de(qual, agora);
      printf("hoje: {Time.format(agora, armazem.DATA)}");
      mostra(a.filtra(f), agora);
    } else if (comando == "busca") {
      mostra(a.filtra(new filtros.Contem(texto)), agora);
    } else if (comando == "add") {
      print("adicionada:", adiciona(a, resto));
      armazem.grava(ARQUIVO, a);
    } else if (comando == "fim") {
      a.conclui(texto);
      print("concluída:", texto);
      armazem.grava(ARQUIVO, a);
    } else if (comando == "remove") {
      a.remove(texto);
      print("removida:", texto);
      armazem.grava(ARQUIVO, a);
    } else {
      throw UsoErrado("não conheço o comando '" + comando + "'");
    }
  } except (UsoErrado e) {
    print(e.message);
    uso();
    exit(2);
  } except (IOError e) {
    print("não foi possível usar o arquivo:", e.message);
    exit(1);
  } except (Error e) {
    // uma tarefa repetida ou que não existe, um título inválido, uma data fora do formato,
    // um arquivo inválido (o ArquivoInvalido do armazem)
    print("erro:", e.message);
    exit(1);
  }
}
```

Repare em:

- **A `main` só coordena**: lê o comando, carrega, chama o modelo, grava e mostra. Nenhuma regra das
  tarefas está aqui.
- **`filtro_de` devolve a interface**: a `main` pede "o filtro de `pendentes`" e recebe um
  `colecao.Filtro[t.Tarefa]`, sem saber qual classe é. Acrescentar uma lista nova é acrescentar uma
  classe e uma linha aqui.
- **Os três tipos de falha**, cada um no seu `except`: o comando errado (`UsoErrado`, um erro só da
  `main`) mostra o uso e sai com 2; o arquivo que não abre (`IOError`) e os erros do modelo e do
  arquivo (`Error`, que pega todos os outros) saem com 1. A ordem importa: o mais específico vem
  primeiro.
- **O relógio entra num lugar só**, a `hoje()`; o resto recebe o instante como parâmetro.
- **Só os comandos que mudam algo gravam**, e só depois que a mudança deu certo: um `fim` de uma
  tarefa que não existe lança antes do `grava`, e o arquivo fica como estava.

## 26.9 Usando

As listas filtradas:

<!-- projeto: tarefas_final -->
```console
$ TAREFAS_HOJE=30/11/2026 cinza main.cinza lista pendentes
```

```saida
hoje: 30/11/2026
[ ] pagar a luz (alta) até 28/11/2026: atrasada há 2 dia(s)
[ ] consertar a bicicleta (baixa) até 05/12/2026: falta(m) 5 dia(s)
[ ] renovar a CNH (media) até 15/01/2027: falta(m) 46 dia(s)
[ ] estudar a Cinza (media): sem prazo
```

<!-- projeto: tarefas_final -->
```console
$ TAREFAS_HOJE=30/11/2026 cinza main.cinza lista atrasadas
```

```saida
hoje: 30/11/2026
[ ] pagar a luz (alta) até 28/11/2026: atrasada há 2 dia(s)
```

A busca, sem diferença entre maiúsculas e minúsculas:

<!-- projeto: tarefas_final -->
```console
$ cinza main.cinza busca CINZA
```

```saida
[ ] estudar a Cinza (media): sem prazo
```

Acrescentar, com as opções no fim, em qualquer ordem:

<!-- projeto: tarefas_final -->
```console
$ cinza main.cinza add entregar o relatório prioridade alta ate 02/12/2026
```

```saida
adicionada: entregar o relatório
```

Concluir e remover:

<!-- projeto: tarefas_final -->
```console
$ cinza main.cinza fim pagar a luz
```

```saida
concluída: pagar a luz
```

<!-- projeto: tarefas_final -->
```console
$ cinza main.cinza remove comprar pão
```

```saida
removida: comprar pão
```

O que não pode ser feito sai com o código 1, e o arquivo fica como estava:

<!-- projeto: tarefas_final -->
<!-- exit: 1 -->
```console
$ cinza main.cinza fim pagar a conta
```

```saida
erro: não há tarefa 'pagar a conta'
```

<!-- projeto: tarefas_final -->
<!-- exit: 1 -->
```console
$ cinza main.cinza add estudar a Cinza
```

```saida
erro: já existe a tarefa 'estudar a Cinza'
```

<!-- projeto: tarefas_final -->
<!-- exit: 1 -->
```console
$ cinza main.cinza add ler um livro prioridade urgente
```

```saida
erro: 'urgente' não é uma prioridade (use alta, media ou baixa)
```

<!-- projeto: tarefas_final -->
<!-- exit: 1 -->
```console
$ cinza main.cinza add ir ao dentista ate 31/02/2027
```

```saida
erro: dia 31 inválido para 2/2027 (o mês tem 28 dias)
```

E o comando errado sai com 2, mostrando o uso:

<!-- projeto: tarefas_final -->
<!-- exit: 2 -->
```console
$ cinza main.cinza lista amanha
```

```saida
não conheço a lista 'amanha'
uso: tarefas lista [todas|pendentes|urgentes|atrasadas]
     tarefas add <título> [ate dd/MM/yyyy] [prioridade alta|media|baixa]
     tarefas fim <título> | remove <título> | busca <trecho>
```

Um `tarefas.json` estragado à mão (aqui, sem o `]` e o `}` do fim) não passa despercebido:

```console
$ cinza main.cinza lista
erro: tarefas.json: Json.parse: esperado ']', mas veio o fim do texto (linha 9, coluna 1)
```

## 26.10 Os testes: `testes.cinza`

Os testes do capítulo 25, agora para o programa inteiro: a tarefa, a agenda, os filtros (com um
"hoje" fixo) e o arquivo, gravado e lido de volta:

<!-- projeto: tarefas_final -->
```cinza testes.cinza
// testes.cinza — os testes do tarefas: rode com cinza testes.cinza; o código de saída diz se passou
import Files;
import Strings;
import Time;
import armazem;
import filtros;
import modelo.agenda;
import modelo.tarefa as t;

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

    fn resumo() -> i32 {
      printf("{total} testes, {falhas} falharam");
      return falhas;
    }
  }
}

fn tarefa(string titulo) -> t.Tarefa {
  return t.nova(titulo, t.Prioridade.Media, null);
}

fn testa_tarefa(Testes ts) {
  ts.confere(tarefa("  comprar pão ").titulo == "comprar pão", "nova tira os espaços das pontas");
  bool vazio = false;
  try {
    tarefa("   ");
  } except (t.TituloInvalido e) {
    vazio = true;
  }
  ts.confere(vazio, "um título só de espaços é vazio");
  bool longo = false;
  try {
    tarefa(Strings.repeat("a", t.TITULO_MAXIMO + 1));
  } except (t.TituloInvalido e) {
    longo = true;
  }
  ts.confere(longo, "um título longo demais é recusado");
  for (string nome in ["alta", "media", "baixa"]) {
    ts.confere(t.nome_da(t.prioridade_de(nome)) == nome, "a prioridade '" + nome + "' vai e volta");
  }
}

fn testa_agenda(Testes ts) {
  agenda.Agenda a = new agenda.Agenda();
  a.adiciona(tarefa("pagar a luz"));
  bool repetida = false;
  try {
    a.adiciona(tarefa("pagar a luz"));
  } except (agenda.TarefaRepetida e) {
    repetida = true;
  }
  ts.confere(repetida, "o mesmo título duas vezes é recusado");
  a.conclui("pagar a luz");
  ts.confere(a.todas()[0].feita, "conclui marca a tarefa");
  bool sumida = false;
  try {
    a.conclui("pagar a conta");
  } except (agenda.TarefaNaoEncontrada e) {
    sumida = true;
  }
  ts.confere(sumida, "concluir o que não existe é um erro");
  a.remove("pagar a luz");
  ts.confere(a.todas().size() == 0, "remove tira a tarefa");
}

fn testa_filtros(Testes ts) {
  i64 hoje = Time.make(2026, 11, 30);
  agenda.Agenda a = new agenda.Agenda();
  a.adiciona(t.nova("ontem", t.Prioridade.Alta, Time.make(2026, 11, 29)));
  a.adiciona(t.nova("hoje", t.Prioridade.Baixa, hoje));
  a.adiciona(t.nova("sem prazo", t.Prioridade.Alta, null));
  ts.confere(a.filtra(new filtros.Atrasada(hoje)).size() == 1, "só a de ontem está atrasada");
  ts.confere(a.filtra(new filtros.Urgente()).size() == 2, "as duas de prioridade alta são urgentes");
  a.conclui("ontem");
  ts.confere(a.filtra(new filtros.Atrasada(hoje)).size() == 0, "a feita não está atrasada");
  ts.confere(a.filtra(new filtros.Contem("PRAZO")).size() == 1, "a busca ignora as maiúsculas");
}

fn testa_armazem(Testes ts) {
  string arquivo = "teste_armazem.json";
  agenda.Agenda a = new agenda.Agenda();
  a.adiciona(t.nova("com prazo", t.Prioridade.Alta, Time.make(2026, 12, 25)));
  a.adiciona(tarefa("sem prazo"));
  a.conclui("sem prazo");
  armazem.grava(arquivo, a);
  list<t.Tarefa> lidas = armazem.carrega(arquivo).todas();
  Files.delete(arquivo);
  ts.confere(lidas.size() == 2, "o arquivo guarda as duas tarefas");
  ts.confere(lidas[0].prioridade == t.Prioridade.Alta, "a prioridade volta do arquivo");
  if (i64 p = lidas[0].prazo) {
    ts.confere(Time.format(p, armazem.DATA) == "25/12/2026", "o prazo volta do arquivo");
  } else {
    ts.confere(false, "o prazo volta do arquivo");
  }
  ts.confere(lidas[1].prazo == null and lidas[1].feita, "a sem prazo volta sem prazo e feita");
}

fn main() {
  Testes ts = new Testes();
  testa_tarefa(ts);
  testa_agenda(ts);
  testa_filtros(ts);
  testa_armazem(ts);
  if (ts.resumo() > 0) {
    exit(1);
  }
}
```

```console
$ cinza testes.cinza
```

```saida
18 testes, 0 falharam
```

Repare que os testes não passam pela `main`: usam os módulos direto, como ela usa. E o teste do
arquivo grava num arquivo próprio (`teste_armazem.json`) e o apaga no fim — nunca no `tarefas.json`
de verdade.

## 26.11 Compilar e usar no dia a dia

Com o programa pronto, o `cinzac` o transforma num executável que não precisa da Cinza instalada
(capítulo 24):

```console
$ cinzac main.cinza -o tarefas.exe
$ ./tarefas.exe lista urgentes
hoje: 01/12/2026
[ ] pagar a luz (alta) até 28/11/2026: atrasada há 3 dia(s)
```

Ponha o `tarefas.exe` numa pasta do `PATH`, e o `tarefas.json` fica na pasta de onde você o chama:
uma lista por pasta. (Uma lista única para tudo seria uma melhoria: o caminho do arquivo viria de
uma variável de ambiente, como o `TAREFAS_HOJE`.)

## 26.12 Como estendê-lo

O desenho diz onde cada mudança entra:

- **Uma lista nova** (as que vencem hoje, as de prioridade baixa): uma classe em `filtros.cinza` e
  uma linha em `filtro_de`.
- **Um comando novo** (`adia`, `renomeia`): um método na `Agenda`, com a regra, e um `else if` na
  `main`, que só o chama e grava.
- **Um campo novo na tarefa** (uma nota, a data de conclusão): o struct, a `nova` se o campo tiver
  regra, e o `armazem` nos dois sentidos — com um campo opcional no arquivo, como o `prazo`, os
  arquivos antigos continuam valendo.
- **Outro formato de saída** (CSV, uma página HTML): um programa novo no projeto, que importa o
  `armazem` e o modelo; a `main` nem muda.
- **Uma regra nova**: primeiro o teste, que falha; depois a regra, no módulo do assunto.

E depois de cada mudança: `cinza fmt`, `cinza testes.cinza`, e a lista de verdade.

## Resumo

- O `tarefas` final tem seis módulos, cada um com um assunto, e os imports só descem: o modelo não
  sabe de arquivo, argumento nem `print`.
- Uma tarefa nasce por uma porta só (`nova`), e o que vem do arquivo passa pelas mesmas regras do
  que vem do teclado.
- O genérico (`Colecao[T]`, `Filtro[T]`) não sabe o que guarda; as regras ficam na `agenda`.
- O opcional diz o que pode faltar (`prazo`, `acha`), e o `else` decide o que fazer quando falta.
- Os erros têm nome e mensagem completa; a `main` os separa pelo código de saída.
- O relógio entra num lugar só, e por isso o programa é testável.

## Exercícios

1. Acrescente a lista `hoje`: as tarefas pendentes que vencem hoje. (Pode escrever o filtro na
   própria `main`.)
2. Escreva no projeto um segundo programa, `exporta.cinza`, que mostra as tarefas em CSV
   (`titulo;prioridade;prazo;feita`), para abrir numa planilha.
3. Mude o `TITULO_MAXIMO` para 40 e rode os testes. Algum teste quebra? Por quê?
4. Por que o filtro `Atrasada` recebe o "hoje" no construtor, em vez de chamar `Time.now()`? O que
   aconteceria com os testes?
5. Edite o `tarefas.json` à mão, repetindo uma tarefa. O que o programa diz? O que aconteceria se o
   `carrega` pusesse as tarefas direto na coleção, sem passar pelo `adiciona`?

As soluções estão em [`solucoes/26-projeto-final.md`](solucoes/26-projeto-final.md).

## Na spec

- Os módulos e os imports: [4.11](../spec/04-declaracoes.md)
- As classes, as interfaces e os genéricos: [4.6](../spec/04-declaracoes.md),
  [4.9](../spec/04-declaracoes.md) e [o capítulo 8](../spec/08-genericos.md)
- Os opcionais e o `else`: [3.10](../spec/03-tipos.md)
- Os erros: [4.10](../spec/04-declaracoes.md) e [5.6](../spec/05-execucao.md)
- A biblioteca (`Json`, `Time`, `Files`, `Env`): [o capítulo 6](../spec/06-biblioteca.md)
