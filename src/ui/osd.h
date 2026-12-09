#ifndef ICHNUSA_OSD_H
#define ICHNUSA_OSD_H

#include "lvgl.h"
#include "data/ichnusa_data.h"
#include "ui/settings.h"

/* Crea tutti gli elementi dell'OSD sopra 'parent' (di solito lo schermo) */
void osd_create(lv_obj_t *parent, const ichnusa_settings_t *settings);

/* Aggiorna i valori a schermo con i dati più recenti */
void osd_update(const ichnusa_data_t *d);

#endif /* ICHNUSA_OSD_H */
