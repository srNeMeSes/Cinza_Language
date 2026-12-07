# A linguagem Cinza

Um livro para quem já programa e quer aprender a Cinza a fundo: a linguagem, a biblioteca, os
o compilador e o porquê de cada decisão. Cobre a versão 0.10 da linguagem.

Todo programa com saída mostrada neste livro roda na suíte de testes do compilador, sem e com o
otimizador: se a linguagem mudar e um exemplo deixar de valer, a suíte acusa. A regra exata de cada assunto está na [especificação](../spec/README.md); o
livro ensina, a spec define.

## Sumário

[Prefácio](00-prefacio.md)

**Parte I — Primeiros passos**

1. [Começando](01-comecando.md)
2. [Valores, tipos e variáveis](02-valores-e-tipos.md)
3. [Operadores e expressões](03-operadores.md)
4. [Controle de fluxo](04-controle-de-fluxo.md)
5. [Funções](05-funcoes.md)

**Parte II — Dados**

6. [Textos](06-textos.md)
7. [Listas](07-listas.md)
8. [Dicionários e pares](08-dicionarios-e-pares.md)
9. [Structs](09-structs.md)
10. [Enums e tipos como valores](10-enums-e-tipos.md)
11. [O opcional: `T?` e `null`](11-opcional.md)

**Parte III — Organizando o programa**

12. [Classes](12-classes.md)
13. [Interfaces](13-interfaces.md)
14. [Erros e exceções](14-erros.md)
15. [`const` e imutabilidade](15-const.md)
16. [Genéricos: funções](16-genericos-funcoes.md)
17. [Genéricos: structs, classes e interfaces](17-genericos-tipos.md)
18. [Módulos e projetos](18-modulos.md)
19. [Pacotes](19-pacotes.md)

**Parte IV — A biblioteca na prática**

20. [Arquivos, ambiente e processos](20-arquivos.md)
21. [Números: `Math`, `Random` e `Convert`](21-numeros.md)
22. [Expressões regulares e JSON](22-regex-e-json.md)
23. [Datas e tempo](23-tempo.md)

**Parte V — Indo além**

24. [O compilador](24-compiladores.md)
25. [Ferramentas e hábitos](25-ferramentas.md)
26. [Projeto final: o `tarefas` completo](26-projeto-final.md)
27. [Extensões em C++](27-extensoes.md)
28. [Bibliotecas e frameworks em C++](28-bibliotecas-em-cpp.md)

**Apêndices**

- A. [Gramática](apendice-a-gramatica.md)
- B. [Precedência e associatividade](apendice-b-precedencia.md)
- C. [Palavras reservadas](apendice-c-palavras-reservadas.md)
- D. [Referência rápida da biblioteca](apendice-d-biblioteca.md)
- E. [Mensagens de erro](apendice-e-mensagens.md)
- F. [Vindo de outra linguagem](apendice-f-outras-linguagens.md)
- G. [Glossário](apendice-g-glossario.md)

As soluções dos exercícios estão em [`solucoes/`](solucoes/).
