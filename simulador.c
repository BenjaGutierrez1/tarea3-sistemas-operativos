#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
#define PUNTERO_BYTES 4

typedef struct {
    int id;
    size_t tam_bytes;
    size_t datos;
    size_t indices;
    size_t *bloques_datos;
    size_t *bloques_indice;
    int activo;
} Archivo;

typedef struct {
    int metodo;
    size_t tam_bloque;
    size_t total_bloques;
    size_t min_kb;
    size_t max_kb;
    int *disco;
    size_t *siguiente; 
    Archivo *archivos;
    size_t cantidad_archivos;
    size_t capacidad_archivos;
    size_t activos;
    size_t eliminados;
    size_t accesos_realizados;
    double suma_accesos;
} Simulador;

static size_t dividir_redondeando(size_t a, size_t b) {
    return a / b + (a % b != 0);
}

static size_t contar_libres(const Simulador *s) {
    size_t libres = 0;
    for (size_t i = 0; i < s->total_bloques; i++) {
        if (s->disco[i] == 0) libres++;
    }
    return libres;
}

static void medir_fragmentacion(const Simulador *s, size_t *mayor, size_t *huecos) {
    size_t racha = 0;
    *mayor = 0;
    *huecos = 0;
    for (size_t i = 0; i < s->total_bloques; i++) {
        if (s->disco[i] == 0) {
            if (racha == 0) (*huecos)++;
            racha++;
            if (racha > *mayor) *mayor = racha;
        } else {
            racha = 0;
        }
    }
}

static void imprimir_fragmentacion(const Simulador *s) {
    size_t mayor, huecos;
    size_t libres = contar_libres(s);
    medir_fragmentacion(s, &mayor, &huecos);
    size_t fuera_mayor = libres - mayor;
    double porcentaje = libres == 0 ? 0.0 : 100.0 * (double)fuera_mayor / (double)libres;
    printf("  Libres: %zu | Huecos: %zu | Mayor tramo: %zu bloques\n",
           libres, huecos, mayor);
    printf("  Fragmentacion externa (libres fuera del mayor tramo): %zu bloques (%.1f%%)\n",
           fuera_mayor, porcentaje);
}

static int leer_entero(const char *pregunta, long long *resultado) {
    printf("%s", pregunta);
    fflush(stdout);
    return scanf("%lld", resultado) == 1;
}

static int configurar(Simulador *s) {
    long long disco_mb, bloque_kb, metodo, minimo, maximo;
    printf("=== SIMULADOR DE ASIGNACION DE ARCHIVOS ===\n\n");
    if (!leer_entero("Tamano del disco (MB): ", &disco_mb) ||
        !leer_entero("Tamano de cada bloque (KB): ", &bloque_kb) ||
        !leer_entero("Metodo (1=Contigua, 2=Enlazada, 3=Indexada): ", &metodo) ||
        !leer_entero("Tamano minimo de archivo (KB): ", &minimo) ||
        !leer_entero("Tamano maximo de archivo (KB): ", &maximo)) {
        printf("Error: debes ingresar numeros enteros.\n");
        return 0;
    }
    if (disco_mb <= 0 || bloque_kb <= 0 || minimo <= 0 || maximo < minimo ||
        metodo < 1 || metodo > 3) {
        printf("Error: parametros invalidos.\n");
        return 0;
    }
    if ((unsigned long long)disco_mb > SIZE_MAX / (1024U * 1024U) ||
        (unsigned long long)bloque_kb > SIZE_MAX / 1024U ||
        (unsigned long long)maximo > SIZE_MAX / 1024U) {
        printf("Error: tamano demasiado grande para esta maquina.\n");
        return 0;
    }
    size_t capacidad_bytes = (size_t)disco_mb * 1024U * 1024U;
    s->tam_bloque = (size_t)bloque_kb * 1024U;
    s->total_bloques = capacidad_bytes / s->tam_bloque;
    s->metodo = (int)metodo;
    s->min_kb = (size_t)minimo;
    s->max_kb = (size_t)maximo;
    if (s->total_bloques == 0 || s->total_bloques > INT_MAX) {
        printf("Error: cantidad de bloques fuera de rango.\n");
        return 0;
    }
    s->disco = calloc(s->total_bloques, sizeof(int));
    if (s->metodo == 2) s->siguiente = malloc(s->total_bloques * sizeof(size_t));
    if (s->disco == NULL || (s->metodo == 2 && s->siguiente == NULL)) {
        free(s->disco);
        free(s->siguiente);
        s->disco = NULL;
        s->siguiente = NULL;
        printf("Error: no fue posible reservar memoria.\n");
        return 0;
    }
    const char *nombres[] = {"", "Contigua", "Enlazada", "Indexada"};
    printf("\nDisco configurado: %zu bloques de %zu KB, metodo %s.\n",
           s->total_bloques, (size_t)bloque_kb, nombres[s->metodo]);
    printf("Archivos: %zu a %zu KB.\n", s->min_kb, s->max_kb);
    printf("Espacio sin dividir en bloques: %zu bytes.\n",
           capacidad_bytes % s->tam_bloque);
    printf("Valor 0 = libre; ID positivo = datos; ID negativo = indice.\n\n");
    return 1;
}

static size_t tamano_aleatorio_kb(const Simulador *s) {
    size_t rango = s->max_kb - s->min_kb + 1;
    /* Para rangos habituales de tareas, rand() resulta suficiente. */
    return s->min_kb + ((size_t)rand() % rango);
}

static size_t buscar_libre_aleatorio(const Simulador *s) {
    size_t inicial = (size_t)rand() % s->total_bloques;
    for (size_t i = 0; i < s->total_bloques; i++) {
        size_t candidato = (inicial + i) % s->total_bloques;
        if (s->disco[candidato] == 0) return candidato;
    }
    return SIZE_MAX; 
}

static int buscar_contiguos(const Simulador *s, size_t cantidad, size_t *inicio) {
    size_t consecutivos = 0;
    for (size_t i = 0; i < s->total_bloques; i++) {
        consecutivos = s->disco[i] == 0 ? consecutivos + 1 : 0;
        if (consecutivos == cantidad) {
            *inicio = i + 1 - cantidad;
            return 1;
        }
    }
    return 0;
}

static void mostrar_bloques(const size_t *bloques, size_t cantidad) {
    printf("[");
    size_t mostrar = cantidad < 30 ? cantidad : 30;
    for (size_t i = 0; i < mostrar; i++) {
        if (i != 0) printf(", ");
        printf("%zu", bloques[i]);
    }
    if (mostrar < cantidad) printf(", ... (%zu bloques en total)", cantidad);
    printf("]");
}

static int asegurar_capacidad_archivos(Simulador *s) {
    if (s->cantidad_archivos < s->capacidad_archivos) return 1;
    size_t nueva = s->capacidad_archivos == 0 ? 16 : s->capacidad_archivos * 2;
    if (nueva <= s->capacidad_archivos || nueva > SIZE_MAX / sizeof(Archivo)) return 0;
    Archivo *tmp = realloc(s->archivos, nueva * sizeof(Archivo));
    if (tmp == NULL) return 0;
    s->archivos = tmp;
    s->capacidad_archivos = nueva;
    return 1;
}

static int crear_archivo(Simulador *s, unsigned segundo) {
    size_t kb = tamano_aleatorio_kb(s);
    size_t tam_bytes = kb * 1024U;
    size_t util = s->tam_bloque - (s->metodo == 2 ? PUNTERO_BYTES : 0);
    size_t datos = dividir_redondeando(tam_bytes, util);
    size_t indices = 0;
    if (s->metodo == 3) {
        size_t punteros_por_indice = s->tam_bloque / PUNTERO_BYTES;
        indices = dividir_redondeando(datos, punteros_por_indice);
    }
    if (datos > SIZE_MAX - indices) return 0;
    size_t total = datos + indices;
    size_t libres = contar_libres(s);
    if (libres < total) {
        printf("\n[%us] FIN: no hay espacio suficiente para un archivo de %zu KB.\n", segundo, kb);
        return 0;
    }
    size_t inicio = 0;
    if (s->metodo == 1 && !buscar_contiguos(s, total, &inicio)) {
        printf("\n[%us] FIN: fragmentacion externa impide guardar %zu bloques contiguos.\n",
               segundo, total);
        return 0;
    }
    if (s->cantidad_archivos >= (size_t)INT_MAX || !asegurar_capacidad_archivos(s)) {
        printf("\n[%us] FIN: no se pudo ampliar la tabla de archivos.\n", segundo);
        return 0;
    }
    size_t *bloques_datos = malloc(datos * sizeof(size_t));
    size_t *bloques_indice = indices ? malloc(indices * sizeof(size_t)) : NULL;
    if (bloques_datos == NULL || (indices && bloques_indice == NULL)) {
        free(bloques_datos);
        free(bloques_indice);
        printf("\n[%us] FIN: memoria insuficiente para administrar el archivo.\n", segundo);
        return 0;
    }
    int id = (int)s->cantidad_archivos + 1;
    if (s->metodo == 1) {
        for (size_t i = 0; i < datos; i++) {
            bloques_datos[i] = inicio + i;
            s->disco[inicio + i] = id;
        }
    } else {
        for (size_t i = 0; i < datos; i++) {
            size_t b = buscar_libre_aleatorio(s);
            bloques_datos[i] = b;
            s->disco[b] = id;
        }
        for (size_t i = 0; i < indices; i++) {
            size_t b = buscar_libre_aleatorio(s);
            bloques_indice[i] = b;
            s->disco[b] = -id;
        }
    }
    if (s->metodo == 2) {
        for (size_t i = 0; i < datos; i++) {
            s->siguiente[bloques_datos[i]] = i + 1 < datos ? bloques_datos[i + 1] : SIZE_MAX;
        }
    }
    Archivo archivo = {id, tam_bytes, datos, indices, bloques_datos, bloques_indice, 1};
    s->archivos[s->cantidad_archivos++] = archivo;
    s->activos++;
    printf("\n[%us] CREADO archivo %d (%zu KB): %zu bloques datos, %zu indices.\n",
           segundo, id, kb, datos, indices);
    if (s->metodo == 2) {
        printf("  Cadena de bloques: ");
        size_t cuantos = datos < 30 ? datos : 30;
        for (size_t i = 0; i < cuantos; i++) {
            if (i) printf(" -> ");
            printf("%zu", bloques_datos[i]);
        }
        if (cuantos < datos) printf(" -> ... (%zu bloques)", datos);
        printf("\n");
    } else {
        printf("  Bloques de datos: ");
        mostrar_bloques(bloques_datos, datos);
        printf("\n");
    }
    if (indices) {
        printf("  Bloques indice: ");
        mostrar_bloques(bloques_indice, indices);
        printf("\n");
    }
    imprimir_fragmentacion(s);
    return 1;
}

static Archivo *archivo_aleatorio(Simulador *s) {
    if (s->activos == 0) return NULL;
    size_t elegido = (size_t)rand() % s->activos;
    for (size_t i = 0; i < s->cantidad_archivos; i++) {
        if (!s->archivos[i].activo) continue;
        if (elegido == 0) return &s->archivos[i];
        elegido--;
    }
    return NULL;
}

static void eliminar_archivo(Simulador *s, unsigned segundo) {
    Archivo *a = archivo_aleatorio(s);
    if (a == NULL) {
        printf("\n[%us] ELIMINACION: no hay archivos activos.\n", segundo);
        return;
    }
    printf("\n[%us] ELIMINADO archivo %d: libera %zu bloques de datos y %zu indices.\n",
           segundo, a->id, a->datos, a->indices);
    for (size_t i = 0; i < a->datos; i++) {
        s->disco[a->bloques_datos[i]] = 0;
        if (s->metodo == 2) s->siguiente[a->bloques_datos[i]] = SIZE_MAX;
    }
    for (size_t i = 0; i < a->indices; i++) s->disco[a->bloques_indice[i]] = 0;
    free(a->bloques_datos);
    free(a->bloques_indice);
    a->bloques_datos = NULL;
    a->bloques_indice = NULL;
    a->activo = 0;
    s->activos--;
    s->eliminados++;
    imprimir_fragmentacion(s);
}

static void acceder_archivo(Simulador *s, unsigned segundo) {
    Archivo *a = archivo_aleatorio(s);
    if (a == NULL) {
        printf("\n[%us] ACCESO: no hay archivos activos.\n", segundo);
        return;
    }
    size_t util = s->tam_bloque - (s->metodo == 2 ? PUNTERO_BYTES : 0);
    size_t posicion = (size_t)rand() % a->tam_bytes;
    size_t bloque_logico = posicion / util;
    size_t desplazamiento = posicion % util;
    size_t bloque_fisico = a->bloques_datos[bloque_logico];
    if (s->metodo == 2) {
        bloque_fisico = a->bloques_datos[0];
        for (size_t paso = 0; paso < bloque_logico; paso++) {
            bloque_fisico = s->siguiente[bloque_fisico];
        }
    }
    size_t accesos = s->metodo == 2 ? bloque_logico + 1 : s->metodo == 3 ? 2 : 1;
    printf("\n[%us] ACCESO al archivo %d, posicion logica %zu bytes.\n",
           segundo, a->id, posicion);
    printf("  Bloque logico: %zu | Bloque fisico: %zu | Desplazamiento: %zu bytes\n",
           bloque_logico, bloque_fisico, desplazamiento);
    if (s->metodo == 3) {
        size_t indice_logico = bloque_logico / (s->tam_bloque / PUNTERO_BYTES);
        printf("  Bloque indice consultado: %zu\n", a->bloques_indice[indice_logico]);
    }
    printf("  Accesos a bloques necesarios: %zu\n", accesos);
    s->accesos_realizados++;
    s->suma_accesos += (double)accesos;
}

static void estadisticas(const Simulador *s) {
    size_t libres = contar_libres(s);
    size_t ocupados = s->total_bloques - libres;
    printf("\n========== ESTADISTICAS FINALES ==========\n");
    printf("Uso del disco: %zu/%zu bloques (%.1f%%)\n",
           ocupados, s->total_bloques, 100.0 * (double)ocupados / (double)s->total_bloques);
    printf("Archivos creados: %zu\n", s->cantidad_archivos);
    printf("Archivos eliminados: %zu\n", s->eliminados);
    printf("Archivos activos al finalizar: %zu\n", s->activos);
    printf("Accesos realizados: %zu\n", s->accesos_realizados);
    printf("Promedio de accesos por busqueda: %.2f\n",
           s->accesos_realizados ? s->suma_accesos / (double)s->accesos_realizados : 0.0);
    imprimir_fragmentacion(s);
    printf("=========================================\n");
}

static void liberar_simulador(Simulador *s) {
    for (size_t i = 0; i < s->cantidad_archivos; i++) {
        free(s->archivos[i].bloques_datos);
        free(s->archivos[i].bloques_indice);
    }
    free(s->archivos);
    free(s->disco);
    free(s->siguiente);
}

int main(int argc, char **argv) {
    Simulador s = {0};
    long pausa_ms = 1000;
    if (argc == 2 && strcmp(argv[1], "--rapido") == 0) {
        pausa_ms = 50;
    } else if (argc != 1) {
        fprintf(stderr, "Uso: %s [--rapido]\n", argv[0]);
        return 1;
    }
    if (!configurar(&s)) return 1;
    srand((unsigned)time(NULL));
    printf("Inicia simulacion: creacion cada 2 s; desde t=30, eliminacion/acceso cada 5 s.\n");
    if (pausa_ms != 1000) printf("MODO PRUEBA: cada segundo simulado dura 50 milisegundos reales.\n");
    printf("Presiona Ctrl+C para interrumpir.\n");
    for (unsigned segundo = 1; ; segundo++) {
        struct timespec pausa = {pausa_ms / 1000, (pausa_ms % 1000) * 1000000L};
        nanosleep(&pausa, NULL);
        if (segundo >= 30 && (segundo - 30) % 5 == 0) {
            eliminar_archivo(&s, segundo);
            acceder_archivo(&s, segundo);
        }
        if (segundo % 2 == 0 && !crear_archivo(&s, segundo)) break;
        if (segundo == UINT_MAX) break;
    }
    estadisticas(&s);
    liberar_simulador(&s);
    return 0;
}
