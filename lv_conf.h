/*
 * Configurazione LVGL per Ichnusa UI.
 * Tutto ciò che non è definito qui prende il valore predefinito di LVGL
 * (vedi lvgl/src/lv_conf_internal.h).
 */
#ifndef LV_CONF_H
#define LV_CONF_H

/* 32 bit con trasparenza: l'OSD sul VRX verrà disegnato sopra il video */
#define LV_COLOR_DEPTH 32

/* Memoria: usa malloc/free della libreria C (sia su PC sia su Linux del VRX) */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB

/* Nessun sistema operativo/thread: un solo ciclo principale */
#define LV_USE_OS LV_OS_NONE

/* Driver SDL2 per il simulatore su PC (sul VRX useremo DRM o framebuffer) */
#ifdef ICHNUSA_SIM
#define LV_USE_SDL 1
#define LV_SDL_INCLUDE_PATH <SDL2/SDL.h>
#define LV_SDL_RENDER_MODE LV_DISPLAY_RENDER_MODE_DIRECT
#define LV_SDL_BUF_COUNT 1
#define LV_SDL_FULLSCREEN 0
#define LV_SDL_DIRECT_EXIT 1
#endif

/* Font usati dall'OSD: SCALA OSD (50 ... 150 %) sceglie per ogni scritta il font
 * più vicino alla misura giusta tra questi (vedi osd.c, font_for) */
#define LV_FONT_MONTSERRAT_10 1
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_22 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_26 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_30 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_FONT_MONTSERRAT_34 1
#define LV_FONT_MONTSERRAT_36 1
#define LV_FONT_MONTSERRAT_38 1
#define LV_FONT_MONTSERRAT_40 1
#define LV_FONT_MONTSERRAT_42 1
#define LV_FONT_MONTSERRAT_44 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_DEFAULT &lv_font_montserrat_20

/* Codice QR della pagina ULTIMA POSIZIONE */
#define LV_USE_QRCODE 1

/* Cattura dello schermo in un'immagine (usata da: ichnusa-sim --shot) */
#define LV_USE_SNAPSHOT 1

/* Log di LVGL su console, utile per il debug */
#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1

#endif /* LV_CONF_H */
