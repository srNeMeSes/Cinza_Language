# Instalar e usar a Cinza

Este guia cobre a instalação pelos pacotes, o `PATH`, os dois comandos com as opções deles, a
extensão do VS Code e a compilação a partir do código-fonte. Para aprender a linguagem, o
[livro](livro/README.md); para a regra exata de cada assunto, a [especificação](spec/README.md).

## Pelos pacotes

Cada versão é publicada na página de releases do repositório
([github.com/srNeMeSes/Cinza_Language/releases](https://github.com/srNeMeSes/Cinza_Language/releases)):

| Arquivo | Para |
|---------|------|
| `cinza-<versão>-windows-x64.zip` | Windows 10 e 11, x64 |
| `cinza-<versão>-linux-x64.tar.gz` | Linux x86-64, qualquer distribuição |
| `cinza-language-<versão>.vsix` | a extensão do VS Code |
| `cinza-livro.pdf` | o livro em PDF |

Cada pacote traz:

```text
cinza-<versão>-<sistema>/
├── bin/          o cinza, o cinzac e a pasta runtime/ (o que o cinzac liga nos programas)
├── include/      o SDK das extensões em C++ (cinza/extensao.h e cinza/extensao.hpp)
├── livro/        o livro, em Markdown
├── spec/         a especificação da linguagem
├── LICENSE, README.md (e README.en.md), INSTALAR.md (este guia) e LICENCAS-TERCEIROS.md
└── licencas/     os textos das licenças de terceiros
```

**Não é preciso instalar mais nada.** O `cinzac` leva consigo o LLVM, o ligador (lld) e as
bibliotecas que os programas usam. No Linux, as ferramentas e os programas que o `cinzac` gera são
executáveis estáticos: rodam em qualquer distribuição.

### Windows

1. Descompacte o `.zip` numa pasta sua, por exemplo `C:\cinza`. Fica `C:\cinza\bin\cinza.exe`.
2. Ponha `C:\cinza\bin` no `PATH` do usuário. Pelas configurações: **Configurações → Sistema →
   Sobre → Configurações avançadas do sistema → Variáveis de Ambiente**, em *Path* do usuário,
   **Novo**. Ou pelo PowerShell:

   ```powershell
   $p = [Environment]::GetEnvironmentVariable("Path", "User")
   [Environment]::SetEnvironmentVariable("Path", "$p;C:\cinza\bin", "User")
   ```

3. Abra um terminal **novo** (o `PATH` é lido quando o terminal abre).

Use o PowerShell, o Prompt de Comando ou o Windows Terminal. No Git Bash, um nome de arquivo ou um
argumento com caracteres fora do alfabeto latino (`文.cinza`, `日本`) chega ao `cinza` como `?` — a
conversão é do próprio Git Bash, antes de o `cinza` receber a linha de comando; os acentos do
português passam.

### Linux

```console
$ tar -xzf cinza-<versão>-linux-x64.tar.gz -C ~
$ echo 'export PATH="$HOME/cinza-<versão>-linux-x64/bin:$PATH"' >> ~/.bashrc
$ source ~/.bashrc
```

(Com outro shell, o arquivo de início dele: `~/.zshrc`, `~/.config/fish/config.fish`...)

### Conferir

```console
$ cinza --version
cinza 0.11.0
$ cinzac --version
cinzac 0.11.0 (LLVM 20.1.8, alvo x86_64-w64-windows-gnu)
```

E um primeiro programa, `ola.cinza`:

```cinza
fn main() {
  print("Olá, mundo!");
}
```

```console
$ cinza ola.cinza
Olá, mundo!
$ cinzac ola.cinza -o ola.exe
$ ./ola.exe
Olá, mundo!
```

## Os dois comandos

### `cinza`: rodar

```text
cinza [opções] <arquivo.cinza> [argumentos para main...]
```

Compila o programa pelo `cinzac` e roda, sem gerar arquivo na sua pasta. É o comando do dia a dia:
escrever, rodar, corrigir. Os argumentos depois do arquivo chegam à `fn main(list<string> args)`;
a entrada, a saída e o código de saída são os do programa.

O executável fica num cache (veja [O que fica fora do projeto](#o-que-fica-fora-do-projeto)), com
a lista dos arquivos que a compilação leu: o programa e os módulos que ele importa. Enquanto
nenhum deles mudar, a próxima execução roda direto, sem compilar de novo.

| Opção | O que faz |
|-------|-----------|
| `--version` | a versão da linguagem e do `cinza` |
| `--tokens`, `-t` | mostra os tokens (a saída do léxico) |
| `--ast`, `-a` | mostra a árvore sintática |
| `--help`, `-h` | a ajuda |

E os subcomandos:

| Subcomando | O que faz |
|------------|-----------|
| `cinza fmt [--check] arquivo...` | formata os arquivos no estilo da Cinza; `--check` só confere (sai com 1 se algum mudaria) |
| `cinza init [pasta]` | cria o `czm.mod`: a pasta vira a raiz de um projeto (os `import` partem dela) |
| `cinza add <url> [versão] [as nome] [--nativo]` | acrescenta um pacote git ao projeto (sem versão: a última tag); `--nativo` aceita um pacote com código nativo (uma extensão em C++, livro, capítulo 27) |
| `cinza add <./caminho> [as nome]` | acrescenta uma dependência local |
| `cinza remove <nome>` | tira uma dependência |
| `cinza get` | escolhe as versões, baixa os pacotes para o cache e grava o `czm.lock` |
| `cinza ext init <nome> [pasta]` | cria um projeto de extensão em C++: o `czm.mod` com `nativo`, o contrato, o C++ (pelo SDK, `include/cinza/extensao.hpp`) e um teste (livro, capítulo 27) |
| `cinza ext build` | compila o C++ do projeto em `nativo/`, com o compilador de C++ do sistema (`c++`, `g++` ou `clang++`, ou o da variável `CINZA_CXX`); sem os símbolos, a menos que se peça `--depuracao` |
| `cinza --lsp` | o servidor de linguagem, que a extensão do VS Code usa |

### `cinzac`: o executável

```text
cinzac [opções] arquivo.cinza [-o saída]
```

Compila o programa para um executável nativo, pelo LLVM. O executável roda sozinho, sem a Cinza
instalada: é o que se entrega.

| Opção | O que faz |
|-------|-----------|
| `-o ARQUIVO` | o nome do executável (padrão: o do programa; `.exe` no Windows) |
| `-O2` | com otimização: compila mais devagar, roda mais rápido |
| `--version` | a versão da linguagem, do `cinzac` e do LLVM |
| `--emit-cir` | mostra a representação intermediária da Cinza e para |
| `--emit-llvm` | grava o IR do LLVM e para |
| `--manter-objeto` | não apaga o `.o` depois de ligar |
| `--depuracao` | mantém os símbolos e a informação de depuração (para um depurador; o executável fica maior) |

O `cinza` usa o `cinzac` (sem o `-O2`): os dois dão a mesma saída, os mesmos erros e o mesmo código
de saída (`0` deu certo; `1` um erro de compilação ou um erro não capturado; o que o programa
pedir com `exit`). O `cinza` procura o `cinzac` na própria pasta (a `bin/` do pacote) ou na
variável `CINZA_CINZAC`.

### O que fica fora do projeto

- **O cache dos pacotes**: `~/.cinza/pacotes` (no Windows, `C:\Users\<você>\.cinza\pacotes`), ou a
  pasta da variável `CINZA_PACOTES`. Apagá-lo só faz o próximo `cinza get` baixar de novo.
- **O cache dos programas**: `~/.cinza/cache`, ou a pasta da variável `CINZA_CACHE`. Guarda os
  executáveis dos 64 programas rodados por último pelo `cinza`; apagá-lo só faz a próxima execução
  de cada um compilar de novo.

## A extensão do VS Code

Mostra os erros enquanto você digita, o tipo ao passar o mouse, vai à definição (F12) e completa os
nomes. Baixe o `.vsix` da release e instale:

```console
$ code --install-extension cinza-language-<versão>.vsix
```

(Ou, no VS Code: **Extensões → … → Instalar do VSIX**.) A extensão procura o `cinza` no `PATH`; se
ele estiver em outro lugar, informe o caminho na configuração `cinza.caminho`. O capítulo 25 do
livro mostra como rodar e compilar pelo editor.

## Do código-fonte

Precisa de um compilador C++20 com suporte a `#embed` (GCC 15 ou Clang 19 em diante), do `make` e do
Python 3 (para a suíte de testes); para o `cinzac`, do LLVM 20.

```console
$ git clone https://github.com/srNeMeSes/Cinza_Language.git
$ cd Cinza_Language
$ make             # o cinza, na raiz
$ make cinzac      # o compilador, em llvm/bin/ (o cinza o acha ali)
$ make test        # a suíte de testes, pelo cinza (em -O0)
$ make test-llvm   # a mesma suíte, pelo cinzac em -O2
$ make livro       # o livro em HTML e PDF, em build/livro/ (precisa do Chrome ou do Edge)
```

### Linux (Ubuntu e Debian)

O LLVM 20 vem do repositório do projeto LLVM:

```console
$ wget https://apt.llvm.org/llvm.sh
$ chmod +x llvm.sh
$ sudo ./llvm.sh 20
$ sudo apt-get install llvm-20-dev
```

Com o GCC 15 (`make`) ou com o Clang 20 (`make CXX=clang++-20`, e `CINZA_GXX=clang++-20` no
ambiente, para o `cinzac` ligar os programas com o mesmo compilador). Para os executáveis estáticos
da distribuição, o build é no Alpine, com `make ESTATICO=1` (o job `linux-estatico` do
`.github/workflows/ci.yml` mostra o passo a passo).

### Windows (MSYS2)

1. Instale o [MSYS2](https://www.msys2.org/).
2. No terminal **UCRT64** do MSYS2, o GCC, o make e o Python:

   ```console
   $ pacman -S make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-python
   ```

3. Para o `cinzac`, o clang, o lld e o LLVM 20 do ambiente **CLANG64**
   (`mingw-w64-clang-x86_64-clang`, `-lld` e `-llvm`, na versão 20.1.8). As versões exatas dos
   pacotes que o projeto usa estão no job `windows` do `.github/workflows/ci.yml`.
4. `make` e `make cinzac`, como acima. Fora do terminal do MSYS2 (no PowerShell, com um MinGW-w64
   no `PATH`), o `make` se chama `mingw32-make`.

O CI compila e roda a suíte inteira a cada push, no Windows e no Linux, com o GCC e com o Clang.

## Desinstalar

Apague a pasta do pacote e tire a pasta `bin/` dela do `PATH`. Se usou pacotes, apague também
`~/.cinza`.
