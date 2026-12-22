# Simulador de sistema de ficheros ext

Proyecto de Sistemas Operativos · Grado en Ingeniería del Software · U-TAD · 2026-2027

**Estudiantes:** Rodrigo Álamo Gonzalo · Mauricio Mero Medina

**Vídeo explicativo:** [pendiente: pegar aquí el enlace]

## Qué hace

`simul_ext.c` carga `particion.bin` (100 bloques de 512 bytes) en memoria y atiende comandos desde el prompt `>>`.

| Bloque | Contenido |
|--------|-----------|
| 0 | Superbloque |
| 1 | Bytemaps de bloques e inodos |
| 2 | Inodos |
| 3 | Directorio |
| 4-99 | Datos |

Los comandos que modifican la partición (`rename`, `remove`, `copy`) trabajan en memoria y, si no hay error, graban los cambios en el fichero. `salir` lo graba todo antes de cerrar.

## Compilar y ejecutar

```bash
gcc -Wall -o simul_ext simul_ext.c
./simul_ext
```

`particion.bin` y `cabeceras.h` tienen que estar en la misma carpeta que el programa.

## Comandos

| Comando | Qué hace |
|---------|----------|
| `info` | Muestra el superbloque |
| `bytemaps` | Muestra el bytemap de inodos y los 25 primeros bloques |
| `dir` | Lista los ficheros con tamaño, inodo y bloques |
| `rename origen destino` | Cambia el nombre de un fichero |
| `imprimir fichero` | Muestra el contenido de un fichero |
| `remove fichero` | Borra un fichero (libera inodo, bloques y entrada) |
| `copy origen destino` | Copia un fichero en un inodo y bloques nuevos |
| `salir` | Graba la partición y termina |
| `rm studio` | Easter egg a probar antes de leer el codigo |

La orden no distingue mayúsculas; los nombres de fichero sí. Los nombres tienen como máximo 16 caracteres.

## Ficheros

- `simul_ext.c`: código del simulador
- `cabeceras.h`: estructuras y constantes (proporcionado)
- `particion.bin`: partición de prueba (proporcionada)
- `Memoria_Proyecto_SSOO.pdf`: memoria del proyecto

