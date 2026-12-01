#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

// Orden del árbol (máximo de hijos por nodo interno)
// En un disco real, esto se ajusta al tamaño de un bloque (ej. 4096 bytes)
#define ORDEN 4
#define MAX_CLAVES (ORDEN - 1)

// Estructura que simula los metadatos de un archivo o bloque en disco
typedef struct {
    char nombre[64];
    int bloque_disco; // Número de sector/bloque donde inicia el archivo
    long tamano;      // Tamaño en bytes
} EntradaArchivo;

// Nodo del Árbol B+
typedef struct NodoBPlus {
    bool es_hoja;
    int num_claves;
    char claves[MAX_CLAVES][64];          // Nombres de archivos usados como índice
    struct NodoBPlus *hijos[ORDEN];       // Punteros a nodos hijos (solo nodos internos)
    EntradaArchivo datos[MAX_CLAVES];     // Metadatos reales (solo en nodos hoja)
    struct NodoBPlus *siguiente;          // Enlace al siguiente nodo hoja (Lista enlazada)
} NodoBPlus;

// Crear un nuevo nodo
NodoBPlus* crear_nodo(bool es_hoja) {
    NodoBPlus* nuevo = (NodoBPlus*)malloc(sizeof(NodoBPlus));
    nuevo->es_hoja = es_hoja;
    nuevo->num_claves = 0;
    nuevo->siguiente = NULL;
    for (int i = 0; i < ORDEN; i++) {
        nuevo->hijos[i] = NULL;
    }
    return nuevo;
}

// 1. LOCALIZAR UN ARCHIVO EN DISCO (Búsqueda logarítmica)
EntradaArchivo* buscar_archivo(NodoBPlus* raiz, const char* nombre) {
    if (raiz == NULL) return NULL;

    NodoBPlus* actual = raiz;
    // Descender por los nodos internos hasta llegar a una hoja
    while (!actual->es_hoja) {
        int i = 0;
        while (i < actual->num_claves && strcmp(nombre, actual->claves[i]) >= 0) {
            i++;
        }
        actual = actual->hijos[i];
    }

    // Buscar dentro del nodo hoja
    for (int i = 0; i < actual->num_claves; i++) {
        if (strcmp(actual->claves[i], nombre) == 0) {
            return &actual->datos[i];
        }
    }
    return NULL; // Archivo no encontrado
}

// 2. LISTAR DIRECTORIO COMPLETO (Aprovechando el enlace entre hojas)
void listar_directorio(NodoBPlus* raiz) {
    if (raiz == NULL) {
        printf("Directorio vacio.\n");
        return;
    }

    // Ir a la hoja más a la izquierda (el primer archivo alfabéticamente)
    NodoBPlus* actual = raiz;
    while (!actual->es_hoja) {
        actual = actual->hijos[0];
    }

    printf("\n--- Contenido del Directorio (Recorrido Secuencial de Hojas) ---\n");
    printf("%-20s | %-15s | %-10s\n", "Archivo", "Bloque Disco", "Tamano");
    printf("----------------------------------------------------------\n");

    // Recorrer todas las hojas usando el puntero 'siguiente' sin volver a la raíz
    while (actual != NULL) {
        for (int i = 0; i < actual->num_claves; i++) {
            printf("%-20s | Bloque #%-7d | %ld bytes\n", 
                   actual->datos[i].nombre, 
                   actual->datos[i].bloque_disco, 
                   actual->datos[i].tamano);
        }
        actual = actual->siguiente;
    }
    printf("----------------------------------------------------------\n\n");
}

// Funciones auxiliares para inserción y división (Split) de nodos
void dividir_hijo(NodoBPlus* padre, int indice, NodoBPlus* hijo) {
    NodoBPlus* nuevo_hermano = crear_nodo(hijo->es_hoja);
    int mitad = MAX_CLAVES / 2;

    if (hijo->es_hoja) {
        // En hojas, la clave media se copia al padre y se mantiene en la hoja derecha
        nuevo_hermano->num_claves = hijo->num_claves - mitad;
        for (int j = 0; j < nuevo_hermano->num_claves; j++) {
            strcpy(nuevo_hermano->claves[j], hijo->claves[mitad + j]);
            nuevo_hermano->datos[j] = hijo->datos[mitad + j];
        }
        hijo->num_claves = mitad;

        // Mantener el enlace de lista entre hojas
        nuevo_hermano->siguiente = hijo->siguiente;
        hijo->siguiente = nuevo_hermano;

        // Subir clave al padre
        for (int j = padre->num_claves; j > indice; j--) {
            padre->hijos[j + 1] = padre->hijos[j];
            strcpy(padre->claves[j], padre->claves[j - 1]);
        }
        padre->hijos[indice + 1] = nuevo_hermano;
        strcpy(padre->claves[indice], nuevo_hermano->claves[0]);
        padre->num_claves++;
    } else {
        // En nodos internos, la clave media sube y no se duplica
        nuevo_hermano->num_claves = hijo->num_claves - mitad - 1;
        for (int j = 0; j < nuevo_hermano->num_claves; j++) {
            strcpy(nuevo_hermano->claves[j], hijo->claves[mitad + 1 + j]);
        }
        for (int j = 0; j <= nuevo_hermano->num_claves; j++) {
            nuevo_hermano->hijos[j] = hijo->hijos[mitad + 1 + j];
        }
        hijo->num_claves = mitad;

        for (int j = padre->num_claves; j > indice; j--) {
            padre->hijos[j + 1] = padre->hijos[j];
            strcpy(padre->claves[j], padre->claves[j - 1]);
        }
        padre->hijos[indice + 1] = nuevo_hermano;
        strcpy(padre->claves[indice], hijo->claves[mitad]);
        padre->num_claves++;
    }
}

void insertar_no_lleno(NodoBPlus* nodo, EntradaArchivo entrada) {
    int i = nodo->num_claves - 1;

    if (nodo->es_hoja) {
        while (i >= 0 && strcmp(entrada.nombre, nodo->claves[i]) < 0) {
            strcpy(nodo->claves[i + 1], nodo->claves[i]);
            nodo->datos[i + 1] = nodo->datos[i];
            i--;
        }
        strcpy(nodo->claves[i + 1], entrada.nombre);
        nodo->datos[i + 1] = entrada;
        nodo->num_claves++;
    } else {
        while (i >= 0 && strcmp(entrada.nombre, nodo->claves[i]) < 0) {
            i--;
        }
        i++;
        if (nodo->hijos[i]->num_claves == MAX_CLAVES) {
            dividir_hijo(nodo, i, nodo->hijos[i]);
            if (strcmp(entrada.nombre, nodo->claves[i]) >= 0) {
                i++;
            }
        }
        insertar_no_lleno(nodo->hijos[i], entrada);
    }
}

// 3. REGISTRAR UN ARCHIVO EN EL SISTEMA DE ARCHIVOS
void insertar_archivo(NodoBPlus** raiz, const char* nombre, int bloque, long tamano) {
    EntradaArchivo nueva_entrada;
    strcpy(nueva_entrada.nombre, nombre);
    nueva_entrada.bloque_disco = bloque;
    nueva_entrada.tamano = tamano;

    if (*raiz == NULL) {
        *raiz = crear_nodo(true);
        strcpy((*raiz)->claves[0], nombre);
        (*raiz)->datos[0] = nueva_entrada;
        (*raiz)->num_claves = 1;
        return;
    }

    if ((*raiz)->num_claves == MAX_CLAVES) {
        NodoBPlus* nueva_raiz = crear_nodo(false);
        nueva_raiz->hijos[0] = *raiz;
        dividir_hijo(nueva_raiz, 0, *raiz);
        
        int i = 0;
        if (strcmp(nombre, nueva_raiz->claves[0]) >= 0) {
            i++;
        }
        insertar_no_lleno(nueva_raiz->hijos[i], nueva_entrada);
        *raiz = nueva_raiz;
    } else {
        insertar_no_lleno(*raiz, nueva_entrada);
    }
}

// Función para liberar memoria
void liberar_arbol(NodoBPlus* nodo) {
    if (nodo == NULL) return;
    if (!nodo->es_hoja) {
        for (int i = 0; i <= nodo->num_claves; i++) {
            liberar_arbol(nodo->hijos[i]);
        }
    }
    free(nodo);
}

int main() {
    NodoBPlus* sistema_archivos = NULL;

    // Simulamos la creación de archivos en distintos bloques físicos del disco
    insertar_archivo(&sistema_archivos, "config.sys", 102, 4096);
    insertar_archivo(&sistema_archivos, "kernel.bin", 504, 2048000);
    insertar_archivo(&sistema_archivos, "readme.txt", 12, 512);
    insertar_archivo(&sistema_archivos, "boot.img", 1, 1474560);
    insertar_archivo(&sistema_archivos, "usuarios.db", 890, 65536);
    insertar_archivo(&sistema_archivos, "notas.md", 45, 2048);

    // 1. Aprovechar el enlace entre hojas para listar todo ordenado
    listar_directorio(sistema_archivos);

    // 2. Aprovechar el balanceo del árbol para localizar un bloque específico
    const char* buscado = "usuarios.db";
    printf("Buscando '%s' en el disco...\n", buscado);
    EntradaArchivo* resultado = buscar_archivo(sistema_archivos, buscado);

    if (resultado != NULL) {
        printf("-> Encontrado! Ubicado en el bloque fisico #%d (Tamano: %ld bytes)\n", 
               resultado->bloque_disco, resultado->tamano);
    } else {
        printf("-> Error 404: Archivo no encontrado en el sistema.\n");
    }

    liberar_arbol(sistema_archivos);
    return 0;
}
