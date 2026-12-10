# Árvore Binária em Disco — BST persistente em C

Árvore binária de busca (BST) persistente em disco, em que cada nó ocupa uma página fixa de 4096 bytes em um arquivo.

## Origem do trabalho

- **Disciplina:** Estrutura de Dados II A (203663)
- **Curso:** Engenharia de Computação — UEPG
- **Ano:** 2025
- **Atividade:** “Código Árvore Binária em Disco”, do Google Classroom, entregue em 6 de novembro de 2025. A atividade pedia comentar e entender o código da árvore binária em disco, com comentários linha a linha para compreender o funcionamento do código.
- **Autoria:** trabalho individual, conforme indicado na atividade.
- **Arquivo original:** `Código Árvore Binária em Disco.c` (nome sem acento neste repositório: `codigo-arvore-binaria-disco.c`).

## Linguagem e ferramentas

- **Linguagem:** C (C11)
- **Bibliotecas:** biblioteca padrão — `stdio.h`, `stdlib.h`, `stdint.h`, `string.h` e `stdbool.h`, com um trecho específico para Windows (`io.h`, `fsync`/`fileno`).
- **Arquivo principal:** `codigo-arvore-binaria-disco.c`.

## O que foi implementado

- Metapágina (página 0) com assinatura `BSTDISK1`, tamanho da página, raiz, lista de páginas livres e próxima página nunca usada.
- Nós em disco de uma página (4096 bytes) com chave, filho esquerdo, filho direito e pai.
- Abertura/criação e validação do arquivo BST (`bst_open`/`bst_close`), com escrita forçada no disco.
- Alocação de páginas reutilizando a lista de páginas livres e liberação de páginas (`alloc_page`/`free_page`).
- Busca e inserção iterativas (`bst_search`/`bst_insert`), sem duplicar chaves.
- Impressão tabulada da árvore (`bst_print_rec`) e percurso em largura (BFS).
- Interface de linha de comando interativa: `a`/`add` (inserir), `s`/`search` (buscar), `print`, `inorder`, `preorder`, `postorder`, `dfs`, `bfs` e `q`/`quit` (sair).
- Os comentários do código foram mantidos integralmente, pois a atividade pedia a documentação linha a linha do código.

## Estado do código entregue

No arquivo entregue, os percursos em-ordem, pré-ordem e pós-ordem e as funções da fila usada pelo BFS estão apenas declarados como esboços (corpos vazios, com comentários indicando a ordem). O BFS chama essas funções da fila. Ou seja: abertura do arquivo, inserção, busca e impressão tabulada estão implementados; os percursos e a fila ainda são esboços a completar.

## Como compilar e executar

```bash
gcc -O2 -std=c11 codigo-arvore-binaria-disco.c -o bst_disk
./bst_disk arquivo.bst
```

## Observação

O arquivo publicado aqui corresponde ao arquivo entregue no Classroom; nenhum comentário foi removido e a lógica não foi alterada.
