# A linguagem Cinza

*[English version](README.en.md)*

Criada por Evaniel Arcanjo Da Silva.

A Cinza é uma linguagem de programação de tipos estáticos, escrita em C++20, **disciplinada**: o que
pode ser conferido antes de rodar é conferido na compilação. Não tem `null` fora do opcional
(`T?`), não tem herança nem funções anônimas, e uma conta que não cabe no tipo é erro, nunca um
valor errado em silêncio.

```cinza
struct Tarefa {
  string titulo;
  bool feita = false;
}

fn main() {
  list<Tarefa> tarefas = [new Tarefa(titulo: "estudar a Cinza"),
                          new Tarefa(titulo: "pagar a luz", feita: true)];
  for (Tarefa t in tarefas) {
    string marca = "[ ]";
    if (t.feita) {
      marca = "[x]";
    }
    printf("{marca} {t.titulo}");
  }
  string? prazo;
  print("prazo:", prazo else "sem prazo");
}
```

```console
$ cinza tarefas.cinza
[ ] estudar a Cinza
[x] pagar a luz
prazo: sem prazo
```

## Dois comandos, um compilador

- **`cinzac`** gera um executável nativo pelo LLVM: `cinzac prog.cinza -o prog.exe` (`-O2` para
  otimizar). O executável roda sem a Cinza instalada.
- **`cinza`** roda o programa: `cinza prog.cinza` compila pelo `cinzac` e executa. O executável fica
  num cache; enquanto nenhum arquivo do programa mudar, a próxima execução não compila de novo.

## Documentação

- **[Instalar e usar](INSTALAR.md)** — os pacotes, o `PATH`, os dois comandos e as opções, a
  extensão do VS Code, compilar do código-fonte.
- **[O livro](livro/README.md)** — a linguagem do começo ao fim, em 28 capítulos e 7 apêndices, com
  exercícios e soluções; também em PDF, na página de cada release. Todo programa do livro roda na
  suíte de testes.
- **[A especificação](spec/README.md)** — a regra exata de cada assunto, com exemplos que também são
  testes.
- **Notas de desenho**: [`llvm/DESENHO.md`](llvm/DESENHO.md) (o compilador) e
  [`extensoes/DESENHO.md`](extensoes/DESENHO.md) (as extensões em C++: a ABI, o SDK, a distribuição).

## Plataformas

Windows e Linux (x86-64), conferidos pelo CI a cada push, com o GCC e com o Clang. Os pacotes da
release não precisam de nada instalado: o `cinzac` leva o LLVM, o ligador (lld) e as bibliotecas que
os programas usam; no Linux, as ferramentas e os programas gerados são executáveis estáticos.

## Desenvolvimento

```console
$ make             # o cinza
$ make cinzac      # o compilador, em llvm/bin/
$ make test        # a suíte de testes, pelo cinza (em -O0)
$ make test-llvm   # a mesma suíte, pelo cinzac em -O2
$ make livro       # o livro em HTML e PDF, em build/livro/
```

Compilar precisa de um compilador C++20 com `#embed` (GCC 15 ou Clang 19 em diante); o `cinzac`, do
LLVM 20. Os detalhes de cada sistema estão no [guia de instalação](INSTALAR.md#do-código-fonte).

## Participar

- **Um defeito, uma mensagem de erro que não ajudou, uma proposta:** pelas [issues](../../issues/new/choose),
  com os modelos de cada caso. O [guia de contribuição](CONTRIBUTING.md) diz o que torna um relato
  útil e como mandar uma mudança.
- **Perguntas e conversas:** pelas [discussões](../../discussions).
- **Uma falha de segurança:** em particular, nunca numa issue pública — veja o [SECURITY.md](SECURITY.md).
- Quem participa segue o [Código de Conduta](CODE_OF_CONDUCT.md).

## Licença

[MIT](LICENSE).
