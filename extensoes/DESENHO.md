# Extensões em C++ — desenho (Q15, fase 1)

Versão de revisão 2, 2026-12-03. **A fase 2 entrou no mesmo dia** (a seção 11 diz o que falta).
Este documento fecha os contratos antes do código. É a fase 1
do plano combinado com o autor (o modelo B, dinâmico; o contrato num `.cinza`; uma ABI em C
versionada com um SDK em C++ por cima; a marca `nativo` nos pacotes). As cinco escolhas que
ficaram abertas na revisão 1 foram decididas pelo autor no mesmo dia, todas como recomendado
(seção 12); onde o texto dizia **[decidir]**, agora diz **[decidido]**.

## 0. Objetivo e princípios

Qualquer pessoa que programe em C++ pode escrever uma biblioteca para a Cinza — uma ligação a uma
biblioteca C/C++ que já existe (SQLite, zlib, OpenCV) ou um trecho que precise de toda a
velocidade — e qualquer programa em Cinza pode usá-la com `import`, como um módulo comum.

1. **O contrato é um arquivo `.cinza`.** O semântico, o servidor de linguagem (o VS Code) e o
   livro leem as assinaturas dele, como as de qualquer módulo, **sem carregar código nativo**.
   Quem só usa uma extensão pronta não precisa de um compilador de C++ para analisar o projeto.
2. **A fronteira é uma ABI em C**, versionada, que não expõe nada de dentro do compilador (AST,
   CIR, LLVM) nem da runtime (`Value`, `CinzaList`). Do lado do autor, um **SDK em C++**, só de
   cabeçalhos, transforma funções e classes C++ comuns nessa ABI.
3. **Só tipos da Cinza atravessam.** Nenhum `std::string`, `std::vector`, exceção ou objeto C++
   cruza a fronteira; nenhuma memória é liberada do outro lado de quem a alocou.
4. **A disciplina da linguagem vale na fronteira.** O que o C++ registra é conferido contra o
   contrato ao carregar (a diferença é erro, com as duas assinaturas); um erro do C++ vira um erro
   da Cinza, com tipo, mensagem e a linha do programa; não há ponteiro nem `null` expostos ao
   programa; um `const` continua somente leitura do lado de lá.
5. **Usar código nativo é uma escolha explícita.** Ela fica escrita no `czm.mod` (`nativo`) e
   aparece na revisão de código: o código nativo roda com todos os privilégios do processo e pode
   quebrar as garantias de memória da linguagem.
6. **Os programas sem extensão não mudam**: continuam executáveis estáticos de um arquivo só.

## 1. O que a extensão não é

- **Não é JIT nem reflexão**: a Cinza compila antes de rodar (`cinza` compila num cache; `cinzac`
  gera o executável). A extensão é uma biblioteca dinâmica (`.dll`, `.so`) carregada na partida
  do programa.
- **Não há funções como valor** (decisão de filosofia, Q1c): o C++ não recebe funções da Cinza
  para chamar de volta. Uma extensão nunca chama código Cinza.
- **Não há threads chamando a runtime**: a runtime da Cinza não é segura entre threads. A
  extensão pode usar threads por dentro, mas só a thread da chamada fala com a runtime, e só
  durante a chamada.
- **Não há descarga**: a biblioteca fica carregada até o fim do processo.
- **macOS** não é alvo da Cinza; nada aqui o considera.

## 2. O que o programador Cinza vê

### 2.1 O contrato

```cinza
// geo.cinza — o contrato do pacote geo; a implementação é C++ (geo.dll / geo.so)
module geo;

pub error ForaDoMapa;

// funções: a assinatura, sem corpo
pub extern fn distancia(f64 lat1, f64 lon1, f64 lat2, f64 lon2) -> f64;
pub extern fn versao() -> string;

// um objeto C++: opaco (sem campos), a runtime cuida da vida dele
pub extern class Indice {
  pub {
    Indice(i32 capacidade);
    fn insere(string id, f64 lat, f64 lon);
    fn proximos(f64 lat, f64 lon, i32 n) -> list<string>;
    fn tamanho() -> i32;
  }
}
```

E o uso, como um módulo qualquer:

```cinza
import geo;

fn main() {
  print(geo.distancia(-23.55, -46.63, -22.91, -43.17));
  geo.Indice ix = new geo.Indice(1000);
  ix.insere("sp", -23.55, -46.63);
  try {
    print(ix.proximos(0.ff, 0.ff, 3));
  } except (geo.ForaDoMapa e) {
    print("fora:", e.message);
  }
}
```

### 2.2 As regras do contrato (o semântico)

- `extern fn` e `extern class` só existem num **projeto nativo**: um projeto cujo `czm.mod`
  declara a biblioteca (`nativo geo`, seção 7.1). Num projeto comum, são erro, com a forma certa
  na mensagem.
- **`extern fn`**: a assinatura sem corpo, terminada em `;`. Não pode ser genérica nem
  `-> const T`. Os tipos dos parâmetros e do retorno são os da tabela da seção 4.2 (cada fase
  libera um grupo); um tipo fora dela é erro no contrato, não na chamada.
- **`extern class`**: sem campos; todos os membros dentro de `pub { }`; o construtor e os métodos
  sem corpo; pode cumprir interfaces (`pub extern class Indice : Busca`, conferidas como numa
  classe comum); não pode ser genérica. Um objeto dela se comporta como qualquer objeto de
  classe: é compartilhado, `==` é a identidade, e o `print` e o `type` o mostram como mostrariam
  uma classe da Cinza com o mesmo nome (`<Indice object>`).
- **Os erros** de uma extensão não aparecem na assinatura — nenhuma função da Cinza declara o que
  lança. O `error` declarado no contrato (`pub error ForaDoMapa;`) é o que o C++ pode lançar pelo
  nome; qualquer outra falha do C++ vira `ExtensionError` (seção 4.4).
- `extern` passa a ser palavra reservada.

### 2.3 `ExtensionError`

Um tipo de erro novo da linguagem, filho de `Error` (spec 7.1): uma falha dentro de uma extensão
que não é um `error` declarado no contrato — uma exceção do C++ que escapou, uma falha sem motivo.
A mensagem começa pelo nome da função: `ExtensionError: geo.distancia: <o que o C++ disse>`.

## 3. O que o autor da extensão escreve

### 3.1 Com o SDK (o caminho normal)

```cpp
#include <cinza/extensao.hpp>   // só cabeçalhos; nada para ligar
#include <cmath>
#include <vector>

double distancia(double lat1, double lon1, double lat2, double lon2) { /* ... */ }

class Indice {
public:
    explicit Indice(int capacidade);
    void insere(std::string_view id, double lat, double lon);
    std::vector<std::string> proximos(double lat, double lon, int n);   // o SDK converte
    int tamanho() const;
};

CINZA_EXTENSAO(geo, m) {
    m.funcao("distancia", &distancia);
    m.funcao("versao", [] { return std::string("1.2.0"); });
    m.classe<Indice>("Indice")
        .construtor<int>()
        .metodo("insere", &Indice::insere)
        .metodo("proximos", &Indice::proximos)
        .metodo("tamanho", &Indice::tamanho);
}
```

O SDK deduz a assinatura de cada função C++ (`double(double, double, double, double)` →
`(f64,f64,f64,f64)->f64`), gera o envoltório na ABI, converte os valores e captura as exceções.
Um erro declarado se lança pelo nome:

```cpp
if (lat < -90 || lat > 90) throw cz::Erro("ForaDoMapa", "latitude fora de [-90, 90]");
```

As conversões do SDK (fase 4): `int32_t`/`int64_t`/`float`/`double`/`bool` ↔ os números e `bool`;
`std::string_view` (parâmetro, emprestado) e `std::string` (retorno, copiado) ↔ `string`;
`cz::Lista<T>` (visão, só durante a chamada; `cz::ListaConst<T>` para um `const list<T>`) e
`std::vector<T>` (retorno, copiado) ↔ `list<T>`; `cz::Dict<K, V>` ↔ `dict<K, V>`; `std::optional<T>`
↔ `T?`; `T&` de uma classe registrada ↔ o objeto `extern class`.

**Revisão das extensões (2026-12-08)**, no SDK:
- **Os inteiros com a faixa conferida.** Antes, todo inteiro de 4 bytes virava `i32` e todo de 8,
  `i64`, sem conferência: um `uint32_t` de 3 bilhões chegava como -1294967296, um `size_t` máximo
  como -1, um -1 num parâmetro `uint32_t` virava 4294967295. Agora `int8_t`/`int16_t`/`uint8_t`/
  `uint16_t` → `i32` e `uint32_t`/`uint64_t`/`size_t` → `i64`, e um valor fora da faixa do outro
  lado é `ExtensionError` com o valor e a faixa. `char` e, no Windows, `long` não compilam (texto ou
  número? 32 ou 64 bits?).
- **Os bytes:** `std::vector<uint8_t>` ↔ `list<i32>` de 0 a 255 (o formato do `Files.read_bytes`).
- **Os objetos:** `std::optional<std::unique_ptr<T>>` → `Nome?` e `std::vector<std::unique_ptr<T>>`
  → `list<Nome>` no retorno; um retorno `T&` de uma classe registrada não compila (era uma cópia em
  silêncio: `Caixa& eu()` devolvia outra caixa).
- E na runtime: a mensagem de um erro da extensão que não é UTF-8 mantém o texto, com os bytes
  inválidos escapados (`conex\xE3o recusada`); antes, virava um aviso genérico, e o que o C++ disse
  se perdia.

### 3.2 Sem o SDK

A ABI em C (seção 4) é pública e documentada: uma extensão em C puro, ou noutra linguagem com
FFI de C (Rust, Zig), é possível. O SDK é só uma camada de conveniência sobre ela.

## 4. A ABI em C (versão 1)

O cabeçalho é `cinza/extensao.h` (C99, sem nada de C++). Nomes com o prefixo `cz_`/`Cz`.

### 4.1 O ponto de entrada e as versões

A biblioteca exporta **uma única função**, com a versão principal da ABI no nome:

```c
CZ_EXPORTA const CzExtensao* cz_extensao_1(const CzHost* host);
```

- A runtime procura `cz_extensao_<N>` para cada versão principal `N` que ela aceita (a ABI 2,
  quando houver, terá `cz_extensao_2`; uma runtime que aceita as duas procura as duas). Uma
  biblioteca sem nenhuma conhecida é recusada: "a extensão 'geo' foi compilada para uma ABI que
  esta Cinza não conhece".
- `CzHost` (a runtime, para a extensão) e `CzExtensao` (a extensão, para a runtime) começam por
  `uint32_t tamanho` (o `sizeof` da estrutura de quem a preencheu) e `uint16_t abi_menor`. Uma
  versão menor só **acrescenta campos no fim** e funções novas: quem lê confere o `tamanho` antes
  de usar um campo que pode não existir. Nunca se tira, reordena ou muda um campo dentro de uma
  versão principal.
- `CzHost.recursos` é um conjunto de bits (`CZ_RECURSO_DICT`, `CZ_RECURSO_LISTA_DIRETA`...): o que
  esta runtime oferece além do mínimo da versão. A extensão confere antes de usar; o SDK faz isso
  sozinho.
- `CzExtensao.minimo_menor`: a menor versão menor da runtime de que a extensão precisa. Uma runtime
  mais velha recusa a extensão na partida, com as duas versões na mensagem.

### 4.2 Os valores

Um valor atravessa como `CzValor` (16 bytes, alinhado a 8):

```c
typedef struct CzValor {
    uint32_t tipo;     /* CZ_I32, CZ_I64, CZ_F32, CZ_F64, CZ_BOOL, CZ_TEXTO, CZ_LISTA, CZ_DICT,
                          CZ_OBJETO, CZ_NULO — a numeração é da ABI, não da runtime */
    uint32_t _reservado;
    union { int32_t i32; int64_t i64; float f32; double f64; uint8_t b; CzRef* ref; } u;
} CzValor;
```

`CzRef` é um apontador opaco para um valor da runtime (texto, lista, dict, objeto): a extensão
nunca lê o que há dentro, só o passa às funções do `CzHost`. A numeração dos tipos é da ABI —
fixa — e a runtime converte para a dela (o `CzValor` interno da runtime tem o mesmo tamanho, mas
pode mudar sem quebrar a ABI).

| Tipo na Cinza | Na ABI | Fase |
|---|---|---|
| `i32`, `i64`, `f32`, `f64`, `bool` | o próprio valor | 2 |
| `string` | `CzRef` de um texto; os bytes (UTF-8) por `host->texto_bytes` | 2 |
| `void` (retorno) | nada | 2 |
| `T?` | `CZ_NULO`, ou o valor do `T` | 3 |
| `list<T>`, `const list<T>` | `CzRef` de uma lista; os elementos pelas funções do host | 3 |
| `dict<K, V>`, `const dict<K, V>` | `CzRef` de um dict | 3 |
| objeto de `extern class` | `CzRef` do objeto; o dado C++ por `host->objeto_dado` | 3 |
| struct, pair, enum, objeto de classe da Cinza, interface | **não atravessam** na versão 1 (converta antes, em Cinza) | — |

A assinatura canônica (a que o SDK gera e a runtime compara) é um texto: `distancia(f64,f64,f64,
f64)->f64`, `Indice.insere(string,f64,f64)->void`, `soma(const list<f64>)->f64`.

### 4.3 A chamada, a posse e a vida dos valores

```c
typedef int32_t (*CzImpl)(CzChamada* c, const CzValor* args, CzValor* resultado);
```

- **Os argumentos são emprestados**: valem só até a função voltar. Um texto, uma lista ou um
  objeto recebido não pode ser guardado para depois — nem o `CzRef`, nem um ponteiro para os
  bytes. Quem precisa dos dados depois faz a própria cópia (o SDK deixa isso claro nos tipos:
  `std::string_view` e `cz::Lista<T>` não saem da função). **Não há, na versão 1, uma função para
  "reter" um valor da Cinza**: assim a extensão não cria referências que a coleta de ciclos não
  vê.
- **O resultado vem com posse**: um texto, uma lista ou um objeto criados pelo `CzHost` durante a
  chamada e postos em `*resultado` passam à runtime. Os que a extensão criou e não devolveu são
  soltos pela runtime ao fim da chamada (nada vaza por esquecimento).
- **Um `const`** chega somente leitura: as funções que mudam uma lista ou um dict recusam um
  `CzRef` recebido num parâmetro `const` (`ExtensionError: ... alteração de um valor const`). Um
  parâmetro sem `const` é compartilhado, como numa função da Cinza: o `add` feito pelo C++ aparece
  para quem chamou.
- **Memória**: a extensão nunca libera o que o host alocou e vice-versa. Os bytes de um texto
  novo são copiados pelo host (`texto_novo(c, bytes, n)`); o texto devolvido pertence à runtime.
- **UTF-8**: todo texto que entra é UTF-8 válido; o que o C++ cria é conferido (`texto_novo` com
  bytes inválidos é `ExtensionError`).

### 4.4 Os erros

- A `CzImpl` devolve `0` (deu certo) ou outro valor (falhou). Antes de falhar, ela chama
  `host->erro(c, tipo, mensagem, n)`: `tipo` é o nome de um `error` declarado no contrato
  (`"ForaDoMapa"`) ou `NULL` (vira `ExtensionError`). Um nome que o contrato não declara vira
  `ExtensionError`, com o nome na mensagem — nunca um erro de outro tipo em silêncio.
- A runtime cria o erro da Cinza **na posição da chamada no programa**, com o stack trace da
  Cinza (os quadros do C++ não aparecem). Ele se captura com `except` como qualquer outro.
- Falhar sem chamar `host->erro` vira `ExtensionError: geo.f: a extensão falhou sem dizer o
  motivo`.
- **Nenhuma exceção do C++ atravessa a ABI**: o envoltório do SDK captura `cz::Erro`,
  `std::exception` (a mensagem é o `what()`) e `...` (`exceção desconhecida do C++`). Uma extensão
  sem o SDK que deixe uma exceção escapar tem comportamento indefinido (a runtime não é compilada
  para atravessá-la).
- Uma queda dentro do C++ (acesso inválido, `abort`) derruba o processo, como em qualquer
  linguagem com extensões nativas; a seção 9 diz por que a marca `nativo` existe.

### 4.5 Os objetos (`extern class`)

```c
typedef struct CzClasse {
    uint32_t       tamanho;
    const char*    nome;                      /* "Indice" */
    const char*    assinatura_construtor;     /* "Indice(i32)" */
    CzImpl         construtor;                /* cria o objeto C++ e devolve host->objeto_novo(...) */
    void         (*destroi)(void* dado);      /* chamado quando a última referência some */
    uint32_t       n_metodos;
    const CzMetodo* metodos;                  /* { tamanho, nome, assinatura, CzImpl }; args[0] é o self */
} CzClasse;
```

- O construtor cria o objeto C++ e o entrega à runtime com `host->objeto_novo(c, classe, dado)`;
  daí em diante a **runtime** cuida da vida dele (a contagem de referências). Quando a última
  referência some, a runtime chama `destroi(dado)` — na mesma thread, fora de qualquer chamada.
- Um objeto extern não guarda valores da Cinza (versão 1): ele é uma folha para a coleta de
  ciclos.
- No fim do programa, todos os objetos ainda vivos são destruídos antes de o processo sair (o
  `cz_fim`), e o `CINZA_VAZAMENTOS=1` também os conta.
- O programa nunca vê o endereço: `print`, `==` e `type` são os de um objeto de classe.

### 4.6 O `CzHost` (o mínimo da versão 1.0)

Agrupadas por fase; cada função recebe o `CzChamada*` quando cria algo ou falha.

| Grupo | Funções | Fase |
|---|---|---|
| erro | `erro(c, tipo, msg, n)` | 2 |
| texto | `texto_bytes(ref, &n) -> const char*` (emprestado), `texto_novo(c, bytes, n) -> CzRef*` | 2 |
| lista | `lista_tamanho`, `lista_le(ref, i, &valor)`, `lista_nova(c, tipo_elem)`, `lista_poe`, `lista_acrescenta`, `lista_remove` | 3 |
| dict | `dict_tamanho`, `dict_le(ref, chave, &valor) -> achou`, `dict_item(ref, i, &chave, &valor)` (na ordem de inserção), `dict_novo`, `dict_poe`, `dict_remove` | 3 |
| objeto | `objeto_novo(c, classe, dado)`, `objeto_dado(ref) -> void*` | 3 |
| informação | `versao_cinza -> const char*` | 2 |

Um índice fora da lista, uma chave que não existe ou um tipo trocado numa dessas funções não
derruba nada: elas devolvem falha e deixam o erro pronto (o `IndexError`, o `KeyError` da Cinza),
que o SDK transforma numa exceção C++ — se o C++ não a tratar, chega ao programa com o tipo
certo.

**[decidido]** `CZ_RECURSO_LISTA_DIRETA`: além das funções, uma visão direta dos elementos de um
`const list<f64>` (`const double*` e o tamanho), sem uma chamada por elemento. Só é possível se a
lista guardar os números lado a lado; hoje a runtime guarda cada elemento num `Value` de 16 bytes,
então a visão direta exigiria a representação especializada das listas (citada no Q11). O
recurso fica previsto na ABI (um bit) e só é ligado quando a representação existir; até lá, o SDK copia para um `std::vector<double>` quando o autor pedir `cz::Vetor<double>`.

**ABI 1.1 (2026-12-07, a revisão bruta, itens 35 e 36)** — só acrescenta, no fim das estruturas
(a runtime confere o `tamanho` de cada uma antes de ler um campo novo, e anda nos vetores da
extensão pelo `tamanho` que ela declara, então uma extensão 1.0 continua carregando):

- `CzFuncao.dado`, `CzMetodo.dado` e `CzClasse.dado_construtor`, um ponteiro devolvido por
  `host->dado(c)` durante a chamada: uma só `CzImpl` atende várias funções (o SDK guarda ali o índice
  do corpo). Era a falta dele que obrigava o SDK a ter um endereço de função por registro — a tabela
  fixa de 1024 trampolins, o limite de funções de uma extensão;
- `host->lista_le_varios(c, lista, ini, n, valores)` e `host->lista_acrescenta_varios(c, lista,
  valores, n)`: as listas em lote, conferidas (de quem, de que tipo, se é const) uma vez por chamada,
  e não por elemento; o SDK as usa nas conversões de `std::vector`, em blocos de 4096.

Uma extensão que usa algo da 1.1 declara `minimo_menor = 1` (o SDK declara).

### 4.7 A partida: carregar e conferir

O executável gerado pelo `cinzac` leva uma tabela de cada extensão que o programa usa: o nome da
biblioteca, as assinaturas que o contrato declara (funções, construtores, métodos) e os nomes dos
`error` declarados. Na partida, antes da `main`:

1. carrega a biblioteca (seção 6.3) e procura `cz_extensao_1`;
2. chama-a com o `CzHost`; confere o `tamanho`, a versão menor mínima e o nome;
3. confere, uma por uma, as assinaturas registradas contra as do contrato — **todas**, inclusive
   as que o programa não chama. Falta, sobra ou diferença é erro, com as duas formas:

   ```text
   ExtensionError: a extensão 'geo' não cumpre o contrato:
       o contrato declara distancia(f64,f64,f64,f64)->f64
       a extensão registra distancia(f64,f64)->f64
   ```

4. guarda os ponteiros das funções numa tabela; cada chamada no código gerado é uma chamada pela
   tabela (`cz_externa`), como as nativas da biblioteca (`cz_nativa`).

Um erro na partida termina o programa com código 1, antes de ele fazer qualquer coisa.

### 4.8 Threads e reentrância

- Só a thread que fez a chamada usa o `CzHost`, e só enquanto a chamada dura (ou dentro de
  `destroi`). A runtime confere a thread em toda função do `CzHost`, sempre (uma comparação; revisão
  bruta, item 24): de outra thread, o programa termina na hora com `ExtensionError: uma extensão
  chamou <função> do CzHost de outra thread` e o código 1 — não há como lançar um erro na thread da
  Cinza a partir de outra. A extensão pode ter as threads dela à vontade, desde que só a da chamada
  fale com o host. Um `CzRef` usado depois da chamada (numa chamada seguinte) é recusado pela
  conferência de cada referência (seção 4.3).
- A extensão não chama código Cinza (não há como: não existem funções como valor), então não há
  reentrância.

## 5. O compilador e a runtime

- **Léxico e parser**: `extern` reservada; `extern fn ...;` e `extern class` com membros sem
  corpo.
- **Semântico**: as regras da seção 2.2; o contrato vira um módulo como os outros (as chamadas
  conferidas como as de qualquer função); o projeto nativo vem do `czm.mod`.
- **CIR e emissor** (feito na fase 2): uma extern fn usa o caminho das nativas da biblioteca. Na
  tabela das nativas do módulo, o "módulo" dela é `@ext:<biblioteca>	<prefixo do contrato>` e o
  nome é a assinatura canônica; cada `error` de um contrato entra como `@exterro:<biblioteca>`.
  Todas as extern fn do contrato entram na tabela, chamadas ou não (a partida confere o contrato
  inteiro). O emissor chama `cz_externa` no lugar de `cz_nativa` para elas, e, depois de resolver
  a tabela, `cz_extensoes_confere`. As conversões ficam na runtime, num lugar só.
- **Runtime** (`llvm/extensoes.cpp`, na libcinzart): o carregador, o `CzHost`, as conversões, o
  `ExtensionError`; na fase 3, os objetos extern (um `GcKind` novo, sem rastreio).
- **LSP e formatador**: leem o contrato como qualquer arquivo; nada é carregado.
- **`cinza`** (o cache): a entrada do cache recebe a pasta de cada extensão por um link (seção
  6.5), e o manifesto a inclui pela impressão — trocar qualquer arquivo da pasta invalida a entrada.

## 6. Distribuição

### 6.1 Windows (x64)

- A extensão é uma DLL (`geo.dll`) que exporta só `cz_extensao_1`.
- O executável continua estático (a runtime, a libc++ e o CRT do MinGW dentro) e carrega a DLL com
  `LoadLibraryExW` pelo caminho completo (seção 6.3). As dependências da própria DLL ficam na pasta
  dela (`LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR`, seção 6.5); o `PATH` não é usado (evita carregar uma
  DLL plantada).
- Qualquer compilador que gere uma DLL x64 com a convenção de chamada padrão serve: a fronteira é
  só C. A biblioteca do C++ da extensão fica **dentro** da DLL (`/MT` no MSVC; `-static` no
  MinGW), para não depender de uma DLL de runtime instalada.

### 6.2 Linux (x86-64)

O ponto difícil: o pacote do Linux é estático com a musl, e **um executável estático com a musl
não carrega `.so`**. A proposta:

- **Os programas sem extensão** continuam estáticos com a musl, como hoje (rodam em qualquer
  distribuição).
- **Os programas com extensão** são ligados **dinamicamente à glibc**, numa versão mínima antiga,
  para rodar nas distribuições de uma faixa larga (o modelo "manylinux" do Python). O pacote do
  `cinzac` passa a levar uma **segunda runtime**, para a glibc:
  - a `libcinzart.a`, a libc++, a libc++abi e a libunwind compiladas contra a glibc mínima (num
    contêiner com ela, no CI), ligadas **estaticamente** no executável;
  - os arquivos de partida da glibc (`crt1.o`, `crti.o`, `crtn.o`; a licença da glibc tem a exceção
    que permite ligá-los);
  - **bibliotecas de fachada** da glibc (`libc.so.6`, `libm.so.6`, só com os símbolos e as versões,
    sem código), para o lld ligar sem a glibc de desenvolvimento instalada — como faz o Zig.

  Assim o `cinzac` continua não precisando de nenhum compilador do sistema; o programa resultante
  roda em toda distribuição com a glibc mínima ou mais nova.
- **[decidido]** A glibc mínima é a **2.28** (Debian 10, RHEL 8, Ubuntu 20.04 e mais novos; a
  mesma linha do `manylinux_2_28`). A 2.17 alcançaria o CentOS 7, que já saiu de suporte.
- **A extensão** (`geo.so`) é compilada contra a mesma glibc mínima, com a biblioteca do C++ dela
  **estática e escondida** (`-static-libstdc++ -static-libgcc`, e um script de versão que só
  exporta `cz_extensao_1`); a runtime a carrega com `RTLD_NOW | RTLD_LOCAL`. Duas bibliotecas do
  C++ no mesmo processo (a libc++ do executável, a libstdc++ da extensão) convivem porque nenhum
  símbolo de uma é visto pela outra e nenhum objeto do C++ cruza a fronteira. (O `cinza ext build`
  faz assim; num sistema sem a libstdc++ estática instalada — no RHEL e derivados, o pacote
  `libstdc++-static` —, ele liga a dinâmica e avisa: a extensão funciona, mas passa a depender da
  libstdc++ do sistema. Para publicar um binário, instale a estática.)
- **[decidido]** As fachadas, e não o compilador do sistema: ligar os programas com extensão pelo
  `cc` (como a ligação externa do `--asan` já faz) exigiria um compilador instalado no Linux só
  para quem usa extensões, a dependência que o Q5 tirou. (Num build do código-fonte no Linux,
  com a glibc do sistema, a ligação pelo compilador do sistema já existe e continua valendo.)

### 6.3 Onde o programa acha a biblioteca

- **`cinzac prog.cinza -o prog`** grava, ao lado do executável, a pasta de cada extensão que o
  programa usa (`geo.nativo/`, com `geo.dll` e o que mais ela trouxer; seção 6.5). O programa
  procura **só ali**: o executável e as extensões dele são entregues juntos. Ausente, o erro de
  partida diz o nome e o caminho.
- **`cinza prog.cinza`**: a entrada do cache recebe a pasta de cada extensão por um link (seção 6.5).
- Não há variável de ambiente para outros caminhos na versão 1 (um caminho a mais é um lugar a
  mais para carregar a biblioteca errada).

### 6.4 Os compiladores suportados (a matriz publicada)

| Sistema | Compiladores | Observação |
|---|---|---|
| Windows x64 | MSVC 2022 (v143), MinGW-w64 GCC 13+, Clang 17+ | a biblioteca do C++ dentro da DLL |
| Linux x86-64 | GCC 10+, Clang 14+ | compilado contra a glibc mínima (o contêiner `manylinux_2_28` serve); a biblioteca do C++ estática e escondida |

O SDK exige C++17 (o `std::string_view` e o `std::optional`). A matriz é conferida no CI pela
extensão de teste (seção 10).

### 6.5 A extensão é uma pasta (revisão bruta, item 9; 2026-12-07)

Uma extensão que liga uma biblioteca de terceiros (o libtorch, centenas de MB em dezenas de
arquivos) precisa levar as dependências junto. Antes, a extensão era um arquivo só, em todo o
caminho: o `ext build`, o release, o cache, a cópia ao lado do executável. Agora:

- **A pasta.** A extensão é a pasta `nativo/` do projeto inteira: a biblioteca `nativo/<nome>.dll`
  (ou `.so`), que o `ext build` compila, e o que o autor puser junto (as dependências, arquivos de
  dados). O formato de um arquivo só saiu.
- **Ao lado do executável.** O `cinzac -o` a entrega em `<nome>.nativo/`, na pasta do executável, e a
  runtime carrega `<nome>.nativo/<nome>.dll`. A cópia é sincronizada: um arquivo só é copiado se
  mudou (o tamanho e o instante da última modificação; a cópia leva o instante da origem), e o que
  sobrou de uma cópia anterior sai — uma pasta de GB não é copiada a cada compilação. Uma saída
  dentro da própria pasta da extensão é recusada (a cópia entraria nela mesma).
- **No cache do `cinza`.** A entrada recebe um **link** para a pasta (uma junção no Windows, que não
  exige administrador nem o modo de desenvolvedor; um link simbólico no POSIX), não uma cópia por
  programa; sem link possível (uma pasta de rede), a cópia. A limpeza do cache apaga o link, nunca
  o alvo (`apagaArvore`). O manifesto inclui a **impressão** da pasta (`pasta-<hex>`: o caminho, o
  tamanho e o instante de cada arquivo) — trocar, acrescentar ou tirar um arquivo compila de novo.
  A impressão não lê o conteúdo: ela é conferida a cada execução, numa pasta que pode ter GB.
- **As dependências.** No **Windows**, na raiz da pasta: o `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR` vale
  durante toda a carga, então as dependências das dependências também são procuradas ali. No
  **Linux**, o `ext build` liga a extensão com `-Wl,-rpath,$ORIGIN -Wl,--disable-new-dtags`: o
  `RPATH` antigo, e não o `RUNPATH`, porque o `RUNPATH` vale só para as dependências diretas da
  biblioteca que o tem, e o `RPATH` vale para a cadeia (o teste `extensoes/pasta` liga uma
  dependência do meio sem `RPATH`, que acha a dela pelo da extensão). Uma biblioteca de terceiros
  com outro caminho gravado aparece no teste de carga do `--empacotar`.
- **O pacote do release:** `<nome>-<versão>-<plataforma>.tar.gz`, com o conteúdo da pasta na raiz do
  arquivo. `cinza ext build --empacotar <versão>` o cria em `dist/` (pelo `tar` do sistema, com
  `-h`: um link vira o arquivo apontado), confere-o como o `get` vai conferi-lo, extrai-o numa pasta
  temporária e carrega a biblioteca dali num processo à parte (um carregador mínimo, compilado na
  hora pelo mesmo compilador): uma dependência que ficou fora da pasta falha no computador do
  autor. O `.tar.gz`, e não o `.zip`: o `tar` vem no Windows 10 ou mais novo (o bsdtar) e em todo
  Linux, e os dois o leem; o `cinza get` já depende do `git` e do `curl` do sistema.
- **A extração no `cinza get`**, pelo `tar` do sistema, com duas barreiras. Antes de extrair, a lista
  das entradas (`tar -tzf` e `tar -tvzf`): só arquivos e pastas comuns (um link simbólico, um link
  físico ou um arquivo especial recusa o pacote inteiro); cada nome relativo, sem `..` nem trecho
  vazio, só em ASCII visível, sem `\ : * ? " < > |`, sem trecho terminado em ponto ou espaço, sem
  nome de dispositivo do Windows (`CON`, `NUL`, `COM1`...); sem dois nomes iguais, nem só pela caixa.
  Depois de extrair numa pasta de trabalho, de novo no disco: nada que não seja arquivo ou pasta
  comum. Só então a pasta vai para o lugar (pelo `rename`), e a biblioteca precisa estar na raiz.
  O `tar` roda dentro da pasta de trabalho, com nomes relativos: o do Windows só abre caminhos na
  página de código ANSI, e a pasta do usuário pode ter outros caracteres (por isso também os
  nomes das entradas ficam no ASCII). A extração interna (um descompressor dentro do `cinza`)
  ficou de fora por ora; se um sistema sem `tar` aparecer, ela entra sem mudar o formato.
- **O hash e o selo.** O `czm.lock` guarda o hash do `.tar.gz`. Depois de instalar, o `get` grava ao
  lado da pasta um selo (`<pasta>.selo`): de onde ela veio (o hash, ou `fonte`) e a impressão dela.
  A compilação confere o selo contra o lock e a impressão contra a pasta: uma pasta modificada
  depois do `get` (ou de outro pacote) é `ImportError`, com a sugestão de rodar `cinza get`. A
  conferência é pelo tamanho e pelo instante, não pelo conteúdo: ela pega a corrupção e a edição
  comum, não um adulterador que preserve os dois — o hash do conteúdo é conferido no download, que
  é onde o pacote vem de fora.
- **Uma limitação do Windows, documentada:** duas extensões no mesmo programa que trazem DLLs com o
  mesmo nome em versões diferentes não convivem — o carregador do Windows usa a que já está na
  memória. (No Linux, o `RTLD_LOCAL` não isola as dependências pelo nome também: o mesmo cuidado.)

## 7. Pacotes e consentimento

### 7.1 O pacote que tem código nativo

O `czm.mod` do pacote declara a biblioteca:

```text
projeto geo
cinza 0.11
nativo geo            // a biblioteca geo.dll / geo.so implementa os extern deste projeto
```

**[decidido]** Como a biblioteca chega a quem usa o pacote: as duas formas, os binários primeiro.

1. **Binários pré-compilados no release do pacote** (`geo-v1.2.0-windows-x64.tar.gz`,
   `geo-v1.2.0-linux-x64.tar.gz`, cada um com a pasta da extensão, seção 6.5): o `cinza get` baixa
   o da plataforma, confere as entradas, extrai e grava o hash no `czm.lock`. Quem usa não precisa
   de compilador. É o caminho principal.
2. **Compilar a fonte** com o compilador do sistema (`cinza ext build`, fase 5): por uma receita
   simples no próprio pacote (as fontes e as opções) ou pelo CMake, se o pacote tiver um. É o
   caminho do autor durante o desenvolvimento, e o de quem usa uma plataforma sem binário
   publicado. **Feito (2026-12-08), a receita:** as fontes são os `.cpp` de `cpp/`; as opções, o
   `cpp/opcoes.txt` — uma linha por grupo (`todas:`, `windows:`, `linux:`), as opções separadas por
   espaço, `//` para comentários; um `-o` é recusado (a saída é a do `ext build`), e uma linha sem
   grupo também, com a linha. O `ext init` cria o arquivo só com comentários. A variável
   `CINZA_CXXFLAGS` continua, para o que é só da máquina de quem compila (o CMake fica para quando
   um pacote precisar). **(2026-12-09)** A biblioteca sai sem os símbolos (`-s`), como os
   executáveis do `cinzac` (Q12) — a do CinzaNet, com o OpenSSL estático, caiu de 12 MB para 8 MB;
   `cinza ext build --depuracao` os mantém, com a informação de depuração (`-g`). **(2026-12-09,
   achado T1)** O compilador roda na raiz do pacote: um caminho relativo da receita vale do mesmo
   jeito no `ext build` (de qualquer subpasta) e no `cinza get` (que compila o pacote no cache a
   partir do projeto de quem usa); os caminhos do `CINZA_CXXFLAGS` vão absolutos.

### 7.2 Quem usa: a marca `nativo`

```text
requer https://github.com/fulano/geo v1.2.0 nativo
requer ../geo nativo
```

- Sem a palavra `nativo`, um `import` de um pacote com código nativo é erro: "o pacote 'geo' tem
  código nativo (C++), que roda com todos os privilégios do programa: acrescente 'nativo' na linha
  do requer (ou use cinza add --nativo)". A escolha fica no arquivo do projeto, à vista na revisão
  de código — sem pergunta interativa (o CI não teria quem respondesse).
- **`cinza add <url> --nativo`** escreve a marca; sem `--nativo`, o `add` de um pacote nativo
  recusa e diz por quê.
- **As dependências transitivas** com código nativo são mostradas sempre (no `add` e no `get`):
  "código nativo: geo v1.2.0 (direto), zlibz v0.3.1 (por geo)". A marca `nativo` de uma linha vale
  para aquele pacote e para o código nativo que ele declara nas dependências dele (o autor de `geo`
  marcou `zlibz` como `nativo` no `czm.mod` dele); o `czm.lock` lista todos, com o hash de cada
  binário, e um pacote nativo novo numa atualização aparece no `get`.

## 8. Compatibilidade

- **[decidido]** Até a linguagem chegar à 1.0, a ABI é **experimental** (a regra "sem
  compatibilidade antiga" vale para ela também): pode mudar de uma versão da Cinza para a
  seguinte, e as extensões são recompiladas. **Na 1.0, a ABI 1 congela**: daí em diante, uma
  extensão compilada para a ABI 1 carrega em toda Cinza 1.x. Prometer estabilidade binária antes
  de a linguagem congelar seria prometer o que ainda pode mudar.
- Dentro da ABI 1: versões menores só acrescentam (seção 4.1); uma extensão declara a menor de que
  precisa; uma runtime mais nova carrega extensões mais velhas.
- **A promessa é um teste, não um número**: a partir do congelamento, o CI guarda os binários de
  uma extensão de teste compilados uma vez para a ABI 1 (num release do repositório, conferidos
  pelo hash) e os carrega a cada versão nova da Cinza, nos dois sistemas.

## 9. Segurança

- Uma extensão roda com todos os privilégios do processo: lê e grava arquivos, abre conexões e
  pode corromper a memória do programa inteiro. Um pacote em Cinza pura também mexe em arquivos
  (`Files`) e roda programas (`Process`); a diferença real do código nativo é que ele **quebra as
  garantias de memória da linguagem**. Por isso a marca `nativo` (seção 7.2): não é uma sandbox, é
  a confiança escrita no projeto.
- O hash do `czm.lock` garante que o binário é o mesmo que se travou, não que ele é confiável.
- O pacote do release é conferido antes de extraído (seção 6.5): nenhuma entrada sai da pasta, e
  nenhum link é criado — o `get` não grava fora do cache, mesmo com um pacote malicioso.
- O carregamento só pelo caminho completo, na pasta do programa (seção 6.3), fecha a porta a uma
  biblioteca plantada no `PATH` ou na pasta atual.

## 10. Testes

- `tests/extensoes/`: uma extensão de teste em C puro (sem SDK: confere a ABI em si) e uma com o
  SDK, compiladas no CI com o compilador de cada job; programas com `// expect` que chamam cada
  tipo, cada erro (o declarado, o `ExtensionError`, o de uma exceção qualquer, o da falha sem
  motivo), o contrato que não confere (cada caso da seção 4.7), a biblioteca que falta, o `const`
  recusado, os objetos (o `destroi` chamado uma vez, também no fim do programa; o
  `CINZA_VAZAMENTOS=1` sem nada sobrando).
- O cache do `cinza`: trocar a biblioteca invalida a entrada.
- A pasta (seção 6.5, `extensoes/pasta` no `run_tests.py`): uma extensão com uma cadeia de duas
  dependências roda pelo cache (por link) e pelo `cinzac -o`; a cópia leva só o que mudou e tira as
  sobras; a saída dentro da pasta é recusada; o `--empacotar` confere e carrega, e acusa uma
  dependência que falta. Os pacotes maliciosos (`..`, caminho absoluto, link simbólico, link
  físico, arquivo especial, nome de dispositivo, nomes iguais pela caixa, sem a biblioteca) são
  recusados pelo `get`, sem gravar nada fora.
- A matriz de compiladores (seção 6.4) no CI; o Linux com a glibc mínima rodando num contêiner com
  ela.
- A partir do congelamento (seção 8), os binários antigos da ABI 1.

## 11. As fases

| Fase | O que entrega | Usável sozinha? |
|---|---|---|
| 1 | Este documento (o contrato, a ABI, a distribuição, os pacotes, a compatibilidade) | — |
| 2 | `extern fn` com os números, `bool` e `string`; o `ExtensionError`; o carregador e a conferência do contrato; a runtime para a glibc no Linux; um projeto nativo local (`requer ../geo nativo`, a biblioteca compilada à mão) | sim: ligar uma biblioteca C simples |
| 3 | `T?`, listas, dicts, `const` e as `extern class` | sim: ligações completas |
| 4 | O SDK em C++ (`cinza/extensao.hpp`), o `cinza ext init` (um projeto de extensão pronto para compilar), o capítulo do livro e a spec | sim: o caminho normal do autor |
| 5 | Os pacotes nativos: o `nativo` no `czm.mod`, os binários no `czm.lock`, o `cinza get` baixando ou compilando, o `cinza add --nativo`, as transitivas | sim: o ecossistema |

Cada fase entra com os testes dela e a parte dela na spec e no livro.

**Situação (2026-12-03): a fase 2 está completa.** A `extern fn` com os números, `bool` e `string`;
o `ExtensionError`; o `nativo` no `czm.mod` e a marca no `requer`; o carregador, o `CzHost` (`erro`,
`texto_bytes`, `texto_novo`) e a conferência do contrato na partida; a cópia da biblioteca para a
pasta do executável (e para o cache do `cinza`, com o hash no manifesto); a spec (4.12, 7.1, 2.4,
1.4); os testes `tests/extensoes/` (uma extensão em C puro, compilada pelo `tests/run_tests.py` com
o compilador de C do sistema, nos dois modos). No Linux, a runtime para a glibc 2.28
(`make runtime-glibc`, num contêiner manylinux_2_28) com as fachadas geradas por
`distribuicao/fachadas_glibc.py`: o `cinzac` estático do pacote liga um programa com extensão
dinamicamente à glibc. O CI confere tudo no Windows, nos builds do Linux com a glibc e no pacote do
Linux rodando num AlmaLinux 8 (glibc 2.28).

**Situação (2026-12-03): a fase 3 está completa.** `T?`, listas, dicts (as chaves: `i32`, `i64`,
`string`, `bool`), `const` e as `extern class` (o construtor recebe o objeto novo e põe nele o dado
C++ com `objeto_inicia`; uma fábrica o cria com `objeto_novo`; os métodos e o construtor viram, no
gerador, funções da classe que chamam a extensão, então as interfaces, o `print` e o `type`
funcionam como numa classe comum; a runtime chama `destroi` quando o objeto é liberado). O `CzHost`
ganhou as funções de lista, de dict e de objeto da seção 4.6; o host confere o tipo de cada valor
que a extensão põe numa coleção ou devolve, recusa alterar um `const`, e segura até o fim da
chamada o que ela leu de dentro de uma coleção. Uma extern class sem construtor só tem os objetos
das fábricas (`new` é erro).

**Situação (2026-12-04): a fase 4 está completa.** O SDK `extensoes/include/cinza/extensao.hpp`
(C++17, só cabeçalho): `CINZA_EXTENSAO(nome, m)`, `m.funcao`, `m.classe<T>(...).construtor<...>()
.metodo(...)`; a assinatura canônica deduzida dos tipos C++ (a tabela da seção 3.1, com
`cz::Lista`/`cz::ListaConst` e `cz::Dict`/`cz::DictConst` para trabalhar na coleção da Cinza sem
copiar, e `std::unique_ptr<T>` para as fábricas); as funções da ABI saíam de uma tabela fixa de
1024 trampolins (desde a ABI 1.1, uma só, pelo `dado`: sem limite); `cz::Erro` e qualquer exceção viram o erro da Cinza. O `cinza ext init` cria o
projeto (o `czm.mod` com `nativo`, o contrato, o C++ e um teste) e o `cinza ext build` o compila em
`nativo/` com o compilador do sistema (`CINZA_CXX`, `CINZA_CXXFLAGS`) e o SDK da instalação (o
pacote leva `include/`). O livro ganhou o capítulo 27.

**Situação (2026-12-04): a fase 5 está completa — o Q15 inteiro.** O `cinza get` confere a marca
`nativo` de cada `requer` que traz um pacote com extensão (sem ela, recusa e sugere o `--nativo`),
mostra todo o código nativo do projeto (direto e transitivo) e prepara a biblioteca de cada pacote
git com extensão numa pasta ao lado da dele no cache (`<pacote>@<versão>.nativo/`): o binário do
release (seção 7.1; `CINZA_NATIVO_BASE` troca o endereço; baixado pelo `curl`) ou, sem ele, a fonte
compilada como no `cinza ext build`. O `czm.lock` ganhou as linhas `nativo <origem> <versão>
<plataforma> binario sha256-<hash>` e `... fonte` (uma por plataforma; as das outras continuam), e a
compilação recusa a biblioteca sem a linha desta plataforma, fora do cache ou com outro hash. O
`cinza add` aceita `--nativo`. Ficou para depois: compilar sozinho, no `get`, as dependências locais
com extensão (o autor roda o `cinza ext build` nelas) e a extensão de teste congelada da ABI 1 no CI
(seção 8: começa quando a ABI congelar, na 1.0).

## 12. As decisões da revisão 2

Decididas pelo autor em 2026-12-03, todas como recomendado na revisão 1:

1. **A glibc mínima** para os programas com extensão no Linux é a 2.28 (seção 6.2).
2. **Fachadas da glibc**, não o compilador do sistema, para ligar esses programas (seção 6.2).
3. **Binários no release do pacote**, com a compilação da fonte como segundo caminho (seção 7.1).
4. **A ABI experimental até a 1.0**, congelando a ABI 1 na 1.0, com o teste dos binários antigos
   no CI (seção 8).
5. **A visão direta das listas de números** fica prevista na ABI e só é ligada quando a
   representação especializada das listas existir (seção 4.6).

O resto deste documento segue o que já foi decidido: o modelo B, o contrato `.cinza` com
`extern fn` e `extern class`, a ABI em C versionada com o SDK em C++, as visões emprestadas só
durante a chamada, os erros pelo `ExtensionError` ou por um `error` declarado (não conferidos na
assinatura), a marca `nativo` com o `cinza add --nativo` e as transitivas à vista, e os programas
com extensão dinâmicos (glibc) no Linux.
