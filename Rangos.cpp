#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#define ORDEN 5 // Máximo 4 claves por nodo y 5 hijos por nodo interno

typedef struct NodoBPlus {
    bool es_hoja;
    int num_claves;
    int claves[ORDEN];
    struct NodoBPlus *hijos[ORDEN + 1];
    struct NodoBPlus *siguiente;
} NodoBPlus;

NodoBPlus* crear_nodo(bool es_hoja) {
    NodoBPlus *nuevo = (NodoBPlus*)malloc(sizeof(NodoBPlus));
    if (!nuevo) {
        fprintf(stderr, "Error: memoria insuficiente.\n");
        exit(EXIT_FAILURE);
    }
    nuevo->es_hoja = es_hoja;
    nuevo->num_claves = 0;
    nuevo->siguiente = NULL;
    for (int i = 0; i <= ORDEN; i++) {
        nuevo->hijos[i] = NULL;
    }
    return nuevo;
}

bool buscar(NodoBPlus *raiz, int clave) {
    if (raiz == NULL) return false;

    NodoBPlus *actual = raiz;
    while (!actual->es_hoja) {
        int i = 0;
        while (i < actual->num_claves && clave >= actual->claves[i]) {
            i++;
        }
        actual = actual->hijos[i];
    }

    for (int i = 0; i < actual->num_claves; i++) {
        if (actual->claves[i] == clave) return true;
    }
    return false;
}

void buscar_rango(NodoBPlus *raiz, int inicio, int fin) {
    if (raiz == NULL) {
        printf("El arbol esta vacio.\n");
        return;
    }

    if (inicio > fin) {
        int temp = inicio;
        inicio = fin;
        fin = temp;
    }

    NodoBPlus *actual = raiz;
    while (!actual->es_hoja) {
        int i = 0;
        while (i < actual->num_claves && inicio >= actual->claves[i]) {
            i++;
        }
        actual = actual->hijos[i];
    }

    int encontrados = 0;
    printf("Elementos en rango [%d, %d]: ", inicio, fin);
    while (actual != NULL) {
        for (int i = 0; i < actual->num_claves; i++) {
            if (actual->claves[i] >= inicio && actual->claves[i] <= fin) {
                printf("%d ", actual->claves[i]);
                encontrados++;
            } else if (actual->claves[i] > fin) {
                if (encontrados == 0) printf("(ninguno)");
                printf("\n");
                return;
            }
        }
        actual = actual->siguiente;
    }
    if (encontrados == 0) printf("(ninguno)");
    printf("\n");
}

NodoBPlus* insertar_recursivo(NodoBPlus *nodo, int clave, int *clave_promovida, bool *insertado) {
    int pos = 0;
    while (pos < nodo->num_claves && clave > nodo->claves[pos]) {
        pos++;
    }

    if (nodo->es_hoja) {
        if (pos < nodo->num_claves && nodo->claves[pos] == clave) {
            *insertado = false;
            return NULL;
        }

        *insertado = true;
        for (int i = nodo->num_claves; i > pos; i--) {
            nodo->claves[i] = nodo->claves[i - 1];
        }
        nodo->claves[pos] = clave;
        nodo->num_claves++;

        if (nodo->num_claves == ORDEN) {
            int mitad = ORDEN / 2;
            NodoBPlus *nueva_hoja = crear_nodo(true);

            for (int i = mitad; i < ORDEN; i++) {
                nueva_hoja->claves[i - mitad] = nodo->claves[i];
                nueva_hoja->num_claves++;
            }
            nodo->num_claves = mitad;

            nueva_hoja->siguiente = nodo->siguiente;
            nodo->siguiente = nueva_hoja;

            *clave_promovida = *(nueva_hoja->claves);
            return nueva_hoja;
        }
        return NULL;
    } else {
        int i = 0;
        while (i < nodo->num_claves && clave >= nodo->claves[i]) {
            i++;
        }

        int nueva_clave;
        NodoBPlus *nuevo_hijo = insertar_recursivo(nodo->hijos[i], clave, &nueva_clave, insertado);

        if (nuevo_hijo != NULL) {
            for (int j = nodo->num_claves; j > i; j--) {
                nodo->claves[j] = nodo->claves[j - 1];
                nodo->hijos[j + 1] = nodo->hijos[j];
            }
            nodo->claves[i] = nueva_clave;
            nodo->hijos[i + 1] = nuevo_hijo;
            nodo->num_claves++;

            if (nodo->num_claves == ORDEN) {
                int mitad = ORDEN / 2;
                NodoBPlus *nuevo_interno = crear_nodo(false);

                *clave_promovida = nodo->claves[mitad];

                for (int j = mitad + 1; j < ORDEN; j++) {
                    nuevo_interno->claves[j - (mitad + 1)] = nodo->claves[j];
                    nuevo_interno->hijos[j - (mitad + 1)] = nodo->hijos[j];
                    nuevo_interno->num_claves++;
                }
                nuevo_interno->hijos[nuevo_interno->num_claves] = nodo->hijos[ORDEN];
                nodo->num_claves = mitad;

                return nuevo_interno;
            }
        }
        return NULL;
    }
}

NodoBPlus* insertar(NodoBPlus *raiz, int clave, bool *insertado) {
    if (raiz == NULL) {
        raiz = crear_nodo(true);
        *(raiz->claves) = clave;
        raiz->num_claves = 1;
        if (insertado) *insertado = true;
        return raiz;
    }

    int clave_promovida;
    bool exito = false;
    NodoBPlus *nuevo_hijo = insertar_recursivo(raiz, clave, &clave_promovida, &exito);
    if (insertado) *insertado = exito;

    if (nuevo_hijo != NULL) {
        NodoBPlus *nueva_raiz = crear_nodo(false);
        *(nueva_raiz->claves) = clave_promovida;
        *(nueva_raiz->hijos) = raiz;
        *(nueva_raiz->hijos + 1) = nuevo_hijo;
        nueva_raiz->num_claves = 1;
        return nueva_raiz;
    }

    return raiz;
}

void imprimir_arbol(NodoBPlus *nodo, int nivel) {
    if (nodo == NULL) {
        printf("(Arbol vacio)\n");
        return;
    }

    for (int i = 0; i < nivel; i++) printf("    ");
    printf("%s [ ", nodo->es_hoja ? "Hoja:" : "Interno:");
    for (int i = 0; i < nodo->num_claves; i++) {
        printf("%d ", nodo->claves[i]);
    }
    printf("]\n");

    if (!nodo->es_hoja) {
        for (int i = 0; i <= nodo->num_claves; i++) {
            imprimir_arbol(nodo->hijos[i], nivel + 1);
        }
    }
}

void imprimir_hojas(NodoBPlus *raiz) {
    if (raiz == NULL) {
        printf("(Arbol vacio)\n");
        return;
    }
    NodoBPlus *actual = raiz;
    while (!actual->es_hoja) {
        actual = *(actual->hijos);
    }
    int total_hojas = 0, total_elementos = 0;
    printf("\nLista enlazada de hojas:\n");
    while (actual != NULL) {
        printf("[ ");
        for (int i = 0; i < actual->num_claves; i++) {
            printf("%d ", actual->claves[i]);
            total_elementos++;
        }
        printf("] -> ");
        actual = actual->siguiente;
        total_hojas++;
    }
    printf("NULL\n(Hojas: %d | Elementos unicos: %d)\n", total_hojas, total_elementos);
}

void liberar_arbol(NodoBPlus *nodo) {
    if (nodo == NULL) return;
    if (!nodo->es_hoja) {
        for (int i = 0; i <= nodo->num_claves; i++) {
            liberar_arbol(nodo->hijos[i]);
        }
    }
    free(nodo);
}

int main() {
    NodoBPlus *raiz = NULL;
    int cantidad, valor;

    printf("=== ARBOL B+ DINAMICO (Orden %d) ===\n", ORDEN);
    printf("Cuantos elementos iniciales deseas ingresar? ");
    if (scanf("%d", &cantidad) != 1 || cantidad < 0) {
        printf("Entrada no valida.\n");
        return 1;
    }

    if (cantidad > 0) {
        printf("Ingresa los %d numeros enteros (separados por espacio o Enter):\n", cantidad);
        for (int i = 0; i < cantidad; i++) {
            if (scanf("%d", &valor) == 1) {
                raiz = insertar(raiz, valor, NULL);
            } else {
                printf("Error de lectura en el elemento %d.\n", i + 1);
                break;
            }
        }
    }

    int opcion;
    do {
        printf("\n--- MENU ---\n");
        printf("1. Insertar nuevo elemento\n");
        printf("2. Insertar varios elementos mas\n");
        printf("3. Buscar un elemento\n");
        printf("4. Buscar por rango [inicio, fin]\n");
        printf("5. Mostrar estructura jerarquica del arbol\n");
        printf("6. Mostrar hojas enlazadas\n");
        printf("0. Salir\n");
        printf("Elige una opcion: ");

        if (scanf("%d", &opcion) != 1) break;

        switch (opcion) {
            case 1: {
                printf("Valor a insertar: ");
                if (scanf("%d", &valor) == 1) {
                    bool insertado = false;
                    raiz = insertar(raiz, valor, &insertado);
                    printf(insertado ? "Elemento %d insertado.\n" : "El elemento %d ya existe en el arbol.\n", valor);
                }
                break;
            }
            case 2: {
                printf("Cuantos elementos adicionales? ");
                if (scanf("%d", &cantidad) == 1 && cantidad > 0) {
                    printf("Ingresa los %d valores:\n", cantidad);
                    for (int i = 0; i < cantidad; i++) {
                        if (scanf("%d", &valor) == 1) {
                            raiz = insertar(raiz, valor, NULL);
                        }
                    }
                    printf("Elementos procesados.\n");
                }
                break;
            }
            case 3: {
                printf("Valor a buscar: ");
                if (scanf("%d", &valor) == 1) {
                    printf("Resultado: %s\n", buscar(raiz, valor) ? "ENCONTRADO" : "NO ENCONTRADO");
                }
                break;
            }
            case 4: {
                int inicio, fin;
                printf("Ingresa inicio y fin del rango (ej. 10 50): ");
                if (scanf("%d %d", &inicio, &fin) == 2) {
                    buscar_rango(raiz, inicio, fin);
                }
                break;
            }
            case 5:
                printf("\nEstructura del arbol:\n");
                imprimir_arbol(raiz, 0);
                break;
            case 6:
                imprimir_hojas(raiz);
                break;
            case 0:
                printf("Liberando memoria y saliendo...\n");
                break;
            default:
                printf("Opcion no valida.\n");
        }
    } while (opcion != 0);

    liberar_arbol(raiz);
    return 0;
}

