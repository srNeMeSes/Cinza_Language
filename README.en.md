# The Cinza programming language

*[Versão em português](README.md)*

Created by Evaniel Arcanjo Da Silva.

Cinza is a statically typed programming language written in C++20, and a **disciplined** one:
whatever can be checked before running is checked at compile time. There is no `null` outside the
optional type (`T?`), no inheritance and no anonymous functions, and arithmetic that doesn't fit
its type is an error, never a silently wrong value.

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

(A to-do list: *tarefa* is a task, *feita* means done, *prazo* is a due date.)

## Two commands, one compiler

- **`cinzac`** builds a native executable through LLVM: `cinzac prog.cinza -o prog.exe` (`-O2` to
  optimize). The executable runs without Cinza installed.
- **`cinza`** runs a program: `cinza prog.cinza` compiles it with `cinzac` and runs it. The
  executable is kept in a cache; as long as none of the program's files change, the next run does
  not compile again.

## Documentation

The documentation is in Portuguese, as are the compiler's messages.

- **[Installing and using](INSTALAR.md)** — the packages, `PATH`, both commands and their
  options, the VS Code extension, building from source.
- **[The book](livro/README.md)** — the whole language in 28 chapters and 7 appendices, with
  exercises and solutions; also as a PDF on each release page. Every program in the book runs in the
  test suite.
- **[The specification](spec/README.md)** — the exact rule for each topic, with examples that are
  also tests.
- **Design notes**: [`llvm/DESENHO.md`](llvm/DESENHO.md) (the compiler) and
  [`extensoes/DESENHO.md`](extensoes/DESENHO.md) (C++ extensions: the ABI, the SDK, distribution).

## Platforms

Windows and Linux (x86-64), checked by CI on every push, with GCC and with Clang. The release
packages need nothing installed: `cinzac` carries LLVM, the linker (lld) and the libraries programs
link against; on Linux, both the tools and the generated programs are static executables.

## Development

```console
$ make             # cinza
$ make cinzac      # the compiler, in llvm/bin/
$ make test        # the test suite, through cinza (at -O0)
$ make test-llvm   # the same suite, through cinzac at -O2
$ make livro       # the book as HTML and PDF, in build/livro/
```

Building needs a C++20 compiler with `#embed` (GCC 15 or Clang 19 and later); `cinzac` needs
LLVM 20. The details for each system are in the [installation guide](INSTALAR.md#do-código-fonte).

## Taking part

- **A bug, an error message that did not help, a proposal:** through the
  [issues](../../issues/new/choose), with a template for each case. The
  [contribution guide](CONTRIBUTING.md) (in Portuguese) says what makes a report useful and how to
  send a change.
- **Questions and conversations:** in the [discussions](../../discussions).
- **A security issue:** privately, never in a public issue — see [SECURITY.md](SECURITY.md).
- Everyone taking part follows the [Code of Conduct](CODE_OF_CONDUCT.md) (in Portuguese).

## License

[MIT](LICENSE).
