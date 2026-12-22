#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100
#define MAX_NOMBRES_EGG 60      // ficheros que se "borran" en el easter egg
#define LONG_RUTA_EGG 256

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
void RmStudio(void);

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

        // Easter egg: no toca la particion ni el disco
        if (strcmp(orden, "rm") == 0) {
            RmStudio();
            continue;
        }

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
    int n, i;

    orden[0] = '\0';
    argumento1[0] = '\0';
    argumento2[0] = '\0';

    n = sscanf(strcomando, "%99s %99s %99s", orden, argumento1, argumento2);
    if (n < 1)
        return 1;   // linea vacia: volvemos a mostrar el prompt sin error

    // La orden no distingue mayusculas (los nombres de fichero si)
    for (i = 0; orden[i] != '\0'; i++)
        orden[i] = tolower((unsigned char)orden[i]);

    // Comando oculto "rm studio" (no sale en la lista de comandos)
    if (strcmp(orden, "rm") == 0 && n == 2) {
        char argMinus[LONGITUD_COMANDO];
        for (i = 0; argumento1[i] != '\0'; i++)
            argMinus[i] = tolower((unsigned char)argumento1[i]);
        argMinus[i] = '\0';
        if (strcmp(argMinus, "studio") == 0)
            return 0;
    }

    if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
        strcmp(orden, "dir") == 0 || strcmp(orden, "salir") == 0)
        return 0;

    if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0) {
        if (n < 2) {
            printf("ERROR: falta el nombre del fichero (uso: %s fichero)\n", orden);
            return 1;
        }
        if (strlen(argumento1) >= LEN_NFICH) {
            printf("ERROR: nombre demasiado largo (maximo %d caracteres)\n", LEN_NFICH - 1);
            return 1;
        }
        return 0;
    }

    if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0) {
        if (n < 3) {
            printf("ERROR: faltan argumentos (uso: %s origen destino)\n", orden);
            return 1;
        }
        if (strlen(argumento1) >= LEN_NFICH || strlen(argumento2) >= LEN_NFICH) {
            printf("ERROR: nombre demasiado largo (maximo %d caracteres)\n", LEN_NFICH - 1);
            return 1;
        }
        return 0;
    }

    printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
    return 1;
}

/* Comandos de consulta                                                */
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    printf("Bloque %u Bytes\n", psup->s_block_size);
    printf("inodos particion = %u\n", psup->s_inodes_count);
    printf("inodos libres = %u\n", psup->s_free_inodes_count);
    printf("Bloques particion = %u\n", psup->s_blocks_count);
    printf("Bloques libres = %u\n", psup->s_free_blocks_count);
    printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    int i;

    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++)
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    printf("\n");

    printf("Bloques [0-24] :");
    for (i = 0; i < 25; i++)
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    printf("\n");
}

// Devuelve la posicion en el directorio del fichero, o -1 si no existe.
// La entrada 0 es el directorio raiz ('.'), asi que se empieza en la 1.
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    int i;

    (void)inodos;   // parametro del esqueleto, no se usa

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo != NULL_INODO &&
            strcmp(directorio[i].dir_nfich, nombre) == 0)
            return i;
    }
    return -1;
}

void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i, j;
    EXT_SIMPLE_INODE *ino;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO)
            continue;
        ino = &inodos->blq_inodos[directorio[i].dir_inodo];
        printf("%-16s tamaño:%-6u inodo:%u bloques:",
               directorio[i].dir_nfich, ino->size_fichero, directorio[i].dir_inodo);
        for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
            if (ino->i_nbloque[j] != NULL_BLOQUE)
                printf(" %u", ino->i_nbloque[j]);
        }
        printf("\n");
    }
}

/* Comandos que modifican la particion                                 */

// Devuelve 0 si se renombra, -1 si hay error
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo)
{
    int pos = BuscaFich(directorio, inodos, nombreantiguo);

    if (pos < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombreantiguo);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombrenuevo) >= 0) {
        printf("ERROR: El fichero %s ya existe\n", nombrenuevo);
        return -1;
    }
    strcpy(directorio[pos].dir_nfich, nombrenuevo);
    return 0;
}

// Junta los bloques del fichero en un unico string y lo imprime
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    char texto[MAX_NUMS_BLOQUE_INODO * SIZE_BLOQUE + 1];
    EXT_SIMPLE_INODE *ino;
    int pos, i, nbloques = 0;
    unsigned int fin;

    pos = BuscaFich(directorio, inodos, nombre);
    if (pos < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    ino = &inodos->blq_inodos[directorio[pos].dir_inodo];

    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        if (ino->i_nbloque[i] == NULL_BLOQUE)
            break;
        // memdatos empieza en el bloque 4, por eso se resta PRIM_BLOQUE_DATOS
        memcpy(texto + nbloques * SIZE_BLOQUE,
               memdatos[ino->i_nbloque[i] - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
        nbloques++;
    }

    // El texto termina donde indica el tamaño del fichero
    fin = ino->size_fichero;
    if (fin > (unsigned int)nbloques * SIZE_BLOQUE)
        fin = nbloques * SIZE_BLOQUE;
    texto[fin] = '\0';

    puts(texto);
    return 0;
}

// Libera inodo, bloques y entrada de directorio. Los datos no se borran.
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich)
{
    int pos, i;
    unsigned short int numinodo;
    EXT_SIMPLE_INODE *ino;

    (void)fich;   // parametro del esqueleto: la grabacion se hace en main

    pos = BuscaFich(directorio, inodos, nombre);
    if (pos < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    numinodo = directorio[pos].dir_inodo;
    ino = &inodos->blq_inodos[numinodo];

    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        if (ino->i_nbloque[i] != NULL_BLOQUE) {
            ext_bytemaps->bmap_bloques[ino->i_nbloque[i]] = 0;
            ext_superblock->s_free_blocks_count++;
        }
        ino->i_nbloque[i] = NULL_BLOQUE;
    }

    ino->size_fichero = 0;
    ext_bytemaps->bmap_inodos[numinodo] = 0;
    ext_superblock->s_free_inodes_count++;

    directorio[pos].dir_nfich[0] = '\0';
    directorio[pos].dir_inodo = NULL_INODO;
    return 0;
}

int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich)
{
    int orig, entrada, inodonuevo, i, bloque, nbloques, libres;
    EXT_SIMPLE_INODE *io, *id;

    (void)fich;   // parametro del esqueleto: la grabacion se hace en main

    orig = BuscaFich(directorio, inodos, nombreorigen);
    if (orig < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombreorigen);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombredestino) >= 0) {
        printf("ERROR: El fichero %s ya existe\n", nombredestino);
        return -1;
    }
    io = &inodos->blq_inodos[directorio[orig].dir_inodo];

    // Cuantos bloques ocupa el origen
    nbloques = 0;
    while (nbloques < MAX_NUMS_BLOQUE_INODO && io->i_nbloque[nbloques] != NULL_BLOQUE)
        nbloques++;

    // Comprobamos antes de tocar nada que hay sitio para la copia
    libres = 0;
    for (i = PRIM_BLOQUE_DATOS; i < MAX_BLOQUES_PARTICION; i++)
        if (ext_bytemaps->bmap_bloques[i] == 0)
            libres++;
    if (libres < nbloques) {
        printf("ERROR: no hay bloques libres suficientes\n");
        return -1;
    }

    // Primera entrada libre del directorio
    for (entrada = 1; entrada < MAX_FICHEROS; entrada++)
        if (directorio[entrada].dir_inodo == NULL_INODO)
            break;
    if (entrada == MAX_FICHEROS) {
        printf("ERROR: el directorio esta lleno\n");
        return -1;
    }

    // Primer inodo libre
    for (inodonuevo = 0; inodonuevo < MAX_INODOS; inodonuevo++)
        if (ext_bytemaps->bmap_inodos[inodonuevo] == 0)
            break;
    if (inodonuevo == MAX_INODOS) {
        printf("ERROR: no hay inodos libres\n");
        return -1;
    }

    // Preparamos el inodo destino
    id = &inodos->blq_inodos[inodonuevo];
    id->size_fichero = io->size_fichero;
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++)
        id->i_nbloque[i] = NULL_BLOQUE;
    ext_bytemaps->bmap_inodos[inodonuevo] = 1;
    ext_superblock->s_free_inodes_count--;

    // Un bloque libre nuevo por cada bloque del origen, copiando el contenido
    for (i = 0; i < nbloques; i++) {
        bloque = PRIM_BLOQUE_DATOS;
        while (ext_bytemaps->bmap_bloques[bloque] != 0)
            bloque++;
        ext_bytemaps->bmap_bloques[bloque] = 1;
        ext_superblock->s_free_blocks_count--;
        id->i_nbloque[i] = bloque;
        memcpy(&memdatos[bloque - PRIM_BLOQUE_DATOS],
               &memdatos[io->i_nbloque[i] - PRIM_BLOQUE_DATOS], SIZE_BLOQUE);
    }

    // Entrada nueva en el directorio
    strcpy(directorio[entrada].dir_nfich, nombredestino);
    directorio[entrada].dir_inodo = inodonuevo;
    return 0;
}

/* Escritura en particion.bin                                          */
/* Bloques: 0 superbloque, 1 bytemaps, 2 inodos, 3 directorio, 4+ datos */

void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich)
{
    fseek(fich, 2 * SIZE_BLOQUE, SEEK_SET);
    fwrite(inodos, SIZE_BLOQUE, 1, fich);
    fseek(fich, 3 * SIZE_BLOQUE, SEEK_SET);
    fwrite(directorio, sizeof(EXT_ENTRADA_DIR), MAX_FICHEROS, fich);
    fflush(fich);
}

void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    fseek(fich, 1 * SIZE_BLOQUE, SEEK_SET);
    fwrite(ext_bytemaps, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    fseek(fich, 0, SEEK_SET);
    fwrite(ext_superblock, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    fseek(fich, PRIM_BLOQUE_DATOS * SIZE_BLOQUE, SEEK_SET);
    fwrite(memdatos, SIZE_BLOQUE, MAX_BLOQUES_DATOS, fich);
    fflush(fich);
}

/* Easter egg: rm studio                                               */
/* Simula que borra el disco. SOLO LEE NOMBRES: no abre ni borra nada. */

static volatile sig_atomic_t intentosSalir = 0;

// Manejador de Ctrl+C, Ctrl+\ y Ctrl+Z: solo cuenta el intento
static void AtraparSenal(int senal)
{
    (void)senal;
    intentosSalir++;
}

// Guarda rutas de ficheros reales (sin ocultos) hasta la profundidad indicada
static void RecogerNombres(const char *ruta, int profundidad,
                           char nombres[][LONG_RUTA_EGG], int *numNombres)
{
    DIR *dir;
    struct dirent *ent;
    struct stat info;
    char rutaCompleta[2 * LONG_RUTA_EGG + 2];   // ruta + '/' + nombre

    dir = opendir(ruta);
    if (dir == NULL)
        return;

    while ((ent = readdir(dir)) != NULL && *numNombres < MAX_NOMBRES_EGG) {
        if (ent->d_name[0] == '.')
            continue;   // saltamos ".", ".." y ocultos
        snprintf(rutaCompleta, sizeof(rutaCompleta), "%s/%s", ruta, ent->d_name);
        if (lstat(rutaCompleta, &info) != 0)
            continue;
        if (S_ISDIR(info.st_mode)) {
            if (profundidad > 0)
                RecogerNombres(rutaCompleta, profundidad - 1, nombres, numNombres);
        } else if (strlen(rutaCompleta) < LONG_RUTA_EGG) {
            strcpy(nombres[*numNombres], rutaCompleta);
            (*numNombres)++;
        }
    }
    closedir(dir);
}

// Si ha pulsado Ctrl+C desde el ultimo aviso, Nedry aparece
static void ComprobarIntentos(int *avisados)
{
    while (*avisados < intentosSalir) {
        printf("\n\033[1;33m  Ah, ah, ah... no has dicho la palabra magica!\n");
        printf("  Ah, ah, ah... no has dicho la palabra magica!\n");
        printf("  Ah, ah, ah... no has dicho la palabra magica!\033[0m\n");
        fflush(stdout);
        (*avisados)++;
        usleep(400000);
    }
}

void RmStudio(void)
{
    static char nombres[MAX_NOMBRES_EGG][LONG_RUTA_EGG];
    const char *falsos[] = { "/etc/passwd", "/boot/vmlinuz", "/usr/bin/gcc",
                             "/home/apuntes_SO.pdf", "/home/TFG_final_v7.docx" };
    int numNombres = 0, avisados = 0, i, pct;
    const char *home = getenv("HOME");

    // Ctrl+C, Ctrl+\ y Ctrl+Z dejan de funcionar hasta el final
    signal(SIGINT, AtraparSenal);
    signal(SIGQUIT, AtraparSenal);
    signal(SIGTSTP, AtraparSenal);
    intentosSalir = 0;

    RecogerNombres(home != NULL ? home : ".", 2, nombres, &numNombres);
    if (numNombres == 0) {   // si no se puede leer nada usamos nombres inventados
        for (i = 0; i < 5; i++)
            strcpy(nombres[i], falsos[i]);
        numNombres = 5;
    }

    printf("\033[1;31m[sudo] ejecutando rm -rf --no-preserve-root /\033[0m\n");
    sleep(1);

    // Primera fase: "borramos" los ficheros uno a uno
    for (i = 0; i < numNombres; i++) {
        printf("\033[31mrm: eliminado '%s'\033[0m\n", nombres[i]);
        fflush(stdout);
        usleep(90000);
        ComprobarIntentos(&avisados);
    }

    // Segunda fase: barra de progreso del "formateo"
    for (pct = 0; pct <= 100; pct += 5) {
        printf("\rFormateando disco: [%-20.*s] %3d%%", pct / 5,
               "####################", pct);
        fflush(stdout);
        usleep(120000);
        ComprobarIntentos(&avisados);
    }
    printf("\n\033[1;31mSistema de ficheros destruido. 0 bytes libres.\033[0m\n");
    sleep(2);
    ComprobarIntentos(&avisados);

    // Final: limpiamos pantalla, logo y tranquilidad
    printf("\033[2J\033[H");
    printf("\033[1;36m");
    printf(" ____   ___  __  __    _      ____ _____ _   _ ____ ___ ___\n");
    printf("|  _ \\ / _ \\|  \\/  |  / \\    / ___|_   _| | | |  _ \\_ _/ _ \\\n");
    printf("| |_) | | | | |\\/| | / _ \\   \\___ \\ | | | | | | | | | | | | |\n");
    printf("|  _ <| |_| | |  | |/ ___ \\   ___) || | | |_| | |_| | | |_| |\n");
    printf("|_| \\_\\\\___/|_|  |_/_/   \\_\\ |____/ |_|  \\___/|____/___\\___/\n");
    printf("\033[0m\n");
    printf("Tranquilo, era bait: no se ha borrado nada (o eso parece).\n");
    printf("ROMA Studio estuvo aqui.\n\n");

    // Devolvemos las senales a su comportamiento normal
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
    signal(SIGTSTP, SIG_DFL);
}
