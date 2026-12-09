/*
 * Dati che arrivano direttamente dall'unità aria (non dal FC e non da wfb-ng):
 * la potenza di uscita reale della radio; e nell'altro verso le impostazioni
 * del menu (video, radio, registrazione, audio).
 */
#ifndef ICHNUSA_AIR_SOURCE_H
#define ICHNUSA_AIR_SOURCE_H

#include "ichnusa_data.h"

/* Avvia il thread che si collega all'unità aria */
void air_source_init(void);

/* Copia in d txpower_ok e txpower_dbm */
void air_source_update(ichnusa_data_t *d);

/* Riga di stato con le impostazioni da applicare sull'unità aria (vedi
 * ui/air_settings.h): il thread la manda una volta al secondo. */
void air_source_set_state(const char *line);

/* true se l'unità aria ha risposto OK negli ultimi 3 s (riceve i comandi) */
bool air_source_cmd_ok(void);

#endif /* ICHNUSA_AIR_SOURCE_H */
