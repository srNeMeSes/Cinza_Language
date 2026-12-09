# 27. Extensões em C++

**Objetivos.** Ao fim deste capítulo você sabe:

- decidir quando uma extensão em C++ vale a pena, e o que ela custa;
- criar, compilar e testar uma extensão com o `cinza ext init` e o `cinza ext build`;
- escrever o contrato em Cinza (`extern fn`, `extern class`) e a implementação em C++ pelo SDK;
- usar a extensão em outro projeto, e entregar o programa com ela.

**Pré-requisitos.** Os capítulos 12 (classes), 14 (erros), 18 (módulos) e 19 (pacotes); e saber
C++ — este capítulo não o ensina.

---

A biblioteca da Cinza cobre o dia a dia: textos, arquivos, datas, JSON, expressões regulares. Para o
que ela não cobre — uma biblioteca que já existe em C ou C++, como o SQLite, o zlib ou o OpenCV, ou
um trecho que precise de toda a velocidade do código nativo —, existem as **extensões**: uma
biblioteca em C++ que implementa funções e classes para a Cinza, usadas com `import` como qualquer
módulo.

## 27.1 Quando escrever uma extensão

Primeiro, a pergunta honesta: **dá para fazer em Cinza?** Um programa em Cinza tem as garantias da
linguagem — nenhum índice fora da lista passa em silêncio, nenhuma conta estoura sem aviso, a
memória se cuida sozinha. Código C++ não tem nenhuma delas: um erro de memória dentro da extensão
derruba o programa inteiro, sem a linha da Cinza na mensagem. Por isso a extensão é para:

- **ligar uma biblioteca que já existe** em C ou C++ (reescrevê-la em Cinza seria um projeto à parte);
- **o trecho que precisa de toda a velocidade**, quando a medição (capítulo 24) mostrou que ele é o
  gargalo — e o resto do programa continua em Cinza.

E o custo é visível: quem usa um pacote com código nativo precisa dizer isso no `czm.mod` dele
(seção 27.5).

## 27.2 Um projeto de extensão

O `cinza ext init` cria um projeto pronto para compilar:

```console
$ cinza ext init geo
extensão criada em geo:
  czm.mod         o projeto (nativo geo)
  geo.cinza       o contrato (as extern fn e extern class)
  cpp/geo.cpp     a implementação, pelo SDK (cinza/extensao.hpp)
  cpp/opcoes.txt  as opções do compilador por plataforma (a receita do pacote)
  teste.cinza     um teste
Próximos passos: cd geo, cinza ext build e cinza teste.cinza
```

São cinco arquivos:

- **`czm.mod`** declara a extensão do projeto com a linha `nativo geo`: as `extern` deste projeto são
  implementadas pela biblioteca `geo`, que fica em `nativo/geo.dll` (Windows) ou `nativo/geo.so`
  (Linux). A pasta `nativo/` inteira é a extensão: o que a biblioteca precisar (outras bibliotecas,
  arquivos de dados) fica junto dela.
- **`geo.cinza`** é o **contrato**: as assinaturas, em Cinza, do que o C++ implementa. É por ele que o
  compilador, o VS Code e quem lê o código conhecem a extensão — sem carregar código nativo.
- **`cpp/geo.cpp`** é a implementação, em C++17, pelo **SDK** da Cinza.
- **`cpp/opcoes.txt`** é a **receita** da extensão: as opções do compilador e do ligador de que ela
  precisa, por plataforma. O `ext init` o cria só com comentários.
- **`teste.cinza`** usa a extensão, para você conferir.

Compilar e rodar:

```console
$ cd geo
$ cinza ext build
compilando geo: g++ -std=c++17 -shared -O2 ... -o nativo/geo.dll -s cpp/geo.cpp -static
pronto: nativo/geo.dll
$ cinza teste.cinza
olá, mundo! 6 4
15
erro: raiz de um número negativo
```

O `cinza ext build` usa o compilador de C++ que estiver instalado (`c++`, `g++` ou `clang++`, ou o da
variável `CINZA_CXX`) e o SDK que vem com a Cinza. A biblioteca sai sem os símbolos (`-s`), menor,
como os executáveis do `cinzac`; para depurar a extensão no `gdb`, `cinza ext build --depuracao` os
mantém, com a informação de depuração (`-g`). As opções de que a extensão precisa — uma
biblioteca para ligar, por exemplo — vão no `cpp/opcoes.txt`, uma linha por plataforma:

```text
// as opções do compilador e do ligador desta extensão
todas:   -DMODO_RAPIDO
windows: -lws2_32
linux:   -pthread
```

As linhas de `todas:` e as da plataforma em que se compila valem; as outras são ignoradas. A
receita vai junto com o pacote: o `cinza get`, ao compilar a fonte para quem usa, usa as mesmas
opções. O compilador roda na raiz do projeto, então um caminho relativo da receita
(`-Ivendor/include`) é relativo a ela, venha a compilação do `ext build` ou do `cinza get`. Para uma
opção só da sua máquina — o caminho de uma biblioteca instalada nela —, há a variável
`CINZA_CXXFLAGS`, que não vai no pacote (com caminhos absolutos).

## 27.3 O contrato

O contrato é um módulo da Cinza em que algumas declarações são `extern`: sem corpo, terminadas em
`;`.

```cinza
module geo;

pub error ForaDoMapa;

pub extern fn distancia(f64 x1, f64 y1, f64 x2, f64 y2) -> f64;
pub extern fn palavras(string texto) -> list<string>;
pub extern fn media(const list<f64> valores) -> f64?;

pub extern class Indice {
  pub {
    Indice(i32 capacidade);
    fn insere(string id, f64 x, f64 y);
    fn proximos(f64 x, f64 y, i32 n) -> list<string>;
    fn tamanho() -> i32;
  }
}
```

- **`extern fn`** é uma função cuja implementação está no C++. Ela é chamada como qualquer outra:
  `geo.distancia(0.ff, 0.ff, 3.ff, 4.ff)`.
- **`extern class`** é uma classe cujo estado está no C++: sem campos, com o construtor e os métodos
  no `pub { }`, sem corpo. Um objeto dela é um objeto como os outros — compartilhado, `==` pela
  identidade, pode cumprir interfaces —, e a runtime destrói o objeto C++ quando o último uso some.
- **`error`** declara um tipo de erro que o C++ pode lançar pelo nome.

Os tipos que atravessam a fronteira são os números, `bool`, `string`, `T?` de um deles, `list` e
`dict` deles e os objetos de uma `extern class`. Struct, pair, enum, classe da Cinza e interface não
atravessam: converta antes, em Cinza. E `extern` só existe num projeto com `nativo` no `czm.mod`:

```cinza f.cinza
extern fn dobro(i32 x) -> i32;

fn main() {
  print(dobro(21));
}
```

```erro
f.cinza:1:8: SemanticError: 'extern fn dobro' só existe num projeto com uma extensão em C++
```

## 27.4 O C++: o SDK

O SDK (`#include <cinza/extensao.hpp>`) deixa você escrever C++ comum. Você registra as funções e
as classes num bloco `CINZA_EXTENSAO`, e o SDK faz o resto: deduz a assinatura de cada uma pelos
tipos C++, converte os valores e transforma as exceções em erros da Cinza.

```cpp
#include <cinza/extensao.hpp>

#include <cmath>
#include <numeric>

double distancia(double x1, double y1, double x2, double y2) {
    return std::hypot(x2 - x1, y2 - y1);
}

std::optional<double> media(const std::vector<double>& valores) {
    if (valores.empty()) return std::nullopt;   // null na Cinza
    return std::accumulate(valores.begin(), valores.end(), 0.0) / valores.size();
}

CINZA_EXTENSAO(geo, m) {
    m.funcao("distancia", &distancia);
    m.funcao("media", &media);
}
```

O nome em `CINZA_EXTENSAO` é o do `nativo` do `czm.mod`. Os tipos C++ e os da Cinza:

| C++ | Cinza |
|-----|-------|
| `int32_t` / `int64_t` | `i32` / `i64` |
| `int8_t`, `int16_t`, `uint8_t`, `uint16_t` | `i32`, com a faixa do C++ conferida |
| `uint32_t` / `uint64_t`, `size_t` | `i64` (o `uint64_t` até 9223372036854775807; além disso, erro) |
| `float` / `double` | `f32` / `f64` |
| `bool` | `bool` |
| `std::string`, `std::string_view` | `string` |
| `std::optional<T>` | `T?` |
| `std::vector<T>` (uma cópia) | `const list<T>` no parâmetro, `list<T>` no retorno |
| `std::vector<uint8_t>` | `list<i32>` de 0 a 255: os bytes, como os do `Files.read_bytes` |
| `std::map<K, V>` (uma cópia) | `const dict<K, V>` no parâmetro, `dict<K, V>` no retorno |
| `cz::Lista<T>`, `cz::ListaConst<T>` | `list<T>`, `const list<T>`, sem copiar |
| `cz::Dict<K, V>`, `cz::DictConst<K, V>` | `dict<K, V>`, `const dict<K, V>`, sem copiar |
| `T&`, `const T&`, `T*` de uma classe registrada | o objeto da `extern class` |
| `std::unique_ptr<T>` no retorno | um objeto novo da `extern class` |
| `std::optional<std::unique_ptr<T>>` no retorno | um objeto novo ou `null` (`Nome?`) |
| `std::vector<std::unique_ptr<T>>` no retorno | uma lista de objetos novos (`list<Nome>`) |

Os inteiros nunca mentem na fronteira: um valor que não cabe no tipo do outro lado — um `-1` num
parâmetro `uint32_t`, um `size_t` maior que o maior `i64` — é um `ExtensionError` com o valor e a
faixa, e não um número errado em silêncio. Dois tipos do C++ não atravessam: `char` (texto ou
número? use `std::string`, `uint8_t` ou `int32_t`) e, no Windows, `long` (32 bits lá, 64 no Linux:
a assinatura mudaria de um sistema para o outro). E um método não devolve uma referência (`T&`) a
um objeto de uma classe registrada — a Cinza não acha o objeto dela por um ponteiro do C++, e uma
cópia em silêncio mudaria o significado: o SDK recusa isso na compilação.

O contrato precisa dizer exatamente o que o C++ diz: um `std::vector<double>` no parâmetro é um
`const list<f64>` no contrato. Na partida do programa, a runtime confere cada assinatura; uma
diferença aparece com as duas formas, antes da `main`:

```text
ExtensionError: a extensão 'geo' não cumpre o contrato:
    o contrato declara media(list<f64>)->f64?
    a extensão registra media(const list<f64>)->f64?
```

**Sem copiar.** Um `std::vector` é uma cópia da lista. Para trabalhar na própria lista da Cinza — e
mudá-la, como uma função da Cinza faria —, use `cz::Lista<T>`:

```cpp
void normaliza(cz::Lista<double> l) {   // list<f64> no contrato: quem chamou vê a mudança
    double maior = 0;
    for (double x : l) maior = std::max(maior, std::abs(x));
    if (maior == 0) return;
    for (int64_t i = 0; i < l.size(); ++i) l.set(i, l[i] / maior);
}
```

Uma lista recebida (e um texto, um `cz::Dict`) vale **só durante a chamada**: para guardar os dados,
copie-os.

**Os erros.** Uma exceção do C++ vira um erro da Cinza, na linha da chamada:

```cpp
double latitude(double lat) {
    if (lat < -90 || lat > 90) throw cz::Erro("ForaDoMapa", "latitude fora de [-90, 90]");
    return lat;
}
```

`cz::Erro("ForaDoMapa", ...)` lança o `error` declarado no contrato, que o programa captura pelo
nome (`except (geo.ForaDoMapa e)`). Qualquer outra exceção — um `std::runtime_error`, um
`cz::Erro` sem o tipo — vira um `ExtensionError`, com a mensagem do C++.

**As classes.** Uma classe C++ comum vira uma `extern class`:

```cpp
class Indice {
public:
    explicit Indice(int32_t capacidade);
    void insere(const std::string& id, double x, double y);
    std::vector<std::string> proximos(double x, double y, int32_t n) const;
    int32_t tamanho() const;
};

CINZA_EXTENSAO(geo, m) {
    m.classe<Indice>("Indice")
        .construtor<int32_t>()
        .metodo("insere", &Indice::insere)
        .metodo("proximos", &Indice::proximos)
        .metodo("tamanho", &Indice::tamanho);
}
```

O `new geo.Indice(100)` da Cinza chama o construtor C++; quando o último uso do objeto some, a
runtime chama o destrutor. Uma função que devolve `std::unique_ptr<Indice>` cria um objeto para a
Cinza (uma fábrica). Sem `.construtor<...>()`, a classe não tem `new`: os objetos dela só vêm das
fábricas.

## 27.5 Usar a extensão em outro projeto

Para usar o pacote `geo` noutro projeto, a linha do `requer` leva a palavra **`nativo`**:

```text
projeto mapa
cinza 0.9
requer ../geo nativo
```

Sem ela, a compilação para, com a linha certa na mensagem: o código nativo roda com todos os
privilégios do programa, e a marca deixa essa escolha à vista no `czm.mod` — e na revisão de código.
Um pacote que depende de outro com código nativo marca a linha dele também; quem usa o primeiro
aceita os dois.

Com um pacote git, o `cinza add` escreve a marca com `--nativo` (sem ele, recusa e diz por quê), e o
`cinza get` mostra todo o código nativo do projeto e prepara a biblioteca:

```console
$ cinza add github.com/fulano/geo v1.2.0 --nativo
extensão geo (github.com/fulano/geo v1.2.0): o pacote de https://github.com/fulano/geo/releases/...
código nativo (C++): geo (o projeto → github.com/fulano/geo v1.2.0)
1 pacote(s) no czm.lock
requer github.com/fulano/geo v1.2.0 nativo
```

O `get` procura primeiro um **pacote publicado** no release — um `.tar.gz` por plataforma, com a
pasta `nativo/` do autor inteira — e grava o hash dele no `czm.lock`, como faz com a fonte dos
pacotes (capítulo 19). Sem o pacote, ele **compila a fonte** (o `cpp/` dele) com o compilador de
C++ do sistema, como o `cinza ext build`. Quem usa um pacote com binários publicados não precisa de
compilador.

O autor cria o pacote de cada plataforma com o `--empacotar`, na tag que vai publicar:

```console
$ cinza ext build --empacotar v1.2.0
compilando geo: ...
pronto: nativo/geo.dll
pacote: dist/geo-v1.2.0-windows-x64.tar.gz (sha256-...)
conferido e carregado. Publique-o no release da tag v1.2.0: ...
```

Antes de criar o arquivo, o `--empacotar` confere os nomes como o `get` vai conferi-los, depois
extrai o pacote numa pasta temporária e **carrega a biblioteca de lá**, num processo à parte: uma
dependência que ficou fora da pasta aparece no computador do autor, e não no de quem usa. Do outro
lado, o `get` confere a lista do pacote antes de extraí-lo e recusa o pacote inteiro se achar um
caminho que sairia da pasta (`..`, um caminho absoluto), um link ou um arquivo especial.

**Uma extensão que usa outras bibliotecas.** As bibliotecas de que ela depende (as DLLs de uma
biblioteca de terceiros, por exemplo) vão para `nativo/`, junto da dela, e a pasta inteira viaja
com o programa. No Windows, elas ficam na raiz da pasta: o Windows procura ali as dependências da
extensão e as dependências delas. No Linux, o `cinza ext build` grava na biblioteca o caminho
`$ORIGIN` (a pasta dela), que vale para a cadeia inteira; uma biblioteca de terceiros que procure as
dependências em outro lugar aparece no teste de carga do `--empacotar`. Um cuidado do Windows: duas
extensões no mesmo programa que trazem DLLs com o mesmo nome em versões diferentes não convivem —
o Windows carrega uma só, a primeira.

Daí em diante, a extensão é um módulo como os outros:

```cinza
import geo;

fn main() {
  geo.Indice ix = new geo.Indice(100);
  ix.insere("praça", 1.ff, 2.ff);
  print(geo.distancia(0.ff, 0.ff, 3.ff, 4.ff), ix.tamanho());
}
```

**Entregar o programa.** O `cinzac` copia a pasta da extensão para `geo.nativo/`, ao lado do
executável, e o programa a procura só ali: o `.exe` e a pasta `geo.nativo/` vão juntos. Compilar de
novo copia só o que mudou, então uma extensão grande não custa a cada compilação. No Linux, um
programa com extensão é ligado à glibc do sistema (a 2.28 ou mais nova), em vez de estático: roda
nas distribuições dos últimos anos, mas não num Alpine.

## Programa do capítulo: estatísticas em C++

Uma extensão pequena e completa, `estat`, com as funções de estatística que o programa do capítulo
21 calculava em Cinza. O contrato:

```cinza
// estat.cinza
module estat;

pub error Vazia;

pub extern fn media(const list<f64> xs) -> f64;
pub extern fn desvio(const list<f64> xs) -> f64;
pub extern fn quantis(const list<f64> xs, i32 n) -> list<f64>;

pub extern class Acumulador {
  pub {
    Acumulador();
    fn soma(f64 x);
    fn media() -> f64;
    fn n() -> i64;
  }
}
```

E o C++:

```cpp
// cpp/estat.cpp
#include <cinza/extensao.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>

double media(const std::vector<double>& xs) {
    if (xs.empty()) throw cz::Erro("Vazia", "a média de uma lista vazia");
    return std::accumulate(xs.begin(), xs.end(), 0.0) / xs.size();
}

double desvio(const std::vector<double>& xs) {
    const double m = media(xs);
    double s = 0;
    for (double x : xs) s += (x - m) * (x - m);
    return std::sqrt(s / xs.size());
}

std::vector<double> quantis(std::vector<double> xs, int32_t n) {
    if (xs.empty()) throw cz::Erro("Vazia", "os quantis de uma lista vazia");
    if (n < 1) throw cz::Erro("n precisa ser pelo menos 1");   // um ExtensionError
    std::sort(xs.begin(), xs.end());
    std::vector<double> r;
    for (int32_t k = 0; k <= n; ++k) r.push_back(xs[(xs.size() - 1) * k / n]);
    return r;
}

class Acumulador {
public:
    void soma(double x) { total_ += x; ++n_; }
    double media() const { return n_ ? total_ / n_ : 0; }
    int64_t n() const { return n_; }

private:
    double  total_ = 0;
    int64_t n_ = 0;
};

CINZA_EXTENSAO(estat, m) {
    m.funcao("media", &media);
    m.funcao("desvio", &desvio);
    m.funcao("quantis", &quantis);
    m.classe<Acumulador>("Acumulador")
        .construtor<>()
        .metodo("soma", &Acumulador::soma)
        .metodo("media", &Acumulador::media)
        .metodo("n", &Acumulador::n);
}
```

Repare em:

- **`quantis` recebe o `std::vector` por valor** e o ordena: é uma cópia, então a lista da Cinza não
  muda — e o contrato diz `const list<f64>`.
- **`media` lança `Vazia`**, o `error` do contrato; o `n < 1` lança um `cz::Erro` sem tipo, que chega
  como `ExtensionError`.
- **`Acumulador` não tem destrutor escrito**: o padrão do C++ basta, e a runtime o chama quando o
  objeto some.

## Resumo

- Uma extensão em C++ serve para ligar uma biblioteca que já existe ou acelerar um gargalo medido;
  o código nativo não tem as garantias da Cinza.
- `cinza ext init` cria o projeto (o `czm.mod` com `nativo`, o contrato, o C++ e um teste); `cinza
  ext build` compila o C++ em `nativo/`.
- O contrato é um módulo da Cinza com `extern fn` e `extern class`, sem corpo; o SDK
  (`cinza/extensao.hpp`) deduz as assinaturas dos tipos C++, e a runtime as confere na partida.
- Uma exceção vira um erro da Cinza: um `error` do contrato pelo nome (`cz::Erro("Tipo", ...)`), ou
  um `ExtensionError`.
- A pasta `nativo/` é a extensão inteira, com as bibliotecas de que ela depende; `cinza ext build
  --empacotar <versão>` cria o pacote `.tar.gz` do release, conferido e carregado.
- Quem usa o pacote escreve `requer ... nativo` (`cinza add ... --nativo`); o `cinza get` baixa o
  pacote do release (conferindo cada entrada) ou compila a fonte; o executável leva a pasta
  `<nome>.nativo/` ao lado dele.

## Exercícios

1. Crie uma extensão com `cinza ext init` e acrescente uma `extern fn inverte(string s) -> string`
   que devolva o texto ao contrário (por bytes, para começar). O que acontece com `"ação"`? Por quê?
2. Mude o contrato de `soma` para `fn soma(list<i64> numeros) -> i64` (sem o `const`) e rode o teste.
   Leia a mensagem e explique de onde vem a diferença.
3. Escreva uma `extern fn` que receba um `cz::Lista<i32>` e remova os números negativos dela. Confira
   em Cinza que a lista de quem chamou mudou.
4. Uma `extern class Relogio` sem construtor, com uma fábrica `fn agora() -> Relogio`. Por que um
   `new estat.Relogio()` não compila?

As soluções estão em [`solucoes/27-extensoes.md`](solucoes/27-extensoes.md).

## Na spec

- As extensões em C++, as regras do contrato: [4.12](../spec/04-declaracoes.md)
- O `ExtensionError`: [7.1](../spec/07-erros.md)
- A gramática de `extern fn` e `extern class`: [2.1](../spec/02-gramatica.md)
- O desenho completo (a ABI, a distribuição): [`extensoes/DESENHO.md`](../extensoes/DESENHO.md)

O capítulo 28 vai por baixo do SDK — o caminho de uma chamada, a ABI em C, a posse dos valores — e
mostra como desenhar uma biblioteca grande ou um framework.
