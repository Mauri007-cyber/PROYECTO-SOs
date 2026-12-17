#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);

int main(void)
{
    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];
    int grabardatos = 0;
    int caracter;
    FILE *fent;

    // Lectura del fichero completo de una sola vez
    fent = fopen("particion.bin", "r+b");
    if (fent == NULL) {
        printf("ERROR: no se puede abrir particion.bin\n");
        return 1;
    }
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        printf("ERROR: particion.bin tiene un tamano incorrecto\n");
        fclose(fent);
        return 1;
    }

    // Cada zona de la particion se copia a su estructura
    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);
    memcpy(&ext_bytemaps, &datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);
    memcpy(directorio, &datosfich[3], MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR));
    memcpy(memdatos, &datosfich[4], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    // Bucle de tratamiento de comandos
    for (;;) {
        do {
            printf(">> ");
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL) {
                // Si se acaba la entrada (Ctrl+D) salimos como con "salir"
                strcpy(comando, "salir");
            } else if (strchr(comando, '\n') == NULL) {
                // Linea mas larga que el buffer: descartamos el resto para que no se lea como otro comando
                while ((caracter = getchar()) != '\n' && caracter != EOF)
                    ;
                printf("ERROR: linea demasiado larga\n");
                comando[0] = '\0';
            }
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        // Comandos que solo leen: no hace falta grabar nada
        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
            continue;
        }

        // Comandos que modifican la particion. Si dan error no se graba nada
        if (strcmp(orden, "rename") == 0) {
            if (Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2) != 0)
                continue;
        }
        if (strcmp(orden, "remove") == 0) {
            if (Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                       argumento1, fent) != 0)
                continue;
        }
        if (strcmp(orden, "copy") == 0) {
            if (Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                       memdatos, argumento1, argumento2, fent) != 0)
                continue;
            grabardatos = 1;   // copy es el unico que cambia bloques de datos
        }

        // Escritura de metadatos en comandos rename, remove, copy (y salir)
        Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
        GrabarByteMaps(&ext_bytemaps, fent);
        GrabarSuperBloque(&ext_superblock, fent);
        if (grabardatos)
            GrabarDatos(memdatos, fent);
        grabardatos = 0;

        // Si el comando es salir ya se han escrito los metadatos,
        // faltan los datos y cerrar
        if (strcmp(orden, "salir") == 0) {
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        }
    }
}

/* Lectura y validacion de comandos                                    */

// Devuelve 0 si el comando es correcto, distinto de 0 si no.
// Separa la linea en orden y hasta dos argumentos.
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    // Pendiente: por ahora solo separamos la orden
    argumento1[0] = '\0';
    argumento2[0] = '\0';
    return sscanf(strcomando, "%99s", orden) == 1 ? 0 : 1;
}

/* Comandos de consulta                                                */
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    // Pendiente
}

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    // Pendiente
}

// Devuelve la posicion en el directorio del fichero, o -1 si no existe.
// La entrada 0 es el directorio raiz ('.'), asi que se empieza en la 1.
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    // Pendiente
    return -1;
}

void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    // Pendiente
}

/* Comandos que modifican la particion                                 */

// Devuelve 0 si se renombra, -1 si hay error
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo)
{
    // Pendiente
    printf("ERROR: rename todavia no implementado\n");
    return -1;
}

// Junta los bloques del fichero en un unico string y lo imprime
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    // Pendiente
    printf("ERROR: imprimir todavia no implementado\n");
    return -1;
}

// Libera inodo, bloques y entrada de directorio. Los datos no se borran.
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich)
{
    // Pendiente
    printf("ERROR: remove todavia no implementado\n");
    return -1;
}

int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich)
{
    // Pendiente
    printf("ERROR: copy todavia no implementado\n");
    return -1;
}

/* Escritura en particion.bin                                          */
/* Bloques: 0 superbloque, 1 bytemaps, 2 inodos, 3 directorio, 4+ datos */

void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich)
{
    // Pendiente
}

void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    // Pendiente
}

void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    // Pendiente
}

void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    // Pendiente
}

