# Soluções do capítulo 27

[Voltar ao capítulo](../27-extensoes.md)

## Exercício 1

No contrato:

```cinza
pub extern fn inverte(string s) -> string;
```

No C++:

```cpp
std::string inverte(std::string_view s) { return std::string(s.rbegin(), s.rend()); }

// e, no CINZA_EXTENSAO:
m.funcao("inverte", &inverte);
```

`inverte("abc")` dá `"cba"`, mas `inverte("ação")` falha com um `ExtensionError`: `texto_novo recebeu
bytes que não são UTF-8 válido`. O texto da Cinza é UTF-8, e `ç` e `ã` ocupam dois bytes cada;
invertidos byte a byte, os pares ficam na ordem errada e o resultado não é mais UTF-8. O host recusa
o texto em vez de deixar entrar um texto quebrado. A versão certa inverte por caractere: anda pelos
bytes e copia cada sequência UTF-8 inteira (um byte que começa com `10` em binário continua o
caractere anterior).

## Exercício 2

O programa nem começa:

```text
ExtensionError: a extensão 'geo' não cumpre o contrato:
    o contrato declara soma(list<i64>)->i64
    a extensão registra soma(const list<i64>)->i64
```

O C++ recebe um `std::vector<int64_t>`, que é uma **cópia** da lista: o SDK a declara como `const
list<i64>`, porque nada que a função faça chega à lista de quem chamou. O contrato precisa dizer o
mesmo. (Para receber a lista sem copiar, e poder mudá-la, o C++ usaria `cz::Lista<int64_t>`, e o
contrato, `list<i64>`.)

## Exercício 3

```cinza
pub extern fn sem_negativos(list<i32> l);
```

```cpp
void sem_negativos(cz::Lista<int32_t> l) {
    for (int64_t i = l.size() - 1; i >= 0; --i)   // de trás para a frente: remover não pula ninguém
        if (l[i] < 0) l.erase(i);
}
```

```cinza
fn main() {
  list<i32> l = [3, -1, 4, -1, 5];
  geo.sem_negativos(l);
  print(l);   // [3, 4, 5]
}
```

A lista é a mesma nos dois lados: o `erase` do C++ muda a lista que a `main` segura.

## Exercício 4

```cinza
pub extern class Relogio {
  pub {
    fn segundos() -> i64;
  }
}

pub extern fn agora() -> Relogio;
```

```cpp
std::unique_ptr<Relogio> agora() { return std::make_unique<Relogio>(); }

// no CINZA_EXTENSAO, a classe sem .construtor<...>():
m.classe<Relogio>("Relogio").metodo("segundos", &Relogio::segundos);
m.funcao("agora", &agora);
```

Sem construtor no contrato, a classe não tem como ser criada pela Cinza: o `new` dela é um
`SemanticError` (`a extern class 'Relogio' não tem construtor: os objetos dela vêm das funções da
extensão`). Os objetos só nascem no C++, pela fábrica — útil quando criar o objeto exige algo que só
a biblioteca sabe fazer (abrir um arquivo, uma conexão).
