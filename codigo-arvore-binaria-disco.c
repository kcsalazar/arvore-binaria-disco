/* bst_disk.c — Árvore Binária de Pesquisa (BST) persistente em disco.
 *
 * Modelo educacional: 1 nó = 1 página fixa (4096B).
 * - Metapágina (pág. 0): header com root e lista livre.
 * - Nó em disco: key, left_pid, right_pid, parent_pid.
 * - Operações: abrir/criar, inserir, buscar, percursos (DFS/BFS/ordens),
 *   impressão tabulada (print).
 *
 * Observação: BST em disco tem baixa localidade (muitos seeks).
 * Para índices em produção, use B+ Tree. Aqui é didático.
 *
 * Compilar: gcc -O2 -std=c11 bst_disk.c -o bst_disk
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#ifdef _WIN32 // Início de pré-processador para código específico do Windows.
#include <io.h> // Inclui a biblioteca de I/O específica do Windows.
#define fsync _commit // 'fsync' força a gravação no disco. No Windows, essa função é '_commit'.
#define fileno _fileno // 'fileno' retorna o descritor de arquivo. No Windows, é '_fileno'.
#endif

#define PAGE_SIZE 4096 // O tamanho fixo de cada página é de 4096 bytes.
#define MAGIC "BSTDISK1" // Assinatura de 8 bytes que identifica o arquivo como um arquivo BST válido.

// Utilizamos uint32_t porque páginas são índices: 0..2^32-1.
typedef uint32_t page_id_t;
#define INVALID_PID ((page_id_t)0)

// ----------------------------------------------------------------
// Metapágina: primeira página do arquivo. (16 bytes)
// ----------------------------------------------------------------
typedef struct {
    char magic[8]; // Assinatura: "BSTDISK1".
    uint32_t page_size; // Tamanho da página, esperado 4096.
    page_id_t root; // Página raiz da BST (0 = vazia).
    page_id_t free_head; // Início da lista de páginas livres.
    page_id_t next_page; // Próxima página nunca usada.
    uint32_t reserved; // Reservado para uso futuro.
} MetaPage;
_Static_assert(sizeof(MetaPage) == 32, "MetaPage deve caber no header");

// ----------------------------------------------------------------
// Nó em disco: ocupa uma página inteira de 4096 bytes.
// ----------------------------------------------------------------
typedef struct {
    uint8_t used; // 1 se a página estiver em uso, 0 se estiver livre.
    uint8_t _pad0[7]; // Preenchimento para alinhamento de 8 bytes.
    int32_t key; // A chave do nó (um inteiro).
    page_id_t left; // Página do filho esquerdo (0 = vazio).
    page_id_t right; // Página do filho direito (0 = vazio).
    page_id_t parent; // Página do pai (0 = raiz).
    uint8_t _pad1[PAGE_SIZE - 32]; // Preenchimento restante da página.
} NodePage;
_Static_assert(sizeof(NodePage) == PAGE_SIZE, "NodePage deve ter 4096 bytes");

// ----------------------------------------------------------------
// Handle do arquivo BST aberto.
// ----------------------------------------------------------------
typedef struct {
    FILE *fp; // Ponteiro para o arquivo aberto.
    MetaPage meta; // Metapágina em memória (cache).
} BstFile;
// ----------------------------------------------------------------
// Leitura/escrita de páginas
// ----------------------------------------------------------------

// Lê uma página inteira (4096B) do arquivo.
static bool read_page(BstFile *bf, page_id_t pid, void *out) {
    if (fseek(bf->fp, (long)pid * PAGE_SIZE, SEEK_SET) != 0) {
        return false; // Falha ao posicionar o ponteiro do arquivo.
    }
    return fread(out, PAGE_SIZE, 1, bf->fp) == 1; // Lê 4096 bytes da página.
}

// Escreve uma página inteira (4096B) no arquivo e força a gravação no disco.
static bool write_page(BstFile *bf, page_id_t pid, const void *in) {
    if (fseek(bf->fp, (long)pid * PAGE_SIZE, SEEK_SET) != 0) {
        return false; // Falha ao posicionar o ponteiro do arquivo.
    }
    if (fwrite(in, PAGE_SIZE, 1, bf->fp) != 1) {
        return false; // Falha ao escrever a página.
    }
    fflush(bf->fp); // Garante que os dados sejam gravados no disco.
#ifndef _WIN32 // Se não estiver no Windows, usa fsync para garantir a gravação no disco.
    fsync(fileno(bf->fp));
#endif
    return true;
}

// Salva a metapágina (página 0) no arquivo.
static bool save_meta(BstFile *bf) {
    uint8_t page[PAGE_SIZE]; // Buffer para a página.
    memset(page, 0, sizeof(page)); // Zera o buffer.
    memcpy(page, &bf->meta, sizeof(MetaPage)); // Copia a metapágina para o buffer.
    return write_page(bf, 0, page); // Escreve a página 0 no arquivo.
}

// Aloca uma nova página (da lista de livres ou do fim do arquivo).
static page_id_t alloc_page(BstFile *bf) {
    page_id_t pid;
    if (bf->meta.free_head != INVALID_PID) { // Se houver páginas livres...
        pid = bf->meta.free_head; // Pega a primeira página livre.
        NodePage node;
        if (!read_page(bf, pid, &node)) {
            return INVALID_PID; // Falha ao ler a página livre.
        }
        bf->meta.free_head = node.left; // O campo left da página livre aponta para a próxima página livre.
    } else {
        pid = bf->meta.next_page++; // Se não há páginas livres, usa a próxima página disponível.
    }
    if (!save_meta(bf)) {
        return INVALID_PID; // Falha ao salvar a metapágina.
    }
    return pid;
}

// Libera uma página, devolvendo-a à lista de páginas livres.
static void free_page(BstFile *bf, page_id_t pid) {
    NodePage node;
    memset(&node, 0, sizeof(node)); // Zera o nó.
    node.used = 0; // Marca a página como livre.
    node.left = bf->meta.free_head; // O campo left aponta para a antiga cabeça da lista de livres.
    write_page(bf, pid, &node); // Escreve o nó (página) no arquivo.
    bf->meta.free_head = pid; // Atualiza a cabeça da lista de livres.
    save_meta(bf); // Salva a metapágina.
}
// ----------------------------------------------------------------
// Abrir/criar o arquivo BST.
// ----------------------------------------------------------------

// Abre um arquivo BST existente ou cria um novo.
BstFile *bst_open(const char *path) {
    BstFile *bf = calloc(1, sizeof(*bf)); // Aloca memória para o handle.
    if (!bf) {
        return NULL; // Falha ao alocar memória.
    }
    // Tenta abrir para leitura/escrita (sem truncar).
    bf->fp = fopen(path, "r+b");
    if (!bf->fp) {
        // Arquivo não existe: cria um novo.
        bf->fp = fopen(path, "w+b");
        if (!bf->fp) {
            free(bf); // Falha ao criar o arquivo.
            return NULL;
        }
        // Inicializa a metapágina.
        memset(&bf->meta, 0, sizeof(bf->meta));
        memcpy(bf->meta.magic, MAGIC, strlen(MAGIC)); // Define a assinatura.
        bf->meta.page_size = PAGE_SIZE;
        bf->meta.root = INVALID_PID; // Árvore vazia.
        bf->meta.free_head = INVALID_PID; // Sem páginas livres.
        bf->meta.next_page = 1; // Página 0 é a metapágina; nós começam em 1.
        if (!save_meta(bf)) {
            fclose(bf->fp); // Falha ao salvar a metapágina.
            free(bf);
            return NULL;
        }
        return bf;
    }
    // Arquivo já existia: lê e valida a metapágina.
    uint8_t page[PAGE_SIZE];
    if (!read_page(bf, 0, page)) {
        fclose(bf->fp); // Falha ao ler a metapágina.
        free(bf);
        return NULL;
    }
    memcpy(&bf->meta, page, sizeof(MetaPage));
    if (memcmp(bf->meta.magic, MAGIC, strlen(MAGIC)) != 0 ||
        bf->meta.page_size != PAGE_SIZE) {
        fprintf(stderr, "arquivo '%s' não é um BST válido.\n", path);
        fclose(bf->fp); // Arquivo inválido.
        free(bf);
        return NULL;
    }
    return bf;
}

// Fecha o arquivo BST, salvando a metapágina e liberando recursos.
void bst_close(BstFile *bf) {
    if (!bf) {
        return;
    }
    save_meta(bf); // Salva a metapágina antes de fechar.
    fclose(bf->fp); // Fecha o arquivo.
    free(bf); // Libera o handle.
}
// ----------------------------------------------------------------
// Nós
// ----------------------------------------------------------------

// Carrega um nó do disco para a memória.
static bool load_node(BstFile *bf, page_id_t pid, NodePage *out) {
    return read_page(bf, pid, out); // Lê a página do disco.
}

// Salva um nó da memória no disco.
static bool save_node(BstFile *bf, page_id_t pid, const NodePage *node) {
    return write_page(bf, pid, node); // Escreve a página no disco.
}

// Cria um novo nó com a chave dada e o salva no disco.
static page_id_t new_node(BstFile *bf, int32_t key, page_id_t parent) {
    page_id_t pid = alloc_page(bf); // Aloca uma nova página.
    if (pid == INVALID_PID) {
        return INVALID_PID; // Falha ao alocar a página.
    }
    NodePage node;
    memset(&node, 0, sizeof(node)); // Zera o nó.
    node.used = 1; // Marca a página como em uso.
    node.key = key; // Define a chave.
    node.left = INVALID_PID; // Sem filho esquerdo.
    node.right = INVALID_PID; // Sem filho direito.
    node.parent = parent; // Define o pai.
    if (!save_node(bf, pid, &node)) {
        return INVALID_PID; // Falha ao salvar o nó.
    }
    return pid;
}

// ----------------------------------------------------------------
// Busca e inserção
// ----------------------------------------------------------------

// Busca uma chave na árvore. Retorna 1 se encontrada, 0 se não, -1 se erro de I/O.
int bst_search(BstFile *bf, int32_t key) {
    page_id_t cur = bf->meta.root; // Começa na raiz.
    while (cur != INVALID_PID) {
        NodePage node;
        if (!load_node(bf, cur, &node)) {
            return -1; // Erro de I/O.
        }
        if (key == node.key) {
            return 1; // Chave encontrada.
        } else if (key < node.key) {
            cur = node.left; // Vai para o filho esquerdo.
        } else {
            cur = node.right; // Vai para o filho direito.
        }
    }
    return 0; // Chave não encontrada.
}

// Insere uma chave na árvore. Retorna 1 se inserida, 0 se já existia, -1 se erro.
int bst_insert(BstFile *bf, int32_t key) {
    if (bf->meta.root == INVALID_PID) { // Árvore vazia.
        page_id_t pid = new_node(bf, key, INVALID_PID); // Cria a raiz.
        if (pid == INVALID_PID) {
            return -1; // Falha ao criar o nó.
        }
        bf->meta.root = pid; // Define a raiz.
        if (!save_meta(bf)) {
            return -1; // Falha ao salvar a metapágina.
        }
        return 1;
    }
    page_id_t cur = bf->meta.root; // Começa na raiz.
    while (1) {
        NodePage node;
        if (!load_node(bf, cur, &node)) {
            return -1; // Erro de I/O.
        }
        if (key == node.key) {
            return 0; // Chave já existe.
        } else if (key < node.key) {
            if (node.left == INVALID_PID) {
                page_id_t pid = new_node(bf, key, cur); // Cria o filho esquerdo.
                if (pid == INVALID_PID) {
                    return -1;
                }
                node.left = pid;
                if (!save_node(bf, cur, &node)) {
                    return -1; // Falha ao salvar o nó pai.
                }
                return 1;
            }
            cur = node.left; // Desce para o filho esquerdo.
        } else {
            if (node.right == INVALID_PID) {
                page_id_t pid = new_node(bf, key, cur); // Cria o filho direito.
                if (pid == INVALID_PID) {
                    return -1;
                }
                node.right = pid;
                if (!save_node(bf, cur, &node)) {
                    return -1; // Falha ao salvar o nó pai.
                }
                return 1;
            }
            cur = node.right; // Desce para o filho direito.
        }
    }
}
// ----------------------------------------------------------------
// Impressão e percursos
// ----------------------------------------------------------------

// Imprime espaços de indentação para a impressão tabulada.
static void print_tabs(int depth) {
    for (int i = 0; i < depth; i++) {
        printf("  "); // Dois espaços por nível de profundidade.
    }
}

// Imprime a árvore de forma recursiva e tabulada.
static void bst_print_rec(BstFile *bf, page_id_t pid, int depth) {
    if (pid == INVALID_PID) {
        return; // Nó vazio, não imprime nada.
    }
    NodePage node;
    if (!load_node(bf, pid, &node)) {
        return; // Erro de I/O.
    }
    print_tabs(depth);
    printf("[%d]\n", node.key); // Imprime a chave do nó.
    bst_print_rec(bf, node.left, depth + 1); // Imprime o filho esquerdo.
    bst_print_rec(bf, node.right, depth + 1); // Imprime o filho direito.
}

// Percurso em-ordem (esquerda, raiz, direita).
static void bst_inorder(BstFile *bf, page_id_t pid) { /* esq, raiz, dir */ }

// Percurso pré-ordem (raiz, esquerda, direita).
static void bst_preorder(BstFile *bf, page_id_t pid) { /* raiz, esq, dir */ }

// Percurso pós-ordem (esquerda, direita, raiz).
static void bst_postorder(BstFile *bf, page_id_t pid) { /* esq, dir, raiz */ }

// Percurso em profundidade (DFS) — usa a pré-ordem.
static void bst_dfs(BstFile *bf, page_id_t pid) { bst_preorder(bf, pid); }

// ----------------------------------------------------------------
// Fila simples (para o BFS).
// ----------------------------------------------------------------
typedef struct QNode { page_id_t pid; struct QNode *next; } QNode;
typedef struct { QNode *head, *tail; } Queue;
static Queue* q_new(void) { /* ... */ }
static int q_empty(Queue *q) { /* ... */ return 1; }
static void q_push(Queue *q, page_id_t pid) { /* ... */ }
static int q_pop(Queue *q, page_id_t *out) { /* ... */ return 0; }
static void q_free(Queue *q) { /* ... */ }

// Percurso em largura (BFS): visita os nós nível por nível.
static void bst_bfs(BstFile *bf, page_id_t pid) {
    if (pid == INVALID_PID) {
        return; // Árvore vazia.
    }
    Queue *q = q_new();
    q_push(q, pid);
    while (!q_empty(q)) {
        page_id_t cur;
        if (!q_pop(q, &cur)) {
            break;
        }
        NodePage node;
        if (!load_node(bf, cur, &node)) {
            continue;
        }
        printf("[%d] ", node.key);
        if (node.left != INVALID_PID) {
            q_push(q, node.left);
        }
        if (node.right != INVALID_PID) {
            q_push(q, node.right);
        }
    }
    printf("\n");
    q_free(q);
}

// Imprime a ajuda com os comandos disponíveis.
static void usage(void) { /*...*/ }

// ----------------------------------------------------------------
// Linha de comando
// ----------------------------------------------------------------

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Uso: %s <arquivo.bst> [comandos...]\n", argv[0]);
        return 1;
    }
    BstFile *bf = bst_open(argv[1]);
    if (!bf) {
        fprintf(stderr, "Falha ao abrir '%s'\n", argv[1]);
        return 1;
    }
    char line[256];
    usage(); // Mostra os comandos disponíveis.
    printf("> ");
    while (fgets(line, sizeof(line), stdin)) {
        char cmd[32];
        int32_t key;
        if (sscanf(line, "%31s", cmd) != 1) {
            printf("> ");
            continue;
        }
        if (strcmp(cmd, "q") == 0 || strcmp(cmd, "quit") == 0) {
            break;
        } else if (strcmp(cmd, "a") == 0 || strcmp(cmd, "add") == 0) {
            if (sscanf(line, "%*s %d", &key) != 1) {
                printf("Uso: a <chave>\n");
            } else {
                int r = bst_insert(bf, key);
                printf(r == 1 ? "inserido\n" : r == 0 ? "já existe\n" : "erro\n");
            }
        } else if (strcmp(cmd, "s") == 0 || strcmp(cmd, "search") == 0) {
            if (sscanf(line, "%*s %d", &key) != 1) {
                printf("Uso: s <chave>\n");
            } else {
                int r = bst_search(bf, key);
                printf(r == 1 ? "encontrado\n" : r == 0 ? "não encontrado\n" : "erro de I/O\n");
            }
        } else if (strcmp(cmd, "print") == 0) {
            bst_print_rec(bf, bf->meta.root, 0);
        } else if (strcmp(cmd, "inorder") == 0) {
            bst_inorder(bf, bf->meta.root);
            printf("\n");
        } else if (strcmp(cmd, "preorder") == 0) {
            bst_preorder(bf, bf->meta.root);
            printf("\n");
        } else if (strcmp(cmd, "postorder") == 0) {
            bst_postorder(bf, bf->meta.root);
            printf("\n");
        } else if (strcmp(cmd, "dfs") == 0) {
            bst_dfs(bf, bf->meta.root);
            printf("\n");
        } else if (strcmp(cmd, "bfs") == 0) {
            bst_bfs(bf, bf->meta.root);
        } else {
            usage();
        }
        printf("> ");
    }
    bst_close(bf);
    return 0;
}
