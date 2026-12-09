# Apêndice D. Referência rápida da biblioteca

Todas as funções da biblioteca, cada uma com a assinatura e uma linha. Os detalhes — os erros que
cada uma lança, os casos de borda — estão no [capítulo 6 da spec](../spec/06-biblioteca.md), e os
exemplos, nos capítulos do livro indicados em cada módulo.

Nas assinaturas, **`número`** é qualquer tipo numérico, **`inteiro`** é `i32` ou `i64`,
**`flutuante`** é `f32` ou `f64`, **`comparável`** é um número ou `string`, e **`T`** é qualquer
tipo. Os colchetes marcam um argumento opcional: `exit([inteiro codigo])`. Posições, tamanhos e
contagens são `i32`; os instantes de `Time` e os tamanhos de arquivo, `i64`. O que pode faltar
devolve um opcional (`find` → `i32?`).

## D.1 As embutidas

Sem `import`, em qualquer arquivo (capítulo 5):

| Função | O que faz |
|---|---|
| `print(valores...)` | escreve os valores, de qualquer tipo, separados por um espaço, e pula linha |
| `printf("texto")` | escreve o texto com as expressões `{...}` substituídas e pula linha |
| `format("texto") -> string` | o mesmo texto do `printf`, devolvido em vez de escrito |
| `input(string prompt) -> string?` | escreve o `prompt` e lê uma linha da entrada; no fim da entrada, `null` |
| `range(inteiro ini, inteiro fim) -> list<inteiro>` | os inteiros de `ini` (inclusive) até `fim` (exclusive) |
| `range(inteiro ini, inteiro fim, inteiro passo) -> list<inteiro>` | idem, de `passo` em `passo` (negativo: para baixo) |
| `type(x) -> type` | o tipo de `x` |
| `exit([inteiro codigo])` | encerra o programa com o código de saída (padrão `0`) |
| `pause([string mensagem])` | espera o Enter (só num terminal), para a janela não fechar no fim do programa |

## D.2 Os métodos

Chamados no próprio valor, sem `import` (capítulos 6, 7 e 8):

| Na lista | O que faz |
|---|---|
| `l.size()` | o número de elementos |
| `l.add(x)` | acrescenta `x` ao fim |
| `l.remove(i)` | remove o elemento do índice `i` |
| `l.has(i)` | `true` se `i` é um índice válido |
| `l[i]` | o elemento do índice `i` |

| No dict | O que faz |
|---|---|
| `d.size()` | o número de entradas |
| `d.add({k, v})` | insere ou substitui |
| `d.remove(k)` | remove a chave |
| `d.has(k)` | `true` se a chave existe |
| `d.keys()`, `d.values()` | as chaves e os valores, na ordem de inserção |
| `d[k]` | o valor da chave, que precisa existir (`KeyError`) |

| No texto | O que faz |
|---|---|
| `s.size()` | o número de caracteres |
| `s[i]` | o caractere do índice `i` (negativo conta do fim) |
| `s[ini:fim]`, `s[ini:fim:passo]` | o trecho (`s[::-1]` inverte) |

## D.3 Os módulos

Cada módulo se importa pelo nome (`import Strings;`) e se usa pelo apelido (`Strings.trim(s)`, ou
`st.trim(s)` com `import Strings as st;`).

### `Strings`

Texto: buscar, cortar, trocar, montar e testar. Strings são imutáveis: toda função devolve um texto
novo. Capítulo 6.

**Buscar**

| Função | O que faz |
|---|---|
| `contains(string s, string trecho) -> bool` | `true` se `trecho` aparece em `s` |
| `starts_with(string s, string prefixo) -> bool`, `ends_with(...)` | `true` se `s` começa / termina com o trecho |
| `find(string s, string trecho) -> i32?` | índice da primeira ocorrência, ou `null` |
| `find_last(string s, string trecho) -> i32?` | índice da última ocorrência, ou `null` |
| `find_from(string s, string trecho, i64 inicio) -> i32?` | como `find`, a partir do índice `inicio` |
| `positions(string s, string trecho) -> list<i32>` | os índices de todas as ocorrências, sem sobreposição (as que o `count` conta) |
| `count(string s, string trecho) -> i32` | ocorrências sem sobreposição (`count("aaaa", "aa")` = `2`) |

**Partes**

| Função | O que faz |
|---|---|
| `char_at(string s, i64 i) -> string` | o caractere do índice `i` (`IndexError` se inválido) |
| `substr(string s, i64 inicio, i64 tamanho) -> string` | `tamanho` caracteres a partir de `inicio` |
| `slice(string s, i64 ini, i64 fim) -> string` | de `ini` até `fim` (exclusive) |
| `left(string s, i64 n) -> string`, `right(...)` | os `n` primeiros / últimos caracteres |
| `chars(string s) -> list<string>` | os caracteres, um por elemento |
| `split(string s, string sep) -> list<string>` | partes separadas por `sep` |
| `lines(string s) -> list<string>` | as linhas, sem o fim de linha (`\n` ou `\r\n`) |
| `words(string s) -> list<string>` | as palavras, separadas por qualquer espaço em branco, sem partes vazias |

**Limpar e trocar**

| Função | O que faz |
|---|---|
| `trim(string s) -> string` | sem espaço em branco no início e no fim |
| `trim_start(string s) -> string`, `trim_end(...)` | só no início / só no fim |
| `replace(string s, string de, string para) -> string` | troca todas as ocorrências |
| `replace_first(string s, string de, string para) -> string` | troca só a primeira |
| `remove(string s, string trecho) -> string` | apaga todas as ocorrências |

**Montar**

| Função | O que faz |
|---|---|
| `join(list<string> partes, string sep) -> string` | as partes unidas por `sep` |
| `repeat(string s, i64 n) -> string` | `s` repetido `n` vezes |
| `reverse(string s) -> string` | os caracteres em ordem inversa |
| `pad_left(string s, i64 largura[, string p]) -> string` | completa à esquerda com `p` (padrão: espaço) até `largura` |
| `pad_right(string s, i64 largura[, string p]) -> string` | idem, à direita |
| `center(string s, i64 largura[, string p]) -> string` | idem, dos dois lados (a sobra ímpar fica à direita) |
| `fixed(flutuante x, i64 casas) -> string` | o número com exatamente `casas` casas decimais (`"2.50"`) |

**Maiúsculas e minúsculas**

| Função | O que faz |
|---|---|
| `upper(string s) -> string`, `lower(...)` | maiúsculas / minúsculas (`ação` → `AÇÃO`) |
| `capitalize(string s) -> string` | a primeira letra maiúscula, o resto minúsculo |
| `title(string s) -> string` | cada palavra com a primeira letra maiúscula |

**Testar**

| Função | O que faz |
|---|---|
| `is_empty(string s) -> bool` | `true` se não tem caracteres |
| `is_digit(string s) -> bool` | só dígitos `0`–`9` (`"-1"` não é) |
| `is_alpha(string s) -> bool`, `is_alnum(...)` | só letras / só letras e dígitos |
| `is_space(string s) -> bool` | só espaço em branco |
| `is_upper(string s) -> bool`, `is_lower(...)` | tem letras, todas maiúsculas / minúsculas (`"ABC 1"` é maiúsculo) |

**Caracteres e comparação**

| Função | O que faz |
|---|---|
| `ord(string c) -> i32` | o código Unicode de um único caractere (`ord("A")` = `65`) |
| `chr(i64 n) -> string` | o caractere do código Unicode `n` |
| `equals_ignore_case(string a, string b) -> bool` | iguais sem diferenciar maiúsculas de minúsculas |
| `compare(string a, string b) -> i32` | `-1`, `0` ou `1`, na ordem de `<` entre strings |

### `Files`

Arquivos e pastas; cada função faz a operação inteira (não há "abrir" e "fechar"). Capítulo 20.

**Ler e gravar**

| Função | O que faz |
|---|---|
| `read(string caminho) -> string` | o conteúdo inteiro do arquivo |
| `lines(string caminho) -> list<string>` | as linhas, sem o fim de linha (`\n` ou `\r\n`) |
| `write(string caminho, string conteudo)` | grava o arquivo, substituindo o conteúdo anterior |
| `append(string caminho, string conteudo)` | acrescenta ao fim |
| `write_lines(string caminho, list<string> linhas)` | grava cada linha seguida de `\n` |
| `append_line(string caminho, string linha)` | acrescenta a linha seguida de `\n` |
| `read_bytes(string caminho) -> list<i32>` | o conteúdo como bytes, de `0` a `255`, sem interpretar como texto |
| `write_bytes(string caminho, list<inteiro> bytes)` | grava os bytes, substituindo o conteúdo anterior |

**Consultar**

| Função | O que faz |
|---|---|
| `exists(string caminho) -> bool` | `true` se existe (arquivo ou pasta) |
| `is_file(string caminho) -> bool` | `true` se é um arquivo |
| `is_dir(string caminho) -> bool` | `true` se é uma pasta |
| `size(string caminho) -> i64` | tamanho do arquivo em **bytes** (não em caracteres) |

**Arquivos e pastas**

| Função | O que faz |
|---|---|
| `copy(string origem, string destino, bool substituir)` | copia um arquivo |
| `move(string origem, string destino, bool substituir)` | move ou renomeia um arquivo ou uma pasta |
| `delete(string caminho)` | apaga um arquivo (uma pasta é erro) |
| `make_dir(string caminho)` | cria a pasta e as intermediárias |
| `list_dir(string caminho) -> list<string>` | os nomes do que há na pasta, em ordem alfabética |
| `delete_dir(string caminho)` | apaga uma pasta **vazia** |
| `delete_tree(string caminho)` | apaga uma pasta e todo o seu conteúdo (um link dentro dela sai sem entrar nele) |
| `current_dir() -> string` | a pasta em que o programa foi executado (caminho completo) |
| `modified(string caminho) -> i64` | o instante da última modificação (um instante de `Time`) |

**Caminhos**

| Função | O que faz |
|---|---|
| `join(string a, string b) -> string` | `a` e `b` unidos por `/` (`b` absoluto substitui `a`) |
| `name(string caminho) -> string` | o último componente: `"dados/a.txt"` → `"a.txt"` |
| `extension(string caminho) -> string` | a extensão com o ponto: `"a.tar.gz"` → `".gz"` |
| `parent(string caminho) -> string` | o caminho sem o último componente: `"dados/a.txt"` → `"dados"` |
| `absolute(string caminho) -> string` | o caminho completo, com `.` e `..` resolvidos |

### `Math`

Matemática. As constantes, em `f64`: `pi`, `e` e `tau` (2π). Capítulo 21.

**Potências, raízes e logaritmos**

| Função | O que faz |
|---|---|
| `sqrt(flutuante x) -> flutuante` | raiz quadrada |
| `cbrt(flutuante x) -> flutuante` | raiz cúbica (aceita negativos: `cbrt(-8.ff)` = `-2`) |
| `pow(flutuante b, flutuante x) -> flutuante` | `b` elevado a `x` |
| `exp(flutuante x) -> flutuante` | *e* elevado a `x` |
| `log(flutuante x) -> flutuante` | logaritmo natural |
| `log10(flutuante x) -> flutuante`, `log2(...)` | logaritmo na base 10 / na base 2 |
| `log_base(flutuante x, flutuante base) -> flutuante` | logaritmo na base dada |
| `hypot(flutuante x, flutuante y) -> flutuante` | √(x² + y²), sem estourar no meio do cálculo |

**Trigonometria**

| Função | O que faz |
|---|---|
| `sin`, `cos`, `tan(flutuante x) -> flutuante` | seno, cosseno, tangente |
| `asin`, `acos(flutuante x) -> flutuante` | arco seno e arco cosseno |
| `atan(flutuante x) -> flutuante` | arco tangente |
| `atan2(flutuante y, flutuante x) -> flutuante` | ângulo do ponto (x, y), de -π a π (note a ordem: `y` primeiro) |
| `sinh`, `cosh`, `tanh(flutuante x) -> flutuante` | funções hiperbólicas |
| `degrees(flutuante rad) -> flutuante`, `radians(flutuante graus)` | conversão entre radianos e graus |

**Arredondamento**

| Função | O que faz |
|---|---|
| `floor(flutuante x) -> i64` | maior inteiro ≤ `x` |
| `ceil(flutuante x) -> i64` | menor inteiro ≥ `x` |
| `round(flutuante x) -> i64` | inteiro mais próximo |
| `trunc(flutuante x) -> i64` | corta as casas, em direção ao zero (`-2.7` → `-2`) |
| `round_to(flutuante x, i64 casas) -> flutuante` | arredonda para `casas` casas decimais (metade se afasta do zero) |

**Inteiros e sinais**

| Função | O que faz |
|---|---|
| `abs(número x) -> número` | valor absoluto |
| `sign(número x) -> i32` | `-1`, `0` ou `1` |
| `min(número a, número b) -> número`, `max(...)` | o menor / o maior (para uma lista, `Lists`) |
| `clamp(número x, número min, número max) -> número` | `x` limitado ao intervalo |
| `gcd(inteiro a, inteiro b) -> inteiro`, `lcm(...)` | máximo divisor comum / mínimo múltiplo comum, sempre ≥ 0 |
| `is_even(inteiro n) -> bool`, `is_odd(...)` | par / ímpar |
| `factorial(i64 n) -> i64` | n! |
| `is_prime(i64 n) -> bool` | `true` se `n` é primo |

**Ponto flutuante**

| Função | O que faz |
|---|---|
| `is_close(flutuante a, flutuante b) -> bool` | iguais a menos do erro de arredondamento |

### `Random`

Números e escolhas aleatórias. Capítulo 21.

| Função | O que faz |
|---|---|
| `seed(i64 s)` | reinicia o gerador |
| `i32(i32 a, i32 b) -> i32` | inteiro de `a` até `b`, **os dois inclusive** |
| `i64(i64 a, i64 b) -> i64` | idem, em `i64` |
| `f64() -> f64` | de `0.0` (inclusive) até `1.0` (exclusive) |
| `f64_range(f64 a, f64 b) -> f64` | de `a` (inclusive) até `b` (exclusive) |
| `bool() -> bool` | `true` ou `false`, com a mesma chance |
| `chance(f64 p) -> bool` | `true` com probabilidade `p`, de `0` (nunca) a `1` (sempre) |
| `gauss(f64 media, f64 desvio) -> f64` | distribuição normal |
| `choice(list<T> l) -> T` | um elemento de `l` |
| `choices(list<T> l, i64 k) -> list<T>` | `k` sorteios **com** repetição (`k` pode passar do tamanho) |
| `sample(list<T> l, i64 k) -> list<T>` | `k` elementos de posições **distintas**, em ordem aleatória |
| `shuffle(list<T> l)` | embaralha `l` no lugar |

### `Convert`

Texto para número sem exceção (com `null`), e as bases numéricas. Capítulo 21.

| Função | O que faz |
|---|---|
| `to_i32(string s) -> i32?`, `to_i64(...) -> i64?`, `to_f32(...) -> f32?`, `to_f64(...) -> f64?` | o número do texto, como no `cast<T>(s)`, ou `null` se o texto não for aceito |
| `to_bool(string s) -> bool?` | `true` ou `false` para `"true"` e `"false"` |

**Bases numéricas**

| Função | O que faz |
|---|---|
| `to_base(i64 n, i64 base) -> string` | `n` na base dada, de 2 a 36 (senão `ValueError`), em minúsculas |
| `to_hex(i64 n) -> string`, `to_binary(...)`, `to_octal(...)` | atalhos para as bases 16, 2 e 8 |
| `from_base(string s, i64 base) -> i64` | o inverso: sinal opcional e dígitos da base (maiúsculas ou minúsculas) |

**Codificações** (o texto da Cinza é sempre UTF-8)

| Função | O que faz |
|---|---|
| `from_bytes(list<inteiro> bytes, string codificacao) -> string` | o texto dos bytes, em `"utf-8"`, `"windows-1252"` ou `"iso-8859-1"` |
| `to_bytes(string s, string codificacao) -> list<i32>` | o inverso |

### `Lists`

Funções de lista. Os métodos (`size`, `add`, `remove`, `has`) estão na seção D.2. Capítulo 7.

**Ordenar**

| Função | O que faz |
|---|---|
| `sort(list<comparável> l)` | ordena `l` no lugar, em ordem crescente |
| `sort_desc(list<comparável> l)` | idem, em ordem decrescente |
| `sort_by(list<T> l, list<comparável> chaves)` | ordena `l` no lugar pela chave da **mesma posição** |
| `sort_by_desc(list<T> l, list<comparável> chaves)` | idem, da maior chave para a menor |
| `sorted(list<comparável> l) -> list<comparável>` | **nova** lista ordenada |
| `reverse(list<T> l)` | inverte `l` no lugar |
| `reversed(list<T> l) -> list<T>` | **nova** lista invertida |

**Estatística**

| Função | O que faz |
|---|---|
| `sum(list<número> l) -> número` | soma, no tipo dos elementos |
| `product(list<número> l) -> número` | produto |
| `average(list<número> l) -> f64` | média |
| `min(list<comparável> l) -> comparável`, `max(...)` | o menor / o maior (o primeiro, se houver empate) |

**Buscar**

| Função | O que faz |
|---|---|
| `contains(list<T> l, T x) -> bool` | `true` se algum elemento é igual a `x` |
| `index_of(list<T> l, T x) -> i32?` | índice do primeiro elemento igual a `x`, ou `null` |
| `last_index_of(list<T> l, T x) -> i32?` | índice do último, ou `null` |
| `count(list<T> l, T x) -> i32` | quantos elementos são iguais a `x` |
| `first(list<T> l) -> T`, `last(...)` | o primeiro / o último elemento |
| `is_empty(list<T> l) -> bool` | `true` se não tem elementos |

**Alterar no lugar**

| Função | O que faz |
|---|---|
| `insert(list<T> l, i64 i, T x)` | insere `x` na posição `i`, de `0` ao tamanho (no tamanho = acrescentar) |
| `pop(list<T> l) -> T` | remove e devolve o último |
| `remove_value(list<T> l, T x)` | remove o primeiro elemento igual a `x` |
| `clear(list<T> l)` | remove todos os elementos |
| `extend(list<T> l, list<T> outra)` | acrescenta os elementos de `outra` ao fim de `l` (`outra` pode ser `l`) |
| `swap(list<T> l, i64 i, i64 j)` | troca dois elementos de lugar (`IndexError` se um índice for inválido) |

**Listas novas**

| Função | O que faz |
|---|---|
| `slice(list<T> l, i64 ini, i64 fim) -> list<T>` | os elementos de `ini` até `fim` (exclusive) |
| `concat(list<T> a, list<T> b) -> list<T>` | os elementos de `a` seguidos dos de `b` |
| `copy(list<T> l) -> list<T>` | uma cópia rasa |
| `unique(list<T> l) -> list<T>` | sem repetidos, mantendo a primeira ocorrência e a ordem |
| `repeat(T x, i64 n) -> list<T>` | `n` cópias de `x` |

### `Dicts`

Funções de dicionário, na ordem de inserção. Os métodos estão na seção D.2. Capítulo 8.

**Ler**

| Função | O que faz |
|---|---|
| `get(dict<K, V> d, K chave) -> V?` | o valor da chave, ou `null` se ela não existir |
| `contains_value(dict<K, V> d, V v) -> bool` | `true` se alguma chave tem o valor `v` |
| `keys_of(dict<K, V> d, V v) -> list<K>` | as chaves com o valor `v`, na ordem do dict (nenhuma: `[]`) |
| `items(dict<K, V> d) -> list<pair<K, V>>` | as entradas como pares, na ordem do dict |
| `is_empty(dict<K, V> d) -> bool` | `true` se não tem entradas |

**Alterar no lugar**

| Função | O que faz |
|---|---|
| `update(dict<K, V> d, dict<K, V> outra)` | as entradas de `outra` entram em `d` |
| `pop(dict<K, V> d, K chave) -> V` | remove a chave e devolve o valor dela |
| `clear(dict<K, V> d)` | remove todas as entradas |

**Criar**

| Função | O que faz |
|---|---|
| `merge(dict<K, V> a, dict<K, V> b) -> dict<K, V>` | **novo** dict com as entradas dos dois |
| `copy(dict<K, V> d) -> dict<K, V>` | uma cópia rasa |
| `from_lists(list<K> chaves, list<V> valores) -> dict<K, V>` | a chave `i` com o valor `i` |
| `from_pairs(list<pair<K, V>> pares) -> dict<K, V>` | um dict dos pares |
| `invert(dict<K, V> d) -> dict<V, K>` | os valores viram as chaves |

### `Env`

As variáveis de ambiente, só para ler. Capítulo 20.

| Função | O que faz |
|---|---|
| `get(string nome) -> string?` | o valor da variável, ou `null` se ela não existir |
| `all() -> dict<string, string>` | todas as variáveis, por nome |

### `Process`

Rodar outro programa, sem shell. Capítulo 20.

| Função | O que faz |
|---|---|
| `run(string programa[, list<string> args]) -> i32` | roda o programa, que escreve direto no terminal |
| `capture(string programa[, list<string> args]) -> pair<i32, string>` | roda o programa e devolve o código de saída e a saída padrão (`first` e `second`) |

### `Regex`

Expressões regulares, com tempo linear para qualquer padrão. O texto vem primeiro e o padrão depois;
numa string, `\d` se escreve `"\\d"`. A sintaxe dos padrões está no capítulo 22.

| Função | O que faz |
|---|---|
| `matches(string s, string padrao) -> bool` | `true` se o padrão casa o texto **inteiro** |
| `contains(string s, string padrao) -> bool` | `true` se casa em algum lugar |
| `find(string s, string padrao) -> i32?` | o índice da primeira ocorrência, ou `null` |
| `find_all(string s, string padrao) -> list<string>` | todas as ocorrências, sem sobreposição |
| `count(string s, string padrao) -> i32` | quantas ocorrências |
| `groups(string s, string padrao) -> list<string?>` | a primeira ocorrência (`[0]`) e os seus grupos |
| `groups_all(string s, string padrao) -> list<list<string?>>` | o mesmo, para cada ocorrência |
| `named(string s, string padrao) -> dict<string, string?>` | os grupos com nome da primeira ocorrência (o que não participou, `null`) |
| `replace_all(string s, string padrao, string troca) -> string` | troca cada ocorrência |
| `replace_first(string s, string padrao, string troca) -> string` | troca só a primeira |
| `split(string s, string padrao) -> list<string>` | as partes entre as ocorrências |
| `escape(string s) -> string` | o texto como padrão literal (`escape("1+1")` → `"1\\+1"`) |
| `is_valid(string padrao) -> bool` | `true` se o padrão é válido |

### `Json`

Ler e gravar JSON. Um valor é um `Json.Value`, e o tipo dele, um `Json.Kind` (`Null`, `Bool`,
`Number`, `Text`, `List`, `Object`). Capítulo 22.

**Criar e ler**

| Função | O que faz |
|---|---|
| `parse(string texto) -> Value` | o valor JSON do texto; texto inválido lança `ValueError` com a linha e a coluna |
| `null_value() -> Value` | o `null` |
| `from_bool(bool b) -> Value`, `from_i64(i64 n)`, `from_f64(f64 x)`, `from_text(string s)` | um valor de cada tipo |
| `new_list() -> Value`, `new_object() -> Value` | uma lista e um objeto vazios |
| `new Value(Kind k, string texto)` | o valor do tipo `k`, a partir do texto dele |

**Métodos de `Value`**

| Função | O que faz |
|---|---|
| `kind() -> Kind`, `is_null() -> bool` | o tipo do valor |
| `as_bool() -> bool`, `as_text() -> string` | o valor de um `Bool` / de um `Text` |
| `as_f64() -> f64` | o número, o mais próximo em `f64` |
| `as_i64() -> i64` | o número inteiro, exato em toda a faixa de `i64` |
| `size() -> i32` | os elementos de uma lista ou as chaves de um objeto |
| `at(i64 i) -> Value`, `items() -> list<Value>`, `add(Value v)` | lista: o elemento `i`, todos, acrescentar no fim |
| `get(string k) -> Value?` | objeto: o valor da chave, ou `null` se ela não existir |
| `field(string k) -> Value` | objeto: o valor da chave, que precisa existir (sem ela, `KeyError`) |
| `keys() -> list<string>`, `set(string k, Value v)`, `remove(string k)` | objeto: as chaves (na ordem em que entraram), gravar, apagar |
| `to_text() -> string` | o JSON compacto |
| `to_text_pretty(i64 recuo) -> string` | o JSON com uma entrada por linha e `recuo` espaços por nível |

### `Time`

Datas e horas. Um instante é um `i64`: segundos desde 1970 em UTC; as funções sem `_utc` usam o fuso
do computador. Capítulo 23.

**Relógio**

| Função | O que faz |
|---|---|
| `now() -> i64` | o instante atual |
| `clock() -> i64` | milissegundos de um relógio que só avança, para medir duração |
| `sleep(i64 ms)` | espera `ms` milissegundos |

**Montar e desmontar**

| Função | O que faz |
|---|---|
| `make(i64 ano, i64 mes, i64 dia[, i64 hora, i64 minuto, i64 segundo]) -> i64` | o instante da data local |
| `year(i64 t) -> i64`, `month`, `day`, `hour`, `minute`, `second` | as partes de `t` |
| `weekday(i64 t) -> i64` | o dia da semana: `1` = segunda ... `7` = domingo |
| `day_of_year(i64 t) -> i64` | de `1` a `366` |
| `make_utc(...)`, `year_utc(i64 t)`, `month_utc`, ..., `day_of_year_utc` | as mesmas, em UTC |

**Texto**

| Função | O que faz |
|---|---|
| `format(i64 t, string padrao) -> string` | o instante como texto, no padrão (`"dd/MM/yyyy HH:mm"`) |
| `parse(string texto, string padrao) -> i64` | o instante do texto, que precisa casar exatamente com o padrão |
| `format_utc(...)`, `parse_utc(...)` | as mesmas, em UTC |

**Contas e calendário**

| Função | O que faz |
|---|---|
| `add_days(i64 t, i64 n) -> i64`, `add_hours`, `add_minutes`, `add_seconds` | `t` mais `n` dias, horas, minutos ou segundos |
| `days_between(i64 a, i64 b) -> i64` | os dias de calendário de `a` até `b` |
| `is_leap_year(i64 ano) -> bool` | ano bissexto |
| `days_in_month(i64 ano, i64 mes) -> i64` | dias do mês (`28` a `31`) |
