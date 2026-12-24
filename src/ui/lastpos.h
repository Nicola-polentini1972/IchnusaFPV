/*
 * ULTIMA POSIZIONE: dove si trovava il drone l'ultima volta che si è sentito.
 *
 * Si registra da armato, con il GPS agganciato, e si continua dopo il disarmo
 * finché la telemetria non si interrompe (un drone caduto si disarma, ma dice
 * ancora dov'è). Un posto per volo, gli ultimi LASTPOS_MAX: se si accende un
 * altro drone per cercare il primo, la posizione del primo resta.
 *
 * Il file (<impostazioni>.posizioni) si scrive in un thread, ogni 10 s in volo
 * e subito quando il segnale cade o il drone si disarma: si può spegnere il VRX.
 */
#ifndef ICHNUSA_LASTPOS_H
#define ICHNUSA_LASTPOS_H

#include <stdbool.h>
#include <stdint.h>

#include "data/ichnusa_data.h"

#define LASTPOS_MAX 5
#define LASTPOS_NAME 16

typedef struct {
    int32_t lat_e7, lon_e7;      /* gradi * 10^7 */
    int alt_m;                   /* altezza sul punto di decollo */
    bool home_ok;                /* distanza e direzione valide */
    int dist_m;                  /* dal punto di decollo */
    int bearing;                 /* dal decollo verso il drone, 0 = nord, 90 = est */
    int speed_kmh, course;       /* come si muoveva (rotta GPS) */
    int max_dist_m;              /* la più lontana del volo */
    char name[LASTPOS_NAME];     /* modello Ichnusa */
    bool session;                /* di questa accensione: when_ms è valido */
    uint32_t when_ms;            /* quando è arrivata */
} lastpos_t;

/* config_path: file delle impostazioni, NULL = niente file */
void lastpos_init(const char *config_path);
void lastpos_update(const ichnusa_data_t *d, const char *model_name, uint32_t now_ms);

int lastpos_count(void);
/* 0 = la più recente; false se non c'è */
bool lastpos_get(int i, lastpos_t *p);
/* posizione del volo in corso (o appena finito), per l'OSD; false se non c'è */
bool lastpos_current(lastpos_t *p);

/* Plus Code (Open Location Code) di 11 cifre, circa 3 x 3 m: "8FHJ6QC9+4VX".
 * Si scrive nella ricerca di Google Maps. n >= 13 */
void lastpos_plus_code(int32_t lat_e7, int32_t lon_e7, char *buf, int n);

/* punto cardinale in italiano (chiave per T()): 0 -> "NORD", 45 -> "NORD-EST" */
const char *lastpos_compass(int degrees);

#endif /* ICHNUSA_LASTPOS_H */
