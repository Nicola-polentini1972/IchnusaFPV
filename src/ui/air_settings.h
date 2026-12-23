/*
 * Impostazioni del menu da applicare sull'unità aria.
 *
 * Costruisce la riga di stato che il VRX manda ogni secondo all'unità aria
 * (air/ichnusa-cmd), per esempio:
 *   S size=1920x1080 fps=60 exp=16 bitrate=8000 txmbm=2000 pit=1 mcs=3 alink=1 recair=1 rec=0 mic=0 vol=50 ch=161 dis=1 rot=0
 *
 * Video, radio, registrazione e audio si mandano solo a menu chiuso: mentre si
 * scorrono i valori con SINISTRA/DESTRA l'unità aria non deve ricostruire il
 * video a ogni passo. Pit e avvio/pausa della registrazione invece sono
 * immediati (dipendono da ARMATO / DISARMATO).
 */
#ifndef ICHNUSA_AIR_SETTINGS_H
#define ICHNUSA_AIR_SETTINGS_H

#include <stdbool.h>
#include "ui/settings.h"
#include "data/ichnusa_data.h"

/* Scrive in buf la riga di stato (senza a capo). menu_open: il menu è aperto. */
void air_settings_line(char *buf, int n, const ichnusa_settings_t *cfg,
                       const ichnusa_data_t *d, bool menu_open);

/* potenza in mW -> mBm (centesimi di dBm), come vuole "iw set txpower" */
int air_mw_to_mbm(int mw);

#endif /* ICHNUSA_AIR_SETTINGS_H */
