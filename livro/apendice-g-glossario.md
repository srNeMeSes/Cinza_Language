# Apêndice G. Glossário

Os termos da linguagem e do livro, em ordem alfabética, com o capítulo onde aparecem com mais
detalhe.

**ABI das extensões.** A fronteira em C entre a runtime da Cinza e uma extensão
(`cinza/extensao.h`): a função `cz_extensao_1`, a descrição das funções e classes, o host e o
`CzValor`. O SDK em C++ é escrito em cima dela. (Capítulo 28.)

**Alargamento.** A passagem automática de um número para um tipo maior da mesma família, onde nada
se perde: um `i32` vale onde se espera um `i64`, um `f32` onde se espera um `f64`. O contrário pede
`cast`. (Capítulo 2.)

**Apelido.** O nome pelo qual um módulo importado é usado no arquivo: o último trecho do caminho
(`import modelo.tarefa;` → `tarefa.nova(...)`) ou o que vem depois do `as`
(`import modelo.tarefa as t;`). (Capítulo 18.)

**Argumento.** O valor passado a uma função na chamada: em `soma(1, 2)`, `1` e `2`. (Capítulo 5.)

**Argumento de tipo.** O tipo que ocupa o lugar de um parâmetro de tipo: em `Pilha[i32]`, o `i32`.
Numa chamada de função genérica, quase sempre é deduzido dos argumentos. (Capítulos 16 e 17.)

**Assinatura.** O nome de uma função, os tipos dos parâmetros e o tipo do retorno:
`fn area() -> f64`. Uma interface é feita de assinaturas. (Capítulos 5 e 13.)

**Bloco.** Instruções entre `{` e `}`. O corpo de toda função, `if`, laço e `try` é um bloco, e uma
variável declarada nele vale até o `}`. (Capítulo 4.)

**`cast`.** A conversão explícita entre os números, e de e para texto: `cast<f64>(n)`,
`cast<i32>("42")`. Um valor que não cabe, ou um texto que não é número, é erro. (Capítulo 2.)

**Campo.** Um dado guardado em cada struct ou objeto: `string titulo;`. Num struct, todos são
públicos; numa classe, todos são privados. (Capítulos 9 e 12.)

**Campo obrigatório.** Um campo sem valor inicial (que não seja lista, dicionário ou opcional): o
construtor precisa atribuí-lo, ou quem cria o struct precisa informá-lo. (Capítulos 9 e 12.)

**`cinza`.** O comando que roda um programa: compila pelo `cinzac`, guarda o executável num cache e
o roda; também formata (`cinza fmt`), cria projetos (`cinza init`) e gerencia pacotes
(`cinza add`). (Capítulos 1, 18, 19, 24 e 25.)

**`cinzac`.** O compilador: gera um executável que roda sem a Cinza instalada (`-O2` com o
otimizador). (Capítulo 24.)

**Classe.** Um tipo com campos privados e métodos; os objetos dela são compartilhados, não
copiados. Não há herança. (Capítulo 12.)

**Código de saída.** O número que um programa devolve ao terminar: `0` deu certo; outro valor, algo
falhou. `exit(n)` escolhe; um erro não capturado sai com `1`. (Capítulos 5 e 25.)

**Compartilhado.** Um valor que, atribuído ou passado adiante, continua sendo o mesmo: listas,
dicionários e objetos. Mudar por um nome muda o que todos os nomes veem. Compare com **cópia**.
(Capítulos 7 e 12.)

**`const`.** Uma variável que não muda depois de criada; no nível de cima, a única forma de um valor
global. Uma lista `const` é **somente leitura** por esse nome — não imutável: quem a tiver por outro
nome pode mudá-la. Uma função `-> const T` devolve o valor como const. (Capítulo 15.)

**Construtor.** O bloco que roda ao criar um objeto (`new Conta(...)`), com o nome da classe,
dentro do `pub { }`; atribui os campos obrigatórios. (Capítulo 12.)

**Cópia.** Um valor que, atribuído ou passado adiante, vira outro, independente: números, textos,
`bool`, enums, pares e structs. Compare com **compartilhado**. (Capítulos 2 e 9.)

**Cópia rasa.** A cópia de um struct: os campos são copiados um a um, mas um campo que é lista,
dicionário ou objeto continua apontando para o mesmo. (Capítulo 9.)

**`czm.lock`.** O arquivo que trava a versão exata (o commit) de cada pacote do projeto, para todos
usarem os mesmos. (Capítulo 19.)

**`czm.mod`.** O arquivo que marca a raiz de um projeto: o nome dele, a versão da Cinza e os
pacotes de que depende. (Capítulos 18 e 19.)

**Declaração.** O que dá nome a algo: uma variável (`i32 x = 1;`), uma função, um tipo, um erro.
No nível de cima de um arquivo só há declarações. (Capítulo 2.)

**Dedução.** O compilador descobrir sozinho um tipo: o de `var x = 1` (`i32`), ou o argumento de
tipo de uma função genérica a partir dos argumentos. (Capítulos 2 e 16.)

**Dicionário (`dict`).** Uma coleção de pares chave → valor, na ordem em que as chaves entraram.
(Capítulo 8.)

**Embutida.** Uma função disponível sem `import`: `print`, `printf`, `format`, `input`, `range`,
`type`, `exit` e `pause`. Não é palavra reservada. (Capítulo 5.)

**Enum.** Um tipo com um conjunto fixo de nomes (`enum Cor { Vermelho, Verde }`), sem número por
trás. (Capítulo 10.)

**Erro (tipo de).** O tipo de uma exceção: os da linguagem (`ValueError`, `IndexError`...) e os do
programa, declarados com `error Nome;`. Todos descendem de `Error`. (Capítulo 14.)

**Escopo.** A parte do programa onde um nome vale: uma variável vale do ponto em que é declarada até
o fim do bloco dela. (Capítulo 4.)

**Estável (ordenação).** Uma ordenação que mantém, entre os elementos de mesma chave, a ordem que
eles tinham. As da Cinza são estáveis. (Capítulo 7.)

**Exceção.** Um erro lançado com `throw` (ou pela linguagem), que sobe pelas chamadas até um
`except` do tipo dele — ou até o fim do programa, com o stack trace. (Capítulo 14.)

**Executável.** O arquivo que o `cinzac` gera (`prog.exe`): roda sozinho, sem a Cinza.
(Capítulo 24.)

**Expressão.** O que tem um valor: `1 + 2`, `nome`, `soma(a, b)`, `x else 0`. Compare com
**instrução**. (Capítulo 3.)

**Extensão.** Uma biblioteca em C++ que implementa funções e classes para a Cinza, declaradas num
contrato com `extern fn` e `extern class`; criada com `cinza ext init`, compilada com `cinza ext
build`. Quem a usa marca o pacote com `nativo` no `requer`. (Capítulo 27.)

**`extern`.** A palavra das declarações implementadas por uma extensão em C++: `extern fn`, sem
corpo, e `extern class`, sem campos. (Capítulo 27.)

**Família numérica.** Os inteiros (`i32`, `i64`) e os de ponto flutuante (`f32`, `f64`). Numa conta,
as famílias não se misturam sem `cast`. (Capítulo 2.)

**Fatia.** Um trecho de um texto: `s[1:4]`, `s[::-1]`. (Capítulo 6.)

**Filtro.** No livro, um objeto que diz se aceita um elemento: a interface `Filtro[T]` do `tarefas`.
(Capítulos 13 e 17.)

**`finally`.** O bloco de um `try` que roda sempre, com erro ou sem: o lugar de deixar as coisas em
ordem. (Capítulo 14.)

**Formatador.** O `cinza fmt`, que reescreve o código no estilo da Cinza (o recuo e os espaços), sem
mudar o que o programa faz. (Capítulo 25.)

**Genérico.** Uma função ou um tipo escrito uma vez para vários tipos, com parâmetros de tipo entre
colchetes: `fn maior[T](...)`, `class Pilha[T]`. É conferido em cada uso. (Capítulos 16 e 17.)

**Identidade.** A igualdade de objetos de classe: `a == b` é `true` só se forem o mesmo objeto.
Compare com **igualdade estrutural**. (Capítulo 12.)

**IEEE 754.** A norma dos números de ponto flutuante (`f32`, `f64`), a mesma de quase todas as
linguagens: por isso `0.1ff + 0.2ff` dá `0.30000000000000004`. (Capítulos 2 e 21.)

**Igualdade estrutural.** A igualdade de listas, dicionários, pares e structs: iguais se o conteúdo
for igual. (Capítulos 7 e 9.)

**`import`.** A linha que traz um módulo para o arquivo: um da biblioteca (`import Math;`) ou do
projeto (`import modelo.tarefa;`). (Capítulo 18.)

**Instante.** Um momento no tempo, num `i64`: os segundos desde 1970, em UTC. (Capítulo 23.)

**Instrução.** O que faz algo: uma declaração, uma atribuição, um `if`, um laço, um `return`. A
atribuição é uma instrução, não uma expressão. (Capítulo 3.)

**Interface.** Um conjunto de assinaturas que uma classe declara cumprir
(`class Quadrado : Forma`); uma variável do tipo da interface aceita qualquer classe que a cumpra.
(Capítulo 13.)

**Interpolação.** Os valores dentro de um texto, entre chaves: `printf("{nome} tem {idade} anos")`.
(Capítulo 6.)

**Laço.** Uma repetição: `while` (enquanto a condição valer) e `for` (para cada elemento de uma
coleção). (Capítulo 4.)

**Lista (`list`).** Uma sequência de valores do mesmo tipo, com índices de `0` a `size() - 1`.
(Capítulo 7.)

**Literal.** Um valor escrito direto no código: `42`, `1.5ff`, `"oi"`, `true`, `[1, 2]`. (Capítulo 2.)

**LLVM.** A infraestrutura de compiladores (a mesma do Clang, do Rust e do Swift) que o `cinzac`
usa para otimizar e gerar código de máquina. (Capítulo 24.)

**`main`.** A função onde o programa começa: `fn main()` ou `fn main(list<string> args)`.
(Capítulos 1 e 5.)

**Método.** Uma função de uma classe, chamada num objeto: `conta.deposita(10)`. Os de fora do
`pub { }` são privados. (Capítulo 12.)

**Módulo.** Um arquivo `.cinza` do projeto, com o nome na primeira linha (`module modelo.tarefa;`),
ou um módulo da biblioteca (`Math`, `Files`, `Json`...). (Capítulo 18.)

**Nível de cima.** O que está fora de qualquer função num arquivo: só declarações (funções, tipos,
erros e `const`). (Capítulo 5.)

**`null`.** A ausência de valor, que só cabe num opcional (`T?`). (Capítulo 11.)

**Objeto.** Um valor de uma classe, criado com `new`. (Capítulo 12.)

**Opcional (`T?`).** Um tipo que admite `null`, além dos valores de `T`. Antes de usar o valor, a
falta é resolvida com `else` ou com `if (T v = x)`. (Capítulo 11.)

**Pacote.** Um projeto Cinza publicado num repositório git, numa tag de versão, e usado por outro
projeto com `cinza add`. (Capítulo 19.)

**Par (`pair`).** Dois valores juntos, `{a, b}`, lidos com `.first` e `.second`. (Capítulo 8.)

**Parâmetro.** Uma variável de uma função que recebe o argumento da chamada: em `fn soma(i32 a,
i32 b)`, `a` e `b`. (Capítulo 5.)

**Parâmetro de tipo.** O nome no lugar de um tipo num genérico: o `T` de `fn maior[T](...)`.
(Capítulo 16.)

**Precedência.** Qual operador se aplica primeiro numa expressão: em `1 + 2 * 3`, o `*`.
(Capítulo 3 e apêndice B.)

**Privado.** O que só se usa de dentro: os campos de uma classe, os métodos fora do `pub { }`, e o
que um módulo não marca com `pub`. (Capítulos 12 e 18.)

**Projeto.** Uma pasta com um `czm.mod`, a raiz de onde os `import` partem. (Capítulo 18.)

**`pub`.** O que torna público: num módulo, uma declaração que outros módulos usam; numa classe, o
bloco dos métodos públicos e do construtor. (Capítulos 12 e 18.)

**Recursão.** Uma função que chama a si mesma. Mais de 2000 chamadas aninhadas é
`StackOverflowError`. (Capítulo 5.)

**`self`.** O objeto atual, dentro de um método ou do construtor: `self.saldo`. (Capítulo 12.)

**Somente leitura.** O que um `const` garante: por aquele nome, o valor não muda. (Capítulo 15.)

**Spec.** A especificação da linguagem, em `spec/`: a referência exata de cada regra, com exemplos
que rodam como testes.

**Stack trace.** A pilha de chamadas que aparece embaixo de um erro não capturado: as funções em
andamento, da mais interna (onde o erro aconteceu) até a `main`. (Capítulos 14 e 25.)

**Struct.** Um tipo só de dados, com campos públicos e sem métodos, copiado na atribuição.
(Capítulo 9.)

**Tag.** O nome de uma versão num repositório git (`v1.2.0`), pelo qual um pacote é usado.
(Capítulo 19.)

**Teste.** Um programa que confere outro e sai com o código 1 se algo falhou. (Capítulo 25.)

**Tipo.** O que um valor é, e o que se pode fazer com ele: `i32`, `string`, `list<i32>`, uma
classe. Todo valor da Cinza tem um tipo conhecido na compilação; `type(x)` o mostra. (Capítulo 2.)

**UTF-8.** A codificação dos textos da Cinza. Os índices e os tamanhos contam caracteres, não
bytes: `"ação".size()` é `4`. (Capítulo 6.)

**`var`.** No lugar do tipo numa declaração local, para o tipo vir do valor: `var x = 1;` é um
`i32`. Só com os tipos primitivos (números, `string`, `bool`). (Capítulo 2.)

**Variável.** Um nome para um valor, declarado com o tipo: `i32 total = 0;`. (Capítulo 2.)

**`void`.** O "tipo" de uma função que não devolve nada; só aparece como retorno, e pode ser
omitido. (Capítulo 5.)

**`yield`.** O valor que o bloco de um `else` dá à expressão: `string n = x else { yield "-"; };`.
(Capítulo 11.)
