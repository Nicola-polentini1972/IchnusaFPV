/*
 * GESTIONE MULTIMEDIA: elenco e cancellazione delle registrazioni del VRX e
 * dei video sulla SD dell'unità aria.
 *
 *  - VRX: la cartella ICHNUSA_DVR_DIR (microSD del VRX o memoria interna).
 *    Una registrazione = i file con lo stesso nome: ichnusa_<data>.mp4,
 *    .osd.csv e .osd.conf (con REGISTRA SU = SD UNITA ARIA ci sono solo
 *    quelli dell'OSD). Cancellandola si tolgono tutti e tre.
 *  - unità aria: i video di majestic (00000.mp4 ...) chiesti ad
 *    air/ichnusa-files con la funzione impostata da media_set_air_request
 *    (sul VRX: air_source_files_request, nel tunnel di wfb-ng). Le richieste
 *    vanno in un thread: l'interfaccia non si blocca se il segnale è debole.
 *    Nel simulatore, senza funzione: la cartella ICHNUSA_AIR_DIR, se c'è.
 *
 * Un file modificato negli ultimi secondi è quello che si sta registrando:
 * non si cancella (busy).
 */
#ifndef ICHNUSA_MEDIA_H
#define ICHNUSA_MEDIA_H

#include <stdbool.h>

typedef enum { MEDIA_VRX, MEDIA_AIR, MEDIA_SRC_COUNT } media_src_t;

typedef enum {
    MEDIA_NONE,      /* mai chiesto */
    MEDIA_LOADING,   /* richiesta in corso (l'elenco di prima resta valido) */
    MEDIA_READY,
    MEDIA_NOSD,      /* unità aria: SD non inserita */
    MEDIA_OFFLINE,   /* unità aria non risponde / cartella del VRX non trovata */
} media_state_t;

typedef struct {
    char name[48];        /* nome base: "ichnusa_2026-12-14_21-43-16" o "00021.mp4" */
    long long bytes;      /* tutti i file della registrazione */
    long long mtime;      /* ultima modifica, secondi unix */
    bool video;           /* c'è il video (VRX: .mp4; unità aria: sempre) */
    bool busy;            /* in registrazione: non si cancella */
} media_file_t;

#define MEDIA_MAX_FILES 256

/* funzione bloccante che parla con air/ichnusa-files (vedi air_source.h) */
typedef int (*media_air_request_fn)(const char *cmd, char *out, int n);
void media_set_air_request(media_air_request_fn fn);

/* rilegge l'elenco (unità aria: in sottofondo) */
void media_reload(media_src_t s);

media_state_t media_state(media_src_t s);
/* aumenta a ogni elenco nuovo: per sapere quando ridisegnare */
unsigned media_version(media_src_t s);

int media_count(media_src_t s);
/* copia la voce i (dalla più recente) in *f; false se non c'è */
bool media_get(media_src_t s, int i, media_file_t *f);
long long media_total_bytes(media_src_t s);
long long media_free_mb(media_src_t s);   /* -1 se non si sa */

/* cancella la voce con questo nome / tutte quelle non in registrazione,
 * poi rilegge l'elenco */
void media_delete(media_src_t s, const char *name);
void media_delete_all(media_src_t s);

#endif /* ICHNUSA_MEDIA_H */
