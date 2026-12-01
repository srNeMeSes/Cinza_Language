# 25. Ferramentas e hábitos

**Objetivos.** Ao fim deste capítulo você sabe:

- formatar o código com o `cinza fmt`, e conferir a formatação num script;
- usar a extensão da Cinza no VS Code: os erros enquanto digita, rodar e compilar pelo editor;
- ler as mensagens de erro de cada fase, e saber por qual começar;
- testar o seu programa com um padrão simples, que outro programa (ou o CI) entende.

**Pré-requisitos.** Os capítulos 14 (erros), 18 (módulos) e 24 (os dois compiladores).

---

Escrever o programa é metade do trabalho; a outra metade é mantê-lo legível, achar o que está errado
e ter certeza de que uma mudança não quebrou o que funcionava. A Cinza traz as ferramentas para isso
no próprio `cinza`.

## 25.1 O formatador

`cinza fmt arquivo.cinza` reescreve o arquivo no estilo da Cinza: dois espaços de recuo, um espaço
em volta dos operadores e depois das vírgulas, a chave na mesma linha. Um arquivo escrito às
pressas:

```console
$ cat baguncado.cinza
fn  soma( list<i32>l)->i32{
i32 s=0;for(i32 x in l){s+=x;}
    return s;}
fn main(){print(soma([1,2,3]));}
$ cinza fmt baguncado.cinza
baguncado.cinza
$ cat baguncado.cinza
fn soma(list<i32> l) -> i32 {
  i32 s = 0; for (i32 x in l) { s += x; }
  return s; }
fn main() { print(soma([1, 2, 3])); }
```

O formatador mostra o nome de cada arquivo que mudou. Três regras:

- **As quebras de linha são suas**: ele arruma os espaços e o recuo, mas não junta nem separa
  linhas — como o `gofmt` do Go. Um bloco numa linha só continua numa linha só.
- **Nunca muda o que o programa faz**: se a formatação mudasse um token, o arquivo é recusado e não
  é tocado.
- **Um estilo só, sem opções**: não há o que configurar, nem o que discutir numa revisão de código.

Um arquivo com um erro de sintaxe não é formatado, e a mensagem diz onde:

```console
$ cinza fmt quebrado.cinza
quebrado.cinza: o '(' aberto na linha 2 não foi fechado (falta um ')' antes deste '}') (linha 3)
```

`cinza fmt --check` só confere: não muda nada, mostra os arquivos que **mudariam**, e sai com o
código 1 se houver algum — o jeito de exigir a formatação num CI. `cinza fmt -` formata o que
chega pela entrada e escreve na saída, para os editores.

Todo o código deste livro está no formato do `cinza fmt`.

## 25.2 O editor: a extensão do VS Code

A extensão da Cinza para o VS Code vem nas releases, no arquivo `.vsix`: no VS Code, **Extensões →
… → Instalar do VSIX**. Ela usa o próprio compilador como **servidor de linguagem** (`cinza --lsp`),
e por isso os erros que ela mostra são exatamente os da compilação:

- **os erros enquanto você digita**, sublinhados e no painel **Problemas**, com a mesma mensagem do
  terminal — inclusive os de um módulo importado, no arquivo dele;
- **o tipo ao passar o mouse** sobre um nome, a assinatura de uma função ou de um método;
- **Ir para a Definição** (F12), também dentro de outro módulo;
- **o completar**: depois de um `.`, os membros públicos do valor ou do módulo;
- **Formatar Documento** (Shift+Alt+F), pelo `cinza fmt`.

A extensão procura o `cinza` no `PATH`. Se ele estiver em outra pasta, a configuração
`cinza.caminho` diz onde (em *Configurações*, ou no `settings.json`):

```text
"cinza.caminho": "C:\\cinza\\bin\\cinza.exe"
```

**Rodar e compilar pelo editor.** A extensão traz o leitor de erros `$cinza`, que põe os erros do
`cinza` e do `cinzac` no painel Problemas, com o link para a linha. Num arquivo `.vscode/tasks.json`
na pasta do projeto, duas tarefas — rodar o arquivo aberto na CVM, e compilá-lo para um executável:

```text
{
  "version": "2.0.0",
  "tasks": [
    {
      "label": "Cinza: rodar",
      "type": "process",
      "command": "cinza",
      "args": ["${file}"],
      "options": { "cwd": "${fileDirname}" },
      "problemMatcher": "$cinza",
      "group": "test"
    },
    {
      "label": "Cinza: compilar",
      "type": "process",
      "command": "cinzac",
      "args": ["-O2", "${file}", "-o", "${fileDirname}/${fileBasenameNoExtension}.exe"],
      "problemMatcher": "$cinza",
      "group": { "kind": "build", "isDefault": true }
    }
  ]
}
```

**Terminal → Executar Tarefa…** roda qualquer uma; **Ctrl+Shift+B**, a de compilar. A saída
aparece no terminal do editor.

## 25.3 Ler as mensagens de erro

Toda mensagem tem a mesma forma — `arquivo:linha:coluna: Tipo: mensagem` —, e o editor e o terminal
a transformam num link para o lugar. O **tipo** diz a fase:

| Tipo | Fase | O que acontece |
|------|------|----------------|
| `LexicalError` | o léxico (os caracteres) | **todos** os erros do arquivo, de uma vez |
| `SyntaxError` | a sintaxe (a forma) | os erros de cada trecho: ele se recupera e segue |
| `ImportError` | os módulos e o `czm.mod` | o primeiro |
| `SemanticError` | o semântico (os tipos e os nomes) | **o primeiro**, e para |
| `ValueError`, `IndexError`... | a execução | o primeiro não capturado, com o stack trace |

O léxico mostra tudo de uma vez:

```cinza lexico.cinza
fn main() {
  i32 ação = 1;
  f64 x = 1.5;
  string s = "a\q";
}
```

```erro
lexico.cinza:2:7: LexicalError: Identificadores não podem conter 'ç' (em 'ação'). Use apenas letras sem acento (a-z, A-Z), dígitos e '_'.
lexico.cinza:3:11: LexicalError: Literal '1.5' sem a precisão: escreva 1.5f (f32) ou 1.5ff (f64)
lexico.cinza:4:14: LexicalError: Escape desconhecido '\q' em string. Escapes válidos: \n, \t, \r, \\ e \"
```

A sintaxe se recupera — depois de um erro, pula até um ponto seguro (o fim do comando, do bloco) e
continua procurando:

```cinza sintaxe.cinza
fn main() {
  i32 x = ;
  print(x
  i32 y = 2
  print(y);
}
```

```erro
sintaxe.cinza:2:11: SyntaxError: Esperado expressão (token: ';')
sintaxe.cinza:4:3: SyntaxError: Esperado ')' após argumentos (token: 'i32')
```

Repare no segundo: o `)` que falta é da linha 3, mas o erro aparece na linha 4 — o compilador só
sabe que faltou quando vê o que veio no lugar (`i32`, mostrado no fim, em `token:`). Um erro de
sintaxe às vezes aponta a linha **seguinte** à do engano. E o `;` que falta depois do `2` não foi
relatado: a recuperação pulou o trecho.

O semântico para no primeiro:

```cinza tipos.cinza
fn main() {
  i32 x = "texto";
  string s = 5;
  print(nada);
}
```

```erro
tipos.cinza:2:7: SemanticError: Tipo incompatível na declaração de 'x': declarado 'i32', mas atribuído 'string'. Converta com cast<i32>(valor)
```

> **Por quê?** Um erro de tipo muda o que o compilador sabe do resto: depois de `i32 x = "texto"`,
> o tipo de `x` está errado, e os erros seguintes poderiam ser só consequência dele — uma cascata de
> mensagens falsas. Parar no primeiro dá uma mensagem sempre verdadeira. A sintaxe pode seguir porque
> a forma de um comando não depende da do anterior.

**O hábito**: corrija o **primeiro** erro e compile de novo. Os seguintes podem ter sumido junto.
Duas leituras completam a lista: o **rastro dos genéricos** (`em maior[Ponto], usada em ...`,
capítulo 16) e o **stack trace** de um erro de execução (capítulo 24).

## 25.4 Testar o seu programa

Um teste é um programa que usa o seu código e confere os resultados. A Cinza não precisa de uma
biblioteca para isso: basta uma função que confere uma condição, e o **código de saída** para dizer
ao mundo se tudo passou — `0` se sim, `1` se não. Um script, um `make` ou um CI rodam
`cinza testes.cinza` e olham só o código.

Há dois estilos:

- **Contar e seguir**: cada conferência registra a falha e continua; no fim, um resumo, e `exit(1)`
  se algo falhou. Mostra todas as falhas de uma vez — o estilo do programa do capítulo.
- **Parar no primeiro**: a conferência lança um erro (`throw`) quando falha. O erro não capturado
  encerra o programa com o código 1 e o stack trace, que aponta o teste:

```cinza exige.cinza
error TesteFalhou;

fn exige(bool ok, string nome) {
  if (not ok) {
    throw TesteFalhou(nome);
  }
}

fn dobro(i32 x) -> i32 {
  return x + x;
}

fn main() {
  exige(dobro(2) == 4, "dobro de 2");
  exige(dobro(-3) == -6, "dobro de -3");
  exige(dobro(0) == 1, "dobro de 0");
  print("tudo certo");
}
```

```erro
exige.cinza:5:11: TesteFalhou: dobro de 0
    em exige (exige.cinza:5)
    em main (exige.cinza:16)
```

O que testar: os casos comuns, os **extremos** (a lista vazia, o zero, o último dia do mês) e os
**erros** — que o título vazio é recusado é tão importante quanto que o título certo é aceito.

## Programa do capítulo: os testes do `tarefas`

O projeto do capítulo 18 ganha um arquivo de testes, ao lado da `main`. Ele importa os mesmos
módulos e confere o modelo, o erro do título e os filtros:

<!-- projeto: tarefas_testes -->
```cinza testes.cinza
// testes.cinza — os testes do tarefas: rode com cinza testes.cinza; o código de saída diz se passou
import colecao;
import filtros;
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

fn main() {
  Testes ts = new Testes();

  // a tarefa nova
  t.Tarefa a = t.nova("comprar pão", t.Prioridade.Alta);
  ts.confere(a.titulo == "comprar pão", "nova guarda o título");
  ts.confere(not a.feita, "a tarefa nasce pendente");

  // o título vazio é recusado com o erro do módulo
  bool recusou = false;
  try {
    t.nova("", t.Prioridade.Baixa);
  } except (t.TituloInvalido e) {
    recusou = true;
  }
  ts.confere(recusou, "o título vazio lança TituloInvalido");

  // os filtros
  colecao.Colecao[t.Tarefa] c = new colecao.Colecao[t.Tarefa]();
  c.poe(a);
  c.poe(t.nova("estudar a Cinza", t.Prioridade.Media));
  ts.confere(c.filtra(new filtros.Urgente()).size() == 1, "Urgente acha só a de prioridade alta");
  ts.confere(c.filtra(new filtros.Pendente()).size() == 2, "Pendente acha as duas");

  if (ts.resumo() > 0) {
    exit(1);
  }
}
```

```console
$ cinza testes.cinza
```

```saida
5 testes, 0 falharam
```

Se alguém mudar o filtro `Urgente` para aceitar também as de prioridade média, o teste aponta:

<!-- projeto: tarefas_testes -->
<!-- variante -->
<!-- roda: testes.cinza -->
<!-- exit: 1 -->
```cinza filtros.cinza
// filtros.cinza — os filtros de tarefas
module filtros;

import colecao;
import modelo.tarefa;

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
      return t.prioridade != tarefa.Prioridade.Baixa;
    }
  }
}
```

```saida
FALHOU: Urgente acha só a de prioridade alta
5 testes, 1 falharam
```

Repare em:

- **Os testes usam o código como a `main` usa**: pelos mesmos imports. Nada é exposto só para o
  teste.
- **Cada conferência tem um nome**, que é a mensagem quando falha: "Urgente acha só a de prioridade
  alta" diz o que se esperava.
- **O erro esperado também é testado**: o `try` em volta do título vazio confere que o
  `TituloInvalido` é lançado.
- **O código de saída** (`exit(1)` quando algo falha) deixa um script saber o resultado sem ler a
  saída: `cinza testes.cinza && echo ok`.

## Resumo

- `cinza fmt` formata no estilo único da Cinza, sem mudar as quebras de linha nem o que o programa
  faz; `--check` confere; `fmt -` lê da entrada.
- A extensão do VS Code usa o compilador como servidor: os mesmos erros, o tipo ao passar o mouse,
  F12, o completar; as tarefas com o `$cinza` rodam e compilam pelo editor.
- O léxico mostra todos os erros; a sintaxe se recupera; o semântico para no primeiro. Corrija o
  primeiro e compile de novo.
- Um teste é um programa que confere e sai com o código 1 se algo falhou: contando todas as falhas,
  ou parando na primeira com um `throw`.

## Exercícios

1. Escreva um arquivo com o recuo e os espaços bagunçados, rode `cinza fmt --check` e depois
   `cinza fmt`. O que mudou, e o que não mudou?
2. Escreva testes para a `mais_um_mes` do capítulo 23: um mês comum, o fim de janeiro (que vira o
   fim de fevereiro), dezembro (que vira janeiro do ano seguinte) e um ano bissexto.
3. Acrescente à classe `Testes` um método `iguais(i64 obtido, i64 esperado, string nome)`, que mostra
   os dois valores quando falha (`FALHOU: soma: obtido 5, esperado 6`).
4. Crie no VS Code a tarefa "Cinza: testes", que roda o `testes.cinza` do projeto, e faça dela a
   tarefa de teste padrão.

As soluções estão em [`solucoes/25-ferramentas.md`](solucoes/25-ferramentas.md).

## Na spec

- O formato das mensagens: [7.3](../spec/07-erros.md)
- As fases e a recuperação dos erros: [7.2](../spec/07-erros.md)
- A linha de comando e o código de saída: [7.4](../spec/07-erros.md)
