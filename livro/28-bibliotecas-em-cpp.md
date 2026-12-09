# 28. Bibliotecas e frameworks em C++

**Objetivos.** Ao fim deste capítulo você sabe:

- o caminho inteiro de uma chamada da Cinza ao C++ e de volta: o compilador, a partida, a ABI;
- escrever uma extensão sem o SDK, direto na ABI em C, e o que o SDK faz por você;
- as regras de posse e de vida dos valores que atravessam a fronteira;
- desenhar uma biblioteca grande pelo custo da fronteira: o dado do lado do C++, muito trabalho
  por chamada;
- montar um framework: o núcleo em C++ e uma camada em Cinza por cima, em vários módulos;
- ligar uma biblioteca de terceiros com as dependências dela, e distribuí-la;
- o que a Cinza **não** deixa uma extensão fazer, e por quê.

**Pré-requisitos.** O capítulo 27 inteiro — este começa onde ele termina. Do C++: classes, RAII,
`std::unique_ptr` e o básico de templates; da ABI em C, um pouco de C.

---

O capítulo 27 ensinou a escrever uma extensão pequena: um contrato, algumas funções, uma classe. Este
é sobre **projetos grandes** — ligar uma biblioteca de verdade (o SQLite, o OpenCV, o libtorch) ou
escrever um framework com vários módulos — e, para isso, sobre o que acontece **por baixo**: quem
carrega a biblioteca, como um número ou uma lista atravessa, quem é dono de quê, quanto custa cada
travessia. Quem sabe isso desenha a biblioteca do jeito certo desde o começo.

## 28.1 O caminho de uma chamada

Uma chamada como `geo.distancia(0.ff, 0.ff, 3.ff, 4.ff)` passa por quatro momentos.

**1. Na compilação.** O contrato (`geo.cinza`) é um módulo como os outros: o compilador confere cada
chamada de uma `extern fn` como confere a de uma função da Cinza — os tipos, a quantidade de
argumentos, o `const`. Nada de C++ é lido nem carregado: o VS Code, o `cinza fmt` e o compilador
conhecem a extensão só pelo contrato. No executável, o compilador grava uma tabela com a
**assinatura canônica** de cada `extern` do contrato — todas, chamadas ou não —, no formato
`distancia(f64,f64,f64,f64)->f64`, e cada chamada vai por uma ponte da runtime.

**2. Na entrega.** O `cinzac -o` copia a pasta da extensão (`nativo/`, a do projeto dela) para
`geo.nativo/`, ao lado do executável (capítulo 27). O programa procura a biblioteca **só ali** —
nunca no `PATH` nem na pasta atual, onde alguém poderia ter plantado outra.

**3. Na partida, antes da `main`.** A runtime carrega `geo.nativo/geo.dll` (ou `.so`), procura nela
uma única função exportada, `cz_extensao_1`, e a chama passando o **host** — a tabela de funções da
runtime que a extensão pode usar. A extensão devolve a descrição dela: o nome, a versão da ABI com que
foi compilada e, para cada função, método e construtor, a assinatura canônica e o endereço do código.
A runtime então **confere o contrato**: cada assinatura gravada no executável precisa existir na
extensão, igual. Uma que falta, sobra ou difere para o programa antes da `main`, com as duas formas:

```text
ExtensionError: a extensão 'conta' não cumpre o contrato:
    o contrato declara dobro(i32)->i32
    a extensão registra dobro(i64)->i32
```

É por isso que um contrato desatualizado nunca chega a chamar a função errada: a diferença aparece
no primeiro segundo, não no meio da execução, com os bytes trocados.

**4. A chamada.** Cada argumento vira um **`CzValor`** — 16 bytes: uma etiqueta com o tipo e o valor.
Os números e o `bool` vão dentro dele; um texto, uma lista, um dict ou um objeto vão como uma
**referência** (`CzRef`), emprestada pela duração da chamada. A função C++ recebe os argumentos, a
**chamada em curso** (`CzChamada`: onde ficam o erro, se houver, e o que a extensão criou) e o lugar
do resultado, e devolve `0` (deu certo) ou outro valor (falhou). Na volta, o resultado vira um valor
da Cinza; uma falha vira um erro da Cinza **na linha da chamada**, com o stack trace da Cinza.

```text
  programa Cinza          runtime da Cinza                       extensão (C++)
  ─────────────          ─────────────────                      ──────────────
  geo.distancia(...) ──▶ argumentos → CzValor[] ─────────────▶ CzImpl(chamada, args, resultado)
                                                                 └─ usa o host: textos, listas...
  valor ou erro      ◀── resultado → Value     ◀───────────── 0 (ok) ou falha + host->erro
```

## 28.2 Por baixo do SDK: a ABI em C

O SDK do capítulo 27 (`cinza/extensao.hpp`) é só cabeçalhos em cima de uma **ABI em C**
(`cinza/extensao.h`). A fronteira é C de propósito: qualquer compilador fala C — o GCC, o Clang, o
MSVC —, e qualquer linguagem que exporte uma função em C (Rust, Zig, o próprio C) pode implementar uma
extensão. Nenhum objeto do C++ atravessa: nem `std::string`, nem exceções, nem a biblioteca do C++
de um lado vista do outro.

Uma extensão inteira, sem o SDK — duas funções:

```c
#include <cinza/extensao.h>
#include <string.h>

static const CzHost* H;   /* as funções da runtime, guardadas na partida */

/* dobro(i32)->i32: os números chegam por valor */
static int32_t dobro(CzChamada* c, const CzValor* args, CzValor* r) {
    (void)c;
    r->tipo = CZ_I32;
    r->u.i32 = 2 * args[0].u.i32;
    return 0;
}

/* ola(string)->string: o texto chega emprestado; o novo é criado pelo host */
static int32_t ola(CzChamada* c, const CzValor* args, CzValor* r) {
    size_t n;
    const char* quem = H->texto_bytes(args[0].u.ref, &n);
    char buf[256];
    if (n > 200) {
        H->erro(c, NULL, "nome comprido demais", 20);   /* vira um ExtensionError */
        return 1;
    }
    memcpy(buf, "olá, ", 6);   /* "olá, " tem 6 bytes em UTF-8 */
    memcpy(buf + 6, quem, n);
    r->tipo = CZ_TEXTO;
    r->u.ref = H->texto_novo(c, buf, 6 + n);
    return r->u.ref ? 0 : 1;
}

static const CzFuncao FUNCOES[] = {
    {sizeof(CzFuncao), "dobro(i32)->i32", dobro, NULL},
    {sizeof(CzFuncao), "ola(string)->string", ola, NULL},
};

static const CzExtensao EXTENSAO = {
    sizeof(CzExtensao), CZ_ABI_MENOR, 0, "conta",   /* a versão, a mínima do host, o nome */
    2, FUNCOES, 0, NULL,                            /* as funções e as classes */
};

CZ_EXPORTA const CzExtensao* cz_extensao_1(const CzHost* host) {
    H = host;
    return &EXTENSAO;
}
```

Com o contrato `pub extern fn dobro(i32 x) -> i32;` e `pub extern fn ola(string quem) -> string;`, o
programa `print(conta.dobro(21), conta.ola("mundo"))` mostra `42 olá, mundo`.

As peças:

- **`cz_extensao_1`** é o único símbolo exportado. O `1` é a versão principal da ABI: uma ABI 2, se
  um dia existir, será outra função, e as duas podem conviver.
- **A descrição** (`CzExtensao`) lista as funções (`CzFuncao`: a assinatura canônica e a função C) e
  as classes (`CzClasse`: o nome, o construtor, os métodos e a função que destrói o dado C++).
  Cada estrutura começa pelo próprio tamanho: é assim que uma runtime mais nova lê uma extensão
  compilada com uma versão menor mais velha, e vice-versa.
- **O host** (`CzHost`) é tudo o que a extensão pode pedir à runtime: ler e criar textos
  (`texto_bytes`, `texto_novo`), ler, criar e mudar listas e dicts (`lista_le`, `lista_nova`,
  `lista_acrescenta`, `dict_item`...), iniciar e criar objetos de uma `extern class`
  (`objeto_inicia`, `objeto_novo`, `objeto_dado`) e registrar o erro da chamada (`erro`). A versão
  1.1 acrescentou o `dado` (um ponteiro por função, que o SDK usa para achar o corpo) e a leitura e a
  gravação de listas **em lote** (`lista_le_varios`, `lista_acrescenta_varios`).
- **As versões menores só acrescentam.** A extensão diz de qual versão do host precisa (o
  `minimo_menor`: o SDK pede a 1.1); uma runtime mais nova carrega uma extensão mais velha.

**O que o SDK faz por você.** Para cada função registrada com `m.funcao(...)`, o SDK deduz a
assinatura canônica pelos tipos C++ (`double(double, double)` vira `(f64,f64)->f64`), gera a função
C que a ABI chama, converte cada `CzValor` para o tipo C++ e o resultado de volta (as listas em
blocos de 4096, pelas funções em lote), e **captura toda exceção**: um `cz::Erro` com o tipo vira o
`error` do contrato, qualquer outra vira um `ExtensionError` com o `what()`. Sem o SDK, uma exceção
que escapa da função C tem comportamento indefinido — a runtime não é compilada para que ela
atravesse. Use o SDK, a não ser que a extensão seja em outra linguagem.

**A ABI ainda pode mudar.** Até a Cinza 1.0, a ABI é experimental como a linguagem: uma versão nova
da Cinza pode pedir que as extensões sejam recompiladas (a partida diz qual versão falta). Na 1.0, a
ABI 1 congela: daí em diante, uma extensão compilada uma vez carrega em toda Cinza 1.x.

## 28.3 Posse e vida dos valores

As regras que valem para toda extensão — com o SDK, elas aparecem nos tipos:

- **Os argumentos são emprestados.** Um texto, uma lista, um dict ou um objeto recebido vale **só até
  a função voltar**. Não guarde o `CzRef`, nem o ponteiro para os bytes de um texto, nem um
  `std::string_view`, um `cz::Lista` ou um `cz::Dict` para depois: copie os dados (um
  `std::string`, um `std::vector`). Não existe, de propósito, uma função para "segurar" um valor da
  Cinza: uma referência guardada no C++ seria invisível para a coleta de ciclos da runtime.
- **O resultado é dado à runtime.** O que a extensão cria pelo host e devolve passa a pertencer à
  Cinza. O que ela criou e não devolveu é solto no fim da chamada: nada vaza por esquecimento.
- **Um `const` chega somente leitura.** Mudar uma lista recebida num parâmetro `const` é recusado
  pelo host (`ExtensionError`); num parâmetro sem `const`, a mudança aparece para quem chamou,
  como numa função da Cinza.
- **Todo texto é UTF-8 válido**, nos dois sentidos: o que chega já foi conferido, e o que o C++ cria
  é conferido pelo host (bytes inválidos são `ExtensionError`, nunca um texto quebrado na Cinza).
- **A memória de cada lado é de cada lado.** A extensão nunca libera o que o host alocou, e o host
  copia os bytes que recebe (`texto_novo` copia).

**Os objetos.** O objeto C++ de uma `extern class` vive **dentro** do objeto da Cinza: o `new` da
Cinza chama o construtor C++, e a runtime chama o destrutor quando o último uso some — ou no fim do
programa, para os que restarem. Uma função ou um método que devolve `std::unique_ptr<T>` cria um
objeto novo (uma fábrica); um parâmetro `const T&` ou `T&` recebe o objeto C++ de outro objeto da
Cinza, sem cópia — é assim que `a.multiplica(b)` chega ao C++ com as duas matrizes.

**Threads.** A extensão pode ter as threads dela — uma biblioteca numérica que divide o trabalho
entre os núcleos, por exemplo —, mas **só a thread da chamada fala com o host**, e só durante a
chamada. A runtime da Cinza não é segura para threads; ela confere isso em cada função do host e
termina o programa na hora se outra thread a chamar, com `ExtensionError: uma extensão chamou
lista_nova do CzHost de outra thread`.

## 28.4 Desenhar uma biblioteca: o custo da fronteira

Atravessar a fronteira custa: cada chamada monta os `CzValor`, confere o tipo de cada argumento e
converte o resultado. Medido para este capítulo, no Windows, pelo `cinza` (o programa do capítulo,
uma matriz de 1000 × 1000 números do lado do C++):

| O que | Tempo |
|-------|-------|
| 1 milhão de chamadas de método (`m.get(i, j)`, um número por chamada) | ~200 ms |
| 1 milhão de números da Cinza para o C++, de uma vez (`m.preenche(lista)`) | ~12 ms |
| 1 milhão de números do C++ para a Cinza, de uma vez (`m.valores()`) | ~26 ms |
| multiplicar duas matrizes de 1000 × 1000 inteiras no C++ (`a.multiplica(b)`) | ~800 ms |

Os números mudam de máquina para máquina; a proporção, não. Três regras saem da tabela:

**1. O dado pesado mora no C++.** A matriz do programa do capítulo é um `std::vector<double>` dentro
de uma `extern class`: a Cinza segura o objeto, não os números. Os números só atravessam quando o
programa os pede. Uma lista da Cinza guarda cada elemento como um valor de 16 bytes, com a etiqueta
do tipo; um `std::vector<double>`, 8 bytes lado a lado, que o C++ (e as instruções vetoriais) percorrem
direto. Um tensor de uma biblioteca como o libtorch é o caso extremo: ele mora no C++ (às vezes na
GPU) e nunca vira uma lista.

**2. Muito trabalho por chamada.** Uma chamada custa centenas de nanossegundos; a multiplicação
inteira, feita do lado do C++, faz um bilhão de contas numa chamada só. Uma API que obriga a Cinza
a chamar o C++ por elemento (`get` e `set` num laço) paga a fronteira um milhão de vezes; uma que
oferece a operação inteira (`multiplica`, `transposta`, `preenche`) paga uma vez. Ofereça as duas —
o acesso por elemento é útil para ler um ou outro valor —, mas desenhe para que o caminho comum seja
o de lote.

**3. Converta na borda, uma vez.** Um `std::vector<T>` no parâmetro copia a lista inteira (rápido:
em lote); um `cz::Lista<T>` trabalha na própria lista da Cinza, sem copiar, mas cada acesso é uma
chamada ao host. Use o `std::vector` para ler tudo de uma vez, e o `cz::Lista` para mudar poucos
elementos de uma lista grande.

**Os erros também são API.** O que o usuário pode tratar — uma dimensão errada, um arquivo que não
existe na biblioteca de terceiros — vira um `error` declarado no contrato, que ele captura pelo nome
(`except (nucleo.DimensaoErrada e)`). O que é um defeito da biblioteca vira `ExtensionError`. E toda
conferência que a Cinza faria sozinha — um índice dentro da matriz, um tamanho que bate — é
**responsabilidade do C++**: dentro da extensão não há as garantias da linguagem, e um acesso fora do
vetor derruba o programa. O `indice()` da matriz do capítulo confere cada par `(i, j)` antes de
tocar no vetor, e lança `DimensaoErrada` em vez de ler a memória ao lado.

## 28.5 De biblioteca a framework: a camada em Cinza

Um framework não precisa ser todo em C++. O desenho que funciona é em duas camadas:

- **o núcleo em C++**: o contrato só com o que precisa de velocidade ou de uma biblioteca de fora —
  poucas operações, cada uma grande;
- **a camada em Cinza**: a API que o usuário vê, escrita em Cinza, com as garantias da linguagem —
  a validação das entradas, os algoritmos que combinam operações do núcleo, as conversões de e para
  os tipos da Cinza que não atravessam a fronteira (structs, enums, interfaces).

Num projeto, isso são módulos diferentes: o contrato num (`nucleo.cinza`), a camada em outros
(`algebra.cinza`). Qualquer arquivo de um projeto com `nativo` no `czm.mod` pode ter `extern`, e um
módulo da Cinza importa o contrato como importa qualquer módulo. Quem usa o framework importa os
dois:

```cinza
import mat.nucleo;
import mat.algebra;

fn main() {
  nucleo.Matriz a = algebra.de_linhas([[2.ff, 0.ff], [0.ff, 3.ff]]);
  print(algebra.mostra(algebra.potencia(a, 3)));
  print(type(a));
}
```

```text
[8 0]
[0 27]
mat.nucleo.Matriz
```

**As interfaces.** Uma `extern class` pode cumprir uma interface declarada em Cinza — e então um
objeto C++ e um objeto de uma classe da Cinza convivem na mesma lista:

```cinza
// formas.cinza
module formas;

pub interface Medida {
  fn area() -> f64;
}
```

```cinza
// nucleo.cinza (o contrato)
module nucleo;

import formas;

pub extern class Disco : formas.Medida {
  pub {
    Disco(f64 raio);
    fn area() -> f64;
  }
}
```

```cinza
import formas;
import nucleo;

class Quadrado : formas.Medida {
  f64 lado;
  pub {
    Quadrado(f64 l) { lado = l; }
    fn area() -> f64 { return lado * lado; }
  }
}

fn main() {
  list<formas.Medida> ms = [new nucleo.Disco(1.ff), new Quadrado(2.ff)];
  f64 total = 0.ff;
  for (formas.Medida m in ms) {
    total += m.area();
  }
  print(total);
}
```

É o jeito de um framework deixar o usuário estender o que ele oferece: o framework declara a
interface, o núcleo em C++ a cumpre com as classes dele, e o usuário a cumpre com as suas, em Cinza.
(O C++ não chama o código do usuário — seção 28.7 —, mas a camada em Cinza do framework pode receber
uma `formas.Medida` e chamar `m.area()` sem saber de que lado ela foi escrita.)

**O tamanho.** Não há limite de funções, métodos nem classes por extensão: uma biblioteca com
milhares de funções registra todas, e a partida confere o contrato por um mapa do nome (medido: 10
mil funções, ~34 ms). O que um projeto não tem é **mais de uma** extensão: o `czm.mod` declara uma
`nativo`. Um framework com partes nativas independentes faz uma biblioteca só, ou vários pacotes,
cada um com a sua.

## 28.6 Uma biblioteca de terceiros e as dependências

Ligar uma biblioteca que já existe é o caso mais comum. Os passos:

1. **Compilar contra ela.** O `cinza ext build` compila o `cpp/` do projeto. As opções do compilador
   e do ligador de que a biblioteca de fora precisa vão na receita, o `cpp/opcoes.txt` (capítulo
   27), que viaja com o pacote; o que só vale na sua máquina — onde a biblioteca está instalada —
   vai na variável `CINZA_CXXFLAGS`:

   ```text
   // cpp/opcoes.txt
   todas:   -lsqlite3
   windows: -lws2_32
   ```

   ```console
   $ CINZA_CXXFLAGS="-I/opt/sqlite/include -L/opt/sqlite/lib" cinza ext build
   ```

   Uma biblioteca só de cabeçalhos (como o `cpp-httplib`) pode ir dentro do próprio `cpp/`: assim
   o pacote compila em qualquer máquina, sem nada instalado.

2. **Pôr as dependências na pasta da extensão.** A pasta `nativo/` inteira é a extensão: a
   biblioteca que o `ext build` compila e o que mais ela precisar — as DLLs ou `.so` da biblioteca
   de terceiros, arquivos de dados. No **Windows**, as DLLs ficam na raiz de `nativo/`: o Windows as
   procura ali, e as dependências delas também. No **Linux**, o `ext build` grava na sua biblioteca o
   caminho `$ORIGIN` (a pasta dela) no formato que vale para a cadeia inteira de dependências; as
   bibliotecas de terceiros grandes costumam já vir assim (o libtorch oficial vem). Copiar as
   dependências para `nativo/` é um passo do autor — um script do projeto, por exemplo —, não do
   `ext build`.

3. **Empacotar e conferir.** `cinza ext build --empacotar v1.0.0` cria o pacote do release,
   `dist/<nome>-v1.0.0-<plataforma>.tar.gz`, com a pasta inteira, e o confere: os nomes como o
   `cinza get` vai conferi-los, e uma **carga de verdade**, num processo à parte, a partir de uma
   cópia extraída do pacote. Uma dependência que ficou fora da pasta falha aqui, no computador do
   autor:

   ```text
   cinza ext build: a extensão, extraída do pacote, não carrega: erro 126 do Windows (uma DLL de que
   ela depende não foi achada: ela precisa estar na raiz da pasta nativo/)
   ```

4. **Publicar um pacote por plataforma** no release da tag (`windows-x64` e `linux-x64`). Quem usa
   escreve `requer <url> v1.0.0 nativo`; o `cinza get` baixa o da plataforma, confere o hash e cada
   entrada, e grava o hash no `czm.lock`. No Linux, compile o pacote contra a glibc 2.28 (o
   contêiner `manylinux_2_28` serve), para ele rodar nas distribuições dos últimos anos.

**O tamanho da pasta.** Uma biblioteca como o libtorch tem alguns GB. O `cinzac -o` copia para
`<nome>.nativo/` só os arquivos que mudaram desde a cópia anterior, e o cache do `cinza` usa um link
para a pasta em vez de uma cópia por programa: o custo é pago uma vez.

**Um cuidado do Windows.** Duas extensões no mesmo programa que trazem DLLs com o **mesmo nome** em
versões diferentes não convivem: o Windows carrega uma só, a primeira. Se duas extensões dependem
da mesma biblioteca, elas precisam concordar na versão — ou uma delas a liga estaticamente.

## 28.7 Os limites, com honestidade

Uma extensão roda com todos os privilégios do programa e fora das garantias da linguagem. Além
disso, há o que ela **não pode** fazer — por decisão, não por falta de tempo:

- **O C++ não chama a Cinza.** A Cinza não tem funções como valor (é uma decisão da linguagem), então
  não há como passar uma função da Cinza para a extensão chamar de volta — nenhum *callback*. Um
  framework que, em outra linguagem, chamaria o código do usuário (um laço de treinamento que chama
  a função de perda dele, uma interface gráfica que chama o tratador de um clique) se desenha com o
  controle invertido: **o programa Cinza conduz o laço** e chama o C++ passo a passo; os eventos do
  C++ viram uma fila que a Cinza consulta (`proximo_evento() -> Evento?`). A interface da seção 28.5
  cobre o outro caso: a camada em Cinza chamando o código do usuário.
- **O que atravessa a fronteira** são os números, `bool`, `string`, `T?` deles, `list` e `dict`
  deles e os objetos de uma `extern class`. Struct, pair, enum, interface e classe da Cinza não
  atravessam: a camada em Cinza os converte (um struct vira os campos, um enum vira um texto ou um
  número).
- **Uma lista de números atravessa convertida**, elemento por elemento (em lote, mas convertida):
  não há uma visão direta, sem cópia, dos números de uma `list<f64>` — ela guarda valores de 16 bytes,
  não `double` lado a lado. Daí a regra 1 da seção 28.4: o dado pesado mora no C++.
- **Sem sobrecarga de operadores.** `a * b` entre duas matrizes não existe, e não vai existir (é uma
  decisão da linguagem): é `a.multiplica(b)`. Um framework numérico em Cinza se lê com nomes.
- **Só a thread da chamada fala com o host** (seção 28.3), e uma extensão não guarda valores da
  Cinza entre chamadas.
- **Uma queda no C++ derruba o processo**, sem a linha da Cinza na mensagem: é o preço do código
  nativo, em qualquer linguagem. É para isso que existe a marca `nativo` no `requer` — a escolha de
  confiar fica escrita no projeto.

**Dá para ligar uma biblioteca como o PyTorch?** O libtorch (o núcleo em C++ dele), sim, no desenho
deste capítulo: os tensores como uma `extern class` (o dado no C++, ou na GPU), as operações como
métodos e funções que fazem o trabalho inteiro numa chamada, as DLLs do libtorch em `nativo/`, as
threads dele à vontade, e uma camada em Cinza com a API. Não do jeito do Python: as operações têm
nome (`a.matmul(b)`, não `a @ b`), e o modelo e o laço de treinamento são escritos em Cinza
chamando passos do C++, sem funções da Cinza passadas ao libtorch.

## Programa do capítulo: o framework `mat`

Um framework pequeno e completo de matrizes, nas duas camadas da seção 28.5. O projeto:

```text
mat/
  czm.mod        projeto mat, cinza 0.11, nativo mat
  nucleo.cinza   o contrato do núcleo em C++
  algebra.cinza  a camada em Cinza
  cpp/mat.cpp    o núcleo
  teste.cinza    um teste
```

O contrato — só o que precisa do C++:

```cinza
// O contrato do núcleo em C++ (cpp/mat.cpp): o que o C++ implementa, e nada mais
module nucleo;

pub error DimensaoErrada;

pub extern class Matriz {
  pub {
    Matriz(i32 linhas, i32 colunas);
    fn linhas() -> i32;
    fn colunas() -> i32;
    fn get(i32 i, i32 j) -> f64;
    fn set(i32 i, i32 j, f64 x);
    fn preenche(const list<f64> valores);
    fn valores() -> list<f64>;
    fn multiplica(Matriz b) -> Matriz;
    fn transposta() -> Matriz;
  }
}

pub extern fn identidade(i32 n) -> Matriz;
```

O núcleo — a matriz é um `std::vector<double>`, e cada operação faz o trabalho inteiro:

```cpp
#include <cinza/extensao.hpp>

#include <memory>
#include <string>
#include <vector>

class Matriz {
public:
    Matriz(int32_t linhas, int32_t colunas) : l_(linhas), c_(colunas) {
        if (linhas < 1 || colunas < 1) throw cz::Erro("DimensaoErrada", "uma matriz tem ao menos 1x1");
        v_.assign(static_cast<std::size_t>(linhas) * colunas, 0.0);
    }

    int32_t linhas() const { return l_; }
    int32_t colunas() const { return c_; }

    double get(int32_t i, int32_t j) const { return v_[indice(i, j)]; }
    void set(int32_t i, int32_t j, double x) { v_[indice(i, j)] = x; }

    // os valores linha por linha, de uma vez (uma lista da Cinza → o vetor do C++)
    void preenche(const std::vector<double>& valores) {
        if (valores.size() != v_.size())
            throw cz::Erro("DimensaoErrada", "esperados " + std::to_string(v_.size()) + " valores, vieram " +
                                                 std::to_string(valores.size()));
        v_ = valores;
    }
    std::vector<double> valores() const { return v_; }

    std::unique_ptr<Matriz> multiplica(const Matriz& b) const {
        if (c_ != b.l_)
            throw cz::Erro("DimensaoErrada", std::to_string(l_) + "x" + std::to_string(c_) + " vezes " +
                                                 std::to_string(b.l_) + "x" + std::to_string(b.c_));
        auto r = std::make_unique<Matriz>(l_, b.c_);
        for (int32_t i = 0; i < l_; ++i)
            for (int32_t k = 0; k < c_; ++k) {
                const double a = v_[static_cast<std::size_t>(i) * c_ + k];
                for (int32_t j = 0; j < b.c_; ++j)
                    r->v_[static_cast<std::size_t>(i) * b.c_ + j] += a * b.v_[static_cast<std::size_t>(k) * b.c_ + j];
            }
        return r;
    }

    std::unique_ptr<Matriz> transposta() const {
        auto r = std::make_unique<Matriz>(c_, l_);
        for (int32_t i = 0; i < l_; ++i)
            for (int32_t j = 0; j < c_; ++j) r->set(j, i, get(i, j));
        return r;
    }

private:
    // a conferência que a Cinza faria sozinha: dentro do C++, ela é da extensão
    std::size_t indice(int32_t i, int32_t j) const {
        if (i < 0 || i >= l_ || j < 0 || j >= c_)
            throw cz::Erro("DimensaoErrada", "(" + std::to_string(i) + ", " + std::to_string(j) + ") fora de " +
                                                 std::to_string(l_) + "x" + std::to_string(c_));
        return static_cast<std::size_t>(i) * c_ + j;
    }

    int32_t             l_, c_;
    std::vector<double> v_;
};

// uma fábrica: a identidade n x n
std::unique_ptr<Matriz> identidade(int32_t n) {
    auto m = std::make_unique<Matriz>(n, n);
    for (int32_t i = 0; i < n; ++i) m->set(i, i, 1.0);
    return m;
}

CINZA_EXTENSAO(mat, m) {
    m.funcao("identidade", &identidade);
    m.classe<Matriz>("Matriz")
        .construtor<int32_t, int32_t>()
        .metodo("linhas", &Matriz::linhas)
        .metodo("colunas", &Matriz::colunas)
        .metodo("get", &Matriz::get)
        .metodo("set", &Matriz::set)
        .metodo("preenche", &Matriz::preenche)
        .metodo("valores", &Matriz::valores)
        .metodo("multiplica", &Matriz::multiplica)
        .metodo("transposta", &Matriz::transposta);
}
```

A camada em Cinza — a validação, o algoritmo da potência e a forma textual ficam em Cinza:

```cinza
// A camada em Cinza do framework: o que se escreve bem em Cinza fica em Cinza — com as garantias
// da linguagem —, e o trabalho pesado vai numa chamada só ao núcleo
module algebra;

import nucleo;
import Strings;

// Uma matriz a partir das linhas: confere que todas têm o mesmo tamanho e manda os números ao C++
// de uma vez (uma chamada, não uma por número)
pub fn de_linhas(list<list<f64>> linhas) -> nucleo.Matriz {
  if (linhas.size() == 0) {
    throw nucleo.DimensaoErrada("uma matriz tem ao menos uma linha");
  }
  i32 colunas = linhas[0].size();
  list<f64> todos;
  for (list<f64> l in linhas) {
    if (l.size() != colunas) {
      throw nucleo.DimensaoErrada("todas as linhas precisam ter " + colunas + " números");
    }
    for (f64 x in l) {
      todos.add(x);
    }
  }
  nucleo.Matriz m = new nucleo.Matriz(linhas.size(), colunas);
  m.preenche(todos);
  return m;
}

// m elevada a k, por quadrados sucessivos: o algoritmo em Cinza, as multiplicações no C++
pub fn potencia(nucleo.Matriz m, i32 k) -> nucleo.Matriz {
  if (m.linhas() != m.colunas()) {
    throw nucleo.DimensaoErrada("só uma matriz quadrada tem potência");
  }
  nucleo.Matriz r = nucleo.identidade(m.linhas());
  nucleo.Matriz base = m;
  i32 e = k;
  while (e > 0) {
    if (e % 2 == 1) {
      r = r.multiplica(base);
    }
    base = base.multiplica(base);
    e = e / 2;
  }
  return r;
}

// O texto da matriz, uma linha por linha
pub fn mostra(nucleo.Matriz m) -> string {
  list<f64> v = m.valores();
  string s = "";
  i32 i = 0;
  while (i < m.linhas()) {
    list<string> linha;
    i32 j = 0;
    while (j < m.colunas()) {
      linha.add("" + v[i * m.colunas() + j]);
      j += 1;
    }
    s += "[" + Strings.join(linha, " ") + "]";
    if (i + 1 < m.linhas()) {
      s += "\n";
    }
    i += 1;
  }
  return s;
}
```

O `DimensaoErrada` é um só para os dois lados: o C++ o lança pelo nome (`cz::Erro("DimensaoErrada",
...)`), a camada em Cinza o lança com `throw`, e o usuário o captura igual. O teste:

```cinza
import nucleo;
import algebra;

fn main() {
  nucleo.Matriz f = algebra.de_linhas([[1.ff, 1.ff], [1.ff, 0.ff]]);
  print(algebra.mostra(algebra.potencia(f, 10)));
  print(algebra.mostra(f.transposta()));
  try {
    algebra.de_linhas([[1.ff, 2.ff], [3.ff]]);
  } except (nucleo.DimensaoErrada e) {
    print("erro:", e.message);
  }
  try {
    f.multiplica(new nucleo.Matriz(3, 1));
  } except (nucleo.DimensaoErrada e) {
    print("erro:", e.message);
  }
}
```

```text
[89 55]
[55 34]
[1 1]
[1 0]
erro: todas as linhas precisam ter 2 números
erro: 2x2 vezes 3x1
```

A matriz `[[1, 1], [1, 0]]` elevada a 10 tem os números de Fibonacci: `89 = F(11)`, `55 = F(10)`. A
potência faz quatro quadrados e duas multiplicações — seis chamadas ao C++, não uma por conta.

Os exemplos deste capítulo precisam de uma extensão compilada, e a suíte não compila C++ a partir do
livro; mas o framework `mat` inteiro — o mesmo código — roda na suíte do compilador, em
`tests/extensoes/mat` e `tests/extensoes/app_mat`.

**Por que assim.**

- **O núcleo é pequeno.** Nove métodos e uma função; tudo o que se escreve bem em Cinza (validar as
  linhas, o algoritmo da potência, o texto) ficou em Cinza, com as garantias dela.
- **O dado não atravessa sem necessidade.** `potencia` multiplica matrizes que nunca saem do C++; só
  `mostra` pede os números, numa chamada só (`valores()`), e não `get` por elemento.
- **O `indice()` confere cada acesso** — a única parte do framework sem as garantias da Cinza é a
  que mais precisa delas.

## Resumo

- Uma chamada a uma `extern fn` é conferida na compilação pelo contrato; na partida, a runtime
  carrega `<nome>.nativo/`, chama `cz_extensao_1` e confere cada assinatura antes da `main`; os
  valores atravessam como `CzValor` e os erros voltam na linha da chamada.
- A ABI é em C (`cinza/extensao.h`): uma função exportada, a descrição das funções e classes, o
  host. O SDK em C++ deduz as assinaturas, converte e captura as exceções. As versões menores só
  acrescentam; a ABI 1 congela na Cinza 1.0.
- Os argumentos são emprestados (copie para guardar), o resultado é da runtime, o `const` é
  respeitado, todo texto é UTF-8; só a thread da chamada fala com o host.
- Desenhe pelo custo da fronteira: o dado pesado no C++, muito trabalho por chamada, conversão em
  lote; os erros que o usuário trata no contrato, e as conferências de memória no C++.
- Um framework tem duas camadas: um núcleo pequeno em C++ e a API em Cinza, em módulos; uma `extern
  class` pode cumprir uma interface da Cinza.
- Uma biblioteca de terceiros vai com as dependências em `nativo/`; o `--empacotar` confere e
  carrega o pacote; um pacote por plataforma no release.
- O C++ não chama a Cinza (sem funções como valor): o programa Cinza conduz o laço. Struct, enum e
  interface não atravessam; listas atravessam convertidas; não há sobrecarga de operadores.

## Exercícios

1. Acrescente ao núcleo do `mat` um método `soma(Matriz b) -> Matriz`, que confere as dimensões e
   lança `DimensaoErrada`. Por que ele fica no C++, e não na camada em Cinza com `get` e `set`?
2. Escreva na camada em Cinza uma `traco(nucleo.Matriz m) -> f64` (a soma da diagonal) de dois
   jeitos: com `m.get(i, i)` e com `m.valores()`. Qual chama menos o C++ numa matriz de 1000 × 1000?
   Qual copia menos números? Qual você escolheria, e por quê?
3. Um usuário pede um `aplica(nucleo.Matriz m, fn f)` que chame uma função dele em cada elemento.
   Por que isso não existe na Cinza? Proponha uma alternativa com a camada em Cinza.
4. No programa do capítulo, troque `const list<f64> valores` por `list<f64> valores` no contrato do
   `preenche`, sem mudar o C++. O que acontece quando o programa começa, e por quê?

As soluções estão em [`solucoes/28-bibliotecas-em-cpp.md`](solucoes/28-bibliotecas-em-cpp.md).

## Na spec

- As extensões em C++, as regras do contrato: [4.12](../spec/04-declaracoes.md)
- O `ExtensionError`: [7.1](../spec/07-erros.md)
- O desenho completo — a ABI (seção 4), a distribuição (seção 6), a pasta da extensão (6.5), as
  threads (4.8): [`extensoes/DESENHO.md`](../extensoes/DESENHO.md)
- O cabeçalho da ABI e o SDK: [`extensoes/include/cinza/`](../extensoes/include/cinza/)
