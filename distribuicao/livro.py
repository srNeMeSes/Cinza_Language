#!/usr/bin/env python3
"""Q7: o livro num HTML só e num PDF (make livro).

    python distribuicao/livro.py            →  build/livro/cinza-livro.html e cinza-livro.pdf
    python distribuicao/livro.py --sem-pdf  →  só o HTML

Os capítulos e os apêndices entram na ordem do sumário (livro/README.md), seguidos das soluções
dos exercícios. O Markdown é convertido aqui mesmo, sem dependências: o livro usa um subconjunto
dele (títulos, parágrafos, listas, tabelas, citações, blocos de código), e um recurso que este
script não conheça aparece no HTML como texto, sem sumir. Os blocos saida e erro ganham um rótulo;
os comentários HTML (as diretivas da suíte) saem. Os links entre os arquivos do livro viram links
internos, e os da spec apontam para o repositório; um link interno que não leva a lugar nenhum é
erro. O PDF é impresso pelo Chrome ou pelo Edge sem janela (a variável NAVEGADOR escolhe outro).
"""
import html
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
LIVRO = RAIZ / "livro"
SAIDA = RAIZ / "build" / "livro"
REPOSITORIO = "https://github.com/srNeMeSes/Cinza_Language/blob/main/"

PALAVRAS = set("""fn return if else while for in true false struct class pub new const self enum interface
error break continue try except finally throw import as module and or not cast null yield""".split())
TIPOS = set("i32 i64 f32 f64 string str bool void var list dict pair".split())
EMBUTIDAS = set("print printf format input range type exit pause".split())

erros = []   # os links internos que não levam a lugar nenhum


# ── a ordem do livro ────────────────────────────────────────────────────────────────────────────

def ordem():
    """[(parte, arquivo)] na ordem do sumário; a parte é o título em negrito do README."""
    r, parte = [], None
    for l in (LIVRO / "README.md").read_text(encoding="utf-8").split("\n"):
        m = re.match(r"^\*\*(.+)\*\*\s*$", l)
        if m:
            parte = m.group(1)
            continue
        for alvo in re.findall(r"\]\(((?:\d\d|apendice-[a-z])-[^)]+\.md)\)", l):
            r.append((parte, alvo))
    return r


def ident(arquivo):
    """O id de um arquivo do livro: f-01-comecando, s-01-comecando (as soluções)."""
    p = Path(arquivo)
    return ("s-" if p.parent.name == "solucoes" else "f-") + p.stem


def slug(texto):
    t = re.sub(r"<[^>]+>", "", texto).lower()
    t = re.sub(r"[^\w\s-]", "", t)
    return re.sub(r"[\s_]+", "-", t).strip("-")


# ── os trechos dentro de uma linha ─────────────────────────────────────────────────────────────

def link(alvo, de):
    """O href de um link escrito no arquivo 'de' (relativo a livro/)."""
    if re.match(r"^[a-z]+:", alvo) or alvo.startswith("#"):
        return alvo
    caminho, _, frag = alvo.partition("#")
    destino = os.path.normpath(os.path.join(os.path.dirname(de), caminho)).replace("\\", "/")
    if destino.startswith(".."):   # fora do livro: a spec e o resto do repositório
        return REPOSITORIO + destino[3:] + ("#" + frag if frag else "")
    if destino == "solucoes":
        return "#parte-solucoes"
    if destino.endswith(".md") and (LIVRO / destino).is_file() and destino != "README.md":
        return "#" + ident(destino)
    if destino == "README.md":
        return "#sumario"
    erros.append(f"{de}: o link '{alvo}' não leva a nenhum arquivo do livro")
    return alvo


def em_linha(texto, de):
    guardados = []

    def guarda(h):
        guardados.append(h)
        return f"\x00{len(guardados) - 1}\x00"

    # o código entre crases primeiro (dentro dele nada é especial)
    texto = re.sub(r"(`+)(.+?)(?<!`)\1(?!`)",
                   lambda m: guarda("<code>" + html.escape(m.group(2).strip() if m.group(1) != "`" else m.group(2),
                                                           quote=False) + "</code>"), texto)
    texto = re.sub(r"\\([\\`*_{}\[\]()#+\-.!|<>])", lambda m: guarda(html.escape(m.group(1))), texto)
    texto = html.escape(texto, quote=False)
    texto = re.sub(r"\[((?:[^\[\]]|\[[^\[\]]*\])+)\]\(([^)\s]+)\)",
                   lambda m: f'<a href="{html.escape(link(m.group(2), de))}">{m.group(1)}</a>', texto)
    texto = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", texto)
    texto = re.sub(r"(?<![\w*])\*(?![\s*])(.+?)(?<![\s*])\*(?![\w*])", r"<em>\1</em>", texto)
    while "\x00" in texto:
        texto = re.sub(r"\x00(\d+)\x00", lambda m: guardados[int(m.group(1))], texto)
    return texto


# ── o código ───────────────────────────────────────────────────────────────────────────────────

RE_CINZA = re.compile(r'(?P<comentario>//[^\n]*)|(?P<texto>"(?:\\.|[^"\\\n])*"?)|'
                      r'(?P<numero>\b\d+(?:\.\d*)?(?:ff|f)?\b)|(?P<nome>[A-Za-z_]\w*)')


def destaca_cinza(codigo):
    r, pos = [], 0
    for m in RE_CINZA.finditer(codigo):
        r.append(html.escape(codigo[pos:m.start()], quote=False))
        pedaco = html.escape(m.group(0), quote=False)
        if m.group("comentario"):
            r.append(f'<span class="com">{pedaco}</span>')
        elif m.group("texto"):
            r.append(f'<span class="txt">{pedaco}</span>')
        elif m.group("numero"):
            r.append(f'<span class="num">{pedaco}</span>')
        elif m.group(0) in PALAVRAS:
            r.append(f'<span class="pal">{pedaco}</span>')
        elif m.group(0) in TIPOS:
            r.append(f'<span class="tip">{pedaco}</span>')
        elif m.group(0) in EMBUTIDAS:
            r.append(f'<span class="emb">{pedaco}</span>')
        else:
            r.append(pedaco)
        pos = m.end()
    r.append(html.escape(codigo[pos:], quote=False))
    return "".join(r)


ROTULOS = {"saida": "saída", "erro": "erro", "console": "terminal", "python": "Python"}


def bloco_de_codigo(info, codigo):
    partes = info.split()
    linguagem = partes[0] if partes else ""
    # um código com linhas longas (a EBNF, um programa largo) ganha uma fonte menor, para não quebrar
    # as linhas; a saída e o erro quebram, porque são o texto que o programa escreve
    largo = " largo" if linguagem not in ("saida", "erro") and \
        max((len(l) for l in codigo.split("\n")), default=0) > 88 else ""
    if linguagem == "cinza":
        legenda = f'<figcaption>{html.escape(partes[1])}</figcaption>' if len(partes) > 1 else ""
        return f'<figure class="codigo cinza{largo}">{legenda}<pre><code>{destaca_cinza(codigo)}</code></pre></figure>'
    corpo = html.escape(codigo, quote=False)
    if linguagem in ROTULOS:
        return (f'<figure class="codigo {linguagem}{largo}"><figcaption class="rotulo">{ROTULOS[linguagem]}'
                f'</figcaption><pre><code>{corpo}</code></pre></figure>')
    return f'<figure class="codigo{largo}"><pre><code>{corpo}</code></pre></figure>'


# ── os blocos ──────────────────────────────────────────────────────────────────────────────────

RE_ITEM = re.compile(r"^([-*]|\d+\.) (.*)$")


def recuo(l):
    return len(l) - len(l.lstrip(" "))


def inicia_bloco(l):
    return (l.startswith("```") or re.match(r"^#{1,6} ", l) or l.startswith(">") or l.startswith("|")
            or RE_ITEM.match(l) or re.match(r"^(---|\*\*\*)\s*$", l))


class Conversor:
    def __init__(self, de, prefixo):
        self.de = de              # o arquivo, relativo a livro/ (para os links)
        self.prefixo = prefixo    # o id do arquivo (os ids dos títulos começam com ele)
        self.ids = set()
        self.primeiro_titulo = True

    def titulo(self, nivel, texto):
        conteudo = em_linha(texto, self.de)
        if self.primeiro_titulo and nivel == 1:
            self.primeiro_titulo = False
            ident_ = self.prefixo
        else:
            base = self.prefixo + "-" + slug(conteudo)
            ident_, n = base, 2
            while ident_ in self.ids:
                ident_, n = f"{base}-{n}", n + 1
        self.ids.add(ident_)
        return f'<h{nivel} id="{ident_}">{conteudo}</h{nivel}>'

    def blocos(self, linhas):
        r, i, n = [], 0, len(linhas)
        while i < n:
            l = linhas[i]
            if not l.strip() or re.match(r"^\s*<!--.*-->\s*$", l):
                i += 1
                continue
            if l.startswith("```"):
                info, j = l[3:].strip(), i + 1
                while j < n and linhas[j].rstrip() != "```":
                    j += 1
                r.append(bloco_de_codigo(info, "\n".join(linhas[i + 1:j]) + "\n"))
                i = j + 1
                continue
            m = re.match(r"^(#{1,6}) (.*)$", l)
            if m:
                r.append(self.titulo(len(m.group(1)), m.group(2).strip()))
                i += 1
                continue
            if re.match(r"^(---|\*\*\*)\s*$", l):
                r.append("<hr>")
                i += 1
                continue
            if l.startswith(">"):
                j = i
                while j < n and linhas[j].startswith(">"):
                    j += 1
                dentro = [re.sub(r"^> ?", "", x) for x in linhas[i:j]]
                r.append("<blockquote>" + "".join(self.blocos(dentro)) + "</blockquote>")
                i = j
                continue
            if l.startswith("|"):
                j = i
                while j < n and linhas[j].startswith("|"):
                    j += 1
                r.append(self.tabela(linhas[i:j]))
                i = j
                continue
            if RE_ITEM.match(l):
                html_lista, i = self.lista(linhas, i)
                r.append(html_lista)
                continue
            j = i + 1
            while j < n and linhas[j].strip() and not inicia_bloco(linhas[j]):
                j += 1
            r.append("<p>" + em_linha(" ".join(x.strip() for x in linhas[i:j]), self.de) + "</p>")
            i = j
        return r

    def celulas(self, linha):
        linha = linha.strip()
        if linha.startswith("|"):
            linha = linha[1:]
        if linha.endswith("|") and not linha.endswith("\\|"):
            linha = linha[:-1]
        partes, atual, crases = [], "", 0
        k = 0
        while k < len(linha):   # um '|' dentro de `...` ou escapado não separa células
            c = linha[k]
            if c == "\\" and k + 1 < len(linha) and linha[k + 1] == "|":
                atual += "|" if crases else "\\|"
                k += 2
                continue
            if c == "`":
                crases ^= 1
            if c == "|" and not crases:
                partes.append(atual)
                atual = ""
            else:
                atual += c
            k += 1
        partes.append(atual)
        return [p.strip() for p in partes]

    def tabela(self, linhas):
        cab = self.celulas(linhas[0])
        alinha = []
        for c in self.celulas(linhas[1]) if len(linhas) > 1 else []:
            alinha.append("center" if c.startswith(":") and c.endswith(":") else "right" if c.endswith(":") else "")
        estilo = lambda k: f' style="text-align:{alinha[k]}"' if k < len(alinha) and alinha[k] else ""
        r = ["<table><thead><tr>"]
        r += [f"<th{estilo(k)}>{em_linha(c, self.de)}</th>" for k, c in enumerate(cab)]
        r.append("</tr></thead><tbody>")
        for l in linhas[2:]:
            r.append("<tr>" + "".join(f"<td{estilo(k)}>{em_linha(c, self.de)}</td>"
                                      for k, c in enumerate(self.celulas(l))) + "</tr>")
        r.append("</tbody></table>")
        return "".join(r)

    def lista(self, linhas, i):
        n = len(linhas)
        ordenada = RE_ITEM.match(linhas[i]).group(1)[0].isdigit()
        inicio = int(RE_ITEM.match(linhas[i]).group(1)[:-1]) if ordenada else 1
        itens, solta = [], False
        while i < n:
            m = RE_ITEM.match(linhas[i])
            if not m or m.group(1)[0].isdigit() != ordenada:
                break
            largura = len(m.group(1)) + 1
            conteudo, i = [m.group(2)], i + 1
            while i < n:
                l = linhas[i]
                if not l.strip():
                    j = i
                    while j < n and not linhas[j].strip():
                        j += 1
                    if j < n and recuo(linhas[j]) >= 2:
                        conteudo += [""] * (j - i)
                        i = j
                        continue
                    break
                if recuo(l) >= 2:
                    conteudo.append(l[min(recuo(l), largura):])
                elif not inicia_bloco(l) and conteudo[-1].strip():
                    conteudo.append(l)          # continuação preguiçosa do parágrafo
                else:
                    break
                i += 1
            if "" in conteudo:
                solta = True
            itens.append(conteudo)
            # uma linha em branco entre dois itens também faz a lista "solta"
            j = i
            while j < n and not linhas[j].strip():
                j += 1
            if j > i and j < n and RE_ITEM.match(linhas[j]) and \
                    RE_ITEM.match(linhas[j]).group(1)[0].isdigit() == ordenada:
                solta = True
                i = j
        partes = []
        for conteudo in itens:
            dentro = self.blocos(conteudo)
            if not solta and dentro and dentro[0].startswith("<p>"):
                dentro[0] = dentro[0][3:-4]
            partes.append("<li>" + "".join(dentro) + "</li>")
        if ordenada:
            ini = f' start="{inicio}"' if inicio != 1 else ""
            return f"<ol{ini}>" + "".join(partes) + "</ol>", i
        return "<ul>" + "".join(partes) + "</ul>", i


def converte(arquivo):
    """O HTML de um arquivo do livro (relativo a livro/), numa <section>."""
    texto = (LIVRO / arquivo).read_text(encoding="utf-8").replace("\r\n", "\n")
    texto = re.sub(r"<!--.*?-->\n?", "", texto, flags=re.S)
    conv = Conversor(arquivo, ident(arquivo))
    return "".join(conv.blocos(texto.split("\n")))


# ── o livro ────────────────────────────────────────────────────────────────────────────────────

CSS = """
@page { size: A4; margin: 20mm 18mm 22mm 18mm;
        @bottom-center { content: counter(page); font: 9pt Georgia, serif; color: #666; } }
:root { --tinta: #1d1d1f; --suave: #5f6368; --fundo-codigo: #f5f6f7; --borda: #dadce0;
        --acento: #3c4a5c; }
html { font: 11pt/1.55 Georgia, "Times New Roman", serif; color: var(--tinta); background: #fff; }
body { max-width: 46em; margin: 0 auto; padding: 1.5em; }
h1, h2, h3 { font-family: "Segoe UI", Helvetica, Arial, sans-serif; color: var(--acento);
             line-height: 1.25; break-after: avoid; }
h1 { font-size: 2em; margin: 0 0 .8em; }
h2 { font-size: 1.4em; margin: 1.6em 0 .5em; }
h3 { font-size: 1.15em; margin: 1.3em 0 .4em; }
a { color: #1a5fb4; text-decoration: none; }
code, pre { font-family: Consolas, "DejaVu Sans Mono", Menlo, monospace; font-size: .86em; }
:not(pre) > code { background: var(--fundo-codigo); padding: .05em .3em; border-radius: 3px; }
figure.codigo { margin: .9em 0; break-inside: avoid; }
figure.codigo pre { background: var(--fundo-codigo); border: 1px solid var(--borda); border-radius: 4px;
                    padding: .7em .9em; margin: 0; white-space: pre-wrap; overflow-wrap: anywhere; }
figure.codigo.largo pre { font-size: .74em; }
figure.codigo figcaption { font: .78em "Segoe UI", Helvetica, Arial, sans-serif; color: var(--suave);
                           margin: 0 0 .2em .2em; }
figure.saida pre { background: #fff; border-left: 4px solid #6c9a5c; }
figure.erro pre { background: #fff; border-left: 4px solid #b3443b; }
figure.console pre { background: #fff; border-left: 4px solid #8a8f98; }
figure.codigo figcaption.rotulo { text-transform: uppercase; letter-spacing: .06em; font-weight: 600; }
.com { color: #6a737d; font-style: italic; } .txt { color: #2f6f2f; } .num { color: #a3522d; }
.pal { color: #7a2a8a; font-weight: 600; } .tip { color: #1f5f8b; } .emb { color: #7a5c00; }
table { border-collapse: collapse; margin: .9em 0; font-size: .92em; break-inside: auto; }
th, td { border: 1px solid var(--borda); padding: .3em .55em; vertical-align: top; text-align: left; }
th { background: var(--fundo-codigo); }
tr { break-inside: avoid; }
blockquote { margin: 1em 0; padding: .5em 1em; border-left: 4px solid var(--acento); background: #f7f8fa; }
blockquote p { margin: .3em 0; }
hr { border: 0; border-top: 1px solid var(--borda); margin: 1.5em 0; }
section.capitulo, section.parte, nav#sumario, section#sobre { break-before: page; }
section.parte { text-align: center; padding-top: 35vh; }
section.parte h1 { font-size: 2.2em; }
.capa { text-align: center; padding-top: 30vh; }
.capa h1 { font-size: 3em; margin-bottom: .2em; }
.capa p { color: var(--suave); font-size: 1.1em; }
nav#sumario ol, nav#sumario ul { list-style: none; padding-left: 0; }
nav#sumario li { margin: .15em 0; }
nav#sumario h3 { margin-top: 1em; }
@media screen { body { padding: 2em 1.5em 6em; } section.parte { padding: 4em 0; } .capa { padding: 4em 0; } }
"""


def versao():
    m = re.search(r'#define CINZA_VERSAO "([^"]+)"', (RAIZ / "versao.h").read_text(encoding="utf-8"))
    return m.group(1) if m else "?"


def sumario(capitulos, solucoes):
    r, parte_atual = ['<nav id="sumario"><h1>Sumário</h1>'], None
    for parte, arquivo in capitulos:
        if parte != parte_atual:
            if parte_atual is not None:
                r.append("</ul>")
            r.append(f"<h3>{em_linha(parte, 'README.md')}</h3><ul>")
            parte_atual = parte
        r.append(f'<li><a href="#{ident(arquivo)}">{titulo_do(arquivo)}</a></li>')
    r.append("</ul>")
    if solucoes:
        r.append('<h3><a href="#parte-solucoes">Soluções dos exercícios</a></h3>')
    r.append("</nav>")
    return "".join(r)


def titulo_do(arquivo):
    for l in (LIVRO / arquivo).read_text(encoding="utf-8").split("\n"):
        if l.startswith("# "):
            return em_linha(l[2:].strip(), arquivo)
    return html.escape(arquivo)


def sobre():
    """A apresentação do README (o que vem antes do sumário)."""
    texto = (LIVRO / "README.md").read_text(encoding="utf-8").replace("\r\n", "\n")
    texto = texto.split("\n## Sumário")[0]
    texto = re.sub(r"^# .*\n", "", texto)
    conv = Conversor("README.md", "sobre")
    return '<section id="sobre"><h1>Sobre este livro</h1>' + "".join(conv.blocos(texto.split("\n"))) + "</section>"


def gera_html():
    capitulos = ordem()
    solucoes = []
    for _, arquivo in capitulos:
        s = LIVRO / "solucoes" / arquivo
        if s.is_file():
            solucoes.append("solucoes/" + arquivo)
    corpo = [f'<div class="capa"><h1>A linguagem Cinza</h1><p>Versão {versao()} da linguagem</p></div>',
             sobre(), sumario(capitulos, solucoes)]
    parte_atual = None
    for parte, arquivo in capitulos:
        if parte != parte_atual:
            corpo.append(f'<section class="parte" id="parte-{slug(parte)}"><h1>{em_linha(parte, "README.md")}</h1></section>')
            parte_atual = parte
        corpo.append(f'<section class="capitulo">{converte(arquivo)}</section>')
    if solucoes:
        corpo.append('<section class="parte" id="parte-solucoes"><h1>Soluções dos exercícios</h1></section>')
        for arquivo in solucoes:
            corpo.append(f'<section class="capitulo">{converte(arquivo)}</section>')
    return ('<!doctype html>\n<html lang="pt-BR"><head><meta charset="utf-8">'
            '<meta name="viewport" content="width=device-width, initial-scale=1">'
            f'<title>A linguagem Cinza</title><style>{CSS}</style></head><body>\n'
            + "\n".join(corpo) + "\n</body></html>\n")


def navegador():
    if os.environ.get("NAVEGADOR"):
        return os.environ["NAVEGADOR"]
    candidatos = [r"C:\Program Files\Google\Chrome\Application\chrome.exe",
                  r"C:\Program Files (x86)\Google\Chrome\Application\chrome.exe",
                  r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
                  r"C:\Program Files\Microsoft\Edge\Application\msedge.exe"]
    for c in candidatos:
        if Path(c).is_file():
            return c
    for nome in ("google-chrome", "google-chrome-stable", "chromium", "chromium-browser", "microsoft-edge"):
        if shutil.which(nome):
            return shutil.which(nome)
    return None


def gera_pdf(arquivo_html, arquivo_pdf):
    nav = navegador()
    if not nav:
        sys.exit("livro: nenhum Chrome ou Edge encontrado para gerar o PDF (defina NAVEGADOR, ou use --sem-pdf)")
    # (no Linux do CI o Chrome não tem a área isolada do usuário; o arquivo é o nosso, local)
    isolamento = [] if os.name == "nt" else ["--no-sandbox"]
    with tempfile.TemporaryDirectory(prefix="cinza_livro_perfil_") as perfil:
        p = subprocess.run([nav, "--headless=new", "--disable-gpu", "--no-pdf-header-footer", *isolamento,
                            f"--user-data-dir={perfil}", f"--print-to-pdf={arquivo_pdf}",
                            arquivo_html.resolve().as_uri()],
                           capture_output=True, text=True, timeout=300)
    if not arquivo_pdf.is_file() or arquivo_pdf.stat().st_size == 0:
        sys.exit(f"livro: o navegador não gerou o PDF (código {p.returncode}): {p.stderr.strip()[:500]}")


def main():
    SAIDA.mkdir(parents=True, exist_ok=True)
    texto = gera_html()
    if erros:
        sys.exit("livro: links quebrados:\n  " + "\n  ".join(erros))
    arquivo_html = SAIDA / "cinza-livro.html"
    arquivo_html.write_text(texto, encoding="utf-8")
    print(arquivo_html.relative_to(RAIZ).as_posix())
    if "--sem-pdf" not in sys.argv:
        arquivo_pdf = SAIDA / "cinza-livro.pdf"
        if arquivo_pdf.exists():
            arquivo_pdf.unlink()
        gera_pdf(arquivo_html, arquivo_pdf)
        print(arquivo_pdf.relative_to(RAIZ).as_posix())


if __name__ == "__main__":
    main()
