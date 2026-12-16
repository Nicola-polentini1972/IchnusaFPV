/*
 * Punto d'ingresso dell'interfaccia Ichnusa.
 * Questo codice è identico su PC (simulatore) e sul VRX: cambia solo chi
 * crea il display e la tastiera (sim/main.c sul PC, in futuro vrx/main.c).
 */
#ifndef ICHNUSA_UI_H
#define ICHNUSA_UI_H

#include "lvgl.h"
#include "data/ichnusa_data.h"

/* Crea OSD e menu sullo schermo attivo.
 * config_path: file delle impostazioni, letto subito e riscritto quando il menu
 * si chiude dopo una modifica. NULL = nessun salvataggio. */
void ui_init(const char *config_path);

/* RISOLUZIONE HDMI del VRX (menu VRX): true = 1280x720, false = 1920x1080.
 * Vale per il VRX, non per il modello: sul VRX la legge e la applica
 * ichnusa_pp.c (file /etc/ichnusa/hdmi-mode e riavvio di PixelPilot). */
extern bool ichnusa_hdmi_720;

/* RIAVVIA VRX (menu SISTEMA): confermato e menu chiuso (impostazioni salvate).
 * Sul VRX ichnusa_pp.c lo vede e riavvia; nel simulatore non succede niente. */
extern bool ichnusa_reboot_request;

/* Schermata di avvio: logo grande su sfondo nero, visibile per ms millisecondi,
 * poi sfuma e mostra l'OSD. Da chiamare dopo ui_init. */
void ui_show_splash(uint32_t ms);

/* Gruppo LVGL a cui collegare l'input (tastiera sul PC, tasti fisici sul VRX) */
lv_group_t *ui_input_group(void);

/* Un tasto (LV_KEY_...): va al player, al menu, o apre il menu / REC.
 * Lo chiamano la tastiera (gruppo di ui_input_group) e il simulatore (--keys). */
void ui_handle_key(uint32_t key);

/* Da chiamare quando arrivano dati nuovi */
void ui_update(const ichnusa_data_t *d);

/* Impostazioni del modello attivo (quelle che il menu sta cambiando) */
#include "ui/settings.h"
const ichnusa_settings_t *ui_settings(void);

/* Rimette il canale scelto prima (cambio canale non riuscito) e salva */
void ui_revert_channel(int channel_idx);

/* Solo l'OSD con queste impostazioni, per ridisegnare una registrazione */
void ui_init_playback(const ichnusa_settings_t *s);

#endif /* ICHNUSA_UI_H */
