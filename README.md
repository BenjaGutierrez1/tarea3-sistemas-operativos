# Tarea 3 - Sistemas Operativos
Simulador de asignación de archivos en disco

## ¿De qué trata el programa?

Este programa simula en memoria cómo un sistema operativo guarda archivos dentro de un disco usando tres estrategias distintas: asignación contigua, enlazada e indexada. No crea archivos reales en el computador, sino que todo se maneja con estructuras en C para ir viendo cómo se ocupan y liberan los bloques en tiempo real.

## Requisitos y compilación

El código está pensado para ejecutarse en un entorno UNIX (Linux o macOS) y necesita gcc con soporte para hilos (pthread).

Para compilarlo, abre la terminal en esta carpeta y ejecuta:

```bash
gcc -Wall -Wextra -std=c17 -lpthread simulador.c -o simulador
```

## Ejecución

Para correr la simulación con los tiempos reales del enunciado:

```bash
./simulador
```

Además, agregamos un modo rápido para poder hacer pruebas sin tener que esperar tanto entre eventos (hace que cada segundo simulado dure 50 ms reales):

```bash
./simulador --rapido
```

Al arrancar, el programa te irá pidiendo por consola los parámetros iniciales:
- Tamaño total del disco (en MB).
- Tamaño de cada bloque (en KB).
- Método de asignación a simular (1: Contigua, 2: Enlazada, 3: Indexada).
- Tamaño mínimo y máximo de los archivos que se van a generar (en KB).

Por ejemplo, para probar rápido funciona bien usar un disco de 1 MB, bloques de 4 KB y archivos de entre 20 y 30 KB.

## Métodos de asignación

El programa cuenta con tres opciones:
- Contigua: los archivos se guardan en bloques que están uno al lado del otro. Si no hay suficientes bloques seguidos disponibles, el archivo no se puede guardar.
- Enlazada: los bloques de un archivo pueden estar en distintas partes del disco. Cada bloque guarda un puntero de 4 bytes que indica dónde está el siguiente bloque.
- Indexada: se utilizan bloques índice que guardan las direcciones de los bloques donde está almacenado el archivo. Estos bloques también ocupan espacio en el disco.

## Decisiones de diseño y estructura del código

Para armar el simulador tomamos las siguientes decisiones:
- Representación del disco: modelamos el disco como un arreglo dinámico de bloques en memoria, donde cada bloque guarda si está libre u ocupado, qué archivo lo usa y (en el caso enlazado) el índice del siguiente bloque.
- Punteros y bloques índice: en la asignación enlazada descontamos 4 bytes por bloque para simular el espacio que ocupa el puntero al siguiente bloque. En la indexada reservamos bloques extra exclusivamente para guardar las direcciones de los bloques de datos del archivo.
- Manejo del tiempo y eventos: usamos un hilo (pthread) y contadores de tiempo para ir disparando las acciones: cada 2 segundos se intenta crear un archivo nuevo de tamaño aleatorio, y a partir del segundo 30, cada 5 segundos se elimina un archivo al azar y se consulta la ubicación física (y el costo en accesos) de una posición lógica de algún archivo activo.
- Término de la simulación: el ciclo se detiene automáticamente cuando intenta entrar un archivo nuevo y ya no cabe en el disco (o en contigua, cuando hay espacio total suficiente pero no bloques seguidos).

## Funciones principales

- Validación e inicialización: funciones encargadas de leer los parámetros por teclado, verificar que sean valores válidos (por ejemplo, que el bloque no sea más grande que el disco o que el mínimo no supere al máximo) y pedir memoria para el disco.
- Funciones de asignación (contigua, enlazada, indexada): buscan bloques libres según las reglas de cada método, calculan cuántos bloques necesita el archivo y actualizan el estado del disco.
- Eliminación y búsqueda: una función libera los bloques de un archivo elegido al azar, y otra traduce un desplazamiento lógico (en bytes) a su bloque físico correspondiente contando cuántos saltos o lecturas tomó llegar ahí.
- Cálculo de estadísticas y fragmentación: al finalizar (y durante la ejecución), se recorre el disco para calcular el porcentaje de uso, el promedio de accesos y la fragmentación externa (midiendo los bloques libres que quedaron fuera del bloque libre continuo más grande).

## Resultados que entrega al final

Cuando el disco se llena y termina la ejecución, se imprime un resumen con:
- El porcentaje del disco utilizado.
- La cantidad de archivos creados y eliminados.
- Los archivos que siguen almacenados.
- La cantidad total y el promedio de accesos necesarios para encontrar los bloques.
- La fragmentación externa del disco.

## Archivos de la tarea

- simulador.c: contiene el código fuente del programa.
- README.md: explica cómo compilar, ejecutar y utilizar el simulador.
