# 19. Pacotes

**Objetivos.** Ao fim deste capítulo você sabe:

- usar o código de outro projeto, do seu disco ou de um repositório git, declarado no `czm.mod`;
- adicionar, atualizar e remover pacotes com `cinza add`, `cinza get` e `cinza remove`;
- explicar o que o `czm.lock` e o cache garantem, e como as versões são escolhidas;
- publicar um pacote seu.

**Pré-requisitos.** O capítulo 18 (módulos e projetos). Para os pacotes git, o `git` instalado.

---

O capítulo 18 dividiu um programa em módulos dentro de um projeto. Um **pacote** é o passo
seguinte: um projeto inteiro — uma pasta com `czm.mod` — usado por outro projeto. Pode estar no seu
disco (uma **dependência local**) ou num repositório git (um **pacote git**, com versões). Nos dois
casos, o projeto declara o que usa numa linha `requer` do `czm.mod`, e o código importa pelo nome do
pacote.

## 19.1 Uma dependência local

O jeito mais simples de dividir código entre projetos é uma pasta ao lado. Na pasta `oficina`, o
pacote `saudacao` e o projeto `app`, que o usa:

```text
oficina/
  saudacao/
    czm.mod            projeto saudacao
    saudacao.cinza
    formatos.cinza
  app/
    czm.mod            projeto app ... requer ../saudacao
    main.cinza
```

O `czm.mod` do `app` ganha uma linha:

```text
// czm.mod: esta pasta é a raiz de um projeto Cinza (os imports partem dela)
projeto app
cinza 0.9
requer ../saudacao
```

O pacote é um projeto comum, com o nome no `czm.mod` dele (`projeto saudacao`) e os seus módulos:

<!-- projeto: oficina -->
```cinza saudacao/saudacao.cinza
// saudacao.cinza — o módulo principal do pacote (import saudacao;)
module saudacao;

import formatos;

pub fn ola(string nome) -> string {
  return formatos.enfeita("Olá, " + nome + "!");
}
```

<!-- projeto: oficina -->
```cinza saudacao/formatos.cinza
// formatos.cinza — outro módulo do pacote (import saudacao.formatos;)
module formatos;

pub fn enfeita(string s) -> string {
  return "* " + s + " *";
}
```

<!-- projeto: oficina -->
```cinza app/main.cinza
import saudacao;
import saudacao.formatos;

fn main() {
  print(saudacao.ola("Ana"));
  print(formatos.enfeita("direto do módulo formatos"));
}
```

```console
$ cd oficina/app
$ cinza main.cinza
```

```saida
* Olá, Ana! *
* direto do módulo formatos *
```

As regras do import ganham um caso:

- **O primeiro trecho do import é o nome do pacote**, e o resto, o caminho dentro dele:
  `import saudacao.formatos;` é o `formatos.cinza` da raiz do pacote.
- **`import saudacao;` sozinho** é o módulo com o nome do pacote, `saudacao.cinza`, na raiz dele.
- **Dentro do pacote, os imports partem da raiz dele**: `saudacao.cinza` escreve `import formatos;`,
  e o `module` de cada arquivo é o caminho a partir dessa raiz (`module formatos;`, não
  `module saudacao.formatos;`):

<!-- projeto: oficina -->
<!-- variante -->
<!-- roda: app/main.cinza -->
```cinza saudacao/formatos.cinza
// formatos.cinza — outro módulo do pacote (import saudacao.formatos;)
module saudacao.formatos;

pub fn enfeita(string s) -> string {
  return "* " + s + " *";
}
```

```erro
saudacao/formatos.cinza:2:1: ImportError: o arquivo 'saudacao/formatos.cinza' declara 'module saudacao.formatos;', mas o nome dele é 'formatos' (o caminho a partir da raiz do projeto dele): troque para 'module formatos;'
```

- **Um pacote enxerga os pacotes do `czm.mod` dele**, nunca os do projeto que o usa: ele é
  compilado igual em qualquer projeto. O pacote não importa nada do `app`.

O caminho do `requer` é relativo à pasta do `czm.mod` (`../saudacao`, `./libs/util`) ou absoluto.
Quando a pasta não existe, ou não tem `czm.mod`, o erro aponta a linha do `czm.mod`:

```console
$ cinza main.cinza
czm.mod:4:1: ImportError: a dependência '../saudacoes' não é um projeto: não há 'saudacoes/czm.mod'
```

**O nome.** O pacote se chama como o `projeto` do `czm.mod` dele. Para usar outro nome — dois
pacotes com o mesmo nome, ou um nome que já é uma pasta ou um arquivo do seu projeto —, `as` no fim
da linha: `requer ../outra as outra`. Os nomes dos módulos da biblioteca (`Math`, `Strings`...) são
reservados, e um pacote com um deles também precisa de `as`.

## 19.2 Pacotes git

Um pacote publicado vive num repositório git, e cada versão é uma **tag** `vX.Y.Z`. O compilador
nunca acessa a rede: quem baixa são os comandos, pelo `git` instalado na sua máquina.

```console
$ cinza add github.com/ana/saudacao
baixando github.com/ana/saudacao v1.1.0
1 pacote(s) no czm.lock
requer github.com/ana/saudacao v1.1.0
```

O `cinza add` sem versão escolhe a maior tag do repositório, escreve a linha `requer` no `czm.mod` e
baixa o pacote:

```text
// czm.mod: esta pasta é a raiz de um projeto Cinza (os imports partem dela)
projeto app
cinza 0.9
requer github.com/ana/saudacao v1.1.0
```

`github.com/ana/saudacao` vira `https://github.com/ana/saudacao`; um endereço com o esquema
(`https://...`, `git@...`) fica como está. Daí em diante o import é igual ao de um pacote local:
`import saudacao;`.

Os comandos:

| Comando | O que faz |
|---|---|
| `cinza add <repositório>` | a linha `requer` com a maior tag, e baixa |
| `cinza add <repositório> v1.0.0` | uma versão escolhida (ou troca a que estava) |
| `cinza add <repositório> v1.0.0 as nome` | com outro nome |
| `cinza add ./caminho` | uma dependência local |
| `cinza remove <nome ou origem>` | tira a linha do `czm.mod` |
| `cinza get` | baixa o que falta e grava o `czm.lock` |

O `cinza get` é o comando de quem acabou de clonar um projeto: ele lê o `czm.mod`, baixa as versões
e confere tudo. Sem ele, a compilação diz o que falta:

```console
$ cinza main.cinza
czm.mod:4:1: ImportError: a dependência 'github.com/ana/saudacao' v1.1.0 não está no czm.lock: rode 'cinza get'
```

## 19.3 O `czm.lock` e o cache

O `cinza get` grava, ao lado do `czm.mod`, o `czm.lock` — uma linha por pacote git:

```text
// czm.lock: gerado pelo cinza get (não edite): a versão, o commit e o hash de cada pacote
pacote github.com/ana/saudacao v1.1.0 c0c7b6859800209f0177bd522b9148bce693f7e9 sha256-35bfaec29f37a99a379cfa914fb41c13b09fd70353646cd1b04fe2c861072fb2
```

- **A versão e o commit** em que a tag estava quando o pacote foi baixado.
- **O hash** (SHA-256) do conteúdo baixado.

E o conteúdo vai para o **cache** do usuário, `~/.cinza/pacotes` (ou a pasta da variável
`CINZA_PACOTES`): cada versão é baixada uma vez, e todos os seus projetos a dividem.

A cada compilação, o compilador confere o pacote do cache contra o hash do lock. Se o conteúdo
mudou — alguém mexeu no cache —, ele recusa:

```console
$ cinza main.cinza
czm.mod:4:1: ImportError: o conteúdo de 'github.com/ana/saudacao' v1.1.0 no cache (/home/voce/.cinza/pacotes/saudacao-f7da5f1cb2f7@v1.1.0) não confere com o hash do czm.lock: o cache foi alterado, ou a tag foi movida no repositório; apague a pasta e rode 'cinza get'
```

E se o dono do pacote **mover a tag** — apontar `v1.1.0` para outro commit, com outro código —, o
`cinza get` percebe, porque o conteúdo novo não confere com o lock:

```console
$ cinza get
baixando github.com/ana/saudacao v1.1.0
cinza get: o conteúdo de 'github.com/ana/saudacao' v1.1.0 mudou no repositório (a tag foi movida): o czm.lock tem o commit c0c7b6859800209f0177bd522b9148bce693f7e9, e a tag aponta agora para 7c5bf300fbf09a1268c0eef55a1fc8f50908eb78. Se a mudança é esperada, tire a linha dele do czm.lock e rode 'cinza get'
```

**O `czm.lock` vai para o controle de versão**, junto do `czm.mod`: quem clona o projeto e roda
`cinza get` recebe exatamente o mesmo código que você testou — não "a v1.1.0 de hoje", que pode não
ser a de ontem.

> **Por quê?** Uma tag é só um nome que aponta para um commit, e pode ser movida. Sem o lock, o
> mesmo `czm.mod` daria programas diferentes em dias diferentes, sem ninguém saber. Com o commit e
> o hash gravados, um pacote que mudou por baixo — por engano, ou de propósito, por alguém que
> tomou o repositório — é recusado em vez de compilado.

## 19.4 As versões

Uma versão `vX.Y.Z` segue a convenção do **versionamento semântico**:

- **Z** (patch) muda com correções;
- **Y** (minor) muda com coisas novas, sem quebrar o que existia;
- **X** (major) muda quando algo deixa de ser compatível — uma função que some, ou muda a
  assinatura.

Quando dois `czm.mod` do seu projeto pedem o mesmo pacote — o seu e o de um pacote que você usa —,
entra **uma versão só**: a **maior pedida**, desde que as duas sejam da mesma major. Se o seu
projeto pede `saudacao v1.0.0` e o pacote `formata` pede `saudacao v1.1.0`, entra a `v1.1.0` — ela
tem tudo o que a `v1.0.0` tinha, e o que o `formata` precisa a mais.

```console
$ cinza get
baixando github.com/ana/saudacao v1.0.0
baixando github.com/bia/formata v1.0.0
baixando github.com/ana/saudacao v1.1.0
2 pacote(s) no czm.lock
```

(A `v1.0.0` é baixada também: o `get` lê o `czm.mod` de cada versão pedida, para achar os pedidos
dela.)

```text
// czm.lock: gerado pelo cinza get (não edite): a versão, o commit e o hash de cada pacote
pacote github.com/ana/saudacao v1.1.0 c0c7b6859800209f0177bd522b9148bce693f7e9 sha256-35bfaec29f37a99a379cfa914fb41c13b09fd70353646cd1b04fe2c861072fb2
pacote github.com/bia/formata v1.0.0 6c7c009196931c7b9f317ac92562ede8e5d8eaa5 sha256-ea1d99486b9e62214cde377cc626f28ae458e3394b13c97d814ea570c177a3d8
```

Majors diferentes não se misturam — a `v2` pode ter quebrado o que o outro usa —, e o `get` mostra
quem pediu cada uma:

```console
$ cinza get
baixando github.com/ana/saudacao v2.0.0
baixando github.com/bia/formata v1.0.0
cinza get: conflito de versões de 'github.com/ana/saudacao': o projeto pede v2.0.0, e o projeto → github.com/bia/formata v1.0.0 pede v1.1.0 (majors diferentes não são compatíveis; escolha uma no czm.mod)
```

> **Cuidado.** `cinza add <repositório>` sem versão escolhe a **maior tag**, que pode ser de uma
> major nova. Num projeto que já funciona, atualize com a versão escrita: `cinza add <repositório>
> v1.2.0`.

> **Por quê?** "A maior pedida" é a menor versão que satisfaz todos os pedidos: não sobe sozinha
> para a última versão publicada (o que o npm e o pip fazem com `^1.0` e `>=1.0`), então nada muda
> no seu programa até alguém mudar um `czm.mod`. É a mesma regra dos módulos do Go.

## 19.5 Publicar um pacote seu

Um pacote é só um projeto num repositório git:

1. O `czm.mod` na raiz, com o nome: `projeto saudacao` (e a versão mínima da linguagem).
2. O módulo principal com o nome do pacote, `saudacao.cinza`, para `import saudacao;` funcionar; os
   outros módulos onde fizer sentido.
3. O que os outros usam com `pub`; o resto fica do pacote.
4. Uma tag para cada versão, e o push das tags:

```console
$ git tag v1.0.0
$ git push origin v1.0.0
```

As regras do versionamento semântico são uma promessa a quem usa o pacote: uma correção sobe o Z,
uma função nova sobe o Y, e qualquer mudança que quebra código de quem usa sobe o X. **Uma tag
publicada não se move**: quem já a tem no lock vai recusar o conteúdo novo (seção 19.3). Errou? Uma
versão nova.

Um pacote git não pode ter dependências locais (`requer ../algo`): quem o baixa não tem a sua pasta.

## 19.6 Os nomes de outras linguagens

| Em outras linguagens | Na Cinza |
|----------------------|----------|
| `package.json` (npm), `Cargo.toml`, `go.mod`, `requirements.txt` | `czm.mod` |
| `package-lock.json`, `Cargo.lock`, `go.sum` | `czm.lock` |
| `npm install x`, `cargo add x`, `go get x` | `cinza add x` |
| `npm install`, `go mod download` | `cinza get` |
| `node_modules` (dentro do projeto) | o cache do usuário, `~/.cinza/pacotes` |
| `^1.2.0`, `>=1.2` (sobe sozinho) | `v1.2.0`: a maior pedida, nunca sobe sozinho |
| um registro central (npmjs, crates.io, PyPI) | não há: o repositório git é o pacote |

## Programa do capítulo: a coleção vira um pacote

No capítulo 18, `colecao.cinza` — a `Colecao[T]` com o `Filtro[T]` — já não sabia nada de tarefas
(exercício 3 do capítulo). A versão 11 do `tarefas` a tira do projeto: ela vira o pacote `colecao`,
numa pasta ao lado, que qualquer outro programa pode usar.

```text
tarefas_pacote/
  colecao/
    czm.mod            projeto colecao
    colecao.cinza
  tarefas/
    czm.mod            projeto tarefas ... requer ../colecao
    main.cinza
    filtros.cinza
    modelo/tarefa.cinza
```

O pacote é o mesmo arquivo do capítulo 18, agora na raiz do pacote:

<!-- projeto: tarefas_pacote -->
```cinza colecao/colecao.cinza
// colecao.cinza — o pacote colecao: uma coleção de qualquer coisa, com filtros
module colecao;

pub interface Filtro[T] {
  fn aceita(T x) -> bool;
}

pub class Colecao[T] {
  list<T> itens;

  pub {
    fn poe(T x) {
      itens.add(x);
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

    fn tamanho() -> i32 {
      return itens.size();
    }
  }
}
```

O `czm.mod` do `tarefas` ganha o `requer`:

```text
// czm.mod: esta pasta é a raiz de um projeto Cinza (os imports partem dela)
projeto tarefas
cinza 0.9
requer ../colecao
```

E o resto do `tarefas` **não muda uma linha**: `import colecao;` em `filtros.cinza` e na `main` era
o módulo `colecao.cinza` do projeto; agora é o módulo principal do pacote `colecao`.

<!-- projeto: tarefas_pacote -->
```cinza tarefas/main.cinza
// main.cinza — tarefas, versão 11: a coleção vira um pacote
import colecao;
import filtros;
import modelo.tarefa as t;

fn main() {
  colecao.Colecao[t.Tarefa] tarefas = new colecao.Colecao[t.Tarefa]();
  tarefas.poe(t.nova("comprar pão", t.Prioridade.Alta));
  tarefas.poe(t.nova("estudar a Cinza", t.Prioridade.Media));
  try {
    tarefas.poe(t.nova("", t.Prioridade.Baixa));
  } except (t.TituloInvalido e) {
    print("recusada:", e.message);
  }
  for (t.Tarefa x in tarefas.filtra(new filtros.Urgente())) {
    print("urgente:", x.titulo);
  }
  print(tarefas.filtra(new filtros.Pendente()).size(), "de", tarefas.tamanho(), "pendentes");
}
```

```saida
recusada: o título não pode ser vazio
urgente: comprar pão
2 de 2 pendentes
```

Repare em:

- **O código não depende de onde o módulo vem**: um módulo do projeto e o módulo principal de um
  pacote se importam do mesmo jeito. Só o `czm.mod` diz qual é.
- **O pacote não pode ter o nome de um arquivo do projeto**: com o `colecao.cinza` ainda na raiz do
  `tarefas`, o import não saberia qual dos dois usar, e o compilador recusa o `czm.mod`.
- **O próximo passo seria publicá-lo**: um repositório `colecao`, a tag `v1.0.0`, e no `tarefas` um
  `cinza add` no lugar do `requer ../colecao`. O resto, de novo, não muda.

## Resumo

- Um pacote é um projeto (uma pasta com `czm.mod`) usado por outro: `requer ../caminho` (local) ou
  `requer repositório vX.Y.Z` (git), no `czm.mod`; `as nome` para outro nome.
- `import pacote;` é o `pacote.cinza` da raiz do pacote; `import pacote.mod;`, outro módulo dele.
  Dentro do pacote, os imports partem da raiz dele.
- `cinza add`, `cinza remove` e `cinza get` editam o `czm.mod` e baixam pelo `git`; o compilador
  nunca acessa a rede.
- O `czm.lock` guarda a versão, o commit e o hash de cada pacote git, e vai para o controle de
  versão; o cache do usuário guarda o conteúdo, conferido a cada compilação.
- Entra a maior versão pedida da mesma major; majors diferentes são erro.
- Publicar é criar tags `vX.Y.Z` que nunca se movem.

## Exercícios

1. No projeto `oficina`, acrescente ao pacote `saudacao` uma função `pub fn tchau(string nome) ->
   string` e use-a no `app`. Precisa mudar o `czm.mod`?
2. Dois pacotes locais se chamam `util` no `czm.mod` deles. Escreva o `czm.mod` de um projeto que use
   os dois, e um `main.cinza` que chame uma função de cada.
3. Seu projeto pede `json v1.2.0`, e um pacote que você usa pede `json v1.4.0`. Qual versão entra? E
   se o pacote pedisse `json v2.0.0`?
4. Um colega clona o seu projeto e roda `cinza main.cinza` direto. O que acontece, e o que ele
   precisa fazer? E se você não tivesse posto o `czm.lock` no repositório?
5. Você publicou `v1.3.0` do seu pacote e percebeu um erro numa função. Como você publica a
   correção, e por que não deve mover a tag `v1.3.0`?

As soluções estão em [`solucoes/19-pacotes.md`](solucoes/19-pacotes.md).

## Na spec

- O `czm.mod`, os pacotes e os comandos: [4.11](../spec/04-declaracoes.md)
