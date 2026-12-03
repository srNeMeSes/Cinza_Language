# Prefácio

## O que é a Cinza

A Cinza é uma linguagem de programação de tipos estáticos, com dois compiladores para a mesma
linguagem: o `cinza`, que roda um programa na hora numa máquina virtual (a CVM), e o `cinzac`, que
gera um executável nativo pelo LLVM. Os dois aceitam os mesmos programas e dão a mesma saída e os
mesmos erros.

A Cinza é **disciplinada**: o que pode ser conferido antes de rodar é conferido na compilação, e o
que sobra para a execução é um erro com tipo e mensagem, nunca um valor errado em silêncio. Daí vem
quase tudo o que a distingue:

- `null` só existe num tipo que o declara (`string?`), e o compilador exige que a ausência seja
  resolvida antes do uso;
- uma conta que não cabe no tipo, uma divisão por zero ou um índice fora da lista param o programa
  no lugar exato, com a conta na mensagem;
- inteiros e números com casas não se misturam sem uma conversão escrita;
- não há herança, nem funções guardadas em variáveis, nem variáveis globais que mudam: o que um
  trecho de código faz está escrito nele.

Cada uma dessas escolhas tem um custo, e o livro mostra os dois lados: o que se ganha e o que se
escreve a mais.

## Para quem é este livro

Para quem já programa, em qualquer linguagem, e quer aprender a Cinza a fundo: a linguagem, a
biblioteca, os dois compiladores e o porquê de cada decisão. O livro não ensina o que é uma
variável, um laço ou uma função; ensina como eles são na Cinza, e o que muda em relação ao que você
já conhece. Quem vem de Python, Java, C#, C, C++, JavaScript ou Go encontra, ao longo dos capítulos,
os quadros **Vindo de outra linguagem** e, no apêndice F, as diferenças reunidas por tema.

## Como o livro se organiza

- **Parte I — Primeiros passos** (capítulos 1 a 5): instalar, rodar, os tipos, os operadores, o
  controle de fluxo e as funções.
- **Parte II — Dados** (6 a 11): textos, listas, dicionários, structs, enums e o opcional.
- **Parte III — Organizando o programa** (12 a 19): classes, interfaces, erros, `const`,
  genéricos, módulos e pacotes.
- **Parte IV — A biblioteca na prática** (20 a 23): arquivos, números, expressões regulares, JSON
  e datas.
- **Parte V — Indo além** (24 a 26): os dois compiladores por dentro, as ferramentas e um projeto
  completo.
- **Os apêndices**: a gramática, a precedência, as palavras reservadas, a referência da
  biblioteca, as mensagens de erro, as diferenças para outras linguagens e um glossário.

Os capítulos foram escritos para serem lidos em ordem, cada um apoiado nos anteriores — o começo de
cada um diz quais. Quem tem pressa pode ler a Parte I e ir direto ao assunto que precisa.

Um programa acompanha o livro: o `tarefas`, um gerenciador de tarefas que começa no capítulo 7
como duas listas de textos e, a cada capítulo, ganha o que o capítulo ensina — structs, um enum, o
opcional, uma classe, filtros por interface, erros, genéricos, módulos, um arquivo JSON, prazos e
testes —, até a versão completa do capítulo 26.

## Como ler os exemplos

Os programas aparecem como estão no arquivo, com o nome dele em cima quando o nome importa. Depois
de um programa, o bloco **saida** mostra exatamente o que ele escreve:

```cinza
fn main() {
  print("Olá,", "leitor");
}
```

```saida
Olá, leitor
```

e o bloco **erro**, a mensagem que ele produz — de compilação ou de execução:

```cinza
fn main() {
  i32 x = "um";
}
```

```erro
prog.cinza:2:7: SemanticError: Tipo incompatível na declaração de 'x': declarado 'i32', mas atribuído 'string'. Converta com cast<i32>(valor)
```

**Todo programa com um bloco saida ou erro roda na suíte de testes da Cinza, nos dois
compiladores**, e a suíte confere que o resultado é exatamente o mostrado. Se a linguagem mudar e um
exemplo deixar de valer, a suíte acusa: o livro não fica desatualizado em silêncio. Os blocos
**terminal** mostram o comando que se digita; os programas sem saída mostrada são trechos para ler.

Os quadros têm três tipos:

- **Por quê?** — a razão de uma decisão da linguagem, e o que ela custa;
- **Vindo de outra linguagem** — o que muda em relação a Python, Java, C, JavaScript...;
- **Cuidado** — um engano fácil de cometer, que o compilador não pega.

Cada capítulo termina com o **programa do capítulo** (um programa completo, comentado em "Repare
em"), um **resumo**, os **exercícios** — com as soluções em `solucoes/`, também conferidas pela
suíte — e a seção **Na spec**, que aponta a regra exata na especificação da linguagem.

## O livro e a especificação

O livro ensina; a [especificação](../spec/README.md) define. Quando um capítulo diz "uma conta que
não cabe é erro", a spec diz exatamente quais contas, com quais mensagens. Os dois são mantidos
juntos, e os exemplos de ambos rodam na mesma suíte.

Este livro cobre a versão **0.9** da linguagem. Como instalar está no capítulo 1 e no
[guia de instalação](../INSTALAR.md).
