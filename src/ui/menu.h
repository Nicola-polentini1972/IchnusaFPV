#ifndef ICHNUSA_MENU_H
#define ICHNUSA_MENU_H

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "ui/settings.h"

void menu_create(lv_obj_t *parent, ichnusa_settings_t *settings);
void menu_open(void);
bool menu_is_open(void);

/* Funzione chiamata ogni volta che il menu si chiude (per salvare le impostazioni) */
void menu_set_close_cb(void (*cb)(void));

/* Riceve un tasto (LV_KEY_UP, LV_KEY_ENTER, ...) quando il menu è aperto */
void menu_handle_key(uint32_t key);

/* GESTIONE MULTIMEDIA: con il drone armato non si riproducono video */
void menu_set_armed(bool armed);

/* CERCA CANALE: con il video del drone in arrivo la misura è falsata */
void menu_set_link(bool link);

/* il player si è chiuso: il menu torna visibile alla pagina del video */
void menu_resume(void);

/* SISTEMA -> ABBINA UNITA ARIA (sul VRX: vrx/ichnusa-abbina).
 * start: avvia l'abbinamento; false se l'unità aria non è collegata.
 * status: stato dell'ultimo abbinamento, "" / "RUN <fase>" / "OK" / "ERR <motivo>".
 * Senza (simulatore) la voce dice SOLO SUL VRX. */
void menu_set_pair_backend(bool (*start)(void), void (*status)(char *buf, int n));

/* COLLEGAMENTO -> CERCA CANALE (sul VRX: vrx/ichnusa-cerca-canale).
 * start: avvia la misura; false se non parte.
 * status: "RUN" / "OK 149:2 153:0 157:1 161:0 165:3" (% occupato) / "ERR <motivo>".
 * Senza, la voce dice SOLO SUL VRX. */
void menu_set_scan_backend(bool (*start)(void), void (*status)(char *buf, int n));

/* SISTEMA -> COPIA IMPOSTAZIONI (sul VRX: vrx/ichnusa-copia).
 * start: "salva", "ripristina", "annulla" o "stato" (cerca microSD e copia); false se non parte.
 * status: "" / "RUN <OP>" / "OK <OP>" / "ERR <OP> <motivo>", OP = SALVA, RIPRISTINA, ANNULLA.
 * info: "<microSD: OK|NO|RO> <data della copia, - = nessuna, ? = non si legge> <modelli>
 *        <1 = l'ultimo ripristino si può annullare>"; "" = non si sa ancora.
 * Dopo RIPRISTINA e ANNULLA l'interfaccia riparte (3 s senza video). */
void menu_set_copy_backend(bool (*start)(const char *op), void (*status)(char *buf, int n),
                           void (*info)(char *buf, int n));

#endif /* ICHNUSA_MENU_H */
