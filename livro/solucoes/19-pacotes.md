# Soluções do capítulo 19

[Voltar ao capítulo](../19-pacotes.md)

## Exercício 1

A função nova vai no módulo principal do pacote, com `pub`:

<!-- projeto: oficina_tchau -->
```cinza saudacao/saudacao.cinza
// saudacao.cinza — o módulo principal do pacote (import saudacao;)
module saudacao;

import formatos;

pub fn ola(string nome) -> string {
  return formatos.enfeita("Olá, " + nome + "!");
}

pub fn tchau(string nome) -> string {
  return formatos.enfeita("Tchau, " + nome + ".");
}
```

<!-- projeto: oficina_tchau -->
```cinza app/main.cinza
import saudacao;

fn main() {
  print(saudacao.ola("Ana"));
  print(saudacao.tchau("Ana"));
}
```

```saida
* Olá, Ana! *
* Tchau, Ana. *
```

O `czm.mod` não muda: ele diz **qual** pacote o projeto usa (a pasta), não o que há dentro dele. Uma
dependência local é lida direto do disco a cada compilação, então a função nova já está lá. (Num
pacote git, a mudança só chega com uma versão nova — uma tag — e um `cinza add` dela.)

## Exercício 2

Os dois pacotes se chamam `util` no `czm.mod` deles; o `as` dá a cada um um nome neste projeto:

```text
// czm.mod: esta pasta é a raiz de um projeto Cinza (os imports partem dela)
projeto app
cinza 0.6
requer ../medidas as medidas
requer ../textos as textos
```

<!-- projeto: dois_util -->
```cinza app/main.cinza
import medidas.util as m;
import textos.util as t;

fn main() {
  print(m.km_para_milhas(10.ff), t.grita("chegamos"));
}
```

```saida
6.21371 CHEGAMOS!
```

O primeiro trecho do import é o nome que o pacote tem **neste** `czm.mod` (`medidas`), e o resto, o
módulo dentro dele (`util.cinza`); o `as` do import dá o apelido no código. Sem os `as` do
`czm.mod`, os dois pacotes teriam o mesmo nome:

```console
$ cinza main.cinza
czm.mod:5:1: ImportError: dois pacotes com o nome 'util' (linhas 4 e 5): dê outro nome a um deles com 'as'
```

## Exercício 3

Entra a `json v1.4.0`: a maior pedida da mesma major. Ela tem tudo o que a `v1.2.0` tinha (uma
minor nova só acrescenta), e o que o outro pacote precisa a mais. O seu código, escrito para a
`v1.2.0`, continua funcionando.

Com o pacote pedindo `json v2.0.0`, o `cinza get` recusa: majors diferentes não são compatíveis, e
a mensagem mostra quem pediu cada uma. Para resolver, um dos dois lados muda: o seu projeto passa
para a `v2` (e ajusta o código ao que mudou), ou você usa uma versão do outro pacote que ainda peça
a `v1`.

## Exercício 4

Sem rodar `cinza get`, os pacotes git não estão no cache dele, e a compilação para no `czm.mod`, já
dizendo o que fazer:

```console
$ cinza main.cinza
czm.mod:4:1: ImportError: a dependência 'github.com/ana/saudacao' v1.1.0 não está no czm.lock: rode 'cinza get'
```

Com o `czm.lock` no repositório, o `cinza get` baixa exatamente as versões, os commits e os
conteúdos que você testou, e confere o hash de cada um. Sem o lock, o `get` do colega faria a
escolha de novo, a partir das tags de hoje: se alguém tiver movido uma tag, ele compilaria outro
código sem ninguém perceber — o lock é o que transforma "a v1.1.0" em "este conteúdo exato".

## Exercício 5

Com uma versão nova, de patch, porque a correção não muda nada para quem usa:

```console
$ git tag v1.3.1
$ git push origin v1.3.1
```

E quem usa o pacote atualiza com `cinza add <repositório> v1.3.1`.

Mover a `v1.3.0` para o commit corrigido não funciona — e não deve: quem já tem a `v1.3.0` no
`czm.lock` guardou o commit e o hash dela, e o próximo `cinza get` recusa o conteúdo novo como "a tag
foi movida". A versão publicada é uma promessa sobre um conteúdo; a correção é outra versão.
