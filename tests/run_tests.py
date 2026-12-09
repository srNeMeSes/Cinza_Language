#!/usr/bin/env python3
"""Runner de testes da linguagem Cinza.

Uso: python tests/run_tests.py [--sem-vazamentos] [--cinzac [--O2] [--asan]] [binario] [filtro]

Os programas rodam pelo cinza (Q13: o backend único), que compila cada um pelo cinzac, em -O0,
num cache (CINZA_CACHE: uma pasta temporária por execução da suíte) e roda o executável. Com
--cinzac (P3, llvm/DESENHO.md seção 10), cada teste é compilado direto pelo cinzac (padrão:
llvm/bin/cinzac.exe) e o executável roda com os mesmos args/stdin/env; um erro de compilação
conta como a saída do teste; --O2 compila cada teste com otimização; --asan, com o código gerado
instrumentado pelo AddressSanitizer (o cinzac de depuração, make cinzac-debug). O que o cinzac
ainda não compila (código 75) é contado à parte, nem como acerto nem como falha. Todo teste roda
com CINZA_VAZAMENTOS=1: se sobrar um objeto do runtime ao sair, o programa termina com
código 70 e o teste falha (--sem-vazamentos desliga).

Cada tests/*.cinza declara a saída esperada em comentários:
    // expect: <linha exata do stdout>
    // expect-error: <trecho da mensagem de erro>
    // expect-not: <trecho que NÃO pode aparecer em stdout+stderr>
    // expect-exit: N (o programa encerra com exit(N): código de saída exato N)
    // args: a b c   (argumentos passados depois do arquivo → main(list<string> args))
    // env: NOME=valor (variável de ambiente; caminhos relativos à raiz do projeto)
    // stdin: linha   (uma linha da entrada padrão; várias diretivas = várias linhas)

Também roda os exemplos executáveis da especificação (spec/*.md): todo bloco ```cinza que
tenha `// expect:` ou `// expect-error:` é extraído para tests/spec_exemplos/ e conferido com as
mesmas regras.

No livro (livro/*.md, Q7) o código fica limpo e a saída vem num bloco à parte, logo depois:
```cinza [nome.cinza] com o programa (sem nome: prog.cinza), seguido de ```saida (a saída
exata, linha por linha) e/ou ```erro (cada linha, um trecho da mensagem de erro). Antes do
código, comentários HTML que o leitor não vê: <!-- args: a b -->, <!-- stdin: linha -->,
<!-- env: NOME=valor -->, <!-- exit: N --> e <!-- nao: trecho -->. Cada exemplo é extraído para
<pasta temporária>/cinza_livro_exemplos_<sufixo>/<capítulo>_<linha>/<nome> (fora de qualquer projeto, como
o programa do leitor) e roda de dentro dessa pasta, com o nome puro, para as mensagens mostrarem o
arquivo como o leitor o chamaria (ola.cinza:2:23: ...). Um ```cinza sem ```saida, ```erro nem
<!-- exit --> é só ilustrativo. As soluções dos exercícios (livro/solucoes/*.md) seguem o mesmo
formato. Os projetos de exemplo ficam em livro/exemplos/<projeto>/ (cada um com o seu czm.mod): um
bloco com <!-- projeto: nome --> antes precisa ser igual ao arquivo do projeto e, com saída ou erro,
roda numa cópia do projeto; <!-- variante --> é uma variação de propósito (não conferida contra o
arquivo); <!-- roda: main.cinza --> põe o bloco no lugar do arquivo e roda outro; um ```console
com <!-- projeto: nome --> antes roda o comando que mostra ([NOME=valor ...] cinza <arquivo>
[argumentos]) numa cópia do projeto. Os arquivos .cinza dos projetos com expectativas também
são testes.

Um capítulo da spec com a linha `<!-- exemplos-pendentes: motivo -->` é escrito antes do
código: seus exemplos são o alvo de uma etapa em andamento e ficam de fora (a suíte
avisa quantos). Na spec, blocos sem as linhas // expect são só ilustrativos.

Sem expect-error: o programa deve sair com código 0 (ou o de `expect-exit`) e o
stdout deve ser exatamente a sequência de linhas `expect`.
Com expect-error: o programa deve sair com código 1 e o trecho deve
aparecer em stdout+stderr; linhas `expect`, se houver, devem casar com o
início do stdout.
"""

import atexit
import io
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
DIR_TESTES = RAIZ / "tests"
DIR_SPEC = RAIZ / "spec"
DIR_LIVRO = RAIZ / "livro"   # Q7
DIR_EXEMPLOS = DIR_TESTES / "spec_exemplos"   # gerado a cada execução (fora do git)
# Q7: uma pasta por exemplo (gerado), fora do repositório: o tests/ é um projeto (tem czm.mod), e o
# exemplo de um arquivo só roda como o do leitor, fora de qualquer projeto
# uma pasta por execução da suíte (revisão bruta, etapa 5): duas suítes ao mesmo tempo (o make test e
# o make test-llvm) apagavam os exemplos uma da outra numa pasta fixa
DIR_EXEMPLOS_LIVRO = Path(tempfile.mkdtemp(prefix="cinza_livro_exemplos_"))
atexit.register(shutil.rmtree, DIR_EXEMPLOS_LIVRO, True)
RE_BLOCO = re.compile(r"^```cinza[ \t]*\r?\n(.*?)^```", re.M | re.S)
RE_PENDENTES = re.compile(r"<!--\s*exemplos-pendentes:\s*(.*?)\s*-->")
# Folgado para o build com sanitizers (-O0 + ASan é dezenas de vezes mais lento:
# o exemplo da rede neural passava dos 10 s); um laço infinito continua sendo pego.
# Q11: CINZA_TEMPO_TESTE troca o limite (o build de depuração da CVM: make test com 90), e o
# --asan do cinzac o triplica — o gc/rev_aninhamento_profundo chegava a 30 s com o ASan
TIMEOUT_S = int(os.environ.get("CINZA_TEMPO_TESTE", "30"))

# as pastas cujos testes rodam de dentro do próprio projeto (o primeiro nível abaixo delas)
BASES_PROPRIAS = [DIR_EXEMPLOS_LIVRO]

RE_EXPECT = re.compile(r"//\s*expect:\s?(.*)$")
RE_EXPECT_ERROR = re.compile(r"//\s*expect-error:\s?(.*)$")
RE_EXPECT_NOT = re.compile(r"//\s*expect-not:\s?(.*)$")
RE_EXPECT_EXIT = re.compile(r"//\s*expect-exit:\s?(\d+)\s*$")
RE_ARGS = re.compile(r"//\s*args:\s?(.*)$")
RE_STDIN = re.compile(r"//\s*stdin:\s?(.*)$")
RE_ENV = re.compile(r"//\s*env:\s?(\w+)=(.*)$")


def ler_argumentos(caminho):
    """Argumentos de `// args:` (separados por espaço), passados depois do arquivo."""
    for linha in caminho.read_text(encoding="utf-8-sig").splitlines():
        m = RE_ARGS.search(linha)
        if m:
            return m.group(1).split()
    return []


def ler_entrada(caminho):
    """Entrada padrão do processo: as linhas de `// stdin:`, cada uma com fim de linha."""
    linhas = []
    for linha in caminho.read_text(encoding="utf-8-sig").splitlines():
        m = RE_STDIN.search(linha)
        if m:
            linhas.append(m.group(1).rstrip() + "\n")
    return "".join(linhas).encode("utf-8")


VAZAMENTOS = True   # P1: todo teste confere também que nenhum objeto do runtime sobra
CINZAC = False      # P3: --cinzac
CINZAC_O2 = False   # P9: --O2 (com --cinzac)
CINZAC_ASAN = False # Q2: --asan (com --cinzac)
PASTA_NATIVA = None # onde ficam os executáveis gerados (temporária)
NAO_SUPORTADO = 75  # código de saída do cinzac para "ainda não suportado"
contador_nativo = 0
executados_nativos = 0   # testes que rodaram como executável nativo (não só a compilação)


def ler_ambiente(caminho):
    """Ambiente do processo: o atual mais as variáveis de `// env: NOME=valor`.
    (tests/czm.mod faz de tests/ a raiz do projeto: `import modulos.geom;` vale em
    qualquer subpasta.) Com o modo sem vazamento (o padrão), o
    programa sai com código 70 se sobrar algum objeto do runtime ao terminar."""
    env = dict(os.environ)
    if VAZAMENTOS:
        env["CINZA_VAZAMENTOS"] = "1"
    for linha in caminho.read_text(encoding="utf-8-sig").splitlines():
        m = RE_ENV.search(linha)
        if m:
            env[m.group(1)] = m.group(2).rstrip()
    return env


def ler_expectativas(caminho):
    """Retorna (linhas esperadas no stdout, trechos de erro esperados, trechos proibidos)."""
    esperado, erros, proibidos = [], [], []
    for linha in caminho.read_text(encoding="utf-8-sig").splitlines():
        m = RE_EXPECT_ERROR.search(linha)
        if m:
            erros.append(m.group(1).rstrip())
            continue
        m = RE_EXPECT_NOT.search(linha)
        if m:
            proibidos.append(m.group(1).rstrip())
            continue
        m = RE_EXPECT.search(linha)
        if m:
            esperado.append(m.group(1).rstrip())
    return esperado, erros, proibidos


def ler_codigo_saida(caminho):
    """Código de `// expect-exit: N`, ou 0 se não houver."""
    for linha in caminho.read_text(encoding="utf-8-sig").splitlines():
        m = RE_EXPECT_EXIT.search(linha)
        if m:
            return int(m.group(1))
    return 0


def eh_teste(caminho):
    """Numa pasta com czm.mod próprio abaixo de tests/ (um projeto de exemplo, como
    projetos/crud_contatos), só os arquivos com expectativas são testes; o resto é
    o código do projeto, importado por eles. Fora disso, todo .cinza é teste (e
    um sem expectativa falha, para não passar despercebido)."""
    pasta = caminho.parent
    while pasta != DIR_TESTES and DIR_TESTES in pasta.parents:
        if (pasta / "czm.mod").is_file():
            esperado, erros, _ = ler_expectativas(caminho)
            return bool(esperado or erros or ler_codigo_saida(caminho))
        pasta = pasta.parent
    return True


def descrever_codigo(codigo):
    """Traduz códigos de saída de crash em algo legível."""
    if codigo < 0:
        return f"{codigo} (morto pelo sinal {-codigo})"
    if codigo > 0xFFFF:  # NTSTATUS do Windows, ex.: 0xC00000FD = stack overflow
        return f"{codigo} (0x{codigo:08X}, crash do processo)"
    return str(codigo)


def rodar(binario, caminho):
    """Executa um teste. Retorna (passou, motivo, detalhes); passou é None quando o
    cinzac ainda não compila o programa (modo --cinzac)."""
    global contador_nativo, executados_nativos
    esperado, erros, proibidos = ler_expectativas(caminho)
    codigo_esperado = ler_codigo_saida(caminho)
    if not esperado and not erros and not codigo_esperado:
        return False, "nenhum '// expect' encontrado no arquivo", ""

    # Q7: um exemplo do livro roda de dentro da pasta dele, com o nome puro (ola.cinza:2:23: ...);
    # Q15: um teste de extensão também, de dentro do projeto dele (na cópia temporária)
    base = next((b for b in BASES_PROPRIAS if b in caminho.parents), None)
    if base is not None:
        partes = caminho.relative_to(base).parts   # Q7: modelo/teste.cinza num projeto
        pasta_teste, arquivo = base / partes[0], "/".join(partes[1:])
    else:
        pasta_teste, arquivo = RAIZ, str(caminho.relative_to(RAIZ))
    comando = [str(binario), arquivo] + ler_argumentos(caminho)
    proc = None
    if CINZAC:
        contador_nativo += 1
        exe = PASTA_NATIVA / f"t{contador_nativo}.exe"
        try:
            opcoes = (["-O2"] if CINZAC_O2 else []) + (["--asan"] if CINZAC_ASAN else [])
            comp = subprocess.run([str(binario), arquivo, "-o", str(exe)] + opcoes,
                                  cwd=pasta_teste, capture_output=True, timeout=TIMEOUT_S * 2,
                                  env=ler_ambiente(caminho))
        except subprocess.TimeoutExpired:
            return False, f"tempo esgotado na compilação ({TIMEOUT_S * 2} s)", ""
        if comp.returncode == NAO_SUPORTADO:
            msg = comp.stderr.decode("utf-8", errors="replace").strip().splitlines()
            motivo = msg[-1].split("ainda não suportado: ", 1)[-1] if msg else "?"
            return None, motivo, ""
        if comp.returncode != 0:
            proc = comp   # erro de compilação: é a saída do teste
        else:
            comando = [str(exe)] + ler_argumentos(caminho)
            executados_nativos += 1

    try:
        if proc is None:
            # Q7: o executável nativo também roda na pasta do teste (a de um exemplo do livro, que pode
            # gravar arquivos; antes rodava na raiz do repositório). Para os outros testes, é a raiz.
            proc = subprocess.run(comando, cwd=pasta_teste, capture_output=True,
                                  timeout=TIMEOUT_S, env=ler_ambiente(caminho), input=ler_entrada(caminho))
    except subprocess.TimeoutExpired:
        return False, f"tempo esgotado ({TIMEOUT_S} s)", ""

    stdout = proc.stdout.decode("utf-8", errors="replace").replace("\r\n", "\n")
    stderr = proc.stderr.decode("utf-8", errors="replace").replace("\r\n", "\n")
    linhas = stdout.splitlines()
    if not CINZAC and proc.returncode == NAO_SUPORTADO and "ainda não suportado: " in stderr:
        # Q13: o cinza devolve o código do cinzac
        return None, stderr.strip().splitlines()[-1].split("ainda não suportado: ", 1)[-1], ""
    detalhes = (
        f"    código de saída: {descrever_codigo(proc.returncode)}\n"
        f"    esperado stdout: {esperado}\n"
        f"    obtido   stdout: {linhas}\n"
        f"    esperado erro:   {erros}\n"
        f"    obtido   stderr: {stderr.strip()!r}"
    )

    if proc.returncode == 70 and "[vazamentos]" in stderr:
        linha = next(l for l in stderr.splitlines() if "[vazamentos]" in l)
        return False, "vazamento de memória: " + linha.replace("[vazamentos] ", ""), detalhes

    presentes = [t for t in proibidos if t in stdout + stderr]
    if presentes:
        return False, f"saída contém trecho proibido {presentes}", detalhes

    if erros:
        if proc.returncode == 0:
            return False, "esperava erro, mas o programa terminou com sucesso", detalhes
        # Fase 2.5: erro de compilação ou de runtime sai com código 1 (crash não conta)
        if proc.returncode != 1:
            return False, f"código de saída {descrever_codigo(proc.returncode)}, esperado 1", detalhes
        saida = stdout + stderr
        faltando = [e for e in erros if e not in saida]
        if faltando:
            return False, f"mensagem de erro não contém {faltando}", detalhes
        if linhas[:len(esperado)] != esperado:
            return False, "stdout antes do erro difere do esperado", detalhes
        return True, "", ""

    if proc.returncode != codigo_esperado:
        return False, (f"código de saída {descrever_codigo(proc.returncode)}, esperado "
                       f"{codigo_esperado}"), detalhes
    if linhas != esperado:
        return False, "stdout difere do esperado", detalhes
    # um programa que termina bem não escreve na saída de erro (pegava o "libunwind: pc not in
    # table" que o executável nativo do Windows escrevia a cada erro capturado)
    if codigo_esperado == 0 and stderr.strip():
        return False, "saída de erro num programa que terminou bem", detalhes
    return True, "", ""


def exemplos_da_spec(filtro):
    """Extrai os exemplos executáveis de spec/*.md e de livro/*.md (Q7). Devolve
    [(nome, caminho)], com nome no formato "spec/arquivo.md:linha" (ou "livro/...")."""
    DIR_EXEMPLOS.mkdir(exist_ok=True)
    for velho in DIR_EXEMPLOS.glob("*.cinza"):
        velho.unlink()
    exemplos = exemplos_do_livro(filtro)
    fontes = [(DIR_SPEC, "spec")] if DIR_SPEC.is_dir() else []
    for md, origem in ((md, origem) for pasta, origem in fontes for md in sorted(pasta.glob("*.md"))):
        texto = md.read_text(encoding="utf-8")
        pendente = RE_PENDENTES.search(texto)
        if pendente:
            n = len(RE_BLOCO.findall(texto))
            print(f"PEND  {origem}/{md.name}: {n} exemplos fora da suíte ({pendente.group(1)})")
            continue
        for m in RE_BLOCO.finditer(texto):
            codigo = m.group(1)
            if not (RE_EXPECT.search(codigo) or RE_EXPECT_ERROR.search(codigo) or
                    any(RE_EXPECT.search(l) or RE_EXPECT_ERROR.search(l) or RE_EXPECT_EXIT.search(l)
                        for l in codigo.splitlines())):
                continue
            linha = texto.count("\n", 0, m.start()) + 1
            nome = f"{origem}/{md.name}:{linha}"
            if filtro and filtro not in nome:
                continue
            prefixo = "" if origem == "spec" else origem + "_"   # livro_01-comecando_12
            caminho = DIR_EXEMPLOS / f"{prefixo}{md.stem}_{linha}.cinza"
            caminho.write_text(codigo, encoding="utf-8")
            exemplos.append((nome, caminho))
    return exemplos


# Q7: a cerca pode vir recuada (um bloco dentro de um item de lista): o recuo sai do conteúdo
RE_CERCA = re.compile(r"^(?P<recuo>[ ]*)```(?P<info>[^\n`]*)\r?\n(?P<corpo>.*?)^(?P=recuo)```[ \t]*$",
                      re.M | re.S)


def cercas_do_texto(texto):
    """Os blocos ``` de um .md: (início, fim, palavras da info, conteúdo sem o recuo da cerca)."""
    r = []
    for m in RE_CERCA.finditer(texto):
        recuo = len(m.group("recuo"))
        corpo = "".join(l[recuo:] if l[:recuo].strip() == "" else l
                        for l in m.group("corpo").splitlines(keepends=True))
        r.append((m.start(), m.end(), m.group("info").split(), corpo))
    return r
RE_DIRETIVA_HTML = re.compile(r"<!--[ \t]*(args|stdin|env|exit|nao|projeto|variante|roda)(?::[ \t]?([^\n]*?))?[ \t]*-->\s*$")
# Q7: os projetos de vários arquivos do livro (livro/exemplos/<projeto>/): cada bloco com
# <!-- projeto: nome --> é conferido contra o arquivo do projeto (o livro mostra o arquivo de verdade),
# a não ser que seja uma <!-- variante --> de propósito
CONFERENCIAS_LIVRO = []
DIRETIVAS_LIVRO = {"args": "args", "stdin": "stdin", "env": "env", "exit": "expect-exit",
                   "nao": "expect-not"}


def exemplos_do_livro(filtro):
    """Q7: os exemplos de livro/*.md, no formato do livro (o código num ```cinza, a saída num
    ```saida e o erro num ```erro logo depois; as diretivas em comentários HTML antes). Cada um
    vira DIR_EXEMPLOS_LIVRO/<capítulo>_<linha>/<nome>, com as linhas // da suíte."""
    if DIR_EXEMPLOS_LIVRO.is_dir():
        shutil.rmtree(DIR_EXEMPLOS_LIVRO)
    if not DIR_LIVRO.is_dir():
        return []
    exemplos = []
    for md in sorted(DIR_LIVRO.glob("*.md")) + sorted((DIR_LIVRO / "solucoes").glob("*.md")):
        texto = md.read_text(encoding="utf-8")
        relativo = md.relative_to(DIR_LIVRO).as_posix()   # 01-comecando.md, solucoes/01-comecando.md
        cercas = cercas_do_texto(texto)
        for i, (ini, fim, info, corpo) in enumerate(cercas):
            if not info or info[0] not in ("cinza", "console"):
                continue
            nome_arquivo = info[1] if len(info) > 1 else "prog.cinza"
            # as diretivas: os comentários HTML logo antes do código
            diretivas, antes = [], texto[:ini]
            while (m := RE_DIRETIVA_HTML.search(antes)) and not antes[m.end():].strip():
                diretivas.insert(0, (m.group(1), m.group(2) or ""))
                antes = antes[:m.start()]
            projeto = next((v for d, v in diretivas if d == "projeto"), None)
            variante = any(d == "variante" for d, _ in diretivas)
            roda = next((v for d, v in diretivas if d == "roda"), None)   # outro arquivo do projeto
            diretivas = [(d, v) for d, v in diretivas if d not in ("projeto", "variante", "roda")]
            linha = texto.count("\n", 0, ini) + 1
            if info[0] == "console":
                # Q7: um ```console com <!-- projeto: nome --> antes roda o comando que mostra
                # ([NOME=valor ...] cinza <arquivo> [argumentos]) numa cópia do projeto; os outros
                # consoles são só ilustrativos
                if not projeto:
                    continue
                onde = f"livro/{relativo}:{linha} (o comando)"
                comando = next((l[2:] for l in corpo.splitlines() if l.startswith("$ ")), "")
                partes = shlex.split(comando)
                ambiente = []
                while partes and re.fullmatch(r"\w+=\S*", partes[0]):
                    ambiente.append(("env", partes.pop(0)))
                if (len(partes) < 2 or partes[0] != "cinza" or variante or roda or
                        any(d in ("args", "env") for d, _ in diretivas)):
                    CONFERENCIAS_LIVRO.append((onde, False, "o console de um projeto mostra um comando "
                                               "'[NOME=valor ...] cinza <arquivo> [argumentos]', e as "
                                               "variáveis e os argumentos ficam nele, não em diretivas"))
                    continue
                if any(not a or re.search(r"\s", a) for a in partes[2:]):
                    CONFERENCIAS_LIVRO.append((onde, False, "um argumento vazio ou com espaço não passa "
                                               "pela diretiva args"))
                    continue
                nome_arquivo = partes[1]
                real = DIR_LIVRO / "exemplos" / projeto / nome_arquivo
                if not real.is_file():
                    CONFERENCIAS_LIVRO.append((onde, False, f"livro/exemplos/{projeto}/{nome_arquivo} não existe"))
                    continue
                corpo = real.read_text(encoding="utf-8").replace("\r\n", "\n")
                diretivas = ambiente + ([("args", " ".join(partes[2:]))] if partes[2:] else []) + diretivas
                variante = True   # o arquivo é o do projeto: nada a conferir contra ele
            if projeto and not variante and (not filtro or filtro in f"livro/{relativo}:{linha}"):
                real = DIR_LIVRO / "exemplos" / projeto / nome_arquivo
                if not real.is_file():
                    CONFERENCIAS_LIVRO.append((f"livro/{relativo}:{linha} (o arquivo)", False,
                                               f"livro/exemplos/{projeto}/{nome_arquivo} não existe"))
                elif real.read_text(encoding="utf-8").replace("\r\n", "\n").rstrip("\n") != corpo.rstrip("\n"):
                    CONFERENCIAS_LIVRO.append((f"livro/{relativo}:{linha} (o arquivo)", False,
                                               f"o bloco difere de livro/exemplos/{projeto}/{nome_arquivo} "
                                               "(ou marque-o <!-- variante -->)"))
                else:
                    CONFERENCIAS_LIVRO.append((f"livro/{relativo}:{linha} (o arquivo)", True, ""))
            # os blocos de saída e de erro logo depois (um ```console no meio, com o comando que o
            # leitor digita, é só ilustrativo)
            saida, erros, ultimo = [], [], fim
            for (ini2, fim2, info2, corpo2) in cercas[i + 1:]:
                if texto[ultimo:ini2].strip() or not info2 or info2[0] not in ("saida", "erro", "console"):
                    # Q7: uma diretiva entre o código e a saída deixaria o exemplo só ilustrativo, sem
                    # aviso (a diretiva vai antes do código)
                    entre = texto[ultimo:ini2]
                    if (info2 and info2[0] in ("saida", "erro") and entre.strip() and
                            not re.sub(r"<!--.*?-->", "", entre, flags=re.S).strip()):
                        CONFERENCIAS_LIVRO.append((f"livro/{relativo}:{texto.count(chr(10), 0, ini) + 1} (a diretiva)",
                                                   False, "uma diretiva entre o código e a saída: ela vai antes do código"))
                    break
                if info2[0] == "console":
                    ultimo = fim2
                    continue
                (saida if info2[0] == "saida" else erros).extend(corpo2.splitlines())
                ultimo = fim2
            if not saida and not erros and not any(d == "exit" for d, _ in diretivas):
                continue   # só ilustrativo
            nome = f"livro/{relativo}:{linha}"
            if filtro and filtro not in nome:
                continue
            linhas = [corpo.rstrip("\n"), ""]
            linhas += [f"// {DIRETIVAS_LIVRO[d]}: {v}" for d, v in diretivas]
            linhas += [f"// expect: {l}".rstrip() if l else "// expect:" for l in saida]
            linhas += [f"// expect-error: {l}" for l in erros if l.strip()]
            pasta = DIR_EXEMPLOS_LIVRO / f"{relativo[:-3].replace('/', '-')}_{linha}"
            if projeto:   # Q7: roda numa cópia do projeto, com o arquivo do bloco no lugar
                shutil.copytree(DIR_LIVRO / "exemplos" / projeto, pasta)
            else:
                pasta.mkdir(parents=True)
            caminho = pasta / nome_arquivo
            caminho.parent.mkdir(parents=True, exist_ok=True)
            if projeto and roda:   # o bloco é um módulo; as expectativas vão no arquivo que roda
                caminho.write_text(corpo, encoding="utf-8")
                caminho = pasta / roda
                linhas[0] = caminho.read_text(encoding="utf-8").rstrip("\n")
            caminho.write_text("\n".join(linhas) + "\n", encoding="utf-8")
            exemplos.append((nome, caminho))
    # Q7: o apêndice A repete a EBNF da spec (capítulo 2): os blocos precisam ser iguais, na ordem
    apendice = DIR_LIVRO / "apendice-a-gramatica.md"
    if apendice.is_file() and (not filtro or filtro in "livro/apendice-a-gramatica.md"):
        def blocos_ebnf(md):
            texto = md.read_text(encoding="utf-8").replace("\r\n", "\n")
            return [corpo for _, _, info, corpo in cercas_do_texto(texto) if info == ["ebnf"]]
        iguais = blocos_ebnf(apendice) == blocos_ebnf(DIR_SPEC / "02-gramatica.md")
        CONFERENCIAS_LIVRO.append(("livro/apendice-a-gramatica.md (a EBNF da spec)", iguais,
                                   "" if iguais else "os blocos ebnf diferem dos de spec/02-gramatica.md"))
    # Q7: o apêndice D lista as funções da biblioteca: as assinaturas de cada módulo são as da spec
    apendice = DIR_LIVRO / "apendice-d-biblioteca.md"
    if apendice.is_file() and (not filtro or filtro in "livro/apendice-d-biblioteca.md"):
        def assinaturas(md):
            modulo, cabecalho, r = "embutidas", None, {}
            for l in md.read_text(encoding="utf-8").replace("\r\n", "\n").split("\n"):
                if (m := re.match(r"^### `(\w+)`", l)):
                    modulo = m.group(1)
                elif l.startswith("|"):
                    celulas = [c.strip() for c in re.split(r"(?<!\\)\|", l)[1:-1]]
                    if cabecalho is None:
                        cabecalho = celulas[0]
                    elif cabecalho in ("Função", "Método") and not set(celulas[0]) <= set("-: "):
                        r.setdefault(modulo, []).append(celulas[0])
                else:
                    cabecalho = None
            return r
        do_livro, da_spec = assinaturas(apendice), assinaturas(DIR_SPEC / "06-biblioteca.md")
        diferentes = sorted(m for m in set(do_livro) | set(da_spec) if do_livro.get(m) != da_spec.get(m))
        CONFERENCIAS_LIVRO.append(("livro/apendice-d-biblioteca.md (as assinaturas da spec)", not diferentes,
                                   f"diferem da spec 6 em: {', '.join(diferentes)}"))
    return exemplos


def testes_do_livro(filtro):
    """Q7: nos projetos de exemplo do livro (livro/exemplos/<projeto>/, com czm.mod), os arquivos
    com expectativas. (As soluções dos exercícios são livro/solucoes/*.md, no formato do livro.)"""
    testes = []
    for p in sorted(DIR_LIVRO.rglob("*.cinza")) if DIR_LIVRO.is_dir() else []:
        partes = p.relative_to(DIR_LIVRO).parts
        if partes[0] == "exemplos":
            esperado, erros, _ = ler_expectativas(p)
            eh = bool(esperado or erros or ler_codigo_saida(p))
        else:
            eh = False
        nome = "livro/" + p.relative_to(DIR_LIVRO).as_posix()
        if eh and filtro in nome:
            testes.append((nome, p))
    return testes


def confere_versao(binario):
    """Q5: a versão é uma só — a de versao.h, a da spec (spec/README.md) e a que o compilador
    mostra em --version."""
    m = re.search(r'#define CINZA_VERSAO "([^"]+)"', (RAIZ / "versao.h").read_text(encoding="utf-8"))
    versao = m.group(1) if m else "?"
    spec = (RAIZ / "spec" / "README.md").read_text(encoding="utf-8")
    problemas = []
    if f"Versão {versao} ·" not in spec:
        problemas.append(f"a spec (spec/README.md) não diz 'Versão {versao}'")
    if binario.exists():
        saida = subprocess.run([str(binario), "--version"], capture_output=True).stdout.decode("utf-8", "replace")
        if not re.match(rf"cinzac? {re.escape(versao)}\s", saida):
            problemas.append(f"'{binario.name} --version' mostrou {saida.strip()!r}, não a versão {versao}")
    for p in problemas:
        print(f"FAIL  versão: {p}")
    return not problemas


def testes_do_formatador(binario, programas):
    """Q6: o cinza fmt. Cada tests/formatador/X.entrada.cinza dá exatamente X.saida.cinza (e a saída
    não muda se formatada de novo), ou recusa com o trecho de X.erro. E em todos os programas da
    suíte o formatador é idempotente e nunca recusa um programa por mudar os tokens."""
    def fmt(entrada):
        r = subprocess.run([str(binario), "fmt", "-"], input=entrada, capture_output=True, timeout=TIMEOUT_S)
        return r.returncode, r.stdout, r.stderr.decode("utf-8", "replace")

    resultados = []
    pasta = DIR_TESTES / "formatador"
    for entrada in sorted(pasta.glob("*.entrada.cinza")):
        base = entrada.name[: -len(".entrada.cinza")]
        nome = f"formatador/{base}"
        rc, saida, err = fmt(entrada.read_bytes())
        esperada = pasta / f"{base}.saida.cinza"
        erro = pasta / f"{base}.erro"
        if erro.exists():
            trecho = erro.read_text(encoding="utf-8").strip()
            ok = rc != 0 and trecho in err
            resultados.append((nome, ok, f"esperada a recusa com {trecho!r}; rc={rc}, {err.strip()!r}"))
        elif esperada.exists():
            if rc != 0:
                resultados.append((nome, False, f"recusou: {err.strip()}"))
            elif saida != esperada.read_bytes():
                resultados.append((nome, False, "a saída difere de " + esperada.name))
            else:
                rc2, saida2, _ = fmt(saida)
                resultados.append((nome, rc2 == 0 and saida2 == saida, "formatar de novo muda a saída"))
        else:
            resultados.append((nome, False, f"falta {base}.saida.cinza ou {base}.erro"))

    problemas = []
    for p in programas:
        if not isinstance(p, Path) or p.suffix != ".cinza":
            continue
        rc, saida, err = fmt(p.read_bytes())
        if rc != 0:
            if "mudaria os tokens" in err:
                problemas.append(f"{p.relative_to(DIR_TESTES).as_posix()}: {err.strip()}")
            continue   # erro léxico ou de sintaxe: recusa certa
        rc2, saida2, _ = fmt(saida)
        if rc2 != 0 or saida2 != saida:
            problemas.append(f"{p.relative_to(DIR_TESTES).as_posix()}: formatar de novo muda o resultado")
    resultados.append(("formatador/a suíte (idempotente, os mesmos tokens)", not problemas, "; ".join(problemas[:3])))
    return resultados


def testes_de_pacotes(binario):
    """Q10: as dependências locais do czm.mod (requer ./caminho [as nome]): a transitiva, o 'as',
    e os erros do czm.mod e dos nomes de pacote, cada caso numa pasta temporária."""
    r = []

    def projeto(base, arquivos):
        for caminho, texto in arquivos.items():
            p = base / caminho
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(texto, encoding="utf-8")

    def roda(base, *args):
        p = subprocess.run([str(binario), *args], cwd=base, capture_output=True, timeout=TIMEOUT_S)
        return p.returncode, p.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), p.stderr.decode("utf-8", "replace")

    LIB_A = {"libs/a/czm.mod": "projeto alfa\nrequer ../b\n",
             "libs/a/x.cinza": "module x;\nimport beta.y;\npub fn f() -> string { return \"x+\" + y.g(); }\n",
             "libs/b/czm.mod": "projeto beta\n",
             "libs/b/y.cinza": "module y;\npub fn g() -> string { return \"y\"; }\n"}
    casos = [
        ("transitiva", {**LIB_A, "czm.mod": "projeto app\nrequer ./libs/a\n",
                        "main.cinza": "import alfa.x;\nfn main() { print(x.f()); }\n"}, 0, "x+y\n"),
        ("as", {**LIB_A, "czm.mod": "requer ./libs/a as outro\n",
                "main.cinza": "import outro.x;\nfn main() { print(x.f()); }\n"}, 0, "x+y\n"),
        ("sem nome", {"czm.mod": "requer ./libs/c\n", "libs/c/czm.mod": "// sem projeto\n",
                      "main.cinza": "fn main() { }\n"}, 1, "não declara o nome no czm.mod dela"),
        ("nomes repetidos", {"czm.mod": "requer ./libs/c\nrequer ./libs/d\n", "libs/c/czm.mod": "projeto util\n",
                             "libs/d/czm.mod": "projeto util\n", "main.cinza": "fn main() { }\n"},
         1, "dois pacotes com o nome 'util' (linhas 1 e 2)"),
        ("nome igual a pasta", {"czm.mod": "requer ./libs/c\n", "libs/c/czm.mod": "projeto libs\n",
                                "main.cinza": "fn main() { }\n"}, 1, "é também uma pasta do projeto"),
        ("nome igual a arquivo", {"czm.mod": "requer ./libs/c\n", "libs/c/czm.mod": "projeto util\n",
                                  "util.cinza": "module util;\n", "main.cinza": "fn main() { }\n"},
         1, "é também um arquivo do projeto ('util.cinza')"),
        ("nome de nativo", {"czm.mod": "requer ./libs/c as Math\n", "libs/c/czm.mod": "projeto c\n",
                            "main.cinza": "fn main() { }\n"}, 1, "tem o nome de um módulo da biblioteca padrão"),
        ("declaração desconhecida", {"czm.mod": "projeto app\nversao 1\n", "main.cinza": "fn main() { }\n"},
         1, "czm.mod:2:1: ImportError: declaração desconhecida no czm.mod: 'versao'"),
        ("cinza nova demais", {"czm.mod": "cinza 9.0\n", "main.cinza": "fn main() { }\n"}, 1, "o projeto pede a Cinza 9.0"),
        ("dependência que não existe", {"czm.mod": "requer ../nada\n", "main.cinza": "fn main() { }\n"},
         1, "a dependência '../nada' não é um projeto"),
        ("módulo que falta", {**LIB_A, "czm.mod": "requer ./libs/a\n", "main.cinza": "import alfa.zz;\nfn main() { }\n"},
         1, "o pacote 'alfa' não tem o módulo 'zz'"),
        ("git sem versão", {"czm.mod": "requer github.com/ana/json\n", "main.cinza": "fn main() { }\n"},
         1, "precisa da versão (uma tag)"),
        # revisão bruta, item 23: uma origem que o git leria como opção
        ("origem que começa com -", {"czm.mod": "requer --upload-pack=touch://x v1.0.0\n",
                                     "main.cinza": "fn main() { }\n"},
         1, "começa com '-' (o git a leria como uma opção)"),
    ]
    for nome, arquivos, rc_esperado, esperado in casos:
        with tempfile.TemporaryDirectory(prefix="cinza_pacote_") as pasta:
            base = Path(pasta)
            projeto(base, arquivos)
            rc, out, err = roda(base, "main.cinza")
            ok = rc == rc_esperado and (esperado in out if rc_esperado == 0 else esperado in err)
            r.append((f"pacotes/{nome}", ok, f"código {rc}, saída {out!r}, stderr {err.strip()!r}"))
    return r


def testes_de_pacotes_git(binario):
    """Q10: os pacotes git — cinza add/get/remove com repositórios git temporários (file://), o
    czm.lock (a versão, o commit e o hash), a seleção das versões (a maior pedida na mesma major;
    majors diferentes são erro) e as conferências da compilação (o lock, o cache e o hash)."""
    import shutil
    r = []
    try:
        subprocess.run(["git", "--version"], capture_output=True, check=True)
    except (OSError, subprocess.CalledProcessError):
        return [("pacotes-git/git instalado", False, "os testes de pacotes git precisam do git")]

    def git(pasta, *args):
        subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", "-c", "core.autocrlf=false", *args],
                       cwd=pasta, capture_output=True, check=True)

    def escreve(base, arquivos):
        for caminho, texto in arquivos.items():
            p = base / caminho
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(texto.encode("utf-8"))

    def repo(base, nome, versoes):
        """um repositório com um commit e uma tag por versão: {tag: {arquivo: texto}}"""
        pasta = base / "repos" / nome
        pasta.mkdir(parents=True)
        git(pasta, "init", "-q")
        for tag, arquivos in versoes.items():
            escreve(pasta, arquivos)
            git(pasta, "add", "-A")
            git(pasta, "commit", "-qm", tag)
            git(pasta, "tag", tag)
        return "file://" + pasta.as_posix()

    def roda(base, *args):
        amb = dict(os.environ, CINZA_PACOTES=str(base / "cache"))
        p = subprocess.run([str(binario), *args], cwd=base / "app", capture_output=True, timeout=TIMEOUT_S * 2, env=amb)
        return p.returncode, p.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), p.stderr.decode("utf-8", "replace")

    def json_v(v, extra=""):
        return {"czm.mod": "projeto json\ncinza 0.9\n" + extra,
                "json.cinza": "module json;\npub fn v() -> string { return \"" + v + "\"; }\n"}

    APP = {"app/czm.mod": "projeto app\n", "app/main.cinza": "import json;\nfn main() { print(json.v()); }\n"}

    def caso(nome, passo):
        with tempfile.TemporaryDirectory(prefix="cz_") as pasta:
            base = Path(pasta)
            try:
                ok, detalhe = passo(base)
            except subprocess.CalledProcessError as e:
                ok, detalhe = False, f"git falhou: {e.cmd} {e.stderr!r}"
            r.append((f"pacotes-git/{nome}", ok, detalhe))

    def add_e_roda(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0"), "v1.1.0": json_v("1.1")})
        escreve(base, APP)
        rc1, _, e1 = roda(base, "add", url, "v1.0.0")
        lock = (base / "app" / "czm.lock").read_text(encoding="utf-8") if (base / "app" / "czm.lock").exists() else ""
        rc2, o2, e2 = roda(base, "main.cinza")
        mod = (base / "app" / "czm.mod").read_text(encoding="utf-8")
        ok = (rc1 == 0 and rc2 == 0 and o2 == "1.0\n" and f"requer {url} v1.0.0" in mod and
              re.search(r"pacote \S+ v1\.0\.0 [0-9a-f]{40} sha256-[0-9a-f]{64}", lock) is not None)
        return ok, f"add {rc1} {e1!r}; roda {rc2} {o2!r} {e2!r}; lock {lock!r}"
    caso("add com versão grava o czm.mod e o czm.lock", add_e_roda)

    def add_ultima(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0"), "v1.10.0": json_v("1.10"), "v1.9.0": json_v("1.9")})
        escreve(base, APP)
        rc1, _, e1 = roda(base, "add", url)
        rc2, o2, e2 = roda(base, "main.cinza")
        return rc1 == 0 and o2 == "1.10\n", f"add {rc1} {e1!r}; roda {rc2} {o2!r} {e2!r}"
    caso("add sem versão pega a maior tag", add_ultima)

    def mvs(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0"), "v1.2.0": json_v("1.2"), "v1.3.0": json_v("1.3")})
        url_b = repo(base, "beta", {"v0.1.0": {"czm.mod": f"projeto beta\nrequer {url} v1.2.0\n",
                                               "beta.cinza": "module beta;\nimport json;\npub fn b() -> string { return json.v(); }\n"}})
        escreve(base, {"app/czm.mod": f"projeto app\nrequer {url} v1.0.0\nrequer {url_b} v0.1.0\n",
                       "app/main.cinza": "import json;\nimport beta;\nfn main() { print(json.v() + \" \" + beta.b()); }\n"})
        rc1, _, e1 = roda(base, "get")
        rc2, o2, e2 = roda(base, "main.cinza")
        return rc1 == 0 and o2 == "1.2 1.2\n", f"get {rc1} {e1!r}; roda {rc2} {o2!r} {e2!r}"
    caso("a maior versão pedida vale para todos", mvs)

    def major(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0"), "v2.0.0": json_v("2.0")})
        url_b = repo(base, "beta", {"v0.1.0": {"czm.mod": f"projeto beta\nrequer {url} v2.0.0\n",
                                               "beta.cinza": "module beta;\n"}})
        escreve(base, {"app/czm.mod": f"projeto app\nrequer {url} v1.0.0\nrequer {url_b} v0.1.0\n",
                       "app/main.cinza": "fn main() { }\n"})
        rc, _, e = roda(base, "get")
        return rc == 1 and "conflito de versões" in e and "pede v1.0.0" in e and "pede v2.0.0" in e, f"{rc} {e!r}"
    caso("majors diferentes são erro", major)

    def sem_get(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0")})
        escreve(base, {"app/czm.mod": f"requer {url} v1.0.0\n", "app/main.cinza": "fn main() { }\n"})
        rc, _, e = roda(base, "main.cinza")
        return rc == 1 and "não está no czm.lock: rode 'cinza get'" in e, f"{rc} {e!r}"
    caso("sem o cinza get, a compilação pede", sem_get)

    def sem_cache(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0")})
        escreve(base, APP)
        roda(base, "add", url)
        shutil.rmtree(base / "cache")
        rc, _, e = roda(base, "main.cinza")
        rc2, _, _ = roda(base, "get")
        rc3, o3, _ = roda(base, "main.cinza")
        return rc == 1 and "não está no cache" in e and rc2 == 0 and o3 == "1.0\n", f"{rc} {e!r}; get {rc2}; {o3!r}"
    caso("sem o cache, o cinza get baixa de novo", sem_cache)

    def alterado(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0")})
        escreve(base, APP)
        roda(base, "add", url)
        [arq] = (base / "cache").glob("json-*@v1.0.0/json.cinza")
        arq.write_text("module json;\npub fn v() -> string { return \"mexido\"; }\n", encoding="utf-8")
        rc, _, e = roda(base, "main.cinza")
        rc2, _, e2 = roda(base, "get")
        rc3, o3, _ = roda(base, "main.cinza")
        return (rc == 1 and "não confere com o hash do czm.lock" in e and rc2 == 0 and o3 == "1.0\n",
                f"{rc} {e!r}; get {rc2} {e2!r}; {o3!r}")
    caso("o cache alterado é recusado, e o get o refaz", alterado)

    def tag_movida(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0")})
        escreve(base, APP)
        roda(base, "add", url)
        pasta = base / "repos" / "json"
        escreve(pasta, json_v("outro"))
        git(pasta, "commit", "-qam", "outro")
        git(pasta, "tag", "-f", "v1.0.0")
        shutil.rmtree(base / "cache")
        rc, o, e = roda(base, "get")
        # Q7: o que acabou de ser baixado não é baixado de novo (antes, "baixando" saía duas vezes)
        return (rc == 1 and "mudou no repositório (a tag foi movida)" in e and o.count("baixando") == 1,
                f"{rc} {o!r} {e!r}")
    caso("a tag movida no repositório é recusada (e baixada uma vez só)", tag_movida)

    def desatualizado(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0"), "v1.1.0": json_v("1.1")})
        escreve(base, APP)
        roda(base, "add", url, "v1.0.0")
        escreve(base, {"app/czm.mod": f"projeto app\nrequer {url} v1.1.0\n"})
        rc, _, e = roda(base, "main.cinza")
        return rc == 1 and "o czm.lock está desatualizado; rode 'cinza get'" in e, f"{rc} {e!r}"
    caso("o czm.lock desatualizado é recusado", desatualizado)

    def remove(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0")})
        escreve(base, APP)
        roda(base, "add", url, "as", "js")
        rc, _, e = roda(base, "remove", "js")
        mod = (base / "app" / "czm.mod").read_text(encoding="utf-8")
        return (rc == 0 and "requer" not in mod and not (base / "app" / "czm.lock").exists(),
                f"{rc} {e!r}; czm.mod {mod!r}")
    caso("remove tira a linha e o czm.lock", remove)

    def git_com_local(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0", "requer ../outro\n")})
        escreve(base, {"app/czm.mod": f"requer {url} v1.0.0\n", "app/main.cinza": "fn main() { }\n"})
        rc, _, e = roda(base, "get")
        return rc == 1 and "um pacote git não pode ter" in e, f"{rc} {e!r}"
    caso("um pacote git com dependência local é erro", git_com_local)

    def tag_inexistente(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0")})
        escreve(base, APP)
        rc, _, e = roda(base, "add", url, "v9.0.0")
        mod = (base / "app" / "czm.mod").read_text(encoding="utf-8")
        return rc == 1 and "não foi possível baixar" in e and mod == "projeto app\n", f"{rc} {e!r}; {mod!r}"
    caso("a tag que não existe é erro, e o czm.mod fica como estava", tag_inexistente)

    def comentario_e_url(base):
        url = repo(base, "json", {"v1.0.0": json_v("1.0")})
        escreve(base, {"app/czm.mod": f"projeto app // o app\nrequer {url} v1.0.0 // o json\n",
                       "app/main.cinza": "import json;\nfn main() { print(json.v()); }\n"})
        rc1, _, e1 = roda(base, "get")
        rc2, o2, e2 = roda(base, "main.cinza")
        return rc1 == 0 and o2 == "1.0\n", f"get {rc1} {e1!r}; {rc2} {o2!r} {e2!r}"
    caso("o // de uma URL não é comentário", comentario_e_url)

    def add_local_de_subpasta(base):
        escreve(base, {"app/czm.mod": "projeto app\n", "app/src/main.cinza": "import util.u;\nfn main() { print(u.f()); }\n",
                       "libs/util/czm.mod": "projeto util\n",
                       "libs/util/u.cinza": "module u;\npub fn f() -> string { return \"u\"; }\n"})
        amb = dict(os.environ, CINZA_PACOTES=str(base / "cache"))
        p = subprocess.run([str(binario), "add", "../../libs/util"], cwd=base / "app" / "src", capture_output=True,
                           timeout=TIMEOUT_S, env=amb)
        mod = (base / "app" / "czm.mod").read_text(encoding="utf-8")
        rc2, o2, e2 = roda(base, "src/main.cinza")
        return (p.returncode == 0 and "requer ../libs/util\n" in mod and o2 == "u\n",
                f"add {p.returncode} {p.stderr!r}; czm.mod {mod!r}; roda {rc2} {o2!r} {e2!r}")
    caso("add local de uma subpasta grava o caminho a partir da raiz", add_local_de_subpasta)
    return r


# Q12: o "olá, mundo" do cinzac era 2,35 MB, quase tudo custo fixo (a runtime, a libc++, a depuração);
# com o --gc-sections e o -s da ligação ficou em ~1,16 MB no Windows. O limite pega uma volta a crescer
# sem ninguém ver; o tamanho de verdade vai no nome do teste
LIMITE_OLA_MUNDO = 1_500_000


def teste_do_tamanho(binario):
    with tempfile.TemporaryDirectory(prefix="cinza_tamanho_") as pasta:
        base = Path(pasta)
        (base / "ola.cinza").write_text('fn main() {\n  print("ola, mundo!");\n}\n', encoding="utf-8")
        exe = base / ("ola.exe" if os.name == "nt" else "ola")
        p = subprocess.run([str(binario), "ola.cinza", "-o", str(exe)], cwd=base, capture_output=True,
                           timeout=TIMEOUT_S * 2)
        if p.returncode != 0 or not exe.is_file():
            return [("tamanho/olá, mundo", False, f"não compilou: {p.stderr.decode('utf-8', 'replace').strip()}")]
        tamanho = exe.stat().st_size
        # o limite é o da ligação embutida (o lld, com a runtime e as bibliotecas de runtime/: a dos
        # pacotes); ligado pelo g++ ou pelo clang do sistema (o build do Linux a partir da fonte), o
        # tamanho depende da libstdc++ de lá, e o teste só o mostra
        # (com CINZA_GXX — o make test-llvm-debug, com o ASan — a ligação também é externa)
        runtime = Path(binario).resolve().parent / "runtime"
        if os.environ.get("CINZA_GXX") or not ((runtime / "crt1.o").is_file() or (runtime / "crt2.o").is_file()):
            return [(f"tamanho/olá, mundo: {tamanho} bytes (ligado pelo compilador do sistema: sem limite)",
                     True, "")]
        return [(f"tamanho/olá, mundo: {tamanho} bytes (limite {LIMITE_OLA_MUNDO})", tamanho <= LIMITE_OLA_MUNDO,
                 "o executável cresceu além do limite (Q12: o --gc-sections e o -s da ligação)")]


def testes_da_versao(binario):
    """Revisão bruta, item 18: a versão é uma só — a do versao.h é a do cinza --version, da spec, do
    INSTALAR.md, do capítulo 1 do livro e da extensão do VS Code (a 0.9.0 publicada ficou para trás
    da linguagem sem ninguém notar)."""
    texto = (RAIZ / "versao.h").read_text(encoding="utf-8")
    m = re.search(r'#define CINZA_VERSAO "([0-9]+\.[0-9]+\.[0-9]+)"', texto)
    v = m.group(1) if m else "?"
    p = subprocess.run([str(binario), "--version"], capture_output=True, timeout=TIMEOUT_S)
    saida = p.stdout.decode("utf-8", "replace")
    pacote = json.loads((RAIZ / "editor" / "vscode" / "package.json").read_text(encoding="utf-8"))
    lugares = {
        "cinza --version": v in saida,
        "spec/README.md": f"Versão {v} " in (RAIZ / "spec" / "README.md").read_text(encoding="utf-8"),
        "INSTALAR.md": f"cinza {v}\n" in (RAIZ / "INSTALAR.md").read_text(encoding="utf-8").replace("\r\n", "\n"),
        "livro/01-comecando.md": f"cinza {v}\n" in
                                 (RAIZ / "livro" / "01-comecando.md").read_text(encoding="utf-8").replace("\r\n", "\n"),
        "editor/vscode/package.json": pacote.get("version") == v,
    }
    fora = [k for k, ok in lugares.items() if not ok]
    return [("versao/a mesma versão em todos os lugares", bool(m) and not fora,
             f"versao.h: {v}; não conferem: {fora}; --version: {saida.strip()!r}")]


def testes_dos_tokens(binario):
    """Revisão depois da seção S, achado T2: o cinza --tokens mostra o nome de cada token. A tabela
    de nomes (main.cpp) tinha um default que escondia os que faltavam: big, null, yield, module,
    extern e ? saíam como UNKNOWN_TYPE."""
    texto = "module a.b;\nextern fn f(i32? x) -> i32;\nfn main() { i32? y = null; yield; big }\n"
    with tempfile.TemporaryDirectory(prefix="cinza_tokens_") as pasta:
        arq = Path(pasta) / "t.cinza"
        arq.write_text(texto, encoding="utf-8")
        p = subprocess.run([str(binario), "--tokens", str(arq)], capture_output=True, timeout=TIMEOUT_S)
    saida = p.stdout.decode("utf-8", "replace")
    esperados = ["KW_MODULE", "KW_EXTERN", "QUESTION", "KW_NULL", "KW_YIELD", "KW_RESERVADA"]
    faltam = [t for t in esperados if t not in saida]
    return [("tokens/o --tokens dá nome a todo token (big, null, yield, module, extern, ?)",
             not faltam and "UNKNOWN_TYPE" not in saida, f"faltam {faltam}; {saida[-400:]!r}")]


def testes_do_projeto(binario):
    """Q1f: sem czm.mod, um import de arquivo é erro (só os nativos valem); 'cinza init' cria o
    czm.mod e o mesmo programa passa a rodar; um segundo 'init' recusa."""
    r = []
    with tempfile.TemporaryDirectory(prefix="cinza_projeto_") as pasta:
        pasta = Path(pasta)
        (pasta / "util.cinza").write_text("module util;\npub fn dobro(i32 x) -> i32 { return x * 2; }\n", encoding="utf-8")
        (pasta / "main.cinza").write_text("import util;\nimport Math;\nfn main() { print(util.dobro(21), Math.abs(-1)); }\n",
                                          encoding="utf-8")
        (pasta / "so.cinza").write_text("import Math;\nfn main() { print(Math.abs(-2)); }\n", encoding="utf-8")
        def roda(*args):
            p = subprocess.run([str(binario), *args], cwd=pasta, capture_output=True, timeout=TIMEOUT_S)
            return p.returncode, p.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), \
                   p.stderr.decode("utf-8", "replace")
        rc, out, err = roda("main.cinza")
        r.append(("projeto/import sem czm.mod é erro", rc == 1 and "não está num projeto" in err and "cinza init" in err,
                  f"código {rc}, stderr {err.strip()!r}"))
        rc, out, err = roda("so.cinza")
        r.append(("projeto/só nativos, sem czm.mod", rc == 0 and out == "2\n", f"código {rc}, saída {out!r} {err.strip()!r}"))
        rc, out, err = roda("init")
        mod = (pasta / "czm.mod").read_text(encoding="utf-8") if (pasta / "czm.mod").is_file() else ""
        # Q10: com o nome do projeto (o da pasta) e a versão da linguagem
        r.append(("projeto/cinza init cria o czm.mod", rc == 0 and f"projeto {pasta.name}" in mod and "cinza 0.11" in mod,
                  f"código {rc}, {out!r} {err!r}, czm.mod {mod!r}"))
        rc, out, err = roda("main.cinza")
        r.append(("projeto/com czm.mod, o import vale", rc == 0 and out == "42 1\n", f"código {rc}, saída {out!r} {err.strip()!r}"))
        rc, out, err = roda("init")
        r.append(("projeto/init de novo recusa", rc == 1 and "já existe" in err, f"código {rc}, stderr {err.strip()!r}"))
        # revisão bruta, item 32: numa pasta de nome inválido, o czm.mod sai sem 'projeto', com o aviso
        (pasta / "meu-app").mkdir()
        rc, out, err = roda("init", "meu-app")
        mod = (pasta / "meu-app" / "czm.mod").read_text(encoding="utf-8")
        r.append(("projeto/init numa pasta de nome inválido avisa e deixa o 'projeto' comentado",
                  rc == 0 and "aviso" in err and "'meu-app'" in err and "\nprojeto" not in mod and
                  "// projeto nome" in mod and "cinza 0.11" in mod, f"código {rc}, {err!r}, czm.mod {mod!r}"))
    return r


def testes_do_cache(binario):
    """Q13: o cache do cinza — a primeira execução compila e guarda; a segunda roda o mesmo
    executável; muda o programa ou um módulo, compila de novo; um arquivo que passa a existir (um
    Math.cinza no projeto, um czm.mod na pasta) também; um erro de compilação não deixa nada."""
    r = []
    with tempfile.TemporaryDirectory(prefix="cinza_cache_") as base:
        base = Path(base)
        cache, pasta = base / "cache", base / "prog"
        (pasta / "proj").mkdir(parents=True)
        amb = dict(os.environ, CINZA_CACHE=str(cache))

        def roda(arquivo, cwd=pasta):
            p = subprocess.run([str(binario), arquivo], cwd=cwd, capture_output=True, timeout=TIMEOUT_S, env=amb)
            return p.returncode, p.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), \
                   p.stderr.decode("utf-8", "replace")

        def entradas():
            return sorted(p for p in cache.iterdir()) if cache.is_dir() else []

        def executavel():
            e = [p for p in entradas() if (p / "manifesto").is_file()]
            exes = [x for d in e for x in d.iterdir() if x.name.startswith("programa")]
            return exes[0].stat().st_mtime_ns if len(exes) == 1 else None

        (pasta / "a.cinza").write_text('fn main() { print("um"); }\n', encoding="utf-8")
        rc, out, err = roda("a.cinza")
        r.append(("cache/a primeira vez compila e guarda", rc == 0 and out == "um\n" and len(entradas()) == 1,
                  f"código {rc}, saída {out!r} {err.strip()!r}, entradas {entradas()}"))
        antes = executavel()
        rc, out, err = roda("a.cinza")
        r.append(("cache/de novo, o mesmo executável", rc == 0 and out == "um\n" and antes and executavel() == antes,
                  f"código {rc}, saída {out!r} {err.strip()!r}"))
        (pasta / "czm.mod").write_text("projeto prog\n", encoding="utf-8")
        rc, out, err = roda("a.cinza")
        r.append(("cache/um czm.mod que aparece compila de novo", rc == 0 and out == "um\n" and executavel() != antes,
                  f"código {rc}, saída {out!r} {err.strip()!r}"))
        (pasta / "a.cinza").write_text('fn main() { print("dois"); }\n', encoding="utf-8")
        rc, out, err = roda("a.cinza")
        r.append(("cache/o programa mudou", rc == 0 and out == "dois\n", f"código {rc}, saída {out!r} {err.strip()!r}"))

        (pasta / "util.cinza").write_text("module util;\npub fn n() -> i32 { return 42; }\n", encoding="utf-8")
        (pasta / "m.cinza").write_text("import util;\nimport Math;\nfn main() { print(util.n(), Math.abs(-1)); }\n",
                                       encoding="utf-8")
        rc, out, err = roda("m.cinza")
        r.append(("cache/com um módulo", rc == 0 and out == "42 1\n", f"código {rc}, saída {out!r} {err.strip()!r}"))
        (pasta / "util.cinza").write_text("module util;\npub fn n() -> i32 { return 43; }\n", encoding="utf-8")
        rc, out, err = roda("m.cinza")
        r.append(("cache/o módulo mudou", rc == 0 and out == "43 1\n", f"código {rc}, saída {out!r} {err.strip()!r}"))
        (pasta / "Math.cinza").write_text("module Math;\n", encoding="utf-8")
        rc, out, err = roda("m.cinza")
        r.append(("cache/um Math.cinza que aparece no projeto", rc == 1 and "nome do módulo nativo" in err,
                  f"código {rc}, saída {out!r} {err.strip()!r}"))

        n = len(entradas())
        (pasta / "erro.cinza").write_text('fn main() { i32 x = "a"; }\n', encoding="utf-8")
        rc, out, err = roda("erro.cinza")
        r.append(("cache/um erro de compilação não fica", rc == 1 and "SemanticError" in err and len(entradas()) == n,
                  f"código {rc}, {err.strip()!r}, entradas {len(entradas())} (antes {n})"))
    return r


def primeira_linha_durante(cmd, cwd, env, prazo_s):
    """Roda cmd com a saída num pipe e lê a primeira linha por até prazo_s segundos; devolve (a
    linha, se o programa ainda rodava quando ela chegou). Para conferir que o que o programa
    imprimiu aparece antes de uma espera, e não só no fim."""
    import threading
    p = subprocess.Popen(cmd, cwd=cwd, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    linha = []
    leitor = threading.Thread(target=lambda: linha.append(p.stdout.readline()), daemon=True)
    leitor.start()
    leitor.join(prazo_s)
    rodando = p.poll() is None
    try:
        p.kill()
    except OSError:
        pass
    p.wait()
    return (linha[0].decode("utf-8", "replace").strip() if linha else None), rodando


def testes_de_integridade(binario):
    """Revisão bruta (2026-12-04), etapa 1 (segurança e integridade), em processos de verdade:
    o cinzac recusa uma saída que é um arquivo de entrada (item 19); um executável plantado na
    pasta atual não roda pelo cinza get nem pelo Process (item 4); matar o cinza mata o programa e,
    no Windows, os descendentes dele (item 3); os argumentos vão para a main como estão, inclusive
    fora do Latin-1 e com curingas (item 20)."""
    r = []
    windows = os.name == "nt"
    exe = ".exe" if windows else ""
    cinzac = RAIZ / "llvm" / "bin" / f"cinzac{exe}"
    amb = dict(os.environ)
    amb.pop("NoDefaultCurrentDirectoryInExePath", None)   # o Windows padrão procura na pasta atual

    def texto(b):
        return b.decode("utf-8", "replace").replace("\r\n", "\n")

    with tempfile.TemporaryDirectory(prefix="cinza_integridade_") as base:
        base = Path(base)
        amb["CINZA_CACHE"] = str(base / "cache")

        # decisão do autor (2026-12-08): o que o programa imprimiu aparece antes de uma espera, também
        # com a saída num pipe (antes, ficava no buffer até o programa terminar: um servidor que
        # imprime e espera não mostrava nada)
        (base / "espera.cinza").write_text('import Time;\nfn main() {\n  print("antes");\n  Time.sleep(8000);\n'
                                           '  print("depois");\n}\n', encoding="utf-8")
        p = subprocess.run([str(cinzac), "espera.cinza", "-o", "espera" + exe], cwd=base, capture_output=True,
                           timeout=TIMEOUT_S * 2)
        linha, rodando = primeira_linha_durante([str(base / ("espera" + exe))], base, amb, 4)
        r.append(("integridade/o print aparece antes do Time.sleep, com a saída num pipe",
                  p.returncode == 0 and linha == "antes" and rodando, f"{p.returncode} {linha!r} rodando={rodando}"))

        # item 19: o principal, um módulo importado e o czm.mod (e, no Windows, o módulo com outra caixa)
        proj = base / "saida"
        proj.mkdir()
        (proj / "czm.mod").write_text("projeto saida\n", encoding="utf-8")
        (proj / "util.cinza").write_text("module util;\npub fn n() -> i32 { return 1; }\n", encoding="utf-8")
        (proj / "main.cinza").write_text("import util;\nfn main() { print(util.n()); }\n", encoding="utf-8")
        antes = {p.name: p.read_bytes() for p in proj.iterdir()}
        ruins = []
        for alvo in ["main.cinza", "util.cinza", "czm.mod"] + (["UTIL.CINZA"] if windows else []):
            p = subprocess.run([str(cinzac), "main.cinza", "-o", alvo], cwd=proj, capture_output=True,
                               timeout=TIMEOUT_S * 2)
            if p.returncode == 0 or "é o arquivo de entrada" not in texto(p.stderr):
                ruins.append(f"-o {alvo}: código {p.returncode}, {texto(p.stderr).strip()!r}")
        intactos = all((proj / n).read_bytes() == b for n, b in antes.items())
        r.append(("integridade/o cinzac recusa a saída sobre um arquivo de entrada (item 19)",
                  not ruins and intactos, "; ".join(ruins) + ("" if intactos else " (um fonte mudou)")))

        # decisão 1: um fonte que não é UTF-8 válido é erro léxico, na posição do byte (antes, o byte
        # entrava num texto); feito aqui (e não em tests/) para nenhum arquivo do repositório ter bytes
        # inválidos (a gramática do VS Code e o formatador leem todos)
        fonte_ruim = base / "latin1.cinza"
        fonte_ruim.write_bytes(b'fn main() {\n  print("a\xe7\xe3o");\n}\n')
        p = subprocess.run([str(binario), "latin1.cinza"] + (["-o", str(base / f"latin1{exe}")] if CINZAC else []),
                           cwd=base, capture_output=True, timeout=TIMEOUT_S * 2, env=amb)
        r.append(("integridade/um fonte que não é UTF-8 válido é erro léxico (decisão 1)",
                  p.returncode == 1 and "latin1.cinza:2:11: LexicalError: O arquivo não é texto UTF-8 válido: o byte 0xE7"
                  in texto(p.stderr), f"código {p.returncode}, {texto(p.stderr).strip()!r}"))

        if CINZAC:
            return r

        # decisão 1: o input() com bytes que não são UTF-8 é ValueError
        (base / "le.cinza").write_text(
            'fn main() {\n  try { print(input("")); } except (ValueError e) { print(e.message); }\n}\n',
            encoding="utf-8")
        p = subprocess.run([str(binario), "le.cinza"], cwd=base, input=b"a\xe7\xe3o\n", capture_output=True,
                           timeout=TIMEOUT_S, env=amb)
        r.append(("integridade/o input() com bytes que não são UTF-8 é ValueError (decisão 1)",
                  "'input': a linha lida não é texto UTF-8 válido (byte inválido na posição 1)" in texto(p.stdout),
                  f"código {p.returncode}, {texto(p.stdout)!r} {texto(p.stderr).strip()!r}"))

        # item 17: vários cinza com o mesmo programa ao mesmo tempo, com o cache frio
        import threading
        corrida = base / "corrida"
        corrida.mkdir()
        (corrida / "p.cinza").write_text('fn main() { print("ok"); }\n', encoding="utf-8")
        falhas_corrida = []
        for rodada in range(3):
            amb_c = dict(amb, CINZA_CACHE=str(base / f"cache_corrida{rodada}"))
            saidas = []

            def roda_um():
                q = subprocess.run([str(binario), "p.cinza"], cwd=corrida, capture_output=True,
                                   timeout=TIMEOUT_S * 4, env=amb_c)
                saidas.append((q.returncode, texto(q.stdout), texto(q.stderr).strip()))

            fios = [threading.Thread(target=roda_um) for _ in range(12)]
            for f in fios:
                f.start()
            for f in fios:
                f.join()
            falhas_corrida += [s for s in saidas if s[0] != 0 or s[1] != "ok\n"]
        r.append(("integridade/12 execuções simultâneas com o cache frio, todas certas (item 17)",
                  not falhas_corrida, f"{len(falhas_corrida)} falharam: {falhas_corrida[:2]}"))

        # item 20: os argumentos chegam como estão (sem curingas, fora do Latin-1)
        args_prog = base / "args"
        args_prog.mkdir()
        (args_prog / "a.cinza").write_text("fn main(list<string> a) { print(a); }\n", encoding="utf-8")
        enviados = ["日本", "😀", "*", "?", "a b", "", "ação", "x\\", 'a\\"b', '"q"']
        p = subprocess.run([str(binario), "a.cinza"] + enviados, cwd=args_prog, capture_output=True,
                           timeout=TIMEOUT_S, env=amb)
        # decisão 4 (2026-12-05): o texto dentro da lista sai escapado (como o json.dumps nestes casos)
        esperado = "[" + ", ".join(json.dumps(a, ensure_ascii=False) for a in enviados) + "]\n"
        r.append(("integridade/os argumentos chegam como estão, sem curingas (item 20)",
                  p.returncode == 0 and texto(p.stdout) == esperado,
                  f"código {p.returncode}, {texto(p.stdout)!r} (esperado {esperado!r}) {texto(p.stderr).strip()!r}"))

        # item 4: o executável plantado na pasta atual (e, no POSIX, numa entrada relativa do PATH)
        marca = base / "MARCA.txt"
        get_dir, proc_dir = base / "plantado_get", base / "plantado_proc"
        get_dir.mkdir()
        proc_dir.mkdir()
        amb_p = dict(amb)
        if windows:
            fonte = base / "plantado.cinza"
            fonte.write_text('import Files;\nfn main() { Files.write("' + marca.as_posix() + '", "x"); }\n',
                             encoding="utf-8")
            c = subprocess.run([str(cinzac), str(fonte), "-o", str(get_dir / "git.exe")], capture_output=True,
                               timeout=TIMEOUT_S * 2)
            if c.returncode != 0:
                return r + [("integridade/compilar o executável plantado", False, texto(c.stderr))]
            shutil.copy(get_dir / "git.exe", proc_dir / "ferramenta_rb.exe")
        else:
            for pasta, nome in ((get_dir, "git"), (proc_dir, "ferramenta_rb")):
                (pasta / nome).write_text(f"#!/bin/sh\ntouch '{marca}'\n", encoding="utf-8")
                os.chmod(pasta / nome, 0o755)
            amb_p["PATH"] = "." + os.pathsep + amb.get("PATH", "")
        (get_dir / "czm.mod").write_text("projeto plantado\nrequer file:///nao/existe/repo v1.0.0\n",
                                         encoding="utf-8")
        p = subprocess.run([str(binario), "get"], cwd=get_dir, capture_output=True, timeout=TIMEOUT_S * 2,
                           env=amb_p)
        r.append(("integridade/o cinza get não roda um git plantado na pasta (item 4)", not marca.exists(),
                  f"a marca do plantado apareceu; código {p.returncode}, {texto(p.stderr).strip()!r}"))
        (proc_dir / "usa.cinza").write_text(
            'import Process;\nfn main() {\n  try { print(Process.run("ferramenta_rb")); } except (IOError e) { print("IOError"); }\n}\n',
            encoding="utf-8")
        p = subprocess.run([str(binario), "usa.cinza"], cwd=proc_dir, capture_output=True, timeout=TIMEOUT_S,
                           env=amb_p)
        r.append(("integridade/o Process não roda um programa plantado na pasta (item 4)",
                  not marca.exists() and texto(p.stdout) == "IOError\n",
                  f"código {p.returncode}, {texto(p.stdout)!r} {texto(p.stderr).strip()!r}, marca: {marca.exists()}"))

        # item 3: matar o cinza mata o programa (e, no Windows, o que o programa iniciou)
        laco = base / "laco"
        laco.mkdir()
        arq_a, arq_b = laco / "a.txt", laco / "b.txt"
        (laco / "ajudante.cinza").write_text(
            'import Files;\nimport Time;\nfn main() {\n  while (true) { Files.append("' + arq_b.as_posix() +
            '", "x"); Time.sleep(20); }\n}\n', encoding="utf-8")
        c = subprocess.run([str(cinzac), "ajudante.cinza", "-o", f"ajudante_rb{exe}"], cwd=laco,
                           capture_output=True, timeout=TIMEOUT_S * 2)
        (laco / "principal.cinza").write_text(
            'import Files;\nimport Process;\nimport Time;\nfn main(list<string> args) {\n'
            '  if (args.size() > 0) { Process.run(args[0]); }\n'
            '  while (true) { Files.append("' + arq_a.as_posix() + '", "x"); Time.sleep(20); }\n}\n',
            encoding="utf-8")

        def cresce_e_para(arquivo, extra):
            proc = subprocess.Popen([str(binario), "principal.cinza"] + extra, cwd=laco, env=amb,
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            limite = time.time() + TIMEOUT_S * 2
            while time.time() < limite and not (arquivo.exists() and arquivo.stat().st_size > 5):
                time.sleep(0.05)
            comecou = arquivo.exists()
            proc.kill()
            proc.wait()
            time.sleep(0.5)
            t1 = arquivo.stat().st_size if comecou else 0
            time.sleep(1.0)
            t2 = arquivo.stat().st_size if comecou else 0
            return comecou, t1 == t2, f"tamanho {t1} → {t2} depois de matar o cinza"

        comecou, parou, det = cresce_e_para(arq_a, [])
        r.append(("integridade/matar o cinza mata o programa (item 3)", comecou and parou,
                  det if comecou else "o programa não começou"))
        if windows and c.returncode == 0:   # no Linux o cinza vira o programa (execv): o descendente segue o Unix
            comecou, parou, det = cresce_e_para(arq_b, [str(laco / f"ajudante_rb{exe}")])
            r.append(("integridade/matar o cinza mata também o que o programa iniciou (item 3)", comecou and parou,
                      det if comecou else "o ajudante não começou"))
            if not parou:
                subprocess.run(["taskkill", "/F", "/IM", f"ajudante_rb{exe}"], capture_output=True)
    return r


def compilador_c():
    """Q15: o compilador de C para a extensão de teste: CINZA_CC, ou cc, gcc, clang no PATH"""
    if os.environ.get("CINZA_CC"):
        return os.environ["CINZA_CC"]
    for c in ("cc", "gcc", "clang"):
        if shutil.which(c):
            return c
    return None


def compilador_cxx():
    """Q15: o compilador de C++ para a extensão do SDK: CINZA_CXX, ou c++, g++, clang++ no PATH"""
    if os.environ.get("CINZA_CXX"):
        return os.environ["CINZA_CXX"]
    for c in ("c++", "g++", "clang++"):
        if shutil.which(c):
            return c
    return None


def receita_da_extensao(binario, base, cxx):
    """A receita do pacote (extensoes/DESENHO.md 7.1): cpp/opcoes.txt dá ao compilador as opções de
    que a extensão precisa, por plataforma — uma biblioteca de rede no Windows pede a ws2_32, e um
    pacote compilado pelo cinza get não tem o CINZA_CXXFLAGS de quem o escreveu. O ext init cria o
    arquivo (só com comentários); as linhas de todas: e da plataforma valem; uma linha sem grupo e
    um -o são recusados com a linha."""
    r = []
    amb = dict(os.environ, CINZA_CXX=cxx, CINZA_CACHE=str(base / "cc_receita"))
    amb.pop("CINZA_CXXFLAGS", None)
    subprocess.run([str(binario), "ext", "init", "receita"], cwd=base, capture_output=True, env=amb)
    raiz = base / "receita"
    criado = (raiz / "cpp" / "opcoes.txt").is_file()
    (raiz / "cpp" / "receita.cpp").write_text(
        '#include <cinza/extensao.hpp>\n#if !defined(VALOR) || !defined(EXTRA)\n#error "a receita não chegou"\n'
        '#endif\nint32_t valor() { return VALOR + EXTRA; }\nCINZA_EXTENSAO(receita, m) { m.funcao("valor", &valor); }\n',
        encoding="utf-8")
    (raiz / "receita.cinza").write_text("module receita;\npub extern fn valor() -> i32;\n", encoding="utf-8")
    (raiz / "teste.cinza").write_text("import receita;\nfn main() { print(receita.valor()); }\n", encoding="utf-8")
    plataforma = "windows" if os.name == "nt" else "linux"
    outra = "linux" if os.name == "nt" else "windows"
    (raiz / "cpp" / "opcoes.txt").write_text(
        "// a receita: VALOR para todas, EXTRA só nesta plataforma (o da outra daria um erro)\n"
        f"todas: -DVALOR=40\n{plataforma}: -DEXTRA=2   // comentário no fim da linha\n{outra}: -DEXTRA=999 -DNAO\n",
        encoding="utf-8")

    def roda(*args):
        p = subprocess.run([str(binario), *args], cwd=raiz, capture_output=True, env=amb, timeout=TIMEOUT_S * 4)
        return p.returncode, p.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), \
            p.stderr.decode("utf-8", "replace")

    rc_b, o_b, e_b = roda("ext", "build")
    rc, o, e = roda("teste.cinza")
    r.append(("extensoes/receita: o cpp/opcoes.txt dá as opções de todas e da plataforma ao compilador",
              criado and rc_b == 0 and rc == 0 and o == "42\n", f"criado={criado} {rc_b} {e_b[-300:]!r} | {rc} {o!r} {e[-200:]!r}"))
    # sem os símbolos por padrão (-s), como os executáveis do cinzac; --depuracao os mantém (-g)
    biblioteca = raiz / "nativo" / ("receita.dll" if os.name == "nt" else "receita.so")
    tam_sem = biblioteca.stat().st_size if biblioteca.is_file() else 0
    rc_d, o_d, e_d = roda("ext", "build", "--depuracao")
    tam_com = biblioteca.stat().st_size if biblioteca.is_file() else 0
    rc_x, _, e_x = roda("ext", "build", "--sem-isso")
    r.append(("extensoes/receita: a biblioteca sai sem os símbolos; --depuracao os mantém",
              rc_b == 0 and " -s " in o_b and " -g " not in o_b and rc_d == 0 and " -g " in o_d and
              " -s " not in o_d and tam_com > tam_sem > 0 and rc_x == 2 and "--depuracao" in e_x,
              f"{rc_b} {rc_d} {tam_sem} {tam_com} {rc_x} {o_b[-200:]!r} {o_d[-200:]!r} {e_d[-200:]!r}"))
    (raiz / "cpp" / "opcoes.txt").write_text("todas: -DVALOR=40\nmac: -DEXTRA=2\n", encoding="utf-8")
    rc, _, e = roda("ext", "build")
    r.append(("extensoes/receita: uma linha sem grupo é recusada, com a linha",
              rc == 1 and "opcoes.txt:2" in e and "'mac:'" in e, f"{rc} {e[-300:]!r}"))
    (raiz / "cpp" / "opcoes.txt").write_text("todas: -DVALOR=40 -DEXTRA=2 -o outro.dll\n", encoding="utf-8")
    rc, _, e = roda("ext", "build")
    r.append(("extensoes/receita: um -o é recusado (a saída é a do ext build)",
              rc == 1 and "opcoes.txt:1" in e and "'-o'" in e, f"{rc} {e[-300:]!r}"))
    # o código de saída do compilador na mensagem: no CI do CinzaNet, o g++ do MSYS2 sem a pasta
    # dele no PATH caía com 0xC0000135 e o ext build só dizia "falhou". Um "compilador" que sai com
    # 2 (o Python, que não conhece -std=c++17) e um que não existe
    (raiz / "cpp" / "opcoes.txt").write_text("todas: -DVALOR=40 -DEXTRA=2\n", encoding="utf-8")
    amb["CINZA_CXX"] = sys.executable
    rc, _, e = roda("ext", "build")
    r.append(("extensoes/receita: a falha do compilador vem com o código de saída dele",
              rc == 1 and "o compilador saiu com o código 2)" in e, f"{rc} {e[-300:]!r}"))
    amb["CINZA_CXX"] = str(base / "nao_existe_cxx")
    rc, _, e = roda("ext", "build")
    r.append(("extensoes/receita: um compilador que não inicia é dito assim (e qual)",
              rc == 1 and "não foi possível executar o compilador" in e and "nao_existe_cxx" in e,
              f"{rc} {e[-300:]!r}"))
    if os.name == "nt":
        # o código de status do Windows, em hexadecimal e com o que ele quer dizer
        falso = base / "cxx_sem_dll.exe"
        (base / "cxx_sem_dll.cpp").write_text("int main() { return (int)0xC0000135u; }\n", encoding="utf-8")
        subprocess.run([cxx, "-o", str(falso), str(base / "cxx_sem_dll.cpp")], capture_output=True)
        amb["CINZA_CXX"] = str(falso)
        rc, _, e = roda("ext", "build")
        r.append(("extensoes/receita: no Windows, o código de status vem em hexadecimal, com o significado",
                  rc == 1 and "0xC0000135" in e and "DLL" in e, f"{rc} {e[-300:]!r}"))
    amb["CINZA_CXX"] = cxx
    # achado T1 (revisão depois da seção S): o compilador roda na raiz do pacote, e um caminho
    # relativo da receita vale de qualquer pasta — o cinza get compila o pacote a partir do projeto
    # de quem usa. Um -Iinclude, com o ext build rodado de dentro de cpp/
    (raiz / "include").mkdir(exist_ok=True)
    (raiz / "include" / "extra.h").write_text("#define EXTRA 2\n", encoding="utf-8")
    (raiz / "cpp" / "receita.cpp").write_text(
        '#include <cinza/extensao.hpp>\n#include "extra.h"\nint32_t valor() { return VALOR + EXTRA; }\n'
        'CINZA_EXTENSAO(receita, m) { m.funcao("valor", &valor); }\n', encoding="utf-8")
    (raiz / "cpp" / "opcoes.txt").write_text("todas: -DVALOR=40 -Iinclude\n", encoding="utf-8")
    p = subprocess.run([str(binario), "ext", "build"], cwd=raiz / "cpp", capture_output=True, env=amb,
                       timeout=TIMEOUT_S * 4)
    rc, o, e = roda("teste.cinza")
    r.append(("extensoes/receita: um caminho relativo da receita é da raiz do pacote (ext build de uma subpasta)",
              p.returncode == 0 and rc == 0 and o == "42\n",
              f"{p.returncode} {p.stderr.decode('utf-8', 'replace')[-300:]!r} | {rc} {o!r} {e[-200:]!r}"))
    return r


def pasta_da_extensao(binario, base, cxx, cc):
    """Revisão bruta, item 9 (extensoes/DESENHO.md 6.5): a extensão é a pasta nativo/ inteira. Uma
    extensão (pelo cinza ext build) que depende de uma biblioteca, que depende de outra (a cadeia:
    no Linux, o RPATH $ORIGIN no formato antigo vale para as dependências das dependências), todas
    em nativo/: roda pelo cache do cinza (por link) e pelo cinzac -o (a pasta copiada só no que
    mudou, sem sobras); a saída dentro da pasta é recusada; o --empacotar confere e carrega o
    pacote, e acusa uma dependência que falta."""
    r = []
    nt = os.name == "nt"
    raiz = base / "comdep"
    amb = dict(os.environ, CINZA_CXX=cxx, CINZA_CACHE=str(base / "cc_comdep"))
    subprocess.run([str(binario), "ext", "init", "comdep"], cwd=base, capture_output=True, env=amb)
    nativo = raiz / "nativo"
    nativo.mkdir(parents=True, exist_ok=True)
    (raiz / "dep2.c").write_text(
        "#ifdef _WIN32\n#define EXPORTA __declspec(dllexport)\n#else\n"
        "#define EXPORTA __attribute__((visibility(\"default\")))\n#endif\n"
        "EXPORTA int dep2_valor(void) { return VALOR; }\n", encoding="utf-8")
    (raiz / "dep.c").write_text(
        "#ifdef _WIN32\n#define EXPORTA __declspec(dllexport)\n#else\n"
        "#define EXPORTA __attribute__((visibility(\"default\")))\n#endif\n"
        "int dep2_valor(void);\nEXPORTA int dep_valor(void) { return dep2_valor() + 2; }\n", encoding="utf-8")
    dep2 = nativo / ("dep2.dll" if nt else "libdep2.so")
    dep = nativo / ("dep.dll" if nt else "libdep.so")

    def compila_dep2(valor):
        cmd = [cc, "-shared", "-O2", f"-DVALOR={valor}", "-o", str(dep2), str(raiz / "dep2.c")]
        if not nt:
            cmd.insert(1, "-fPIC")
        return subprocess.run(cmd, capture_output=True).returncode == 0

    # a do meio sem RPATH: a dep2 só é achada pelo RPATH da extensão (o DT_RPATH vale na cadeia)
    cmd = [cc, "-shared", "-O2", "-o", str(dep), str(raiz / "dep.c")]
    cmd += [str(dep2)] if nt else ["-fPIC", f"-L{nativo}", "-ldep2"]
    ok_deps = compila_dep2(40) and subprocess.run(cmd, capture_output=True).returncode == 0
    (raiz / "cpp" / "comdep.cpp").write_text(
        '#include <cinza/extensao.hpp>\nextern "C" int dep_valor(void);\n'
        'CINZA_EXTENSAO(comdep, m) { m.funcao("valor", [] { return static_cast<int32_t>(dep_valor()); }); }\n',
        encoding="utf-8")
    (raiz / "comdep.cinza").write_text("module comdep;\npub extern fn valor() -> i32;\n", encoding="utf-8")
    (raiz / "teste.cinza").write_text("import comdep;\nfn main() { print(comdep.valor()); }\n", encoding="utf-8")
    amb["CINZA_CXXFLAGS"] = str(dep) if nt else f"-L{nativo} -ldep -Wl,-rpath-link,{nativo}"
    pb = subprocess.run([str(binario), "ext", "build"], cwd=raiz, capture_output=True, env=amb)
    if not ok_deps or pb.returncode != 0:
        return [("extensoes/pasta: compilar a extensão com dependências", False,
                 pb.stderr.decode("utf-8", "replace")[-800:])]

    def cinza(*args, cwd=raiz):
        p = subprocess.run([str(binario), *args], cwd=cwd, capture_output=True, env=amb, timeout=TIMEOUT_S * 4)
        return p.returncode, p.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), \
            p.stderr.decode("utf-8", "replace")

    rc, o, e = cinza("teste.cinza")
    manifestos = [m.read_text(encoding="utf-8") for m in (base / "cc_comdep").glob("*/manifesto")]
    entrada = next((base / "cc_comdep").glob("*/comdep.nativo"), None)
    if entrada is None:
        link = False
    elif nt:
        link = bool(os.lstat(entrada).st_file_attributes & 0x400)   # FILE_ATTRIBUTE_REPARSE_POINT
    else:
        link = entrada.is_symlink()
    r.append(("extensoes/pasta: a cadeia de dependências em nativo/ carrega pelo cinza (o cache por link)",
              rc == 0 and o == "42\n" and any("pasta-" in m for m in manifestos) and link,
              f"{rc} {o!r} {e[-400:]!r} link={link} {manifestos!r}"[:1200]))

    # o cinzac ao lado do cinza (o pacote, no CI do Linux) ou o do repositório
    nome_cinzac = "cinzac.exe" if nt else "cinzac"
    cinzac = next((c for c in (Path(binario).resolve().parent / nome_cinzac, RAIZ / "llvm" / "bin" / nome_cinzac)
                   if c.is_file()), RAIZ / "llvm" / "bin" / nome_cinzac)
    saida = base / "entrega" / ("prog.exe" if nt else "prog")
    saida.parent.mkdir()

    def compila_e_roda():
        c = subprocess.run([str(cinzac), "teste.cinza", "-o", str(saida)], cwd=raiz, capture_output=True)
        if c.returncode != 0:
            return c.returncode, "", c.stderr.decode("utf-8", "replace")
        x = subprocess.run([str(saida)], cwd=base, capture_output=True, timeout=TIMEOUT_S)
        return x.returncode, x.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), \
            x.stderr.decode("utf-8", "replace")

    rc, o, e = compila_e_roda()
    copia = saida.parent / "comdep.nativo"
    nomes = sorted(x.name for x in copia.iterdir()) if copia.is_dir() else []
    r.append(("extensoes/pasta: o cinzac -o leva a pasta inteira (<nome>.nativo/) e o programa roda dela",
              rc == 0 and o == "42\n" and nomes == sorted(["comdep" + (".dll" if nt else ".so"), dep.name, dep2.name]),
              f"{rc} {o!r} {e[-400:]!r} {nomes}"))

    copia.mkdir(exist_ok=True)
    (copia / "sobra.txt").write_text("x", encoding="utf-8")
    (nativo / "dados").mkdir()
    (nativo / "dados" / "leia.txt").write_text("dados", encoding="utf-8")
    ok_dep2 = compila_dep2(50)
    rc, o, e = compila_e_roda()
    rc2, o2, e2 = cinza("teste.cinza")
    r.append(("extensoes/pasta: o que mudou na pasta vai para a cópia (e para o cache), e as sobras saem",
              ok_dep2 and rc == 0 and o == "52\n" and not (copia / "sobra.txt").exists() and
              (copia / "dados" / "leia.txt").is_file() and rc2 == 0 and o2 == "52\n",
              f"{rc} {o!r} {e[-300:]!r} | {rc2} {o2!r} {e2[-300:]!r}"))

    (nativo / "dentro").mkdir()
    c = subprocess.run([str(cinzac), "teste.cinza", "-o", str(nativo / "dentro" / ("p.exe" if nt else "p"))],
                       cwd=raiz, capture_output=True)
    err = c.stderr.decode("utf-8", "replace")
    r.append(("extensoes/pasta: a saída dentro da pasta da extensão é recusada",
              c.returncode == 1 and "fica dentro da pasta da extensão" in err and not (nativo / "dentro" / "comdep.nativo").exists(),
              f"{c.returncode} {err[-300:]!r}"))
    shutil.rmtree(nativo / "dentro", ignore_errors=True)

    plat = "windows-x64" if nt else "linux-x64"
    pacote = raiz / "dist" / f"comdep-v1.0.0-{plat}.tar.gz"
    rc, o, e = cinza("ext", "build", "--empacotar", "v1.0.0")
    conteudo = []
    if pacote.is_file():
        with tarfile.open(pacote) as t:
            conteudo = sorted(m.name for m in t.getmembers() if m.isfile())
    r.append(("extensoes/pasta: o ext build --empacotar confere e carrega o pacote (a pasta inteira)",
              rc == 0 and "conferido e carregado" in o and conteudo == sorted(
                  ["comdep" + (".dll" if nt else ".so"), dep.name, dep2.name, "dados/leia.txt"]),
              f"{rc} {o[-300:]!r} {e[-500:]!r} {conteudo}"))

    guardada = dep2.read_bytes()
    dep2.unlink()
    rc, o, e = cinza("ext", "build", "--empacotar", "v1.0.0")
    dep2.write_bytes(guardada)
    r.append(("extensoes/pasta: o --empacotar acusa a dependência que falta na pasta (e não deixa o pacote)",
              rc == 1 and "não carrega" in e and not pacote.exists(), f"{rc} {e[-500:]!r}"))
    return r



def pacotes_nativos(binario, base, cxx):
    """Q15, fase 5: um pacote git com código nativo (o projeto do cinza ext init, num repositório
    temporário): o cinza add sem --nativo recusa; com ele, o cinza get compila a fonte (a linha
    'nativo ... fonte' no czm.lock) e o programa roda; com um binário publicado (CINZA_NATIVO_BASE,
    pelo curl), o get o baixa e grava o hash; um binário adulterado no cache é recusado."""
    r = []
    pasta = base / "nat"
    (pasta / "repos").mkdir(parents=True)
    (pasta / "app").mkdir()
    amb = dict(os.environ, CINZA_CXX=cxx, CINZA_PACOTES=str(pasta / "cache"), CINZA_CACHE=str(pasta / "cc"))

    def roda(*args, extra=None, cwd=None):
        p = subprocess.run([str(binario), *args], cwd=cwd or (pasta / "app"), capture_output=True,
                           env=dict(amb, **(extra or {})), timeout=TIMEOUT_S * 4)
        return p.returncode, p.stdout.decode("utf-8", "replace").replace("\r\n", "\n"), \
            p.stderr.decode("utf-8", "replace")

    def git(*args):
        subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", "-c", "core.autocrlf=false", *args],
                       cwd=pasta / "repos" / "geo", capture_output=True, check=True)

    roda("ext", "init", "geo", cwd=pasta / "repos")
    git("init", "-q")
    git("add", "-A")
    git("commit", "-qm", "v1")
    git("tag", "v1.0.0")
    url = "file://" + (pasta / "repos" / "geo").as_posix()
    app = pasta / "app"
    (app / "czm.mod").write_text("projeto app\ncinza 0.9\n", encoding="utf-8")
    (app / "main.cinza").write_text('import geo;\nfn main() {\n  print(geo.ola("app"), geo.soma([4, 5]));\n}\n',
                                    encoding="utf-8")
    plat = "windows-x64" if os.name == "nt" else "linux-x64"
    ext = ".dll" if os.name == "nt" else ".so"

    rc, _, e = roda("add", url, "v1.0.0")
    mod = (app / "czm.mod").read_text(encoding="utf-8")
    r.append(("extensoes/pacote nativo: o add sem --nativo recusa",
              rc == 1 and "tem código nativo" in e and "--nativo" in e and "requer" not in mod, f"{rc} {e[-300:]!r}"))

    rc, o, e = roda("add", url, "v1.0.0", "--nativo")
    lock = (app / "czm.lock").read_text(encoding="utf-8") if (app / "czm.lock").exists() else ""
    rc2, o2, e2 = roda("main.cinza")
    r.append(("extensoes/pacote nativo: o get compila a fonte e o programa roda",
              rc == 0 and f"nativo {url} v1.0.0 {plat} fonte" in lock and "código nativo (C++): geo" in o and
              rc2 == 0 and o2 == "olá, app! 9\n", f"{rc} {e[-400:]!r} {lock!r} | {rc2} {o2!r} {e2[-300:]!r}"))

    if shutil.which("curl"):
        # revisão bruta, item 9: o release leva a pasta da extensão num .tar.gz (ext build --empacotar)
        rc_e, _, e_e = roda("ext", "build", "--empacotar", "v1.0.0", cwd=pasta / "repos" / "geo")
        rel = pasta / "rel" / "v1.0.0"
        rel.mkdir(parents=True)
        bom = pasta / "repos" / "geo" / "dist" / f"geo-v1.0.0-{plat}.tar.gz"
        if rc_e != 0 or not bom.is_file():
            r.append(("extensoes/pacote nativo: o ext build --empacotar", False, e_e[-500:]))
            return r
        shutil.copy(bom, rel / f"geo-v1.0.0-{plat}.tar.gz")
        shutil.rmtree(pasta / "cache")
        (app / "czm.lock").unlink()
        base_url = "file:///" + (pasta / "rel").as_posix().lstrip("/")
        rc, o, e = roda("get", extra={"CINZA_NATIVO_BASE": base_url})
        lock = (app / "czm.lock").read_text(encoding="utf-8") if (app / "czm.lock").exists() else ""
        rc2, o2, e2 = roda("main.cinza")
        r.append(("extensoes/pacote nativo: o get baixa o binário do release (o hash no czm.lock)",
                  rc == 0 and f"nativo {url} v1.0.0 {plat} binario sha256-" in lock and rc2 == 0 and
                  o2 == "olá, app! 9\n", f"{rc} {e[-400:]!r} {lock!r} | {rc2} {o2!r} {e2[-300:]!r}"))
        with open(next((pasta / "cache").glob("*.nativo/geo" + ext)), "ab") as f:
            f.write(b"x")
        rc, _, e = roda("main.cinza")
        r.append(("extensoes/pacote nativo: a pasta adulterada no cache é recusada",
                  rc == 1 and "não confere com o czm.lock" in e and "rode 'cinza get'" in e, f"{rc} {e[-300:]!r}"))

        # revisão bruta, item 9: os pacotes que o cinza get recusa antes de extrair (ou depois, no
        # disco) — cada um com a biblioteca certa, e mais uma entrada ruim
        with tarfile.open(bom) as t:
            boa = t.extractfile("geo" + ext).read()
        alvo = rel / f"geo-v1.0.0-{plat}.tar.gz"
        fora = pasta / "fora.txt"
        absoluto = Path(tempfile.gettempdir()) / f"cinza_teste_absoluto_{os.getpid()}.txt"

        def pacote_ruim(extra):
            with tarfile.open(alvo, "w:gz", format=tarfile.GNU_FORMAT) as t:
                ti = tarfile.TarInfo("geo" + ext)
                ti.size = len(boa)
                t.addfile(ti, io.BytesIO(boa))
                extra(t)

        def arquivo(nome, dados=b"x"):
            def f(t):
                ti = tarfile.TarInfo(nome)
                ti.size = len(dados)
                t.addfile(ti, io.BytesIO(dados))
            return f

        def link(nome, para, tipo):
            def f(t):
                ti = tarfile.TarInfo(nome)
                ti.type = tipo
                ti.linkname = para
                t.addfile(ti)
            return f

        casos = [
            ("um '..'", arquivo("../../fora.txt"), "'..'"),
            ("um link simbólico", link("atalho", "../../fora.txt", tarfile.SYMTYPE), "link simbólico"),
            ("um link físico", link("duro", "geo" + ext, tarfile.LNKTYPE), "link físico"),
            ("um nome de dispositivo do Windows", arquivo("CON.txt"), "dispositivo"),
            ("dois nomes que só diferem na caixa", lambda t: (arquivo("Leia.txt")(t), arquivo("leia.TXT")(t)),
             "duas vezes"),
            ("um arquivo especial", link("fila", "", tarfile.FIFOTYPE), "arquivo especial"),
        ]
        for nome, extra, motivo in casos:
            pacote_ruim(extra)
            (app / "czm.lock").unlink(missing_ok=True)
            rc, _, e = roda("get", extra={"CINZA_NATIVO_BASE": base_url})
            r.append((f"extensoes/pacote nativo: o get recusa um pacote com {nome}",
                      rc == 1 and "foi recusado" in e and motivo in e and not fora.exists(), f"{rc} {e[-400:]!r}"))
        # sem a biblioteca na raiz
        with tarfile.open(alvo, "w:gz") as t:
            arquivo("leia.txt")(t)
        (app / "czm.lock").unlink(missing_ok=True)
        rc, _, e = roda("get", extra={"CINZA_NATIVO_BASE": base_url})
        r.append(("extensoes/pacote nativo: o get recusa um pacote sem a biblioteca na raiz",
                  rc == 1 and "não tem a biblioteca" in e, f"{rc} {e[-400:]!r}"))
        # um caminho absoluto: recusado pelo nome (o tar do Windows o lista com a barra) ou com a
        # barra tirada pelo tar (o GNU); nos dois, nada é gravado fora da pasta
        pacote_ruim(arquivo("/" + absoluto.as_posix().split(":", 1)[-1].lstrip("/")))   # sem a letra do disco
        (app / "czm.lock").unlink(missing_ok=True)
        rc, _, e = roda("get", extra={"CINZA_NATIVO_BASE": base_url})
        r.append(("extensoes/pacote nativo: um caminho absoluto no pacote não grava fora da pasta",
                  not absoluto.exists() and (rc == 0 or "caminho absoluto" in e), f"{rc} {e[-400:]!r}"))
        absoluto.unlink(missing_ok=True)
        # o pacote bom de volta: o get o instala de novo, e o programa roda
        shutil.copy(bom, alvo)
        (app / "czm.lock").unlink(missing_ok=True)
        rc, _, e = roda("get", extra={"CINZA_NATIVO_BASE": base_url})
        rc2, o2, e2 = roda("main.cinza")
        r.append(("extensoes/pacote nativo: depois das recusas, o pacote bom instala e o programa roda",
                  rc == 0 and rc2 == 0 and o2 == "olá, app! 9\n", f"{rc} {e[-300:]!r} | {rc2} {o2!r} {e2[-300:]!r}"))

    # cada linha que traz o pacote nativo precisa da marca: um pacote local que o pede sem ela é
    # recusado, mesmo com o projeto o pedindo com a marca (antes, a segunda linha não era conferida)
    (pasta / "b").mkdir()
    (pasta / "b" / "czm.mod").write_text(f"projeto b\ncinza 0.9\nrequer {url} v1.0.0\n", encoding="utf-8")
    (pasta / "b" / "b.cinza").write_text("module b;\npub fn x() -> i32 { return 1; }\n", encoding="utf-8")
    with open(app / "czm.mod", "a", encoding="utf-8") as f:
        f.write("requer ../b\n")
    rc, _, e = roda("get")
    r.append(("extensoes/pacote nativo: cada linha requer precisa da marca (a de um pacote local também)",
              rc == 1 and f"a linha 'requer {url} v1.0.0'" in e and "não diz 'nativo'" in e, f"{rc} {e[-400:]!r}"))
    return r


def testes_de_extensoes(binario):
    """Q15 (extensoes/DESENHO.md): a extensão de teste (tests/extensoes/geo/geo.c, em C puro) é
    compilada numa cópia temporária de tests/extensoes — como geo e como geo_errado — e cada
    .cinza com expectativas roda de dentro do projeto dele, pelo cinza (ou pelo cinzac)."""
    origem = DIR_TESTES / "extensoes"
    # o build estático do Linux (musl, no Alpine) liga os programas com extensão à glibc (a
    # runtime-glibc), e o Alpine não tem glibc para rodá-los: o CI os roda no pacote, numa glibc 2.28
    # (o job linux-extensoes)
    if os.name != "nt" and (RAIZ / "llvm" / "bin" / "runtime" / "libc.a").is_file():
        return [("extensoes/puladas: o build estático (musl) liga esses programas à glibc, que este sistema "
                 "não tem (o CI os roda no pacote, numa glibc 2.28)", True, "")]
    cc = compilador_c()
    if not cc:
        return [("extensoes/puladas: sem compilador de C (cc, gcc ou clang; ou CINZA_CC)", True, "")]
    r = []
    base = Path(tempfile.mkdtemp(prefix="cinza_ext_"))
    try:
        destino = base / "extensoes"
        shutil.copytree(origem, destino)
        ext = ".dll" if os.name == "nt" else ".so"
        for nome in ("geo", "geo_errado"):
            saida = destino / nome / "nativo" / (nome + ext)
            saida.parent.mkdir(parents=True, exist_ok=True)
            cmd = [cc, "-shared", "-O2", "-I", str(RAIZ / "extensoes" / "include"), f'-DNOME="{nome}"',
                   "-o", str(saida), str(destino / "geo" / "geo.c")]
            if os.name != "nt":
                cmd.insert(1, "-fPIC")
            p = subprocess.run(cmd + ([] if os.name == "nt" else ["-lm"]), capture_output=True)
            if p.returncode != 0:
                return [(f"extensoes/compilar {nome}{ext}", False,
                         f"{' '.join(cmd)}: {p.stderr.decode('utf-8', 'replace').strip()[:500]}")]
        # ABI 1.1 (revisão bruta, 2026-12-07): uma extensão compilada com o cabeçalho da 1.0 (congelado
        # em tests/extensoes/abi10) continua carregando — as estruturas cresceram no fim, e a runtime
        # anda nos vetores dela pelo tamanho que ela declara. Os testes do app rodam de novo contra ela
        shutil.copytree(destino / "geo", destino / "geo_abi10")
        saida = destino / "geo_abi10" / "nativo" / ("geo" + ext)
        cmd = [cc, "-shared", "-O2", "-I", str(destino / "abi10"), '-DNOME="geo"', "-o", str(saida),
               str(destino / "geo" / "geo.c")]
        if os.name != "nt":
            cmd.insert(1, "-fPIC")
        p = subprocess.run(cmd + ([] if os.name == "nt" else ["-lm"]), capture_output=True)
        if p.returncode != 0:
            return [("extensoes/compilar geo com a ABI 1.0", False, p.stderr.decode("utf-8", "replace")[:500])]
        shutil.copytree(destino / "app", destino / "app_abi10")
        (destino / "app_abi10" / "czm.mod").write_text("projeto app\ncinza 0.9\nrequer ../geo_abi10 nativo\n",
                                                       encoding="utf-8")
        # revisão bruta, item 24 (extensoes/DESENHO.md 4.8): uma extensão que usa o CzHost de outra
        # thread — a runtime confere e termina o programa com a mensagem (antes, nada conferia)
        th = destino / "threads"
        (th / "nativo").mkdir(parents=True)
        (th / "czm.mod").write_text("projeto threads\ncinza 0.9\nnativo threads\n", encoding="utf-8")
        (th / "threads.cinza").write_text("module threads;\npub extern fn outra() -> i32;\n", encoding="utf-8")
        (th / "threads.c").write_text(r"""#include <cinza/extensao.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif
static const CzHost* H;
static CzChamada* C;
#ifdef _WIN32
static DWORD WINAPI corpo(LPVOID p) { (void)p; H->lista_nova(C, "list<i64>"); return 0; }
#else
static void* corpo(void* p) { (void)p; H->lista_nova(C, "list<i64>"); return 0; }
#endif
static int32_t outra(CzChamada* c, const CzValor* a, CzValor* r) {
    (void)a;
    C = c;
#ifdef _WIN32
    HANDLE t = CreateThread(0, 0, corpo, 0, 0, 0);
    WaitForSingleObject(t, INFINITE);
#else
    pthread_t t;
    pthread_create(&t, 0, corpo, 0);
    pthread_join(t, 0);
#endif
    r->tipo = CZ_I32; r->_reservado = 0; r->u.i64 = 0; r->u.i32 = 1;
    return 0;
}
static const CzFuncao FUNCOES[] = {{sizeof(CzFuncao), "outra()->i32", outra}};
static const CzExtensao EXT = {sizeof(CzExtensao), CZ_ABI_MENOR, 0, "threads", 1, FUNCOES, 0, 0};
CZ_EXPORTA const CzExtensao* cz_extensao_1(const CzHost* host) { H = host; return &EXT; }
""", encoding="utf-8")
        cmd = [cc, "-shared", "-O2", "-I", str(RAIZ / "extensoes" / "include"), "-o",
               str(th / "nativo" / ("threads" + ext)), str(th / "threads.c")]
        if os.name != "nt":
            cmd[1:1] = ["-fPIC", "-pthread"]
        p = subprocess.run(cmd, capture_output=True)
        if p.returncode != 0:
            return [("extensoes/compilar threads" + ext, False, p.stderr.decode("utf-8", "replace")[:800])]
        (destino / "app_threads").mkdir()
        (destino / "app_threads" / "czm.mod").write_text("projeto app_threads\ncinza 0.9\nrequer ../threads nativo\n",
                                                         encoding="utf-8")
        (destino / "app_threads" / "rb_host_outra_thread.cinza").write_text(
            "// revisão bruta, item 24: o CzHost usado de outra thread termina o programa, com a mensagem\n"
            "import threads;\nfn main() { print(threads.outra()); }\n"
            "// expect-error: ExtensionError: uma extensão chamou lista_nova do CzHost de outra thread\n",
            encoding="utf-8")
        # a extensão do SDK (C++17): as mesmas opções do cinza ext build
        cxx = compilador_cxx()
        if cxx:
            saida = destino / "sdk" / "nativo" / ("sdk" + ext)
            saida.parent.mkdir(parents=True, exist_ok=True)
            cmd = [cxx, "-std=c++17", "-shared", "-O2", "-I", str(RAIZ / "extensoes" / "include"), "-o", str(saida),
                   str(destino / "sdk" / "sdk.cpp")]
            cmd += ["-static"] if os.name == "nt" else ["-fPIC", "-fvisibility=hidden", "-static-libstdc++",
                                                        "-static-libgcc", "-Wl,--exclude-libs,ALL"]
            p = subprocess.run(cmd, capture_output=True)
            if p.returncode != 0 and os.name != "nt":   # sem a libstdc++ estática: a dinâmica (como o ext build)
                p = subprocess.run([x for x in cmd if x not in ("-static-libstdc++", "-static-libgcc")],
                                   capture_output=True)
            if p.returncode != 0:
                return [("extensoes/compilar sdk" + ext, False,
                         f"{' '.join(cmd)}: {p.stderr.decode('utf-8', 'replace').strip()[:1500]}")]
            # decisão do autor (2026-12-08): o print aparece antes de uma chamada a uma extensão (que pode
            # esperar: a próxima requisição de um servidor), também com a saída num pipe
            (destino / "app_sdk" / "espera_ext.cinza").write_text(
                'import sdk;\nfn main() {\n  print("antes");\n  sdk.espera(8000);\n  print("depois");\n}\n',
                encoding="utf-8")
            cmd_espera = [str(binario), "espera_ext.cinza"]
            if CINZAC:   # o cinzac só compila: o executável é que roda
                exe_espera = destino / "app_sdk" / ("espera_ext.exe" if os.name == "nt" else "espera_ext")
                subprocess.run([str(binario), "espera_ext.cinza", "-o", str(exe_espera)], cwd=destino / "app_sdk",
                               capture_output=True, timeout=TIMEOUT_S * 2)
                cmd_espera = [str(exe_espera)]
            linha, rodando = primeira_linha_durante(cmd_espera, destino / "app_sdk",
                                                    dict(os.environ, CINZA_CACHE=str(base / "cc_espera")), 25)
            r.append(("extensoes/o print aparece antes de uma chamada à extensão, com a saída num pipe",
                      linha == "antes" and rodando, f"{linha!r} rodando={rodando}"))
            # revisão das extensões (2026-12-08): o que o SDK recusa na compilação, com a mensagem —
            # um T& de uma classe registrada (era uma cópia em silêncio), char e (no Windows) long
            recusas = [
                ("um retorno T& de uma classe registrada", "não pode devolver uma referência",
                 "class Caixa { public: Caixa& eu() { return *this; } };\n"
                 "CINZA_EXTENSAO(r, m) { m.classe<Caixa>(\"Caixa\").metodo(\"eu\", &Caixa::eu); }\n"),
                ("um char", "char não atravessa",
                 "char letra() { return 'a'; }\nCINZA_EXTENSAO(r, m) { m.funcao(\"letra\", &letra); }\n"),
            ]
            if os.name == "nt":
                recusas.append(("um long no Windows", "long tem 32 bits no Windows",
                                "long n() { return 1; }\nCINZA_EXTENSAO(r, m) { m.funcao(\"n\", &n); }\n"))
            for nome_r, trecho, corpo in recusas:
                arq = base / "recusa.cpp"
                arq.write_text("#include <cinza/extensao.hpp>\n" + corpo, encoding="utf-8")
                pr = subprocess.run([cxx, "-std=c++17", "-fsyntax-only", "-I", str(RAIZ / "extensoes" / "include"),
                                     str(arq)], capture_output=True)
                msg = pr.stderr.decode("utf-8", "replace")
                r.append((f"extensoes/o SDK recusa na compilação {nome_r}", pr.returncode != 0 and trecho in msg,
                          f"{pr.returncode} {msg[-400:]!r}"))
            # o programa do capítulo 28 do livro: o framework mat (o núcleo em C++ pelo SDK, a camada
            # em Cinza), compilado com as mesmas opções; os testes em mat/ e app_mat/
            cmd_mat = [x if x != str(destino / "sdk" / "sdk.cpp") else str(destino / "mat" / "mat.cpp") for x in cmd]
            cmd_mat[cmd_mat.index("-o") + 1] = str(destino / "mat" / "nativo" / ("mat" + ext))
            (destino / "mat" / "nativo").mkdir(parents=True, exist_ok=True)
            p = subprocess.run(cmd_mat, capture_output=True)
            if p.returncode != 0 and os.name != "nt":
                p = subprocess.run([x for x in cmd_mat if x not in ("-static-libstdc++", "-static-libgcc")],
                                   capture_output=True)
            if p.returncode != 0:
                return [("extensoes/compilar mat" + ext, False, p.stderr.decode("utf-8", "replace")[:800])]
            # ABI 1.1 (revisão bruta, item 35): uma extensão pelo SDK com mais de 1024 funções (antes, a
            # tabela fixa de trampolins recusava o registro: "mais de 1024 funções")
            muitas, n_muitas = destino / "muitas", 1100
            (muitas / "nativo").mkdir(parents=True)
            (muitas / "czm.mod").write_text("projeto muitas\ncinza 0.9\nnativo muitas\n", encoding="utf-8")
            (muitas / "muitas.cinza").write_text(
                "module muitas;\n" + "".join(f"pub extern fn g{i}(i32 x) -> i32;\n" for i in range(n_muitas)),
                encoding="utf-8")
            (muitas / "muitas.cpp").write_text(
                "#include <cinza/extensao.hpp>\n" +
                "".join(f"static int32_t g{i}(int32_t x) {{ return x + {i}; }}\n" for i in range(n_muitas)) +
                "CINZA_EXTENSAO(muitas, m) {\n" + "".join(f'  m.funcao("g{i}", &g{i});\n' for i in range(n_muitas)) +
                "}\n", encoding="utf-8")
            cmd_m = [x if x != str(destino / "sdk" / "sdk.cpp") else str(muitas / "muitas.cpp") for x in cmd]
            cmd_m[cmd_m.index("-o") + 1] = str(muitas / "nativo" / ("muitas" + ext))
            cmd_m[cmd_m.index("-O2")] = "-O0"   # 1100 funções: compilar rápido
            p = subprocess.run(cmd_m, capture_output=True)
            if p.returncode != 0 and os.name != "nt":
                p = subprocess.run([x for x in cmd_m if x not in ("-static-libstdc++", "-static-libgcc")],
                                   capture_output=True)
            if p.returncode != 0:
                return [("extensoes/compilar muitas" + ext, False, p.stderr.decode("utf-8", "replace")[:800])]
            (destino / "app_muitas").mkdir()
            (destino / "app_muitas" / "czm.mod").write_text("projeto app_muitas\ncinza 0.9\nrequer ../muitas nativo\n",
                                                            encoding="utf-8")
            (destino / "app_muitas" / "rb_muitas_funcoes.cinza").write_text(
                f"// ABI 1.1: {n_muitas} funções numa extensão pelo SDK (o limite de 1024 saiu)\nimport muitas;\n"
                f"fn main() {{ print(muitas.g0(1), muitas.g{n_muitas - 1}(1), muitas.g512(0)); }}\n"
                f"// expect: 1 {n_muitas} 512\n", encoding="utf-8")
        else:
            r.append(("extensoes/sdk pulado: sem compilador de C++ (c++, g++ ou clang++; ou CINZA_CXX)", True, ""))
            shutil.rmtree(destino / "app_sdk", ignore_errors=True)
            shutil.rmtree(destino / "mat", ignore_errors=True)
            shutil.rmtree(destino / "app_mat", ignore_errors=True)
        # cinza ext init + ext build + rodar o teste gerado (o fluxo de quem escreve uma extensão)
        if cxx and not CINZAC:
            amb = dict(os.environ, CINZA_CXX=cxx)
            pi = subprocess.run([str(binario), "ext", "init", "demo"], cwd=base, capture_output=True, env=amb)
            pb = subprocess.run([str(binario), "ext", "build"], cwd=base / "demo", capture_output=True, env=amb)
            pt = subprocess.run([str(binario), "teste.cinza"], cwd=base / "demo", capture_output=True, env=amb,
                                timeout=TIMEOUT_S * 4)
            saida = pt.stdout.decode("utf-8", "replace").replace("\r\n", "\n")
            esperado = "olá, mundo! 6 4\n15\nerro: raiz de um número negativo\n"
            ok = pi.returncode == 0 and pb.returncode == 0 and pt.returncode == 0 and saida == esperado
            detalhe = "" if ok else (f"init {pi.returncode}, build {pb.returncode}: "
                                     f"{pb.stderr.decode('utf-8', 'replace').strip()[-800:]}; teste {pt.returncode}: "
                                     f"{saida!r} {pt.stderr.decode('utf-8', 'replace').strip()[:400]}")
            r.append(("extensoes/cinza ext init e ext build (o projeto gerado compila e roda)", ok, detalhe))
            r += pasta_da_extensao(binario, base, cxx, cc)
            r += receita_da_extensao(binario, base, cxx)
            if shutil.which("git"):
                r += pacotes_nativos(binario, base, cxx)
        BASES_PROPRIAS.append(destino)
        for caminho in sorted(destino.rglob("*.cinza")):
            esperado, erros, _ = ler_expectativas(caminho)
            if not (esperado or erros or ler_codigo_saida(caminho)):
                continue   # um contrato, não um teste
            nome = "extensoes/" + caminho.relative_to(destino).as_posix()
            passou, motivo, detalhes = rodar(binario, caminho)
            r.append((nome, bool(passou), motivo + ("\n" + detalhes if detalhes and not passou else "")))
    finally:
        if destino in BASES_PROPRIAS:
            BASES_PROPRIAS.remove(destino)
        shutil.rmtree(base, ignore_errors=True)
    return r


def testes_do_lsp(binario):
    """Q6: o servidor de linguagem (cinza --lsp), por um cliente mínimo (tests/lsp/cliente.py): os
    erros do front-end como diagnósticos (com a coluna em UTF-16, depois de acentos), limpos quando
    o texto é corrigido, as análises repetidas no mesmo processo, um erro num módulo importado no
    arquivo dele, a formatação e o encerramento."""
    sys.path.insert(0, str(DIR_TESTES / "lsp"))
    from cliente import Cliente, uri_de
    r = []
    with tempfile.TemporaryDirectory(prefix="cinza_lsp_") as pasta:
        pasta = Path(pasta)
        (pasta / "czm.mod").write_text("", encoding="utf-8")   # Q1f: os imports exigem o projeto
        principal = pasta / "prog.cinza"
        uri = uri_de(principal)
        c = Cliente(binario, pasta)
        try:
            ini = c.pede("initialize", {"processId": None, "rootUri": uri_de(pasta), "capabilities": {}})
            caps = (ini or {}).get("result", {}).get("capabilities", {})
            r.append(("lsp/initialize", caps.get("documentFormattingProvider") is True and caps.get("textDocumentSync") == 1,
                      f"resposta: {ini}"))
            c.avisa("initialized", {})

            texto = 'fn main() {\n  print("ação", nao_existe);\n}\n'
            c.avisa("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "cinza", "version": 1, "text": texto}})
            ds = c.diagnosticos(uri)
            col = texto.split("\n")[1].index("nao_existe")
            ok = (ds is not None and len(ds) == 1 and "SemanticError" in ds[0]["message"] and "nao_existe" in ds[0]["message"]
                  and ds[0]["range"]["start"] == {"line": 1, "character": col}
                  and ds[0]["range"]["end"] == {"line": 1, "character": col + len("nao_existe")})
            r.append(("lsp/erro semântico (coluna em UTF-16, depois de acentos)", ok, f"diagnósticos: {ds}"))

            def muda(t, versao):
                c.avisa("textDocument/didChange", {"textDocument": {"uri": uri, "version": versao}, "contentChanges": [{"text": t}]})
                return c.diagnosticos(uri)

            ds = muda('fn main() {\n  print(1\n}\n', 2)
            r.append(("lsp/erro de sintaxe", bool(ds) and all("SyntaxError" in d["message"] for d in ds), f"diagnósticos: {ds}"))
            ds = muda('fn main() {\n  print(1);\n}\n', 3)
            r.append(("lsp/corrigido: sem erros", ds == [], f"diagnósticos: {ds}"))
            def quantos(ds):
                return -1 if ds is None else len(ds)
            repetidas = []
            for k in range(5):
                repetidas.append(quantos(muda('fn main() { i32 x = "a"; }\n', 10 + 2 * k)))
                repetidas.append(quantos(muda('fn main() { i32 x = 1; }\n', 11 + 2 * k)))
            r.append(("lsp/análises repetidas no mesmo processo", repetidas == [1, 0] * 5, f"contagens: {repetidas}"))

            muda("fn main(){print(1);}\n", 30)
            f = c.pede("textDocument/formatting", {"textDocument": {"uri": uri}, "options": {"tabSize": 2, "insertSpaces": True}})
            edicoes = (f or {}).get("result") or []
            r.append(("lsp/formatação (o cinza fmt)", len(edicoes) == 1 and edicoes[0]["newText"] == "fn main() { print(1); }\n",
                      f"resposta: {f}"))

            (pasta / "util.cinza").write_text("module util; pub fn f() -> i32 {\n  return \"texto\";\n}\n", encoding="utf-8")
            muda("import util;\nfn main() {\n  print(util.f());\n}\n", 31)
            du = c.diagnosticos(uri_de(pasta / "util.cinza"))
            r.append(("lsp/erro num módulo importado, no arquivo dele", bool(du) and du[0]["range"]["start"]["line"] == 1,
                      f"diagnósticos: {du}"))

            # revisão bruta, item 6: um módulo aberto no editor (com `module`, sem main) não é um
            # programa — sem o erro falso "Função 'main' não encontrada"; um erro dele continua aparecendo
            mod = pasta / "modulo_aberto.cinza"
            uri_mod = uri_de(mod)
            c.avisa("textDocument/didOpen", {"textDocument": {"uri": uri_mod, "languageId": "cinza", "version": 1,
                                                              "text": "module modulo_aberto;\npub fn f() -> i32 { return 1; }\n"}})
            dm = c.diagnosticos(uri_mod)
            c.avisa("textDocument/didChange", {"textDocument": {"uri": uri_mod, "version": 2}, "contentChanges": [
                {"text": "module modulo_aberto;\npub fn f() -> i32 { return \"x\"; }\n"}]})
            dm2 = c.diagnosticos(uri_mod)
            r.append(("lsp/um módulo aberto não pede a main, e os erros dele aparecem (item 6)",
                      dm == [] and bool(dm2) and "main" not in dm2[0]["message"], f"diagnósticos: {dm} / {dm2}"))
            r += testes_do_indice(c, pasta)
        finally:
            rc = c.encerra()
        r.append(("lsp/shutdown e exit", rc == 0, f"código de saída {rc}"))
    r += testes_do_lsp_robustez(binario)
    r += testes_do_lsp_lote(binario)
    return r


def testes_do_lsp_lote(binario):
    """Revisão bruta, suspeita S2: o servidor junta as mudanças que chegam juntas e analisa só o
    estado final de cada arquivo. Antes, cada tecla era uma análise do projeto inteiro, em fila (10
    teclas, 10 análises; um hover esperava atrás de todas). Uma rajada de 20 mudanças num projeto de
    10 módulos: bem menos que 20 publicações, e a última é a do último texto (com o erro dele)."""
    sys.path.insert(0, str(DIR_TESTES / "lsp"))
    from cliente import Cliente, uri_de
    r = []
    with tempfile.TemporaryDirectory(prefix="cinza_lsp_lote_") as pasta:
        pasta = Path(pasta)
        (pasta / "czm.mod").write_text("projeto lote\n", encoding="utf-8")
        for i in range(10):
            fns = "".join(f"pub fn g{k}(i64 a) -> i64 {{\n  i64 t = 0;\n  for (i64 j in range(0, a)) {{\n"
                          f"    t += j * {k};\n  }}\n  return t;\n}}\n" for k in range(60))
            (pasta / f"m{i}.cinza").write_text(f"module m{i};\n\n" + fns, encoding="utf-8")
        base = "".join(f"import m{i};\n" for i in range(10)) + "\nfn main() {\n  print(m0.g1(3));\n}\n"
        principal = pasta / "main.cinza"
        principal.write_text(base, encoding="utf-8")
        uri = uri_de(principal)
        c = Cliente(binario, pasta)
        try:
            c.pede("initialize", {"processId": None, "rootUri": uri_de(pasta), "capabilities": {}})
            c.avisa("initialized", {})
            c.avisa("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "cinza", "version": 1,
                                                              "text": base}})
            c.diagnosticos(uri, espera=30)
            n = 20
            for v in range(2, 2 + n):   # o último texto tem um erro: só ele deve aparecer no fim
                texto = base + "// " + "x" * v + "\n" + ("fn f() -> i32 { return \"x\"; }\n" if v == n + 1 else "")
                c.avisa("textDocument/didChange", {"textDocument": {"uri": uri, "version": v},
                                                   "contentChanges": [{"text": texto}]})
            publicacoes = []
            while True:
                d = c.diagnosticos(uri, espera=3)
                if d is None:
                    break
                publicacoes.append(d)
        finally:
            c.encerra()
        ultima = publicacoes[-1] if publicacoes else []
        r.append(("lsp/uma rajada de mudanças vira poucas análises, e a última é a do último texto (S2)",
                  0 < len(publicacoes) < n // 2 and len(ultima) == 1 and "string" in ultima[0]["message"],
                  f"{len(publicacoes)} publicações para {n} mudanças; a última: {ultima}"))
    return r


def testes_do_lsp_robustez(binario):
    """Revisão bruta, item 26: o servidor de linguagem diante de mensagens ruins. Um Content-Length
    que não é número encerra o servidor com a mensagem (sem ele, não há como achar a mensagem
    seguinte); um grande demais é pulado sem alocar; um JSON aninhado demais e um par substituto
    incompleto são recusados — e o servidor continua respondendo. Antes: o stoul lançava (o
    servidor caía), o assign do tamanho alocava o que viesse e a recursão do leitor estourava a
    pilha."""
    def msg(corpo):
        b = corpo.encode("utf-8") if isinstance(corpo, str) else corpo
        return b"Content-Length: " + str(len(b)).encode() + b"\r\n\r\n" + b

    init = msg('{"jsonrpc":"2.0","id":7,"method":"initialize","params":{"processId":null,"capabilities":{}}}')

    def roda(entrada):
        p = subprocess.run([str(binario), "--lsp"], input=entrada, capture_output=True, timeout=TIMEOUT_S * 2)
        return p.returncode, p.stdout.decode("utf-8", "replace"), p.stderr.decode("utf-8", "replace")

    r = []
    rc, o, e = roda(b"Content-Length: abc\r\n\r\n{}")
    r.append(("lsp/um Content-Length que não é número encerra o servidor, com a mensagem",
              rc == 1 and "Content-Length inválido" in e, f"{rc} {e[-300:]!r}"))
    rc, o, e = roda(b"Content-Length: 99999999999999999999999\r\n\r\n{}")
    r.append(("lsp/um Content-Length que não cabe num número encerra o servidor",
              rc == 1 and "Content-Length inválido" in e, f"{rc} {e[-300:]!r}"))
    grande = 70 << 20
    rc, o, e = roda(b"Content-Length: " + str(grande).encode() + b"\r\n\r\n" + b" " * grande + init)
    r.append(("lsp/uma mensagem acima do limite é pulada, e a seguinte é respondida",
              "acima do limite" in e and '"id":7' in o, f"{rc} {o[:200]!r} {e[-300:]!r}"))
    rc, o, e = roda(msg("[" * 200000 + "]" * 200000) + init)
    r.append(("lsp/um JSON aninhado demais é recusado, e o servidor segue",
              "aninhado demais" in e and '"id":7' in o, f"{rc} {o[:200]!r} {e[-300:]!r}"))
    rc, o, e = roda(msg('{"jsonrpc":"2.0","method":"x","params":"\\ud800"}') +
                    msg('{"jsonrpc":"2.0","method":"x","params":"\\udc00"}') +
                    msg('{"jsonrpc":"2.0","method":"x","params":"\\u12g4"}') + init)
    r.append(("lsp/um par substituto incompleto e um \\u inválido são recusados, e o servidor segue",
              "substituto alto sem o baixo" in e and "substituto baixo sem o alto" in e and "hexadecimal" in e
              and '"id":7' in o, f"{rc} {o[:200]!r} {e[-400:]!r}"))
    return r


PROGRAMA_LSP = """import util;
import Strings as st;

struct Ponto {
  i32 x = 0;
  i32 y = 0;
}

enum Cor { Vermelho, Verde }

class Conta {
  i64 saldo = 0;
  pub {
    fn deposita(i64 v) { saldo += v; }
    fn total() -> i64 { return saldo; }
  }
}

fn maior[T](T a, T b) -> T {
  if (a > b) { return a; }
  return b;
}

fn main() {
  Conta c = new Conta();
  c.deposita(10);
  Ponto p = new Ponto(1, 2);
  i32 soma = p.x + p.y;
  string nome = st.upper("ação");
  Cor cor = Cor.Verde;
  for (i32 i in range(0, 3)) { soma += maior(i, util.dobro(i)); }
  try { print(c.total(), soma, nome, cor); } except (ValueError e) { print(e.message); }
}
"""


def testes_do_indice(c, pasta):
    """O tipo ao passar o mouse, ir para a definição e completar nomes, sobre um programa com classe,
    struct, enum, genérico, módulo da Cinza, módulo nativo, laço e except."""
    from cliente import uri_de, normaliza
    (pasta / "util.cinza").write_text("module util; pub fn dobro(i32 x) -> i32 {\n  return x * 2;\n}\n", encoding="utf-8")
    uri = uri_de(pasta / "indice.cinza")
    c.avisa("textDocument/didOpen", {"textDocument": {"uri": uri, "languageId": "cinza", "version": 1, "text": PROGRAMA_LSP}})
    ds = c.diagnosticos(uri)
    r = [("lsp/índice: o programa sem erros", ds == [], f"diagnósticos: {ds}")]
    linhas = PROGRAMA_LSP.split("\n")

    def pos(alvo, n=0, delta=1):
        k = 0
        for i, l in enumerate(linhas):
            j = l.find(alvo)
            while j >= 0:
                if k == n:
                    return {"line": i, "character": j + delta}
                k += 1
                j = l.find(alvo, j + 1)
        raise ValueError(alvo)

    def hover(alvo, n=0):
        res = (c.pede("textDocument/hover", {"textDocument": {"uri": uri}, "position": pos(alvo, n)}) or {}).get("result")
        return res and res["contents"]["value"].replace("```cinza\n", "").replace("\n```", "")

    def definicao(alvo, n=0):
        res = (c.pede("textDocument/definition", {"textDocument": {"uri": uri}, "position": pos(alvo, n)}) or {}).get("result")
        return res and (normaliza(res["uri"]).rsplit("/", 1)[-1], res["range"]["start"]["line"], res["range"]["start"]["character"])

    casos = [
        ("soma", 1, "i32 soma", ("indice.cinza", 27, 6)),
        ("deposita", 1, "fn Conta.deposita(i64 v)", ("indice.cinza", 13, 7)),
        ("saldo", 1, "i64 saldo", ("indice.cinza", 11, 6)),
        ("Verde", 1, "Cor.Verde", ("indice.cinza", 8, 21)),
        ("maior", 1, "fn maior(i32 a, i32 b) -> i32", ("indice.cinza", 18, 3)),
        ("dobro", 0, "fn util.dobro(i32 x) -> i32", ("util.cinza", 0, 20)),
        ("upper", 0, "fn Strings.upper(string) -> string", None),
        ("e.message", 0, "ValueError e", ("indice.cinza", 31, 64)),
        ("Conta()", 0, "class Conta", ("indice.cinza", 10, 6)),
    ]
    for alvo, n, info, defin in casos:
        h, d = hover(alvo, n), definicao(alvo, n)
        r.append((f"lsp/índice: {alvo}", h == info and d == defin, f"hover {h!r} (esperado {info!r}), definição {d} (esperada {defin})"))

    def completa(texto, linha, coluna):
        c.avisa("textDocument/didChange", {"textDocument": {"uri": uri}, "contentChanges": [{"text": texto}]})
        c.diagnosticos(uri)
        res = (c.pede("textDocument/completion", {"textDocument": {"uri": uri}, "position": {"line": linha, "character": coluna}}) or {}).get("result")
        return [i["label"] for i in res or []]

    alvo = linhas.index("  c.deposita(10);")
    com_ponto = "\n".join(linhas[:alvo + 1] + ["  c.", "  st."] + linhas[alvo + 1:])
    membros = completa(com_ponto, alvo + 1, 4)
    r.append(("lsp/completar: os métodos públicos depois de c.", membros == ["deposita", "total"], f"itens: {membros}"))
    modulo = completa(com_ponto, alvo + 2, 5)
    r.append(("lsp/completar: o módulo nativo depois de st.", "upper" in modulo and "split" in modulo, f"itens: {modulo[:8]}"))
    livres = completa(PROGRAMA_LSP, linhas.index("  i32 soma = p.x + p.y;"), 2)
    esperados = {"c", "p", "Ponto", "Conta", "maior", "main", "print", "st", "util", "fn"}
    r.append(("lsp/completar: as locais anteriores, o nível de cima e os embutidos", esperados <= set(livres) and "nome" not in livres,
              f"itens: {livres[:20]}"))
    return r


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")

    global VAZAMENTOS, CINZAC, CINZAC_O2, CINZAC_ASAN, PASTA_NATIVA, TIMEOUT_S
    if "--sem-vazamentos" in sys.argv:
        VAZAMENTOS = False
        sys.argv.remove("--sem-vazamentos")
    if "--cinzac" in sys.argv:
        CINZAC = True
        sys.argv.remove("--cinzac")
    if "--O2" in sys.argv:
        CINZAC_O2 = True
        sys.argv.remove("--O2")
    if "--asan" in sys.argv:
        CINZAC_ASAN = True
        sys.argv.remove("--asan")
        TIMEOUT_S *= 3

    if len(sys.argv) > 1:
        binario = Path(sys.argv[1])
        if not binario.is_absolute():
            binario = RAIZ / binario
    elif CINZAC:
        binario = RAIZ / "llvm" / "bin" / "cinzac.exe"
        if not binario.exists():
            binario = RAIZ / "llvm" / "bin" / "cinzac"
    else:
        binario = RAIZ / "cinza.exe"
        if not binario.exists():
            binario = RAIZ / "cinza"
    filtro = sys.argv[2] if len(sys.argv) > 2 else ""
    if not confere_versao(binario):
        sys.exit(1)

    if not binario.exists():
        print(f"Binário não encontrado: {binario} (rode 'make' antes)")
        return 2

    # Q13: o cache do cinza (e os executáveis do --cinzac) numa pasta temporária desta execução
    with tempfile.TemporaryDirectory(prefix="cinza_nativo_") as pasta:
        PASTA_NATIVA = Path(pasta)
        os.environ["CINZA_CACHE"] = str(PASTA_NATIVA / "cache")
        return roda_suite(binario, filtro)


def roda_suite(binario, filtro):
    # Testes em subpastas por assunto (tests/genericos/gen_modulo.cinza); ficam de fora os
    # módulos de apoio, os exemplos extraídos da spec e pastas locais (tests_adm)
    fora = {"modulos", "spec_exemplos", "tests_adm", "formatador", "lsp", "extensoes"}   # Q15: à parte
    testes = [(p.relative_to(DIR_TESTES).as_posix(), p)
              for p in sorted(DIR_TESTES.rglob("*.cinza"))
              if not fora.intersection(p.relative_to(DIR_TESTES).parts[:-1])
              and filtro in p.relative_to(DIR_TESTES).as_posix() and eh_teste(p)]
    testes += exemplos_da_spec(filtro)
    testes += testes_do_livro(filtro)
    so_formatador = filtro and ((not CINZAC and (filtro in "formatador/" or filtro in "lsp/" or filtro in "cache/"
                                                 or filtro in "versao/"))
                                or filtro in "extensoes/" or filtro in "integridade/")
    if not testes and not so_formatador and not CONFERENCIAS_LIVRO:   # Q7: um apêndice só com conferências
        print(f"Nenhum teste encontrado em {DIR_TESTES} com o filtro '{filtro}'")
        return 2

    falhas = 0
    extras = 0            # os testes do formatador (não são programas a rodar)
    nao_suportados = {}   # motivo → quantos (modo --cinzac)
    extras_lista = list(CONFERENCIAS_LIVRO)   # Q7: os arquivos dos projetos do livro
    if not CINZAC and "formatador" in (filtro or "formatador"):
        extras_lista += testes_do_formatador(binario, [c for _, c in testes])
    if not CINZAC and "lsp" in (filtro or "lsp"):
        extras_lista += testes_do_lsp(binario)
    if not CINZAC and "projeto" in (filtro or "projeto"):
        extras_lista += testes_do_projeto(binario)
    if not CINZAC and "versao" in (filtro or "versao"):   # revisão bruta, item 18
        extras_lista += testes_da_versao(binario)
    if not CINZAC and "tokens" in (filtro or "tokens"):   # revisão depois da seção S, T2
        extras_lista += testes_dos_tokens(binario)
    if not CINZAC and "cache" in (filtro or "cache"):
        extras_lista += testes_do_cache(binario)
    if not CINZAC and "pacote" in (filtro or "pacote"):
        extras_lista += testes_de_pacotes(binario)
        extras_lista += testes_de_pacotes_git(binario)
    if "extensoes" in (filtro or "extensoes"):   # Q15: nos dois modos
        extras_lista += testes_de_extensoes(binario)
    if "integridade" in (filtro or "integridade"):   # a revisão bruta, etapa 1: nos dois modos
        extras_lista += testes_de_integridade(binario)
    if CINZAC and "tamanho" in (filtro or "tamanho"):
        extras_lista += teste_do_tamanho(binario)
    if extras_lista:
        for nome, passou, motivo in extras_lista:
            extras += 1
            if passou:
                print(f"PASS  {nome}")
            else:
                falhas += 1
                print(f"FAIL  {nome}: {motivo}")
    for nome, caminho in testes:
        passou, motivo, detalhes = rodar(binario, caminho)
        if passou is None:
            nao_suportados[motivo] = nao_suportados.get(motivo, 0) + 1
            print(f"NSUP  {nome}: {motivo}")
        elif passou:
            print(f"PASS  {nome}")
        else:
            falhas += 1
            print(f"FAIL  {nome}: {motivo}")
            if detalhes:
                print(detalhes)

    nsup = sum(nao_suportados.values())
    if nsup:
        print("\nAinda não suportados pelo cinzac (os motivos mais comuns):")
        for motivo, n in sorted(nao_suportados.items(), key=lambda kv: -kv[1])[:10]:
            print(f"  {n:4}  {motivo}")
    total = len(testes) + extras
    resumo = f"{total - falhas - nsup} passaram, {falhas} falharam"
    if not CINZAC and nsup:
        resumo += f", {nsup} ainda não suportados pelo cinzac"
    if CINZAC:
        resumo += (f", {nsup} ainda não suportados ({executados_nativos} rodaram como executável "
                   f"nativo; os demais que passaram são erros de compilação, do front-end comum)")
    print(f"\n{resumo}, {total} no total")
    return 1 if falhas else 0


if __name__ == "__main__":
    sys.exit(main())
