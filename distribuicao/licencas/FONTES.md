# Os textos das licenças do pacote do Linux

O pacote do Linux (`distribuicao/empacota.sh linux-x64`, no job "Linux estático" do CI) leva, em
`licencas/`, o texto da licença de cada biblioteca de terceiros que vai dentro dele. Os textos ficam
aqui, no repositório, para o pacote não depender da rede (antes, o CI os baixava a cada build). As
fontes, nas versões usadas no build — ao subir uma versão, troque o arquivo junto:

| Pasta | Arquivo | Fonte |
|-------|---------|-------|
| `llvm` | `LICENSE.TXT` | https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-20.1.8/llvm/LICENSE.TXT |
| `musl` | `COPYRIGHT` | https://git.musl-libc.org/cgit/musl/plain/COPYRIGHT?h=v1.2.5 |
| `zlib` | `LICENSE` | https://raw.githubusercontent.com/madler/zlib/v1.3.1/LICENSE |
| `zstd` | `LICENSE` | https://raw.githubusercontent.com/facebook/zstd/v1.5.7/LICENSE |
| `glibc` | `COPYING.LIB` | https://raw.githubusercontent.com/bminor/glibc/glibc-2.28/COPYING.LIB |
| `gcc` | `COPYING.RUNTIME` | https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-14.2.0/COPYING.RUNTIME |
| `gcc` | `COPYING3` | https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-14.2.0/COPYING3 |

O pacote do Windows copia os textos do próprio MSYS2 (`/clang64/share/licenses`), no job do Windows.
Os avisos de cada uma estão em `distribuicao/LICENCAS-TERCEIROS.md`.
