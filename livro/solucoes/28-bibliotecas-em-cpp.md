# Soluções do capítulo 28

[Voltar ao capítulo](../28-bibliotecas-em-cpp.md)

## Exercício 1

No C++, um método a mais na `Matriz`, registrado no `CINZA_EXTENSAO`:

```cpp
std::unique_ptr<Matriz> soma(const Matriz& b) const {
    if (l_ != b.l_ || c_ != b.c_)
        throw cz::Erro("DimensaoErrada", std::to_string(l_) + "x" + std::to_string(c_) + " mais " +
                                             std::to_string(b.l_) + "x" + std::to_string(b.c_));
    auto r = std::make_unique<Matriz>(l_, c_);
    for (std::size_t k = 0; k < v_.size(); ++k) r->v_[k] = v_[k] + b.v_[k];
    return r;
}

// e, no CINZA_EXTENSAO:
//     .metodo("soma", &Matriz::soma);
```

No contrato, dentro do `pub { }` da `Matriz`:

```cinza
fn soma(Matriz b) -> Matriz;
```

Com `a = [[1, 2], [3, 4]]`, `algebra.mostra(a.soma(a))` mostra `[2 4]` e `[6 8]`, e
`a.soma(new nucleo.Matriz(1, 2))` lança `DimensaoErrada: 2x2 mais 1x2`.

Ele fica no C++ pela regra 2 da seção 28.4: na camada em Cinza, somar com `get` e `set` seriam três
chamadas ao C++ por elemento — três milhões numa matriz de 1000 × 1000, centenas de milissegundos
só de fronteira. No C++, é uma chamada e um laço sobre dois vetores.

## Exercício 2

Com `get`, só a diagonal atravessa:

```cinza
pub fn traco(nucleo.Matriz m) -> f64 {
  f64 t = 0.ff;
  i32 i = 0;
  while (i < m.linhas() and i < m.colunas()) {
    t += m.get(i, i);
    i += 1;
  }
  return t;
}
```

Com `valores()`, a matriz inteira:

```cinza
pub fn traco(nucleo.Matriz m) -> f64 {
  list<f64> v = m.valores();
  f64 t = 0.ff;
  i32 i = 0;
  while (i < m.linhas() and i < m.colunas()) {
    t += v[i * m.colunas() + i];
    i += 1;
  }
  return t;
}
```

Numa matriz de 1000 × 1000, a primeira faz 1000 chamadas (e as de `linhas()` e `colunas()`) e
copia 1000 números; a segunda faz uma chamada, mas copia **um milhão** de números para usar mil.
Pela tabela da seção 28.4, a primeira fica perto de 0,2 ms e a segunda, de 26 ms. Aqui o acesso por
elemento ganha: a regra não é "sempre em lote", é **atravessar só o que se usa**. Melhor ainda, se o
traço for usado com frequência: um método `traco()` no núcleo, uma chamada e nenhuma cópia.

## Exercício 3

Não existe porque a Cinza não tem funções como valor (seção 28.7): não há como passar `f` para o C++
chamar. A alternativa é uma interface — o usuário escreve uma classe que a cumpre — e a camada em
Cinza faz o laço:

```cinza
pub interface Transformacao {
  fn aplica(f64 x) -> f64;
}

pub fn aplica(nucleo.Matriz m, Transformacao t) -> nucleo.Matriz {
  list<f64> novos;
  for (f64 x in m.valores()) {
    novos.add(t.aplica(x));
  }
  nucleo.Matriz r = new nucleo.Matriz(m.linhas(), m.colunas());
  r.preenche(novos);
  return r;
}
```

E o usuário:

```cinza
class Dobro : algebra.Transformacao {
  pub {
    Dobro() {}
    fn aplica(f64 x) -> f64 { return 2.ff * x; }
  }
}
```

`algebra.aplica(a, new Dobro())` atravessa a fronteira duas vezes (os valores de ida e de volta, em
lote); a função do usuário roda em Cinza, com as garantias dela. Para as transformações comuns
(multiplicar por um número, somar um número), um método do núcleo é mais rápido — e o framework
pode oferecer os dois.

## Exercício 4

O programa nem chega à `main`:

```text
ExtensionError: a extensão 'mat' não cumpre o contrato:
    o contrato declara Matriz.preenche(list<f64>)->void
    a extensão registra Matriz.preenche(const list<f64>)->void
```

O C++ recebe um `const std::vector<double>&` — uma cópia da lista, que o C++ não devolve —, e o SDK
registra isso como `const list<f64>`. Um `list<f64>` sem `const` no contrato prometeria que a
extensão pode mudar a lista de quem chamou, o que o C++ não faz (e, com o `std::vector`, nem poderia:
para mudar a lista da Cinza, é `cz::Lista<double>`). A partida confere cada assinatura antes da
`main` justamente para que essa diferença apareça logo, e não como um comportamento estranho no meio
da execução.
