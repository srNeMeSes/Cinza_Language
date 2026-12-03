#!/usr/bin/env python3
"""As fachadas da glibc (Q15, extensoes/DESENHO.md 6.2): bibliotecas .so com os mesmos nomes
(SONAME), símbolos e versões das da glibc mínima, mas sem código — cada função é um `ret`, cada
dado, zeros do mesmo tamanho. O lld as usa para ligar os programas com extensão no Linux; quem roda
é a glibc do sistema do usuário (a mesma ou mais nova). Assim o pacote do Linux liga esses programas
sem a glibc de desenvolvimento instalada e sem levar o código da glibc.

Roda no contêiner com a glibc mínima (manylinux_2_28), com o readelf e o gcc dele:

    python3 distribuicao/fachadas_glibc.py <pasta de saída>

Gera, na pasta: libc.so.6, libm.so.6, libpthread.so.0, libdl.so.2, librt.so.1 e
ld-linux-x86-64.so.2. Os símbolos GLIBC_PRIVATE ficam de fora (não são para ligar programas).
"""
import os
import re
import subprocess
import sys
import tempfile

BIBLIOTECAS = ["libc.so.6", "libm.so.6", "libpthread.so.0", "libdl.so.2", "librt.so.1", "ld-linux-x86-64.so.2"]
PASTAS = ["/lib64", "/usr/lib64", "/lib/x86_64-linux-gnu", "/usr/lib/x86_64-linux-gnu"]

RE_SIMBOLO = re.compile(
    r"^\s*\d+:\s+[0-9a-fA-F]+\s+(\d+|0x[0-9a-fA-F]+)\s+(\w+)\s+(\w+)\s+\w+\s+(\w+)\s+(\S+)")


def acha(nome):
    for p in PASTAS:
        c = os.path.join(p, nome)
        if os.path.exists(c):
            return os.path.realpath(c)
    sys.exit(f"fachadas_glibc: '{nome}' não encontrada em {PASTAS}")


def soname(arquivo):
    saida = subprocess.run(["readelf", "-d", arquivo], capture_output=True, text=True, check=True).stdout
    m = re.search(r"\(SONAME\)\s+Library soname: \[([^\]]+)\]", saida)
    return m.group(1) if m else os.path.basename(arquivo)


def simbolos(arquivo):
    """[(nome, versão, padrão?, tipo, tamanho, fraco?)] dos símbolos definidos e exportados"""
    saida = subprocess.run(["readelf", "-W", "--dyn-syms", arquivo], capture_output=True, text=True,
                           check=True).stdout
    r = []
    for linha in saida.splitlines():
        m = RE_SIMBOLO.match(linha)
        if not m:
            continue
        tam, tipo, bind, ndx, nome = m.groups()
        if ndx in ("UND", "ABS") or bind == "LOCAL" or "@" not in nome:
            continue
        padrao = "@@" in nome
        base, versao = nome.split("@@") if padrao else nome.split("@", 1)
        versao = versao.split(" ")[0]
        if versao == "GLIBC_PRIVATE" or not base:
            continue
        r.append((base, versao, padrao, tipo, int(tam, 0), bind == "WEAK"))
    return r


def gera(arquivo, destino, trabalho):
    nome_so = soname(arquivo)
    simb = simbolos(arquivo)
    versoes = []
    padrao_por_versao = {}
    for base, versao, padrao, _, _, _ in simb:
        if versao not in versoes:
            versoes.append(versao)
        if padrao:
            padrao_por_versao.setdefault(versao, []).append(base)

    asm = [".text"]
    k = 0
    for base, versao, padrao, tipo, tam, fraco in simb:
        rotulo = base if padrao else f"cz_fachada_{k}"
        k += 1
        if tipo in ("OBJECT", "COMMON"):
            asm += [".data" if tam else ".text", ".balign 8"]
        elif tipo == "TLS":
            asm += ['.section .tbss,"awT",@nobits', ".balign 8"]
        else:
            asm += [".text"]
        asm.append(f".globl {rotulo}")
        if fraco and padrao:
            asm.append(f".weak {rotulo}")
        if tipo in ("OBJECT", "COMMON"):
            asm += [f".type {rotulo},@object", f".size {rotulo},{tam}", f"{rotulo}:", f".zero {max(tam, 1)}"]
        elif tipo == "TLS":
            asm += [f".type {rotulo},@tls_object", f".size {rotulo},{tam}", f"{rotulo}:", f".zero {max(tam, 1)}"]
        else:   # FUNC, IFUNC, NOTYPE: um ret
            asm += [f".type {rotulo},@function", f"{rotulo}:", "ret"]
        if not padrao:
            asm.append(f".symver {rotulo},{base}@{versao}")

    script = []
    for i, versao in enumerate(versoes):
        globais = "".join(f" {b};" for b in sorted(set(padrao_por_versao.get(versao, []))))
        local = " local: *;" if i == 0 else ""
        script.append(f"{versao} {{ global:{globais}{local} }};" if globais or local else f"{versao} {{ }};")

    fonte = os.path.join(trabalho, nome_so + ".S")
    vs = os.path.join(trabalho, nome_so + ".map")
    with open(fonte, "w") as f:
        f.write("\n".join(asm) + "\n")
    with open(vs, "w") as f:
        f.write("\n".join(script) + "\n")
    saida = os.path.join(destino, nome_so)
    subprocess.run(["gcc", "-shared", "-nostdlib", "-o", saida, f"-Wl,-soname,{nome_so}",
                    f"-Wl,--version-script,{vs}", "-Wl,--no-undefined", fonte], check=True)
    print(f"{nome_so}: {len(simb)} símbolos em {len(versoes)} versões")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    destino = sys.argv[1]
    os.makedirs(destino, exist_ok=True)
    with tempfile.TemporaryDirectory() as trabalho:
        for nome in BIBLIOTECAS:
            gera(acha(nome), destino, trabalho)


if __name__ == "__main__":
    main()
