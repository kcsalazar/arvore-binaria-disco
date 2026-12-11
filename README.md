# Árvore Binária em Disco — BST persistente em C

Árvore binária de busca (BST) persistente em disco, em que cada nó ocupa uma página fixa de 4096 bytes em um arquivo.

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

No arquivo entregue, os percursos em-ordem, pré-ordem e pós-ordem e as funções da fila usada pelo BFS estão apenas declarados como esboços (corpos vazios, com comentários indicando a ordem). O BFS chama essas funções da fila, ou seja, abertura do arquivo, inserção, busca e impressão tabulada estão implementados. Os percursos e a fila ainda são esboços a completar.

