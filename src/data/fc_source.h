/*
 * Telemetria del flight controller sul VRX (MSP per INAV e Betaflight,
 * MAVLink per ArduCopter), ricevuta da wfb-ng su UDP 127.0.0.1:14560.
 */
#ifndef ICHNUSA_FC_SOURCE_H
#define ICHNUSA_FC_SOURCE_H

#include "ichnusa_data.h"

/* Avvia il thread che chiede e legge la telemetria */
void fc_source_init(void);

/* Copia in d i campi del flight controller (link radio escluso) */
void fc_source_update(ichnusa_data_t *d);

#endif /* ICHNUSA_FC_SOURCE_H */
