/*
 * Modelli: un profilo di impostazioni per ogni drone (fino a MODELS_MAX).
 *
 * Le impostazioni "vive" (quelle che OSD e menu usano) sono sempre quelle
 * del modello attivo. Cambiare modello le sostituisce tutte in un colpo.
 *
 * File (accanto al file di configurazione, es. ichnusa.conf):
 *   ichnusa.conf          quale modello è attivo   (active_model=2)
 *                         e la lingua              (language=en)
 *   ichnusa.model1.conf   impostazioni del modello 1
 *   ichnusa.model2.conf   impostazioni del modello 2  ...
 * Un vecchio ichnusa.conf con le impostazioni dentro diventa il modello 1.
 */
#ifndef ICHNUSA_MODELS_H
#define ICHNUSA_MODELS_H

#include <stdbool.h>
#include "ui/settings.h"

#define MODELS_MAX 8

/* Legge tutti i modelli e mette in *live quelle del modello attivo.
 * *live deve contenere i valori predefiniti (usati per i modelli nuovi).
 * config_path NULL = modelli solo in memoria, niente file. */
void models_init(ichnusa_settings_t *live, const char *config_path);

/* Salva su file solo ciò che è cambiato (da chiamare alla chiusura del menu) */
void models_save(void);

int  models_count(void);       /* quanti modelli esistono          */
int  models_position(void);    /* posizione del modello attivo, 1 ... models_count() */

void models_switch(int dir);   /* passa al modello precedente (-1) o successivo (+1) */
bool models_add(void);         /* nuovo modello, copia di quello attivo; false se pieno */
bool models_delete_active(void); /* elimina il modello attivo; false se è l'ultimo */

/* ELIMINA MODELLO sceglie quale: k = posto del modello (0 ... MODELS_MAX-1) */
int  models_active_slot(void);              /* posto del modello attivo */
int  models_next_slot(int k, int dir);      /* modello esistente dopo (+1) / prima (-1) di k */
const char *models_name(int k);             /* nome (con spazi in fondo); "" se non esiste */
bool models_delete(int k);                  /* elimina il modello k; false se è l'ultimo */

#endif /* ICHNUSA_MODELS_H */
