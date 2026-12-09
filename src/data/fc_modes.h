/*
 * Modi di volo dei diversi flight controller (Betaflight, INAV, ArduCopter).
 *
 * Betaflight e INAV (MSP) mandano già i nomi dei modi attivi.
 * ArduCopter (MAVLink) manda invece un numero nel messaggio HEARTBEAT
 * (campo custom_mode): qui lo si traduce nel nome da mostrare nell'OSD.
 */
#ifndef ICHNUSA_FC_MODES_H
#define ICHNUSA_FC_MODES_H

#include <stdint.h>

/* Nome del modo ArduCopter dato il custom_mode del HEARTBEAT MAVLink.
 * Numero sconosciuto: "MODO n" scritto in buf (almeno 16 caratteri). */
const char *ichnusa_arducopter_mode_name(uint32_t custom_mode, char *buf, int n);

/* Tipo di modo, per il colore nell'OSD */
typedef enum {
    FC_MODE_NORMAL,     /* pilotato a mano: ACRO, ANGLE, STABILIZE...        bianco */
    FC_MODE_ASSISTED,   /* il drone fa qualcosa da solo: RTH, RTL, LOITER...  giallo */
    FC_MODE_DANGER,     /* emergenza: FAILSAFE, TURTLE...                     rosso  */
} fc_mode_kind_t;

/* Riconosce i nomi di tutti e tre i flight controller */
fc_mode_kind_t ichnusa_mode_kind(const char *name);

#endif /* ICHNUSA_FC_MODES_H */
