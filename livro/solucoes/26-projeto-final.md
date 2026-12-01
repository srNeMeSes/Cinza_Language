# Soluções do capítulo 26

[Voltar ao capítulo](../26-projeto-final.md)

## Exercício 1

Três mudanças na `main`: o filtro, o nome dele em `filtro_de` e o uso.

```cinza
// pendente e com o prazo hoje
class VenceHoje : colecao.Filtro[t.Tarefa] {
  i64 hoje;

  pub {
    VenceHoje(i64 hoje) {
      self.hoje = hoje;
    }

    fn aceita(t.Tarefa x) -> bool {
      i64 p = x.prazo else { return false; };
      return not x.feita and Time.days_between(hoje, p) == 0;
    }
  }
}
```

```cinza
  if (nome == "hoje") {
    return new VenceHoje(agora);
  }
```

O arquivo inteiro, rodado com o "hoje" no dia do conserto da bicicleta
(`TAREFAS_HOJE=05/12/2026 cinza main.cinza lista hoje`):

<!-- projeto: tarefas_final -->
<!-- variante -->
<!-- args: lista hoje -->
<!-- env: TAREFAS_HOJE=05/12/2026 -->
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
  print("uso: tarefas lista [todas|pendentes|urgentes|atrasadas|hoje]");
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

// pendente e com o prazo hoje
class VenceHoje : colecao.Filtro[t.Tarefa] {
  i64 hoje;

  pub {
    VenceHoje(i64 hoje) {
      self.hoje = hoje;
    }

    fn aceita(t.Tarefa x) -> bool {
      i64 p = x.prazo else { return false; };
      return not x.feita and Time.days_between(hoje, p) == 0;
    }
  }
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
  if (nome == "hoje") {
    return new VenceHoje(agora);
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

```saida
hoje: 05/12/2026
[ ] consertar a bicicleta (baixa) até 05/12/2026: vence hoje
```

O filtro também poderia ir para `filtros.cinza`, ao lado do `Atrasada` (com `pub`); na `main`, ele
é privado do programa.

## Exercício 2

<!-- projeto: tarefas_final -->
<!-- variante -->
```cinza exporta.cinza
// exporta.cinza — as tarefas em CSV, para abrir numa planilha
import Time;
import armazem;
import modelo.tarefa as t;

fn main() {
  print("titulo;prioridade;prazo;feita");
  for (t.Tarefa x in armazem.carrega("tarefas.json").todas()) {
    string prazo = "";
    if (i64 p = x.prazo) {
      prazo = Time.format(p, armazem.DATA);
    }
    string feita = "nao";
    if (x.feita) {
      feita = "sim";
    }
    printf("{x.titulo};{t.nome_da(x.prioridade)};{prazo};{feita}");
  }
}
```

```console
$ cinza exporta.cinza
```

```saida
titulo;prioridade;prazo;feita
pagar a luz;alta;28/11/2026;nao
estudar a Cinza;media;;nao
renovar a CNH;media;15/01/2027;nao
comprar pão;alta;30/11/2026;sim
consertar a bicicleta;baixa;05/12/2026;nao
```

(Para gravar num arquivo: `cinza exporta.cinza > tarefas.csv`.) A `main` não mudou: o programa novo
usa o `armazem` e o modelo como ela usa. Um título com `;` quebraria a coluna; um CSV completo
poria o título entre aspas (e dobraria as aspas de dentro).

## Exercício 3

<!-- projeto: tarefas_final -->
<!-- variante -->
<!-- roda: testes.cinza -->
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

pub const i32 TITULO_MAXIMO = 40;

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

```saida
18 testes, 0 falharam
```

Nenhum teste quebra, porque o teste do título longo usa a constante (`TITULO_MAXIMO + 1`), não o
número 61: ele confere a regra, qualquer que seja o limite. Mas a mudança tem um efeito que os
testes não veem: um `tarefas.json` com um título de 50 caracteres, que era válido, passa a ser
recusado na leitura (`erro: tarefas.json: o título passa de 40 caracteres`), porque o arquivo passa
pelas mesmas regras. Apertar uma regra pede pensar nos dados que já existem.

## Exercício 4

Porque assim o filtro dá sempre a mesma resposta para as mesmas tarefas: quem decide o dia é quem
chama. Os testes usam um "hoje" fixo (`Time.make(2026, 11, 30)`) e conferem que a tarefa de ontem
está atrasada; se o filtro chamasse `Time.now()`, o mesmo teste passaria hoje e falharia amanhã — e
o `TAREFAS_HOJE`, que fixa o dia na `main`, não chegaria até ele. O relógio entra num lugar só (a
`hoje()` da `main`), e o resto do programa recebe o instante como um valor qualquer.

## Exercício 5

Com a tarefa "pagar a luz" duas vezes no arquivo:

```console
$ cinza main.cinza lista
erro: tarefas.json: já existe a tarefa 'pagar a luz'
$ echo $?
1
```

O programa recusa o arquivo, com o nome dele, e não muda nada. Se o `carrega` pusesse as tarefas
direto na coleção, a agenda teria dois "pagar a luz" — o que o `adiciona` promete que nunca
acontece. O `fim pagar a luz` concluiria só a primeira (a `posicao` acha a primeira), a lista
mostraria uma feita e outra pendente com o mesmo título, e o `remove` precisaria ser rodado duas
vezes. Uma regra que vale só para o que vem do teclado não é uma regra da agenda.
