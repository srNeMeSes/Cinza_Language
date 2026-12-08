# Segurança

## Que versões recebem correções

A Cinza está na fase de prévia (0.x): as correções de segurança entram na versão seguinte, e não
em versões antigas. Use sempre a última versão publicada nos
[releases](../../releases).

## Como relatar uma falha

**Não abra uma issue pública** para uma falha de segurança: ela ficaria visível para todos antes
da correção. Use o **relato privado do GitHub**: na aba **Security** do repositório, **Report a
vulnerability**. Só o mantenedor vê o relato, e a conversa fica privada até a correção sair.

Um relato útil diz:

- o que a falha permite (gravar fora de uma pasta, rodar um programa que não devia, ler memória...);
- como reproduzi-la, com o menor programa, projeto ou pacote possível;
- a versão (`cinza --version`) e o sistema;
- se você sabe de alguém explorando a falha.

O mantenedor responde assim que possível. Quando a correção sair, o relato é publicado com o crédito
a quem relatou, se a pessoa quiser.

## O que conta como falha de segurança

Alguns exemplos do que a Cinza promete e que, se quebrado, é uma falha de segurança:

- **o `cinza get`** baixa e extrai só o que o `czm.lock` trava: um pacote que grave fora da pasta
  dele no cache, ou que crie um link, é uma falha;
- **o `Process` e as ferramentas** nunca rodam um programa da pasta atual nem um script do `cmd`;
- **o `Files.delete_tree`** não atravessa links nem junções;
- **o `cinzac`** não grava a saída por cima de um arquivo de entrada da compilação;
- **o servidor de linguagem** não executa nada do projeto aberto, e a extensão do VS Code só aceita
  o caminho do `cinza` das configurações do usuário.

**O que não é uma falha da Cinza:** uma extensão em C++ roda com todos os privilégios do programa,
fora das garantias da linguagem — é por isso que o `requer` de um pacote com código nativo exige a
palavra `nativo`. Um defeito dentro de uma extensão é da extensão (relate ao autor dela); uma
extensão que consiga contornar a exigência do `nativo` é uma falha da Cinza.
