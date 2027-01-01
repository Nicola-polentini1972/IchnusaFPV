#include "ui/ui.h"

#include "ui/menu.h"
#include "ui/lastpos.h"
#include "ui/osd.h"
#include "ui/settings.h"
#include "ui/models.h"
#include "ui/lang.h"
#include "ui/player.h"

#include <stdio.h>
#include <string.h>

bool ichnusa_hdmi_720;
bool ichnusa_reboot_request;

static ichnusa_settings_t settings = {
    .channel_idx = 3,     /* 161 = 5805 MHz, il canale predefinito di OpenIPC */
    .bitrate_idx = 2,
    .resolution_idx = 0, /* 720p    */
    .fps_idx = 3,        /* 120 fps */
    .show_el = {true, true, true, true, true, true, true, true},
    .show_horizon = true,
    .show_crosshair = true,
    .osd_transparency = 50,
    .text_color_idx = 0,  /* BIANCO */
    .osd_scale = 100,     /* % */
    .osd_pos = {
        [OSD_EL_LINK] = POS_TOP_LEFT,
        [OSD_EL_FLIGHT] = POS_TOP_MID,
        [OSD_EL_STATS] = POS_TOP_RIGHT,
        [OSD_EL_BATTERY] = POS_BOTTOM_LEFT,
        [OSD_EL_NAV] = POS_BOTTOM_RIGHT,
        [OSD_EL_HOME] = POS_BOTTOM_MID,
        [OSD_EL_REC] = POS_TOP_MID,   /* accanto al tempo volo, a sinistra */
        [OSD_EL_MODE] = POS_TOP_MID,  /* sotto il tempo volo */
    },
    .warn_cell_cv = 350,
    .warn_lq = 30,
    .warn_alt_idx = ICHNUSA_ALT_LIMIT_DEFAULT,
    .rec_mode = REC_OFF,
    .rec_res = 0,              /* come il video trasmesso */
    .rec_bitrate_idx = 2,      /* 20 Mbps */
    .rec_split = REC_SPLIT_1GB,
    .rec_osd_file = true,
    .rec_start = REC_START_ARM,
    .adaptive_link = true,
    .mcs = 3,
    .txpower_idx = 0,     /* 25 mW */
    .txpower_auto = false,
    .pit_mode = true,     /* potenza minima ai box */
    .mic_enabled = false,
    .mic_volume = 70,
    .audio_hdmi = true,
    .format_4_3 = false,
    .rotate180 = false,
};

static lv_group_t *group;

/* Alla chiusura del menu: salva solo i modelli cambiati, così i file
 * (sul VRX: la memoria flash) non vengono riscritti per niente. */
static void on_menu_closed(void)
{
    models_save();
}

/* Tutti i tasti arrivano a questo oggetto invisibile, che li smista:
 * a menu chiuso, INVIO apre il menu e REC (ESC: sul VRX è lo stesso tasto)
 * avvia/ferma la registrazione; a menu aperto, i tasti vanno al menu. */
static bool last_armed;   /* dall'ultimo ui_update: serve a sapere se si registra */

static lv_obj_t *osd_layer;   /* tutto l'OSD: si nasconde mentre va il player */

/* il player si è chiuso: torna l'OSD e il menu alla pagina del video */
static void on_player_exit(void)
{
    lv_obj_remove_flag(osd_layer, LV_OBJ_FLAG_HIDDEN);
    menu_resume();
}

void ui_handle_key(uint32_t key)
{
    if (player_active()) {
        player_handle_key(key);
    } else if (menu_is_open()) {
        menu_handle_key(key);
        if (player_active()) lv_obj_add_flag(osd_layer, LV_OBJ_FLAG_HIDDEN);   /* RIPRODUCI */
    } else if (key == LV_KEY_ENTER) {
        menu_open();
    } else if (key == LV_KEY_ESC) {
        rec_control_toggle(ichnusa_rec_active(&settings, last_armed));
    }
}

static void key_event_cb(lv_event_t *e)
{
    ui_handle_key(lv_event_get_key(e));
}

#ifdef ICHNUSA_HAS_LOGO
extern const lv_image_dsc_t ichnusa_logo_big;   /* src/ui/logo_img.c */
#endif

#define SPLASH_FADE_MS 600

#ifndef ICHNUSA_VERSION          /* lo passa CMake da project(... VERSION ...) */
#define ICHNUSA_VERSION "?"
#endif

/* fine dello splash: resta solo il logo (che sta sfumando) */
static void splash_end_cb(lv_timer_t *t)
{
    lv_obj_t *splash = lv_timer_get_user_data(t);
    lv_obj_set_style_bg_opa(splash, LV_OPA_TRANSP, 0);
    for (uint32_t i = 1; i < lv_obj_get_child_count(splash); i++)   /* figlio 0 = logo */
        lv_obj_add_flag(lv_obj_get_child(splash, (int32_t)i), LV_OBJ_FLAG_HIDDEN);
    /* la dissolvenza parte solo ora: se fosse programmata all'inizio
     * cancellerebbe quella d'entrata del logo (stessa animazione di opacità) */
    lv_obj_fade_out(lv_obj_get_child(splash, 0), SPLASH_FADE_MS, 0);
}

/* barra di caricamento: l'animazione chiama questa funzione con il valore 0..100 */
static void splash_bar_anim_cb(void *bar, int32_t v)
{
    lv_bar_set_value(bar, v, LV_ANIM_OFF);
    lv_obj_t *pct = lv_obj_get_user_data(bar);   /* etichetta della percentuale */
    lv_label_set_text_fmt(pct, "%d %%", (int)v);
}

void ui_show_splash(uint32_t ms)
{
    /* ultimo oggetto creato sullo schermo: sta sopra OSD e menu */
    lv_obj_t *splash = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(splash);
    lv_obj_set_size(splash, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(splash, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(splash, LV_OPA_COVER, 0);
    lv_obj_remove_flag(splash, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

#ifdef ICHNUSA_HAS_LOGO
    lv_obj_t *logo = lv_image_create(splash);
    lv_image_set_src(logo, &ichnusa_logo_big);
    /* un po' più piccolo dell'immagine (320 px): 75 %, cioè 240 px; anche
     * l'oggetto si stringe, così scritta e barra restano attaccate al logo */
    lv_image_set_scale(logo, LV_SCALE_NONE * 3 / 4);
    lv_obj_set_size(logo, ichnusa_logo_big.header.w * 3 / 4, ichnusa_logo_big.header.h * 3 / 4);
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, -30);
    lv_obj_fade_in(logo, 500, 0);
#else
    lv_obj_t *logo = lv_label_create(splash);
    lv_label_set_text(logo, "ICHNUSA FPV");
    lv_obj_set_style_text_font(logo, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(logo, lv_color_white(), 0);
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, -30);
#endif

    lv_obj_t *sub = lv_label_create(splash);
    lv_label_set_text(sub, "VRX  -  Ichnusa Digital System");
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(sub, lv_color_hex(0x8090A0), 0);
    lv_obj_align_to(sub, logo, LV_ALIGN_OUT_BOTTOM_MID, 0, 24);

    /* barra di caricamento: rossa come il logo, si riempie mentre la schermata
     * è visibile. Per ora va a tempo; sul VRX potrà seguire l'avvio vero
     * (link radio pronto, video ricevuto...). */
    lv_obj_t *bar = lv_bar_create(splash);
    lv_obj_set_size(bar, 320, 8);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x2A3038), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0xE3131B), LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 4, LV_PART_INDICATOR);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_align_to(bar, sub, LV_ALIGN_OUT_BOTTOM_MID, 0, 18);

    lv_obj_t *pct = lv_label_create(splash);
    lv_label_set_text(pct, "0 %");
    lv_obj_set_width(pct, 120);                         /* larghezza fissa: il testo */
    lv_obj_set_style_text_align(pct, LV_TEXT_ALIGN_CENTER, 0);   /* non balla */
    lv_obj_set_style_text_font(pct, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(pct, lv_color_hex(0xC0C8D0), 0);
    lv_obj_align_to(pct, bar, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
    lv_obj_set_user_data(bar, pct);

    /* versione in basso al centro */
    lv_obj_t *ver = lv_label_create(splash);
    lv_label_set_text_fmt(ver, "%s%s", T("versione "), ICHNUSA_VERSION);
    lv_obj_set_style_text_font(ver, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(ver, lv_color_hex(0x606870), 0);
    lv_obj_align(ver, LV_ALIGN_BOTTOM_MID, 0, -24);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, bar);
    lv_anim_set_exec_cb(&a, splash_bar_anim_cb);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_duration(&a, ms > 200 ? ms - 200 : ms);   /* piena poco prima di sparire */
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);

    /* dopo ms: sfondo, scritta e barra spariscono subito, sfuma solo il logo
     * (sopra l'OSD); poi la schermata si cancella da sola */
    lv_timer_t *t = lv_timer_create(splash_end_cb, ms, splash);
    lv_timer_set_repeat_count(t, 1);
    lv_obj_delete_delayed(splash, ms + SPLASH_FADE_MS);
}

void ui_init(const char *path)
{
    /* settings contiene i valori predefiniti: models_init ci mette
     * quelli del modello attivo (o li usa per il primo modello) */
    models_init(&settings, path);
    lastpos_init(path);

    lv_obj_t *scr = lv_screen_active();

    /* l'OSD in un contenitore grande quanto lo schermo: stesse posizioni, e
     * si nasconde tutto insieme durante la riproduzione di un video */
    osd_layer = lv_obj_create(scr);
    lv_obj_remove_style_all(osd_layer);
    lv_obj_set_size(osd_layer, lv_pct(100), lv_pct(100));
    lv_obj_remove_flag(osd_layer, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    osd_create(osd_layer, &settings);
    menu_create(scr, &settings);
    menu_set_close_cb(on_menu_closed);
    player_create(scr);
    player_set_exit_cb(on_player_exit);

    lv_obj_t *input = lv_obj_create(scr);
    lv_obj_remove_style_all(input);
    lv_obj_set_size(input, 0, 0);
    lv_obj_add_event_cb(input, key_event_cb, LV_EVENT_KEY, NULL);

    group = lv_group_create();
    lv_group_add_obj(group, input);
    lv_group_focus_obj(input);
}

/* Solo l'OSD, con impostazioni date (niente menu, modelli o file): serve al
 * programma che ridisegna l'OSD di una registrazione (tools/osd_render.c) */
void ui_init_playback(const ichnusa_settings_t *s)
{
    settings = *s;
    osd_create(lv_screen_active(), &settings);
}

lv_group_t *ui_input_group(void)
{
    return group;
}

const ichnusa_settings_t *ui_settings(void)
{
    return &settings;
}

void ui_revert_channel(int channel_idx)
{
    if (channel_idx < 0 || channel_idx >= ICHNUSA_CHANNEL_COUNT) return;
    settings.channel_idx = channel_idx;
    models_save();
}

void ui_update(const ichnusa_data_t *d)
{
    last_armed = d->armed;
    menu_set_armed(d->armed);
    menu_set_link(d->link_ok);
    lastpos_update(d, settings.model_name, lv_tick_get());
    player_update(d->armed);      /* armato durante la riproduzione: torna la diretta */
    osd_update(d);
}
