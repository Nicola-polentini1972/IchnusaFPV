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
#include <stdint.h>
#include "ui/settings.h"
#include "data/ichnusa_data.h"

/* Potenza da usare adesso in mW; 0 = potenza minima della radio (modalità pit).
 * pit_active (può essere NULL): true se la modalità pit sta abbassando la potenza. */
int link_power_target_mw(const ichnusa_settings_t *cfg, const ichnusa_data_t *d, bool *pit_active);

/* POTENZA AUTO: potenza da usare adesso in mW, mai più di quella scelta nel menu.
 * Si decide sul segnale ricevuto e non sulla distanza: il segnale tiene conto
 * anche di ostacoli, antenne e inclinazione del drone, e non serve il GPS.
 *  - si sale subito al massimo se il segnale scende sotto AUTO_UP_DBM, se si
 *    perdono pacchetti o se il collegamento manca;
 *  - si scende di un gradino solo dopo AUTO_HOLD_MS di segnale sempre forte;
 *  - a ogni armo si riparte dal massimo.
 * Nei voli del 29 e 31/12 sopra -60 dBm il link adattivo teneva l'MCS più alto:
 * si risale prima di arrivarci. Se il VRX tace ci pensa l'unità aria, che torna
 * da sola al massimo (air/ichnusa-cmd).
 * Da chiamare a ogni aggiornamento dei dati; now_ms: orologio in millisecondi. */
#define AUTO_UP_DBM   (-58)
#define AUTO_DOWN_DBM (-50)
#define AUTO_HOLD_MS  5000
int link_power_auto_mw(const ichnusa_settings_t *cfg, const ichnusa_data_t *d, uint32_t now_ms);

#endif /* ICHNUSA_LINK_POWER_H */
