/*
 * Player per rivedere negli occhiali i video registrati dal VRX
 * (GESTIONE MULTIMEDIA -> VRX -> un video -> RIPRODUCI).
 *
 * Il video lo riproduce PixelPilot (il suo lettore di file: la stessa
 * decodifica del video in diretta), attraverso le funzioni di
 * player_backend_t impostate da vrx/pixelpilot/ichnusa_pp.c. Qui c'è la
 * barra in basso (nome, avanzamento, tempo, comandi) e i tasti:
 *   INVIO              pausa / riprendi (alla fine: ricomincia)
 *   SINISTRA / DESTRA  indietro / avanti di 10 secondi
 *   ESC (tasto REC)    esce: torna il video in diretta e la pagina del video
 * Durante la riproduzione l'OSD in diretta è nascosto (non è di quel volo).
 * Se il drone si arma, la riproduzione si ferma subito e torna la diretta.
 *
 * Il tempo lo conta il player (PixelPilot non lo dice): parte quando parte il
 * video e si ferma in pausa; la durata si legge dall'intestazione del file mp4.
 * Nel simulatore non c'è video: la barra va avanti lo stesso, per provarla.
 */
#ifndef ICHNUSA_PLAYER_H
#define ICHNUSA_PLAYER_H

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

typedef struct {
    bool (*start)(const char *path);   /* passa al file; false se non riesce */
    void (*stop)(void);                /* torna al video in diretta */
    void (*pause)(void);
    void (*resume)(void);
    void (*seek)(int64_t rel_ms);      /* salta avanti (>0) o indietro (<0) */
} player_backend_t;

void player_set_backend(const player_backend_t *b);

/* crea la barra (nascosta) sopra parent */
void player_create(lv_obj_t *parent);

/* riproduce path; title = nome da mostrare. false se non parte */
bool player_start(const char *path, const char *title);
bool player_active(void);
void player_handle_key(uint32_t key);

/* da chiamare con i dati nuovi: armato -> si ferma */
void player_update(bool armed);

/* chiamata quando il player si chiude (ESC, armo, errore) */
void player_set_exit_cb(void (*cb)(void));

/* durata di un mp4 in ms dall'intestazione (moov/mvhd), -1 se non si legge */
long long player_mp4_duration_ms(const char *path);

#endif /* ICHNUSA_PLAYER_H */
