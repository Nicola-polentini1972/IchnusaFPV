/*
 * Registrazione a mano con il tasto REC del VRX.
 *
 * Di base si registra in automatico (menu REGISTRAZIONE: all'armo o sempre).
 * Il tasto REC, a menu chiuso, cambia lo stato attuale:
 *  - se non si registra, parte; continua finché non si ripreme REC
 *    (anche dopo armo e disarmo);
 *  - se si registra, si ferma; se era partita in automatico, riparte da sola
 *    al prossimo cambio (per esempio al prossimo armo).
 * Con REGISTRA SU = SPENTA il tasto registra sul VRX.
 */
#ifndef ICHNUSA_REC_CONTROL_H
#define ICHNUSA_REC_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

/* Stato voluto dalla registrazione automatica -> stato effettivo */
bool rec_control_apply(bool auto_active);

/* Il tasto REC è stato premuto; active_now = si sta registrando adesso */
void rec_control_toggle(bool active_now);

/* true se la registrazione è stata avviata col tasto */
bool rec_control_forced_on(void);

/* Il video sta entrando davvero nella registrazione? Lo dice PixelPilot quando
 * si registra sul VRX. Senza questa notizia (simulatore, solo SD dell'unità
 * aria) il tempo conta dal comando. */
typedef enum { REC_WRITING_UNKNOWN, REC_WRITING_NO, REC_WRITING_YES } rec_writing_t;
void rec_control_set_writing(rec_writing_t w);
rec_writing_t rec_control_writing(void);

/* Secondi registrati finora (0 se non si registra). Da chiamare a ogni
 * aggiornamento dell'OSD: mentre il video non entra nel file il tempo sta fermo. */
uint32_t rec_control_seconds(bool recording, uint32_t now_ms);

#endif /* ICHNUSA_REC_CONTROL_H */
