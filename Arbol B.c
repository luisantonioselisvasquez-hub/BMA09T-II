#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

typedef int BTreeKey;

typedef enum {
    BTREE_OK = 0,
    BTREE_DUPLICATE_KEY,
    BTREE_KEY_NOT_FOUND,
    BTREE_INVALID_ARG,
    BTREE_ALLOC_ERROR
} BTreeStatus;

typedef struct {
    size_t node_visits;
    size_t key_comparisons;
    size_t splits;
    size_t merges;
    size_t borrows;
    size_t total_keys;
    size_t total_nodes;
} BTreeStats;

typedef struct BTreeNode {
    BTreeKey *keys;
    struct BTreeNode **child;
    int n;
    bool is_leaf;
} BTreeNode;

typedef struct {
    BTreeNode *root;
    int t;
    BTreeStats stats;
} BTree;

static BTreeNode *node_create(int t, bool is_leaf) {
    BTreeNode *node = (BTreeNode *)calloc(1, sizeof(BTreeNode));
    if (!node) return NULL;

    size_t max_keys = (size_t)(2 * t - 1);
    size_t max_children = (size_t)(2 * t);

    node->keys = (BTreeKey *)malloc(max_keys * sizeof(BTreeKey));
    node->child = (BTreeNode **)calloc(max_children, sizeof(BTreeNode *));

    if (!node->keys || !node->child) {
        free(node->keys);
        free(node->child);
        free(node);
        return NULL;
    }

    node->n = 0;
    node->is_leaf = is_leaf;
    return node;
}

static void node_destroy(BTreeNode *node) {
    if (!node) return;
    if (!node->is_leaf) {
        for (int i = 0; i <= node->n; i++) {
            node_destroy(node->child[i]);
        }
    }
    free(node->keys);
    free(node->child);
    free(node);
}

BTree *btree_create(int t) {
    if (t < 2) return NULL;

    BTree *tree = (BTree *)calloc(1, sizeof(BTree));
    if (!tree) return NULL;

    tree->t = t;
    tree->root = node_create(t, true);
    if (!tree->root) {
        free(tree);
        return NULL;
    }

    tree->stats.total_nodes = 1;
    return tree;
}

void btree_destroy(BTree *tree) {
    if (!tree) return;
    node_destroy(tree->root);
    free(tree);
}

void btree_reset_counters(BTree *tree) {
    if (!tree) return;
    tree->stats.node_visits = 0;
    tree->stats.key_comparisons = 0;
    tree->stats.splits = 0;
    tree->stats.merges = 0;
    tree->stats.borrows = 0;
}

BTreeStats btree_get_stats(const BTree *tree) {
    BTreeStats empty = {0};
    return tree ? tree->stats : empty;
}

static int lower_bound_key(BTree *tree, const BTreeNode *node, BTreeKey key) {
    int left = 0;
    int right = node->n;

    while (left < right) {
        int mid = left + (right - left) / 2;
        tree->stats.key_comparisons++;
        if (node->keys[mid] < key) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

static BTreeStatus search_recursive(BTree *tree, BTreeNode *node, BTreeKey key,
                                    BTreeNode **out_node, int *out_idx) {
    if (!node) return BTREE_KEY_NOT_FOUND;

    tree->stats.node_visits++;
    int idx = lower_bound_key(tree, node, key);

    if (idx < node->n) {
        tree->stats.key_comparisons++;
        if (node->keys[idx] == key) {
            if (out_node) *out_node = node;
            if (out_idx) *out_idx = idx;
            return BTREE_OK;
        }
    }

    if (node->is_leaf) {
        return BTREE_KEY_NOT_FOUND;
    }

    return search_recursive(tree, node->child[idx], key, out_node, out_idx);
}

BTreeStatus btree_search(BTree *tree, BTreeKey key, BTreeNode **out_node, int *out_idx) {
    if (!tree || !tree->root) return BTREE_INVALID_ARG;
    return search_recursive(tree, tree->root, key, out_node, out_idx);
}

static BTreeStatus split_child(BTree *tree, BTreeNode *parent, int idx, BTreeNode *full_child) {
    int t = tree->t;
    BTreeNode *sibling = node_create(t, full_child->is_leaf);
    if (!sibling) return BTREE_ALLOC_ERROR;

    tree->stats.total_nodes++;
    tree->stats.splits++;
    sibling->n = t - 1;

    for (int j = 0; j < t - 1; j++) {
        sibling->keys[j] = full_child->keys[j + t];
    }

    if (!full_child->is_leaf) {
        for (int j = 0; j < t; j++) {
            sibling->child[j] = full_child->child[j + t];
        }
    }

    BTreeKey median = full_child->keys[t - 1];
    full_child->n = t - 1;

    for (int j = parent->n; j >= idx + 1; j--) {
        parent->child[j + 1] = parent->child[j];
    }
    parent->child[idx + 1] = sibling;

    for (int j = parent->n - 1; j >= idx; j--) {
        parent->keys[j + 1] = parent->keys[j];
    }
    parent->keys[idx] = median;
    parent->n += 1;

    return BTREE_OK;
}

static BTreeStatus insert_non_full(BTree *tree, BTreeNode *node, BTreeKey key) {
    int t = tree->t;
    tree->stats.node_visits++;

    if (node->is_leaf) {
        int pos = lower_bound_key(tree, node, key);
        if (pos < node->n) {
            tree->stats.key_comparisons++;
            if (node->keys[pos] == key) {
                return BTREE_DUPLICATE_KEY;
            }
        }

        for (int i = node->n - 1; i >= pos; i--) {
            node->keys[i + 1] = node->keys[i];
        }
        node->keys[pos] = key;
        node->n += 1;
        tree->stats.total_keys++;
        return BTREE_OK;
    }

    int idx = lower_bound_key(tree, node, key);
    if (idx < node->n) {
        tree->stats.key_comparisons++;
        if (node->keys[idx] == key) {
            return BTREE_DUPLICATE_KEY;
        }
    }

    if (node->child[idx]->n == 2 * t - 1) {
        BTreeStatus st = split_child(tree, node, idx, node->child[idx]);
        if (st != BTREE_OK) return st;

        tree->stats.key_comparisons++;
        if (key > node->keys[idx]) {
            idx++;
        } else if (key == node->keys[idx]) {
            return BTREE_DUPLICATE_KEY;
        }
    }

    return insert_non_full(tree, node->child[idx], key);
}

BTreeStatus btree_insert(BTree *tree, BTreeKey key) {
    if (!tree || !tree->root) return BTREE_INVALID_ARG;

    int t = tree->t;
    BTreeNode *root = tree->root;

    if (root->n == 2 * t - 1) {
        BTreeNode *new_root = node_create(t, false);
        if (!new_root) return BTREE_ALLOC_ERROR;

        tree->stats.total_nodes++;
        new_root->child[0] = root;
        tree->root = new_root;

        BTreeStatus st = split_child(tree, new_root, 0, root);
        if (st != BTREE_OK) return st;

        return insert_non_full(tree, new_root, key);
    }

    return insert_non_full(tree, root, key);
}

static BTreeKey get_predecessor(BTree *tree, BTreeNode *node, int idx) {
    BTreeNode *curr = node->child[idx];
    while (!curr->is_leaf) {
        tree->stats.node_visits++;
        curr = curr->child[curr->n];
    }
    tree->stats.node_visits++;
    return curr->keys[curr->n - 1];
}

static BTreeKey get_successor(BTree *tree, BTreeNode *node, int idx) {
    BTreeNode *curr = node->child[idx + 1];
    while (!curr->is_leaf) {
        tree->stats.node_visits++;
        curr = curr->child[0];
    }
    tree->stats.node_visits++;
    return curr->keys[0];
}

static void merge_children(BTree *tree, BTreeNode *parent, int idx) {
    int t = tree->t;
    BTreeNode *left = parent->child[idx];
    BTreeNode *right = parent->child[idx + 1];

    tree->stats.merges++;
    tree->stats.total_nodes--;

    left->keys[t - 1] = parent->keys[idx];

    for (int i = 0; i < right->n; i++) {
        left->keys[i + t] = right->keys[i];
    }

    if (!left->is_leaf) {
        for (int i = 0; i <= right->n; i++) {
            left->child[i + t] = right->child[i];
        }
    }

    for (int i = idx + 1; i < parent->n; i++) {
        parent->keys[i - 1] = parent->keys[i];
    }
    for (int i = idx + 2; i <= parent->n; i++) {
        parent->child[i - 1] = parent->child[i];
    }

    left->n += right->n + 1;
    parent->n -= 1;

    free(right->keys);
    free(right->child);
    free(right);
}

static void borrow_from_left(BTree *tree, BTreeNode *parent, int idx) {
    BTreeNode *child = parent->child[idx];
    BTreeNode *left_sib = parent->child[idx - 1];

    tree->stats.borrows++;

    for (int i = child->n - 1; i >= 0; i--) {
        child->keys[i + 1] = child->keys[i];
    }
    if (!child->is_leaf) {
        for (int i = child->n; i >= 0; i--) {
            child->child[i + 1] = child->child[i];
        }
    }

    child->keys[0] = parent->keys[idx - 1];
    if (!child->is_leaf) {
        child->child[0] = left_sib->child[left_sib->n];
    }
    parent->keys[idx - 1] = left_sib->keys[left_sib->n - 1];

    child->n += 1;
    left_sib->n -= 1;
}

static void borrow_from_right(BTree *tree, BTreeNode *parent, int idx) {
    BTreeNode *child = parent->child[idx];
    BTreeNode *right_sib = parent->child[idx + 1];

    tree->stats.borrows++;

    child->keys[child->n] = parent->keys[idx];
    if (!child->is_leaf) {
        child->child[child->n + 1] = right_sib->child[0];
    }
    parent->keys[idx] = right_sib->keys[0];

    for (int i = 1; i < right_sib->n; i++) {
        right_sib->keys[i - 1] = right_sib->keys[i];
    }
    if (!right_sib->is_leaf) {
        for (int i = 1; i <= right_sib->n; i++) {
            right_sib->child[i - 1] = right_sib->child[i];
        }
    }

    child->n += 1;
    right_sib->n -= 1;
}

static void ensure_min_keys(BTree *tree, BTreeNode *parent, int idx) {
    int t = tree->t;
    if (idx > 0 && parent->child[idx - 1]->n >= t) {
        borrow_from_left(tree, parent, idx);
    } else if (idx < parent->n && parent->child[idx + 1]->n >= t) {
        borrow_from_right(tree, parent, idx);
    } else {
        if (idx < parent->n) {
            merge_children(tree, parent, idx);
        } else {
            merge_children(tree, parent, idx - 1);
        }
    }
}

static BTreeStatus delete_recursive(BTree *tree, BTreeNode *node, BTreeKey key);

static BTreeStatus delete_from_leaf(BTree *tree, BTreeNode *node, int idx) {
    for (int i = idx + 1; i < node->n; i++) {
        node->keys[i - 1] = node->keys[i];
    }
    node->n -= 1;
    tree->stats.total_keys--;
    return BTREE_OK;
}

static BTreeStatus delete_from_internal(BTree *tree, BTreeNode *node, int idx) {
    int t = tree->t;
    BTreeKey key = node->keys[idx];

    if (node->child[idx]->n >= t) {
        BTreeKey pred = get_predecessor(tree, node, idx);
        node->keys[idx] = pred;
        return delete_recursive(tree, node->child[idx], pred);
    }
    if (node->child[idx + 1]->n >= t) {
        BTreeKey succ = get_successor(tree, node, idx);
        node->keys[idx] = succ;
        return delete_recursive(tree, node->child[idx + 1], succ);
    }

    merge_children(tree, node, idx);
    return delete_recursive(tree, node->child[idx], key);
}

static BTreeStatus delete_recursive(BTree *tree, BTreeNode *node, BTreeKey key) {
    int t = tree->t;
    tree->stats.node_visits++;

    int idx = lower_bound_key(tree, node, key);

    if (idx < node->n) {
        tree->stats.key_comparisons++;
        if (node->keys[idx] == key) {
            if (node->is_leaf) {
                return delete_from_leaf(tree, node, idx);
            }
            return delete_from_internal(tree, node, idx);
        }
    }

    if (node->is_leaf) {
        return BTREE_KEY_NOT_FOUND;
    }

    bool was_last_child = (idx == node->n);
    if (node->child[idx]->n < t) {
        ensure_min_keys(tree, node, idx);
    }

    int target_idx = (was_last_child && idx > node->n) ? (idx - 1) : idx;
    return delete_recursive(tree, node->child[target_idx], key);
}

BTreeStatus btree_delete(BTree *tree, BTreeKey key) {
    if (!tree || !tree->root || tree->root->n == 0) {
        return BTREE_KEY_NOT_FOUND;
    }

    BTreeStatus st = delete_recursive(tree, tree->root, key);

    if (tree->root->n == 0) {
        BTreeNode *old_root = tree->root;
        if (old_root->is_leaf) {
            tree->root = node_create(tree->t, true);
            if (!tree->root) return BTREE_ALLOC_ERROR;
            tree->stats.total_nodes = 1;
        } else {
            tree->root = old_root->child[0];
            tree->stats.total_nodes--;
        }
        free(old_root->keys);
        free(old_root->child);
        free(old_root);
    }

    return st;
}

static int height_recursive(const BTreeNode *node) {
    if (!node || node->is_leaf) return 0;
    return 1 + height_recursive(node->child[0]);
}

int btree_height(const BTree *tree) {
    if (!tree || !tree->root || tree->root->n == 0) return 0;
    return height_recursive(tree->root);
}

static void inorder_recursive(const BTreeNode *node) {
    if (!node) return;
    int i;
    for (i = 0; i < node->n; i++) {
        if (!node->is_leaf) inorder_recursive(node->child[i]);
        printf("%d ", node->keys[i]);
    }
    if (!node->is_leaf) inorder_recursive(node->child[i]);
}

void btree_print_inorder(const BTree *tree) {
    if (!tree || !tree->root) return;
    inorder_recursive(tree->root);
    printf("\n");
}

void btree_print_levels(const BTree *tree) {
    if (!tree || !tree->root || tree->root->n == 0) {
        printf("(Arbol vacio)\n");
        return;
    }

    size_t cap = tree->stats.total_nodes + 4;
    const BTreeNode **q = (const BTreeNode **)malloc(cap * sizeof(BTreeNode *));
    int *lvl = (int *)malloc(cap * sizeof(int));
    if (!q || !lvl) {
        free(q);
        free(lvl);
        return;
    }

    size_t front = 0, rear = 0;
    q[rear] = tree->root;
    lvl[rear] = 0;
    rear++;

    int curr_lvl = 0;
    printf("Nivel %d: ", curr_lvl);

    while (front < rear) {
        const BTreeNode *node = q[front];
        int l = lvl[front];
        front++;

        if (l > curr_lvl) {
            curr_lvl = l;
            printf("\nNivel %d: ", curr_lvl);
        }

        printf("[");
        for (int i = 0; i < node->n; i++) {
            printf("%d%s", node->keys[i], (i < node->n - 1) ? " | " : "");
        }
        printf("] ");

        if (!node->is_leaf) {
            for (int i = 0; i <= node->n; i++) {
                if (node->child[i]) {
                    q[rear] = node->child[i];
                    lvl[rear] = l + 1;
                    rear++;
                }
            }
        }
    }
    printf("\n");

    free(q);
    free(lvl);
}

static void print_metrics(const char *label, const BTree *tree) {
    BTreeStats s = btree_get_stats(tree);
    printf("[%s] altura=%d | nodos=%zu | claves=%zu | visitas_nodo=%zu | "
           "comp=%zu | splits=%zu | borrows=%zu | merges=%zu\n",
           label, btree_height(tree), s.total_nodes, s.total_keys,
           s.node_visits, s.key_comparisons, s.splits, s.borrows, s.merges);
}

static size_t load_keys_from_file(BTree *tree, const char *filepath) {
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        perror("Error al abrir el archivo de claves");
        return 0;
    }

    int key;
    size_t loaded = 0;
    while (fscanf(fp, "%d", &key) == 1) {
        if (btree_insert(tree, key) == BTREE_OK) {
            loaded++;
        }
    }

    fclose(fp);
    return loaded;
}

int main(void) {
    int t = 5;
    BTree *tree = btree_create(t);
    if (!tree) {
        fprintf(stderr, "No se pudo inicializar el Arbol B.\n");
        return 1;
    }

    const char *filepath = "claves_120.txt";
    size_t count = load_keys_from_file(tree, filepath);
    if (count == 0) {
        fprintf(stderr, "No se cargaron claves. Asegurate de poner '%s' en la misma carpeta del programa.\n", filepath);
        btree_destroy(tree);
        return 1;
    }

    printf("=== CARGA COMPLETADA DESDE '%s' (t = %d) ===\n", filepath, t);
    printf("Total de claves insertadas: %zu\n\n", count);

    printf("--- ESTRUCTURA DEL ARBOL B POR NIVELES ---\n");
    btree_print_levels(tree);
    printf("\n");
    print_metrics("Estado Inicial", tree);

    int option = 0;
    int key = 0;

    while (1) {
        printf("\n================ MENU DE EXPOSICION ================\n");
        printf("1. Insertar una clave y ver estructura actualizada\n");
        printf("2. Buscar una clave y ver metricas\n");
        printf("3. Eliminar una clave y ver estructura actualizada\n");
        printf("4. Mostrar estructura por niveles\n");
        printf("5. Mostrar recorrido inorden (ordenado)\n");
        printf("0. Salir\n");
        printf("Seleccione una opcion: ");

        if (scanf("%d", &option) != 1) break;
        if (option == 0) break;

        switch (option) {
            case 1:
                printf("Clave a insertar: ");
                if (scanf("%d", &key) == 1) {
                    btree_reset_counters(tree);
                    BTreeStatus st = btree_insert(tree, key);
                    if (st == BTREE_OK) {
                        printf("-> Clave %d insertada correctamente.\n", key);
                        btree_print_levels(tree);
                    } else if (st == BTREE_DUPLICATE_KEY) {
                        printf("-> La clave %d ya existe en el arbol.\n", key);
                    }
                    print_metrics("Insercion", tree);
                }
                break;

            case 2:
                printf("Clave a buscar: ");
                if (scanf("%d", &key) == 1) {
                    btree_reset_counters(tree);
                    BTreeNode *found = NULL;
                    int idx = -1;
                    BTreeStatus st = btree_search(tree, key, &found, &idx);
                    if (st == BTREE_OK) {
                        printf("-> Clave %d ENCONTRADA en el indice %d del nodo.\n", key, idx);
                    } else {
                        printf("-> Clave %d NO encontrada en el arbol.\n", key);
                    }
                    print_metrics("Busqueda", tree);
                }
                break;

            case 3:
                printf("Clave a eliminar: ");
                if (scanf("%d", &key) == 1) {
                    btree_reset_counters(tree);
                    BTreeStatus st = btree_delete(tree, key);
                    if (st == BTREE_OK) {
                        printf("-> Clave %d eliminada correctamente.\n", key);
                        btree_print_levels(tree);
                    } else {
                        printf("-> Clave %d no estaba en el arbol.\n", key);
                    }
                    print_metrics("Eliminacion", tree);
                }
                break;

            case 4:
                btree_print_levels(tree);
                print_metrics("Consulta", tree);
                break;

            case 5:
                printf("Recorrido inorden:\n");
                btree_print_inorder(tree);
                break;

            default:
                printf("Opcion no valida.\n");
                break;
        }
    }

    btree_destroy(tree);
    return 0;
}