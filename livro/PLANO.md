# Plano do livro da Cinza (Q7)

Documento de trabalho: o mapa do livro, as convenções e o andamento. Cada capítulo é escrito
numa etapa própria, conferido contra a spec e com os exemplos rodando na suíte; ao
terminar, a caixa dele é marcada aqui. Quem retoma o trabalho lê este arquivo primeiro.

## Público e tom

- **Para quem já programa** (decidido pelo autor em 2026-11-25): o leitor conhece alguma
  linguagem — Python, Java, C, C#, JavaScript, Go. O livro não explica o que é uma variável ou um
  laço; explica como a Cinza faz e **por quê** (sem `null` solto, sem herança, sem closures, as
  duas famílias de números, a ordem de inserção do dict...).
- Comparações com outras linguagens quando ajudam ("como o `Optional` do Java, mas conferido na
  compilação"), em quadros curtos, nunca como base da explicação.
- Português do Brasil, direto, segunda pessoa ("você"). Termos da linguagem como na spec.
- O livro **ensina**; a spec **define**. Cada capítulo aponta as seções da spec que cobre, para
  quem quer a regra exata; o livro não repete a spec tabela por tabela.
- **Regra editorial: ensinar a linguagem e o porquê do desenho dela.** Cada recurso vem com a
  decisão por trás (as classes: encapsulamento sempre, composição e interfaces em vez de herança;
  os genéricos: conferidos no uso, sem restrições declaradas; o opcional: a ausência no tipo). O
  que a Cinza deixa de fora de propósito (spec, README: "O que fica fora") é explicado como
  decisão, não como lacuna. Clareza e precisão antes de extensão.

## Convenções

- **Onde:** `livro/`, um arquivo Markdown por capítulo (`01-comecando.md`, ...), mais
  `livro/README.md` com o sumário. Os apêndices em `livro/apendice-a-gramatica.md` etc.
- **Exemplos executados pela suíte** (decidido pelo autor em 2026-11-25: o código limpo, sem as
  linhas `// expect`, e a saída à parte):
  - ` ```cinza nome.cinza ` — o programa, como o leitor o escreveria (o nome é opcional; sem
    ele, `prog.cinza`);
  - logo depois, ` ```saida ` — a saída exata, linha por linha — e/ou ` ```erro ` — a mensagem de
    erro, com o arquivo pelo nome do bloco (`ola.cinza:2:23: SyntaxError: ...`); cada linha é
    conferida como trecho;
  - um ` ```console ` entre os dois, com o comando que o leitor digita, é só ilustrativo;
  - os raros casos com argumentos, entrada, ambiente, código de saída ou um trecho que não pode
    aparecer: comentários HTML logo antes do código, que o leitor não vê — `<!-- args: a b -->`,
    `<!-- stdin: linha -->`, `<!-- env: NOME=valor -->`, `<!-- exit: 2 -->`,
    `<!-- nao: trecho -->`.

  O `tests/run_tests.py` extrai cada exemplo para uma pasta temporária (`cinza_livro_exemplos/
  <capítulo>_<linha>/`, fora de qualquer projeto) e o roda de dentro dela, com o nome puro, pelo cinza
  (em -O0) e pelo cinzac -O2; um exemplo quebrado quebra o
  `make test`. Um ` ```cinza ` sem saída nem erro é só ilustrativo. Trechos que não são programas
  completos (uma linha de comando, um `czm.mod`, um fragmento) vão em ` ```text ` ou
  ` ```console `.
- **Exemplos com vários arquivos** (módulos, pacotes, arquivos lidos do disco): o projeto de
  exemplo fica em `livro/exemplos/<projeto>/`, com o seu `czm.mod`. No capítulo, cada arquivo vem
  num ` ```cinza caminho/no/projeto.cinza ` com `<!-- projeto: nome -->` antes: a suíte confere que o
  bloco é igual ao arquivo do projeto (o livro mostra os arquivos de verdade) e, se houver saída ou
  erro depois, roda o arquivo numa cópia do projeto. Uma variação de propósito (para mostrar um erro)
  leva `<!-- variante -->`, e não é conferida contra o arquivo; com `<!-- roda: main.cinza -->`, o
  bloco entra no lugar do arquivo e quem roda é outro (o módulo com erro, e a `main` que o importa).
  Os exemplos de um arquivo só rodam numa pasta temporária, fora de qualquer projeto, como os do
  leitor.
- **Exercícios:** de 3 a 5 por capítulo, no fim, do mais simples ao mais aberto. As soluções em
  `livro/solucoes/NN-nome.md`, no mesmo formato dos capítulos, rodadas pela suíte.
- **PDF** (pedido do autor em 2026-11-25): os `.md` são a fonte; ao fim, um `make livro` gera o
  livro inteiro num PDF (e num HTML) pelo pandoc, com o sumário, a numeração e os blocos de saída
  e de erro com rótulo próprio; o PDF entra na release.
- **Estrutura de cada capítulo:** os objetivos (o que o leitor sabe fazer ao fim, 2 a 4 tópicos)
  e os pré-requisitos (os capítulos de que ele depende); as seções, cada uma
  com um exemplo curto que roda; um "Programa do capítulo" que junta tudo num programa de verdade
  (de 30 a 80 linhas); "Resumo" em tópicos; "Exercícios"; "Na spec" (as seções correspondentes).
- **Quadros:** `> **Por quê?**` (a decisão de desenho por trás da regra), `> **Vindo de outra
  linguagem**` (a diferença que costuma pegar), `> **Cuidado**` (o erro comum e a mensagem que
  ele produz).
- **Mensagens de erro:** sempre como o compilador as mostra (copiadas da execução, não
  inventadas), para o leitor reconhecer na tela. Se uma mensagem ficar confusa ao ser explicada,
  ela é melhorada no compilador (com teste), não no livro.

## Fio condutor

Os "Programas do capítulo" das Partes II a IV constroem aos poucos um mesmo programa, o
**gerenciador de tarefas** `tarefas`: a lista de tarefas (cap. 7), as tarefas com prazo e
prioridade (structs e enums, cap. 9 e 10), o que pode faltar (opcional, cap. 11), a classe
`Agenda` (cap. 12), filtros por interface (cap. 13), os erros de entrada (cap. 14), a coleção
genérica (cap. 17), a divisão em módulos (cap. 18), a gravação em JSON (cap. 22) e os prazos com
datas (cap. 23). O capítulo 26 o fecha como um programa de linha de comando completo. Cada
versão roda sozinha: o leitor pode pular para qualquer capítulo.

## Sumário

### Abertura

- [x] **Prefácio e como ler este livro** (2026-12-02, `00-prefacio.md`) — o que é a Cinza (estática, disciplinada, dois
  backends); para quem é o livro; como os capítulos se organizam; as convenções dos exemplos e dos
  quadros; a versão da linguagem coberta (0.6).

### Parte I — Primeiros passos

- [x] **1. Começando** (2026-11-25) — instalar pelos pacotes da release (Windows e Linux, sem dependências) e,
  para quem quiser, compilar do código-fonte; o primeiro programa (`fn main`, `print`,
  comentários); `cinza prog.cinza` (roda na hora) e `cinzac prog.cinza -o prog` (executável
  nativo); a extensão do VS Code e o `cinza fmt`; ler a primeira mensagem de erro (o formato
  `arquivo:linha:coluna: Tipo: mensagem`); argumentos da linha de comando (`main(list<string>
  args)`). *Spec: 4.2, 7.3, 7.4.*
- [x] **2. Valores, tipos e variáveis** (2026-11-25) — `i32`, `i64`, `f32`, `f64`, `string`, `bool`; os
  literais (o tipo do inteiro pelo tamanho; `1.5f` e `1.5ff`: a precisão sempre escrita; sem `0x`
  nem expoente); declarar com tipo e com `var`; o valor inicial obrigatório; as duas famílias que
  não se misturam e a promoção dentro da família; `cast<T>` e as conversões que podem falhar;
  estouro é erro, não volta ao começo; sem infinito nem NaN; como os números aparecem no `print`.
  Fecha com **o mapa do sistema de tipos**: primitivos e compostos, o que é valor (copiado) e o
  que é referência (compartilhado), o implícito (só alargar dentro da família) e o explícito
  (`cast`), o que nunca é `null`, o que é conferido na compilação e o que sobra para a execução —
  cada item com o capítulo que o aprofunda. *Spec: 1.5, 3.1, 3.2, 3.5, 3.6, 5.1, 5.4.*
- [x] **3. Operadores e expressões** (2026-11-26) — aritmética (a divisão inteira trunca em direção a zero; o
  sinal do `%` segue o dividendo); comparação, igualdade (estrutural e por identidade, adiantada) e
  os lógicos com `and`/`or`/`not`; concatenação com `+`; a atribuição composta e a regra do tipo
  do alvo; a tabela de precedência; a ordem de avaliação (da esquerda para a direita, o
  curto-circuito). *Spec: 2.4, 5.2, 5.3.*
- [x] **4. Controle de fluxo** (2026-11-26) — `if`/`else if`/`else` (sempre com chaves); `while`; `for` sobre
  lista, dict, texto e `range` (os elementos copiados no início); `break` e `continue`; o que o
  compilador confere no fluxo: o retorno em todos os caminhos e o código inalcançável. *Spec: 5.5.*
- [x] **5. Funções** (2026-11-26) — declaração, parâmetros e retorno; o que é copiado e o que é compartilhado
  ao passar um valor (a tabela de 5.1, primeira vez); recursão e o limite de 2000 níveis
  (`StackOverflowError`); sem sobrecarga; funções não são valores (e o que se faz no lugar: o
  capítulo 13); as embutidas (`print`, `range`, `type`, `input`, `exit`) e a precedência de uma
  função do programa com o mesmo nome; o `exit` e os `finally`. *Spec: 4.4, 4.5, 5.1, 5.8, 6.1.*

### Parte II — Dados

- [x] **6. Textos** (2026-11-26) — `string` em UTF-8: tamanho e índices em caracteres, não em bytes; índices
  negativos e fatias com passo; strings imutáveis; `printf` e `format` com interpolação e
  formatos (`{x:.2f}`, `{nome:10}`); o módulo `Strings` por tarefa (buscar, partir, limpar,
  montar, testar), com os opcionais de `find`. *Spec: 1.5, 5.7, 6.1 (interpolação), 6.2 Strings.*
- [x] **7. Listas** (2026-11-26) — `list<T>`: literal, índice, `add`/`remove`/`has`/`size`; a lista é
  compartilhada (o aliasing e quando copiar com `Lists.copy`); a invariância (`list<i32>` não é
  `list<i64>`) e o literal que se adapta; o módulo `Lists`: ordenar (estável; `sort_by` para
  ordenar objetos), buscar, estatística, listas novas e alteração no lugar. Programa: a primeira
  lista de tarefas. *Spec: 3.3, 3.5, 5.7, 6.2 Lists.*
- [x] **8. Dicionários e pares** (2026-11-26) — `dict<K, V>` na ordem de inserção; ler (`d[k]` e o
  `KeyError`), inserir (`add`) e trocar (`d[k] = v` só troca); as chaves permitidas e por quê;
  `==` sem ligar para a ordem; o `for` com `pair<K, V>`; `pair<A, B>` imutável; o módulo `Dicts`
  (`get` devolve opcional, `items`, `merge`, `invert`...). Programa: contar palavras de um texto.
  *Spec: 3.3, 5.7, 6.2 Dicts.*
- [x] **9. Structs** (2026-11-26) — o agrupamento de campos que é um **valor**: cópia na atribuição, no
  argumento e no retorno (cópia rasa); os três jeitos de criar (`new P()`, em ordem, pelo nome);
  os campos obrigatórios; por que atribuir a um temporário é erro; um struct que contém uma lista
  de si mesmo. Programa: a tarefa vira um struct. *Spec: 4.7, 5.1.*
- [x] **10. Enums e tipos como valores** (2026-11-26) — `enum` (valores só nomes, sempre qualificados, chave de
  dict); `type(x)` e os tipos escritos como valor; o que a Cinza não tem (reflexão) e por quê.
  Programa: prioridade e situação da tarefa. *Spec: 3.8, 4.8.*
- [x] **11. O opcional: `T?` e `null`** (2026-11-26) — o `null` só onde o tipo diz; `valor else padrão`, o
  `else` com bloco e `yield`; `if (T x = opcional)` e `while (T x = opcional)`; sem estreitamento
  (`x != null` não muda o tipo); a biblioteca devolve opcionais (`find`, `Dicts.get`, `Env.get`,
  `input`, `Convert.to_i32`); quando usar um opcional e quando um erro. Programa: buscar uma tarefa
  pelo nome. *Spec: 3.10, 6.2 (o que pode faltar).*

### Parte III — Organizando o programa

- [x] **12. Classes** (2026-11-26) — campos sempre privados, `pub { }` para os métodos públicos, o
  construtor; os campos obrigatórios que o construtor atribui (e as regras que garantem que nenhum
  objeto existe pela metade); `self`; os valores iniciais e a ordem da criação; o objeto é
  compartilhado e a igualdade é por identidade; sem herança — e o que fazer no lugar. Programa: a
  classe `Agenda`. *Spec: 4.6, 5.1, 5.3.*
- [x] **13. Interfaces** (2026-11-27) — o contrato que uma classe declara cumprir; listas de interface e
  polimorfismo; um valor de interface nunca volta a ser a classe; como uma interface substitui a
  função passada como argumento (estratégia, filtro, comparador); `Lists.sort_by` como a outra
  saída. Programa: filtros de tarefas. *Spec: 3.7, 4.9.*
- [x] **14. Erros e exceções** (2026-11-27) — os erros de execução e os seus tipos; `error Nome;` para os seus;
  `throw`, `try`/`except`/`finally` (a ordem dos `except`, o `finally` que sempre roda, o erro no
  `finally` que substitui o anterior); relançar com `throw e`; os campos `kind`, `message`,
  `line`, `column`; o stack trace; erro ou opcional: a regra da biblioteca. Programa: validar o que
  o usuário digita. *Spec: 4.10, 5.6, 7.1, 7.3.*
- [x] **15. `const` e imutabilidade** (2026-11-27) — `const` em local, parâmetro e global; o recipiente
  inteiro fechado, em qualquer profundidade; o `const` que para no objeto de classe (e por que
  `const Pessoa p` é erro); o `const` global como expressão constante calculada na compilação.
  *Spec: 3.9, 4.3.*
- [x] **16. Genéricos: funções** (2026-11-28) — `fn maior[T](T a, T b) -> T`; a monomorfização (uma cópia
  por combinação de tipos, sem custo na execução); a conferência no uso (sem restrições
  declaradas: `T` precisa ter o que o corpo usa — e por que a Cinza escolheu isso em vez de
  `T: Forma`, com o preço: o erro aparece no uso, com o rastro); a dedução dos tipos e os tipos explícitos;
  `cast<T>` para literais genéricos; o rastro dos usos nos erros; o limite de 64 cópias
  encadeadas. *Spec: 8.1 a 8.5.*
- [x] **17. Genéricos: structs, classes e interfaces** (2026-11-28) — `struct Par[A, B]`, `class Pilha[T]`,
  `interface Comparavel[T]`; os tipos sempre escritos no uso; o corpo do método conferido só
  quando ele é usado; uma classe genérica que cumpre uma interface genérica. Programa: uma
  coleção genérica de tarefas. *Spec: 8.6, 8.7.*
- [x] **18. Módulos e projetos** (2026-11-28) — o projeto (`czm.mod`, `cinza init`); `module a.b;` no começo
  de cada arquivo importado; `import` pela raiz do projeto, o apelido e o `as`; `pub`; o que um
  módulo enxerga; os módulos nativos; como organizar as pastas. Programa: o `tarefas` dividido em
  módulos. *Spec: 4.11.*
- [x] **19. Pacotes** (2026-11-30) — dependências git e locais no `czm.mod` (`requer`); `cinza add`, `remove` e
  `get`; o `czm.lock` e o cache; a escolha das versões (a maior pedida, sem misturar majors); como
  publicar um pacote seu (uma tag `vX.Y.Z`). *Spec: 4.11 (o czm.mod, pacotes).*

### Parte IV — A biblioteca na prática

- [x] **20. Arquivos, ambiente e processos** (2026-11-30) — `Files` (ler e gravar inteiro, linhas, bytes,
  pastas, caminhos; toda falha é `IOError`); `Env` (só leitura); `Process` (sem shell: os
  argumentos como estão); `input`, `args` e `exit` num utilitário de linha de comando. Programa:
  o `tarefas` lendo e gravando um arquivo de texto. *Spec: 6.1, 6.2 Files, Env, Process.*
- [x] **21. Números: `Math`, `Random` e `Convert`** (2026-11-30) — as funções seguem a largura do argumento;
  domínio e estouro como erros; arredondamentos (`round` se afasta do zero; `round_to` arredonda
  o número como ele é escrito); `is_close` e por que `0.1 + 0.2 != 0.3`; números aleatórios com
  semente; `Convert` para bases e para a conversão que pode falhar sem erro. *Spec: 6.2 Math,
  Random, Convert.*
- [x] **22. Expressões regulares e JSON** (2026-11-30) — `Regex` (o motor linear no estilo do RE2: nenhum
  padrão trava o programa; a sintaxe, os grupos, as trocas com `$1`, o `split`); `Json` (o
  `Json.Value` e o `Json.Kind`, ler com `field` e `get`, montar e gravar, `to_text_pretty`).
  Programa: o `tarefas` gravando em JSON. *Spec: 6.2 Regex, Json.*
- [x] **23. Datas e tempo** (2026-12-01) — o instante como `i64`; horário local e UTC; montar, desmontar,
  `format` e `parse`; contas com dias e dias de calendário; medir duração com `clock`. Programa:
  os prazos das tarefas. *Spec: 6.2 Time.*

### Parte V — Indo além

- [x] **24. O compilador** (2026-12-01; reescrito em 2026-12-03, Q13) — o caminho de um programa:
  léxico → sintaxe → semântico → CIR → LLVM → objeto e lld; o `cinza` (compila sem o otimizador,
  guarda num cache e roda) e o `cinzac` (o executável para entregar): o mesmo compilador, a mesma
  saída e os mesmos erros; `-O2`; os executáveis sem dependências; diagnosticar um programa (o
  stack trace, comparar sem e com o `-O2`); ver a CIR (`--emit-cir`) e o IR (`--emit-llvm`); medir o desempenho do seu programa; a memória
  (contagem de referências e o coletor de ciclos, sem destrutores). *Spec: 5.9, 7.4; os DESENHO.md.*
- [x] **25. Ferramentas e hábitos** (2026-12-01) — o `cinza fmt`; o servidor de linguagem e a extensão do VS
  Code; ler as mensagens de erro (os léxicos saem todos juntos, o sintático se recupera, o
  semântico para no primeiro; o rastro dos genéricos); testar o próprio programa (um padrão
  simples de testes com `throw` e o código de saída). *Spec: 7.2, 7.3.*
- [x] **26. Projeto final: o `tarefas` completo** (2026-12-01) — o programa de linha de comando
  inteiro, com módulos, classes, interfaces, genéricos, opcionais, erros, JSON em arquivo e datas,
  comentado parte por parte; como estendê-lo. O código em `livro/exemplos/tarefas_final/` (o
  `tarefas/` é o do capítulo 18), rodado pela suíte.
- [x] **27. Extensões em C++** (2026-12-04) — quando escrever uma; `cinza ext init` e `ext build`; o
  contrato; o SDK; usar e entregar. *Spec: 4.12, 7.1.*
- [x] **28. Bibliotecas e frameworks em C++** (2026-12-07, o "grande próximo passo" pedido pelo autor
  em 2026-12-06) — o caminho de uma chamada (a compilação, a entrega, a partida e a conferência do
  contrato, o `CzValor`); a ABI em C sem o SDK e o que o SDK faz; a posse e a vida dos valores, os
  objetos e as threads; o custo da fronteira, medido, e as três regras de desenho; o framework em
  duas camadas (o núcleo em C++, a API em Cinza; a interface cumprida pela `extern class`); uma
  biblioteca de terceiros com as dependências (`CINZA_CXXFLAGS`, a pasta `nativo/`, o
  `--empacotar`); os limites, com honestidade (sem callbacks, o que atravessa, sem sobrecarga de
  operadores, e o PyTorch). *Spec: 4.12; extensoes/DESENHO.md.*

### Apêndices

- [x] **A. Gramática** (2026-12-01) — a EBNF da Cinza (a do capítulo 2 da spec, com notas de leitura).
- [x] **B. Precedência e associatividade** (2026-12-01) — a tabela dos operadores, com `not`/`and`/`or` e o
  `else`.
- [x] **C. Palavras reservadas** (2026-12-01) — a lista, os sinônimos (`and`, `or`, `not`, `str`) e as
  embutidas que não são reservadas.
- [x] **D. Referência rápida da biblioteca** (2026-12-01) — cada módulo numa página: as funções com a
  assinatura e uma linha, apontando para a spec.
- [x] **E. Mensagens de erro** (2026-12-01) — as mensagens mais comuns de cada fase (léxico, sintaxe, import,
  semântico, execução), o que significam e como resolver (o item do Q7 "as mensagens revistas
  como referência").
- [x] **F. Vindo de outra linguagem** (2026-12-01) — Python, Java, C#, C, C++, JavaScript e Go: o que muda,
  em tabelas (nulos, números, coleções, classes, erros, genéricos, módulos), sem tentar fazer da
  Cinza uma cópia de nenhuma delas.
- [x] **G. Glossário** (2026-12-01) — os termos da linguagem e do livro.

## Fora do livro (o resto do Q7)

- [x] **O PDF e o HTML do livro** (`make livro`) — 2026-12-01: os capítulos e os apêndices na
  ordem do sumário, as soluções no fim, os blocos `saida` e `erro` com rótulo, os comentários HTML
  de fora; o PDF na release. Sem o pandoc (decidido em 2026-12-01): `distribuicao/livro.py`, sem
  dependências, converte o Markdown do livro e imprime o PDF pelo Chrome ou pelo Edge.
- [x] **Guia de instalação e uso** (`INSTALAR.md`) — 2026-12-01: os pacotes, o PATH no Windows e no
  Linux, os dois comandos e as opções, a extensão do VS Code, compilar do código-fonte; no pacote da
  release, e o capítulo 1 aponta para ele.
- [x] **README** em português e em inglês, apontando para o livro, a spec e o guia — 2026-12-01: o
  `README.md` em português (decidido em 2026-12-01) e o `README.en.md` em inglês.
- [x] **O suporte da suíte**: o `run_tests.py` lendo os exemplos de `livro/` e as soluções de
  `livro/solucoes/` (antes do primeiro capítulo, para que cada um já nasça testado). — 2026-11-25
- [x] **O livro no pacote da release** (`distribuicao/empacota.sh`, ao lado da spec; o `PLANO.md`
  fica de fora). — 2026-11-25

## Ordem de trabalho

1. O suporte da suíte e o `livro/README.md` (o sumário com os links).
2. Os capítulos na ordem, **um por etapa**: escrever; rodar os exemplos e as soluções nos dois
   backends; reler contra a spec; marcar a caixa aqui, com a data. Os defeitos ou as mensagens
   ruins achados no caminho entram no compilador com teste, como em qualquer correção.
3. Os apêndices (A a C saem da spec; D e E ao fim, quando as mensagens já foram vistas no livro
   todo; F e G por último).
4. O prefácio, o guia de instalação e os READMEs.
5. Uma releitura do livro inteiro, de ponta a ponta, atrás de incoerências entre os capítulos. —
   2026-12-02

Commits por parte do livro, num ramo `q7-livro`; merge no `main` quando o autor pedir.

## Andamento

| Data | O que foi feito |
|------|-----------------|
| 2026-11-25 | Plano escrito; público decidido (quem já programa). |
| 2026-11-25 | O suporte da suíte (`livro/*.md`, `livro/solucoes/`, `livro/exemplos/`); o sumário (`livro/README.md`); o capítulo 1, com 10 exemplos e 4 soluções, nos dois backends. Achados no caminho, corrigidos no compilador com teste: o `;` que falta é relatado no fim da linha dele (era no começo da seguinte); as colunas contam caracteres, não bytes (decidido pelo autor; spec 7.3; o LSP converte); o README da extensão listava o `?` como inválido. |
| 2026-11-25 | Os exemplos no formato do livro (o código limpo, ```saida e ```erro à parte; decidido pelo autor). O capítulo 2, com 23 exemplos e as soluções. Achado no caminho, corrigido no léxico com teste: um literal com expoente (`6.022e23`, `1.5e-3`) diz que não há notação com expoente e sugere o `cast<f64>("...")` (antes falava do sufixo `f`/`ff`, e `1.5e-3` virava `1.5e` menos 3). |
| 2026-11-26 | O capítulo 3, com 25 exemplos e as soluções. Achadas no caminho, as mensagens para o que outras linguagens têm e a Cinza não, melhoradas com testes (`tests/operadores/q7_*`): `++` e `--`, `**`, os operadores de bits (`&`, `|`, `^`, `~`), o ternário, a atribuição como expressão, a comparação encadeada (`1 < x < 10`) e o `not a == 1`. |
| 2026-11-26 | O capítulo 4, com 20 exemplos e as soluções. Achados no caminho, corrigidos no parser com testes (`tests/fluxo/q7_*`): a recuperação de um erro de sintaxe pula inteiro o bloco que se abre no meio (antes, o `}` dele fechava a função, e o `}` dela virava um segundo erro, falso); `elif`/`elsif`/`elseif`, `switch`, `do`/`while` e o `for` de três partes do C com mensagem própria, um erro só; o `if`/`while`/`for` sem parênteses mostra a forma certa; "no Cinza" virou "na Cinza". |
| 2026-11-26 | O capítulo 5, com 19 exemplos e as soluções: a Parte I completa. Achados no caminho, corrigidos no parser com testes (`tests/funcoes/q7_*`): a função anônima (`fn(...) { }` numa expressão) é um erro só, que aponta a interface como alternativa (antes, quatro em cascata); o valor padrão de parâmetro e o argumento pelo nome numa chamada com mensagem própria. Fica como está, explicado no livro: o `StackOverflowError` aponta a declaração da função chamada, não a chamada. |
| 2026-11-26 | O capítulo 6, com 26 exemplos e as soluções. Achados no caminho, melhorados com testes: um método que não existe em `string`, `list` ou `dict`, mas cuja função está no módulo, aponta o módulo (`s.upper()` → `Strings.upper(s)`, com import Strings); `'a'` entre aspas simples é um erro só, que mostra as aspas duplas (antes, dois "Caractere inesperado"). |
| 2026-11-26 | O capítulo 7, com 24 exemplos e as soluções; o `tarefas` começa (versão 1: duas listas de textos). Achados no caminho, melhorados com testes: os nomes de outras linguagens apontam o da Cinza — `l.append`/`push` → `l.add`, `len(x)`, `l.length`/`s.length()` → `size()`, `d.put` → `d.add`, `d.contains_key` → `d.has` — e o `Lists.sort` de objetos aponta o `Lists.sort_by`. |
| 2026-11-26 | O capítulo 8, com 20 exemplos e as soluções. Achados no caminho, corrigidos no parser com testes: `{"a": 1}` (o dict do Python e do JSON) mostra a forma da Cinza num erro só (antes, três); os literais vazios `{}` e `[]` são um erro só cada (o `{}` dava mais dois em cascata). |
| 2026-11-26 | O capítulo 9, com 16 exemplos e as soluções; o `tarefas` na versão 2 (a tarefa é um struct). Achados no caminho, melhorados com testes (`tests/structs/q7_*`): um método num struct é um erro só (antes, mais um "Esperado nome do campo"); `Ponto(1, 2)` sem `new` e `Ponto p = {1, 2}` apontam o `new`. Uma afirmação do texto (a ordem da montagem de uma árvore de structs) estava errada pela cópia rasa e foi reescrita com um exemplo testado: o que o texto afirma sobre o comportamento vira exemplo com saída. |
| 2026-11-26 | O capítulo 10, com 14 exemplos e as soluções; o `tarefas` na versão 3 (prioridade e situação como enums). Achados no caminho, melhorados com testes: `enum Cor { Vermelho = 1 }` diz que os valores são só nomes (uma vez por enum); `Cor.A.name()` e `Cor.values()` explicam a falta de reflexão; o `+` entre texto e um valor que não é primitivo (enum, lista) e o `cast<string>` de um enum apontam a interpolação (o exemplo do capítulo 3 com a mensagem nova). |
| 2026-11-26 | O capítulo 11, com 19 exemplos e as soluções: a Parte II completa; o `tarefas` na versão 4 (a busca devolve um opcional; responsável e prazo opcionais). Achados no caminho, melhorados com testes: a dica do opcional mostra o `if (T v = valor)` e avisa que `x != null` não muda o tipo (o estreitamento do Kotlin e do TypeScript), mantendo o começo da mensagem; `nil`, `None`, `NULL`, `undefined` e `nullptr` apontam o `null`. O exemplo do capítulo 6 com a mensagem nova. |
| 2026-11-26 | O capítulo 12, com 18 exemplos e as soluções; o `tarefas` na versão 5 (a classe `Agenda`). Achados no caminho, melhorados com testes (`tests/classes/q7_*`): os hábitos de Java, C# e C++ apontam o jeito da Cinza, um erro por caso — `this` (self), `super` e `extends` (não há herança: composição e interfaces), `implements` (`:`), `public`, `private`/`protected`, `static`, `abstract`/`virtual`/`override`/`final` e o construtor fora do `pub`. A sugestão do texto para o campo obrigatório calculado num `if` virou exemplo testado. |
| 2026-11-27 | O capítulo 13, com 13 exemplos e as soluções; o `tarefas` na versão 6 (filtros por interface, e o filtro composto `E`). **Decidido pelo autor**: no construtor, `self.campo = valor;` atribui um campo obrigatório (era recusado como "usar self antes de atribuir"; spec 4.6; registrado também no REVISAO, Q7). Mensagens, com testes: um campo, um corpo ou um `default fn` numa interface é um erro cada, sem cascata; `struct Q : Forma` diz que um struct não cumpre interfaces; `cast<Classe>(...)` explica que não há volta da interface para a classe. |
| 2026-11-27 | O capítulo 14, com 14 exemplos e as soluções; o `tarefas` na versão 7 (as regras da agenda viram erros com tipo; os comandos que falham não param os seguintes). Achados no caminho, melhorados com testes (`tests/excecoes/q7_*`): `catch` (e `rescue`) aponta o `except`, num erro só (antes, "o try precisa de pelo menos um except"); `raise` aponta o `throw` (antes, era lido como a declaração de uma variável do tipo `raise`). |
| 2026-11-27 | O capítulo 15, com 25 exemplos e as soluções; o `tarefas` na versão 8 (constantes globais para o limite do título e o separador; os comandos numa constante da `main`, passada por um parâmetro const). **Decidido pelo autor**: const só vai para const — o valor de um const que guarda lista ou dict só vai para variável ou parâmetro const, e a versão alterável é a cópia explícita (antes, `list<i32> b = a;` ou um parâmetro sem const alteravam o const pela outra referência, nos dois backends; spec 3.9; registrado no REVISAO, Q7; `tests/const/q7_*`); o parâmetro const de uma interface é const na classe. **Decidido pelo autor em 2026-11-28**: o
`const` é somente leitura, não imutável (`list<i32> a; const list<i32> b = a; a.add(3)` muda `b`);
a seção 15.5 o mostra, e o valor que ninguém altera nasce no const. Mensagens, com testes: `final` aponta o `const`; `let` e `val` apontam a declaração com tipo, `var` ou `const`; `list<const i32>` dá um erro só; o const global usado antes da declaração diz que ela está mais abaixo; o `.add` numa parte de um const nomeia o const; a nota sobre objetos de classe só aparece quando há objetos no tipo. |
| 2026-11-28 | O capítulo 16, com 23 exemplos e as soluções; o programa do capítulo conta, ordena e mostra frequências de palavras, números e enums com quatro genéricas (doze cópias). Mensagens, com testes (`tests/genericos/q7_*`): `fn maior<T>` aponta os colchetes (antes, "Esperado '('"); `maior<i32>(...)` aponta os colchetes, num erro só (antes, "Esperado ')'"); `[T: Comparable]` e `[T extends X]` dizem que não há restrições (antes, "Esperado ']'"); o conflito entre inteiro e ponto flutuante sugere o ponto flutuante (antes, `cast<i32>`, que perderia a parte decimal); a chave inválida no tipo de retorno aponta o tipo, também na cópia de uma genérica (antes, a coluna 1 do `fn`). |
| 2026-11-28 | O capítulo 17, com 19 exemplos e as soluções; o `tarefas` na versão 9 (uma `Colecao[T]` com filtros `Filtro[T]`, que guarda as tarefas e as etiquetas; o `maior` que só é conferido onde é usado). Mensagens, com testes (`tests/genericos/q7_*`): `struct Caixa<T>`, `class Pilha<T>` e `interface I<T>` apontam os colchetes (antes, "Esperado '{'"); `new Caixa<i32>(...)` aponta os colchetes, num erro só (antes, "Esperado '('" e uma cascata); `Caixa<i32> c = ...` aponta os colchetes do tipo (antes, a mensagem da chamada genérica e uma cascata); a genérica que recebe uma interface genérica diz que a dedução não passa pela interface que a classe cumpre, e aponta os tipos explícitos (antes: esperado 'Transforma[A, B]', mas recebeu 'Tamanho'). |
| 2026-11-28 | O capítulo 18, com 12 exemplos e as soluções, e os primeiros projetos de exemplo (`livro/exemplos/loja`, `tarefas` e os das soluções); o `tarefas` na versão 10, em módulos. A suíte passa a conferir cada arquivo mostrado contra o do projeto (`<!-- projeto -->`, `<!-- variante -->`, `<!-- roda -->`), e os exemplos de um arquivo só passam a rodar fora do projeto `tests/` (antes, viam o `czm.mod` e os pacotes dele). **Bug achado e corrigido**: um tipo que não existe dentro de outro tipo passava sem erro (`list<Nada> l;`, `dict<string, Nada>`, `Nada?`, num campo, num parâmetro ou num retorno); agora é "Tipo desconhecido", e o iterador do `for` também (antes, "incompatível com o elemento"). Mensagens, com testes: o tipo de um módulo sem o apelido diz o apelido (antes, "declarado 'Colecao[Tarefa]', mas atribuído 'Colecao[Tarefa]'"); o apelido errado aponta o certo; `import ./x`, `import "x.cinza"`, `import a/b`, `import x.*`, `from x import y`, `using x`, `#`, `export`/`public` e `pub fn` dentro do `pub { }` apontam a forma da Cinza, num erro só; o `import` fora do lugar e o apelido repetido não geram mais erros em cascata. |
| 2026-11-28 | Revisão geral (pedida pelo autor) depois do merge dos capítulos 14 a 18: a CVM com ASan e UBSan limpa na suíte inteira; o CI no Linux (GCC 15, Clang 20, Alpine) e as três suítes daqui (CVM, cinzac, cinzac -O2) verdes; as referências do livro ("seção N.M", os links da spec e de arquivos) e o código dele conferidos contra o `cinza fmt`. **Bugs achados e corrigidos**, com testes (`tests/tipos/q7_tipo_desconhecido_*`): o tipo de retorno que não existe passava (um método `-> Nada` que só lança compilava); um tipo desconhecido dentro da assinatura de uma interface também; um campo de classe de um tipo desconhecido dava o erro do campo sem valor inicial. A referência da gramática do VS Code (`invalidos.esperado`) estava atrasada desde 2026-11-25 (o CI não a roda): atualizada com os 24 erros léxicos de propósito dos testes novos. Textos atrasados corrigidos: o `run_tests.py`, o `tests/README.md` (o `czm.mod` de `tests/` não é vazio) e as convenções deste plano. |
| 2026-11-29 | Revisão pedida pelo autor (o `input` do programa dele): o capítulo 11 ganha a seção 11.8, "Ler o que o usuário digita" — por que o `input` devolve `string?` (o fim da entrada, diferente da linha vazia), o erro de quem esquece o `else`, os valores do `else` que funcionam, o menu que compara textos, `Convert.to_i32` (um `i32?`) e não `cast<i32>` (que lança erro com o que não é número) para o que o usuário digita, os espaços e a vírgula decimal (`Strings.trim`, `Strings.replace`), o laço que insiste até vir um número; 11.8 e 11.9 passam a 11.9 e 11.10 (e a referência do capítulo 14). |
| 2026-11-30 | O capítulo 19, com 3 exemplos que rodam (as dependências locais; os comandos com git em blocos de console, com a saída de execuções reais com repositórios git locais) e as soluções; os projetos `livro/exemplos/oficina` e `tarefas_pacote` (o `tarefas` na versão 11: a coleção genérica vira um pacote, sem mudar uma linha do resto), e os das soluções. Achados, corrigidos com testes (`pacotes-git`, `pacotes`): o `cinza get` mostrava `baixando` duas vezes quando a tag tinha sido movida (baixava de novo o que acabara de baixar); o nome de pacote igual ao de um arquivo do projeto citava `'tarefas/colecao'` em vez de `'tarefas/colecao.cinza'` (agora diz se é uma pasta ou um arquivo). |
| 2026-11-30 | O capítulo 20, com 17 exemplos e as soluções; o `tarefas` na versão 12 (um utilitário de linha de comando: as tarefas num arquivo de texto, os comandos nos argumentos, os códigos de saída), com as pastas `livro/exemplos/tarefas_arquivo` e `arquivos_ex`. A suíte passa a rodar o executável nativo dos exemplos na pasta deles (antes, na raiz do repositório: um exemplo que grava arquivos a sujaria). Mensagens, com testes (`tests/biblioteca/q7_*`): `open`/`fopen` apontam o `Files`; `system`/`exec` dizem que não há shell e apontam o `Process` e o `pause`; `getenv` aponta o `Env.get`; um módulo da biblioteca usado sem o `import` diz o import (antes, "Variável 'Files' não declarada"), também o `Json`; `Env.set` diz que o ambiente é só para ler. |
| 2026-11-30 | O capítulo 21, com 18 exemplos e as soluções; o programa do capítulo é a tabela de um financiamento (o sistema Price: `Math.pow`, `round_to` em cada mês, os argumentos com a vírgula aceita). Os aleatórios mostram propriedades, não os números (a sequência de uma semente difere entre a CVM e o cinzac, o que a spec permite). Mensagens, com testes (`tests/biblioteca/q7_*`): `import math;` aponta a maiúscula (antes, o erro falava do projeto); um nome do módulo escrito de outro jeito aponta o certo (`Math.PI` → `pi`, `Strings.StartsWith` → `starts_with`); `Math.random` aponta o `Random`; `parseInt`, `int(...)` e afins apontam o `cast<T>` e o `Convert`. |
| 2026-11-30 | O capítulo 22, com 18 exemplos e as soluções; o `tarefas` na versão 13 (o arquivo em JSON, com a prioridade: `field` para o que precisa existir, `get` para o campo que os arquivos antigos não têm; o arquivo corrompido tratado), com a pasta `livro/exemplos/tarefas_json`. Mensagens, com testes (`tests/biblioteca/q7_*`): o `\d` de um padrão escrito com uma barra só aponta a barra dobrada; `Regex.match`/`search`/`sub`/`compile` apontam `matches`, `contains`, `find`, `replace_all`; `Json.loads` aponta o `parse`, e `dumps`/`stringify`, o `to_text`; `JSON.parse` aponta o apelido `Json` (ou o import, sem ele). Registrado no REVISAO (Q7) como melhoria possível: o erro lançado dentro do `Json` aponta primeiro a linha da biblioteca. |
| 2026-12-01 | O capítulo 23, com 11 exemplos e as soluções; o `tarefas` na versão 14 (os prazos: um `i64?` no struct, a situação em dias de calendário, a ordem por prazo; "hoje" vem de `TAREFAS_HOJE` quando ela existe — o jeito de testar o que depende do relógio), com a pasta `livro/exemplos/tarefas_prazos`. Os exemplos não mostram instantes locais em número (eles dependem do fuso: −03:00 aqui, UTC no CI). Mensagens, com testes (`tests/biblioteca/q7_time_*`): `Time.today`/`time`/`date` apontam o `Time.now`, e `strftime`/`strptime`, o `format`/`parse` com os campos da Cinza. Registrado no REVISAO (Q7) como melhoria possível: o padrão com os campos do `strftime` (`%d/%m/%Y`) sai como texto, e `dd/mm/yyyy` mostra o minuto; o livro avisa dos dois. |
| 2026-12-01 | O capítulo 24, com 5 exemplos e as soluções; o programa do capítulo é um medidor (o mesmo trabalho com o resultado sempre igual e, com `--tempo`, os tempos; os números citados, deste computador: o nativo é ~10x mais rápido onde pesa o código do programa e <2x onde pesa a runtime). Medido no caminho: montar um texto de 100 mil partes com `+=` leva ~700 ms na CVM, e com uma lista e `Strings.join`, 4 ms; o capítulo usa o exemplo. A memória com a variável de diagnóstico `CINZA_GC_STATS=1` (igual nos dois backends), marcada como das implementações, não da linguagem. Corrigido no texto antes de publicar: o `cinzac` compila um programa pequeno em 0,1 a 0,2 s, não em "alguns segundos". |
| 2026-12-01 | O capítulo 25, com 6 exemplos e as soluções; o programa do capítulo são os testes do `tarefas` (o projeto `livro/exemplos/tarefas_testes`: o do capítulo 18 com um `testes.cinza`; e uma variante que quebra um filtro, para mostrar a falha e o código 1). O capítulo inclui o `tasks.json` para rodar e compilar pelo VS Code. Achados: o código de todo o livro conferido contra o `cinza fmt` — `fn main() { }` (15 vezes) vira `fn main() {}`; os outros 12 casos são erros de propósito. O formatador dizia "um '}' sem o '{'" para um `)` que faltava; agora aponta o `(` aberto e a linha dele (teste em `tests/formatador`). A suíte passa a acusar uma diretiva HTML posta entre o código e a saída (o exemplo virava ilustrativo em silêncio; aconteceu numa solução deste capítulo). |
| 2026-12-01 | O capítulo 26, com 13 exemplos e as soluções; o projeto `livro/exemplos/tarefas_final` (seis módulos: `modelo/tarefa`, `modelo/agenda`, `colecao`, `filtros`, `armazem` e a `main`, mais o `testes.cinza`, com 18 testes), igual nos dois backends. Cada execução do capítulo é um ```console com `<!-- projeto: nome -->` antes: a suíte roda o comando que ele mostra (`[NOME=valor ...] cinza <arquivo> [argumentos]`) numa cópia do projeto e confere a saída — o livro mostra o comando de verdade, sem repetir a `main` a cada execução. Achado: nenhum na linguagem; o erro de um arquivo inválido ganhou o nome do arquivo no próprio programa (`ArquivoInvalido`, um padrão que o capítulo ensina). |
| 2026-12-01 | Os apêndices A, B e C. O A traz a EBNF da spec com notas de leitura que apontam os capítulos; a suíte confere que os blocos `ebnf` são iguais aos de `spec/02-gramatica.md`. O B, a tabela com a associatividade e um exemplo por nível, o `else` mais fraco que tudo, os casos que pegam desprevenido e a ordem de avaliação. O C, as 33 palavras-chave por uso, os tipos, os sinônimos, as embutidas, a exceção depois do apelido e as palavras de outras linguagens. Achados (com testes): uma palavra reservada no lugar de um nome dizia "Esperado nome da variável" (agora diz que é reservada); `i32 b = a = 5;` dizia "Esperado ';'" (agora: a atribuição não é uma expressão); a sugestão de valor inicial de um `f64` era `0.0`, que não é literal (agora `0.0ff`; e o `i32`, `0`); `def`/`function`/`func`, `void main()`, `int f()`, `foreach`, `match`, `async`, `abstract class`, `interface B : A`, `int`/`long`/`float`/`double`/`boolean`/`char`/`String`/`auto`, `println`, `typeof` e `console.log` ganharam mensagens que dizem o que usar. A spec 1.4 não listava a `pause` entre as embutidas. |
| 2026-12-01 | O apêndice D: as 207 funções da biblioteca (as embutidas e os 12 módulos), com a assinatura da spec e uma linha cada, mais os métodos de lista, dict e texto; cada módulo aponta o capítulo do livro. A suíte confere que as assinaturas de cada módulo são as da spec 6, na mesma ordem (uma função nova ou mudada na spec acusa o apêndice). |
| 2026-12-01 | O apêndice E: como ler uma mensagem (o formato, as fases, corrigir o primeiro) e 40 mensagens comuns, do léxico à execução, cada uma num programa pequeno que a suíte roda, com o que fazer; os erros de import num projeto pequeno (`livro/exemplos/erros_import`). Achados (com testes): a dica do `#` dizia que os comentários da Cinza são `//` e `/* */`, mas não há comentário de bloco — e um `/* ... */` dava "Esperado expressão" (agora um erro léxico que explica, e pula o comentário inteiro); um `}` que falta dizia "Esperado '}' após bloco (token: '')" (agora: "Falta um '}': o '{' da linha N não foi fechado"); "Aridade incorreta" virou "Número de argumentos errado"; um `else` solto dizia "Esperado expressão"; comparar um texto com um número agora diz como converter. |
| 2026-12-01 | Os apêndices F e G. O F: um resumo em uma página e tabelas por tema (declarar, a ausência de valor, números, textos, coleções, funções, classes, erros, genéricos, módulos, o programa) comparando Python, Java, C#, C, C++, JavaScript e Go, com exemplos que a suíte roda, e um programa traduzido do Python. O G: 81 termos, cada um com o capítulo. Nenhum achado na linguagem; o exemplo traduzido lembrou que `d[k] = v` com uma chave nova é `KeyError` (a chave nova entra pelo `add`), o que o apêndice F agora explica. |
| 2026-12-01 | O livro em HTML e PDF: `make livro` (`distribuicao/livro.py`) gera `build/livro/cinza-livro.html` e `.pdf` (549 páginas), sem dependências — o Markdown do livro convertido pelo próprio script (títulos, parágrafos, listas com blocos dentro, tabelas, citações, código com o destaque da Cinza), os links entre os arquivos viram links internos e os da spec apontam para o repositório; um link interno quebrado é erro. O PDF sai do Chrome ou do Edge sem janela. No CI, o job `livro` gera o PDF a cada push e o põe no release de uma tag. Achado: a suíte não testava os blocos de código recuados (dentro de um item de lista) — o exemplo do capítulo 2 tinha a mensagem antiga do valor inicial (`= <valor>`, hoje `= 0`); agora a cerca recuada é lida, e o exemplo foi corrigido. |
| 2026-12-01 | O guia de instalação (`INSTALAR.md`: os pacotes, o PATH, os dois comandos com as opções reais da ajuda, a extensão, compilar no Linux e no MSYS2, desinstalar) e os READMEs: o `README.md` em português, o principal, e o `README.en.md` em inglês, com um programa de exemplo e os links para o guia, o livro, a spec e as notas de desenho; os dois e o guia entram no pacote da release. Achados: o CI do Windows falhava desde o capítulo 20 — os `.txt` dos exemplos viravam CRLF no checkout (os tamanhos em bytes mudavam; agora um `.gitattributes` os mantém LF) e os passos do cinzac não tinham o git no PATH (o exemplo do `Process.capture`). |
| 2026-12-02 | A releitura do livro: o texto corrido dos 26 capítulos, lido de ponta a ponta, e conferências por script — os nomes da biblioteca citados existem, os exemplos ilustrativos com `main` compilam (todos), as seções citadas existem, as referências a capítulos apontam o assunto certo, as versões do `tarefas` seguem de 1 a 15, as mensagens em blocos não testados conferem com o compilador. Achados: os apêndices diziam "pilha de chamadas" e os capítulos "stack trace" (uniformizado, com o verbete no glossário); o apêndice A e o glossário não diziam que o `var` é só para os primitivos; o `exit` encerra o bloco de um `else`, mas a spec 3.10 e o capítulo 11 não o listavam (com teste); a interface que não estende outra entrou no 13.6; "no nível de cima só há constantes" (15.7, 18.6) dizia mais do que queria; a tabela das embutidas (5.8) chamava o capítulo 10 de seção; quebras de linha longas. |
| 2026-12-02 | O prefácio (`00-prefacio.md`): o que é a Cinza e o que a distingue, para quem é o livro, as partes, o `tarefas` que atravessa os capítulos, como ler os exemplos (os blocos saida e erro, com dois exemplos que a suíte roda), os três quadros (Por quê?, Vindo de outra linguagem, Cuidado), o fim de cada capítulo, o livro e a spec, a versão 0.6. No sumário do README, antes da Parte I; no PDF, a primeira página depois do sumário, no lugar da apresentação do README, que ele repetia. |
| 2026-12-03 | A prévia 0.9.0 (Q8), no livro: a versão 0.9 (prefácio, README, capítulo 1, os `czm.mod` mostrados e os de exemplo); o retorno `-> const T` no 15.4 (subseção nova, com o objetivo, o resumo, a tabela de outras linguagens e o glossário); no 22, o erro do `Json` apontando o programa, com as linhas da biblioteca no stack trace; no 23, os campos do `strftime` recusados, com um exemplo de erro; no 24 e nas soluções, o executável de pouco mais de 1 MB e a opção `--depuracao`. |
| 2026-12-03 | O backend único (Q13, `REVISAO_V2.md`): a CVM saiu. O capítulo 24 reescrito como "O compilador" (o caminho até o executável, o `cinza` com o cache, comparar sem e com o `-O2`, a CIR no lugar do bytecode, os tempos medidos de novo); o capítulo 1, o prefácio, o README, os apêndices F e G e as menções aos "dois compiladores" acompanham. A suíte roda o livro pelo `cinza` (em `-O0`) e pelo `cinzac -O2`. |
| 2026-12-07 | O capítulo 28, "Bibliotecas e frameworks em C++" (o próximo grande passo depois da revisão bruta, pedido pelo autor em 2026-12-06), com 4 exercícios e as soluções. O programa do capítulo é o framework `mat` (o núcleo em C++, a camada em Cinza), que roda na suíte em `tests/extensoes/mat` e `app_mat` (o mesmo código do livro); os exemplos de C e de C++ do capítulo foram compilados e rodados antes de entrar. **Bug achado e corrigido** ao medir para a seção 28.4 (item 38 do REVISAO): uma lista do C++ para a Cinza era quadrática (a reserva exata a cada bloco do lote) — 1 milhão de `f64`, 806 → 26 ms; teste `extensoes/app_sdk/rb_lista_grande_volta`. A Parte V vai do 24 ao 28; o glossário ganhou "ABI das extensões"; o README do livro cobre a 0.10. |
| 2026-12-04 | O capítulo 27, "Extensões em C++" (Q15, fase 4): quando escrever uma extensão, o `cinza ext init` e o `cinza ext build`, o contrato (`extern fn`, `extern class`), o SDK em C++ (a tabela dos tipos, as coleções sem copiar, os erros, as classes), o `requer ... nativo` e a entrega; o programa do capítulo é a extensão `estat`. Os exemplos que dependem de uma extensão compilada são ilustrativos (a suíte não compila C++ a partir do livro: a extensão de teste do SDK fica em `tests/extensoes/sdk`); o erro de uma `extern fn` fora de um projeto nativo roda na suíte. A Parte V passa a ir do 24 ao 27; o glossário ganhou "Extensão" e "`extern`". |
| 2026-11-25 | Revisão externa do plano: entram a regra editorial do porquê, objetivos e pré-requisitos por capítulo, o mapa do sistema de tipos (cap. 2), o caminho da compilação e o diagnóstico (cap. 24), C++ e C# no apêndice F. |
