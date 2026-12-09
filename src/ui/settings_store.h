/*
 * Salvataggio delle impostazioni su file di testo.
 *
 * Formato: una riga "chiave=valore" per impostazione, con valori leggibili
 * (canale 149, non "indice 0"), così il file si può anche correggere a mano:
 *
 *   # Ichnusa FPV - impostazioni
 *   channel=149
 *   resolution=1280x720
 *   fps=120
 *   ...
 *
 * Righe sconosciute o valori non validi vengono ignorati: resta il valore
 * predefinito. Così un file vecchio o rovinato non blocca mai l'interfaccia.
 */
#ifndef ICHNUSA_SETTINGS_STORE_H
#define ICHNUSA_SETTINGS_STORE_H

#include <stdbool.h>

#include "ui/settings.h"

/* Legge il file e aggiorna 's'. Restituisce false se il file non esiste
 * (normale al primo avvio): 's' resta com'era. */
bool settings_load(ichnusa_settings_t *s, const char *path);

/* Scrive 's' nel file. Scrive prima in "path.tmp" e poi lo rinomina,
 * così uno spegnimento a metà scrittura non lascia un file rovinato. */
bool settings_save(const ichnusa_settings_t *s, const char *path);

#endif /* ICHNUSA_SETTINGS_STORE_H */
