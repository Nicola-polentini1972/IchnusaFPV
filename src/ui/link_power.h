/*
 * Potenza di uscita dell'air unit da usare in questo momento.
 *
 * MODALITA PIT: con i motori disarmati la radio trasmette alla potenza minima
 * (per non disturbare gli altri piloti al campo, ai box); appena il FC dice
 * ARMATO si passa alla potenza scelta nel menu.
 *
 * Sicurezza: se la telemetria del FC si perde si tiene l'ultimo stato
 * conosciuto, così in volo la potenza non cade mai al minimo per un buco
 * di telemetria.
 */
#ifndef ICHNUSA_LINK_POWER_H
#define ICHNUSA_LINK_POWER_H

#include <stdbool.h>
#include "ui/settings.h"
#include "data/ichnusa_data.h"

/* Potenza da usare adesso in mW; 0 = potenza minima della radio (modalità pit).
 * pit_active (può essere NULL): true se la modalità pit sta abbassando la potenza. */
int link_power_target_mw(const ichnusa_settings_t *cfg, const ichnusa_data_t *d, bool *pit_active);

#endif /* ICHNUSA_LINK_POWER_H */
