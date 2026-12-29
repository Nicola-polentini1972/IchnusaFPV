/*
 * File OSD per la post produzione.
 *
 * Mentre si registra (sul VRX e/o sulla SD dell'unità aria) il VRX salva in
 * DIR due file con lo stesso nome del video del VRX:
 *   ichnusa_AAAA-MM-GG_hh-mm-ss.osd.csv   i dati mostrati dall'OSD, 10 righe al secondo
 *   ichnusa_AAAA-MM-GG_hh-mm-ss.osd.conf  le impostazioni dell'OSD in quel momento
 *                                         (posizioni, colori, scala, elementi visibili)
 * Sul PC tools/osd_render.c li usa per ridisegnare lo stesso OSD come video
 * trasparente da mettere sopra la registrazione. Il .csv si apre anche con un
 * foglio di calcolo o con programmi di telemetria.
 *
 * Formato del .csv:
 *   # ichnusa-osd 1
 *   # screen=1280x720          dimensione dello schermo su cui era disegnato l'OSD
 *   t_ms,link_ok,rssi0,...     intestazione (vedi OSD_LOG_FIELDS in osd_log.c)
 *   0,1,-45,...                t_ms = millisecondi dall'inizio della registrazione
 */
#ifndef ICHNUSA_OSD_LOG_H
#define ICHNUSA_OSD_LOG_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "ui/settings.h"
#include "data/ichnusa_data.h"

/* Da chiamare a ogni aggiornamento dei dati (10 volte al secondo).
 * recording: in questo momento si registra; all'inizio apre i file nuovi, alla
 * fine li chiude. dir: cartella delle registrazioni. screen_w/h: schermo OSD. */
void osd_log_update(const ichnusa_settings_t *cfg, const ichnusa_data_t *d, bool recording,
                    uint32_t now_ms, const char *dir, int screen_w, int screen_h);

/* La registrazione è ricominciata in un file nuovo: chiude i file OSD aperti; il
 * prossimo osd_log_update ne apre altri. video: nome del file nuovo senza .mp4 (con
 * o senza cartella), o NULL per usare l'ora. */
void osd_log_restart(const char *video);

/* --- lettura (programma di montaggio sul PC) --- */

typedef struct {
    FILE    *f;
    int      screen_w, screen_h;
    int      col[64];     /* per ogni colonna del file: indice del campo, -1 = sconosciuta */
    int      ncol;
} osd_log_reader_t;

/* Apre il .csv e legge intestazione e dimensione schermo; false se non è un file OSD */
bool osd_log_open(osd_log_reader_t *r, const char *csv_path);

/* Legge la riga successiva in d (i campi mancanti restano com'erano) e il suo
 * tempo in t_ms; false a fine file */
bool osd_log_next(osd_log_reader_t *r, ichnusa_data_t *d, uint32_t *t_ms);

void osd_log_close(osd_log_reader_t *r);

#endif /* ICHNUSA_OSD_LOG_H */
