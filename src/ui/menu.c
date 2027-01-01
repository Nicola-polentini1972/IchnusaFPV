/*
 * Menu impostazioni, pensato per pochi tasti fisici (come sul VRX):
 *   SU / GIU          scegli la voce
 *   SINISTRA / DESTRA cambia il valore
 *   INVIO             apre un sottomenu / conferma (su ESCI o INDIETRO esce)
 *   ESC               torna indietro di una pagina, o chiude
 *
 * Il menu è fatto di pagine divise per categoria; ogni pagina è una tabella
 * di voci. Le pagine si possono annidare (OSD -> ELEMENTI VISIBILI): una pila
 * ricorda da dove si è arrivati, così INDIETRO torna alla pagina giusta.
 *
 *   IMPOSTAZIONI
 *     UNITA ARIA     ciò che si imposta sull'unità aria
 *       VIDEO          risoluzione, fps, esposizione
 *       COLLEGAMENTO   canale (e CERCA CANALE: quanto sono occupati), potenza (mW), modalità pit, link adattivo, MCS (solo senza link adattivo), bitrate
 *       MICROFONO      microfono unità aria, volume
 *     VRX            ciò che fa il ricevitore
 *       OSD            trasparenza, colore, dimensione,
 *                      ELEMENTI VISIBILI, POSIZIONE ELEMENTI
 *       ALLARMI        batteria, segnale, altezza
 *       AUDIO SU HDMI
 *     REGISTRAZIONE  SD unità aria / VRX / entrambi, avvio, bitrate, file
 *     GESTIONE MULTIMEDIA  registrazioni del VRX e video della SD dell'unità
 *                    aria: elenco (scorre con SU/GIU); INVIO apre il video:
 *                    DIMENSIONE, DURATA, RIPRODUCI (solo VRX, player.c), CANCELLA
 *     ULTIMA POSIZIONE  dove si è sentito il drone l'ultima volta (ui/lastpos.c)
 *     SISTEMA        vale per tutte e due le parti
 *       MODELLI        un profilo per drone: scegli, rinomina, nuovo, elimina
 *       LINGUA / LANGUAGE
 *       ABBINA UNITA ARIA  chiave nuova per VRX e unità aria (vrx/ichnusa-abbina)
 *
 * Tipi di voce:
 *   - valore:        'change' + 'value_text'      (si cambia con sinistra/destra)
 *   - sola lettura:  solo 'value_text'            (saltata dalla navigazione)
 *   - sottomenu:     'subpage' >= 0               (INVIO apre la pagina)
 *   - uscita:        nessuna funzione, subpage -1 (ESCI / INDIETRO)
 *   - azione:        'change' che agisce solo con INVIO (NUOVO, ELIMINA)
 */
#include "ui/menu.h"
#include "ui/ui.h"

#ifndef ICHNUSA_VERSION          /* lo passa CMake da project(... VERSION ...) */
#define ICHNUSA_VERSION "?"
#endif

#include "ui/models.h"
#include "ui/lang.h"
#include "ui/media.h"
#include "ui/player.h"
#include "ui/lastpos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

#define COL_SEL lv_color_hex(0x2F7DF6)
#define MENU_HINT LV_SYMBOL_UP LV_SYMBOL_DOWN " scegli    " LV_SYMBOL_LEFT LV_SYMBOL_RIGHT " cambia    REC indietro"
#define FILES_HINT LV_SYMBOL_UP LV_SYMBOL_DOWN " scegli    INVIO apri    REC indietro"

typedef struct {
    const char *name;
    void (*change)(int dir);              /* dir = -1 sinistra, +1 destra */
    void (*value_text)(char *buf, int n); /* scrive il valore attuale     */
    bool (*value_color)(lv_color_t *c);   /* facoltativo: colore del valore */
    int subpage;                          /* pagina da aprire con INVIO, -1 = nessuna */
} menu_item_t;

typedef struct {
    const char *title;
    const menu_item_t *items;
    int count;
} menu_page_t;

static ichnusa_settings_t *cfg;
static lv_obj_t *panel;
static lv_obj_t *title_lbl;
static lv_obj_t *hint_lbl;   /* suggerimenti sui tasti, in fondo */
static lv_obj_t *logo_img;   /* logo in cima alla pagina principale (se presente) */

#ifdef ICHNUSA_HAS_LOGO
extern const lv_image_dsc_t ichnusa_logo;   /* src/ui/logo_img.c */
#endif
static lv_obj_t **row_obj, **name_lbl, **value_lbl;
static int selected;
static int page;          /* pagina mostrata */

/* pila delle pagine aperte prima di quella attuale, con la voce selezionata */
#define MAX_DEPTH 6
static struct { int page, sel; } stack[MAX_DEPTH];
static int depth;
static void (*close_cb)(void);

/* --- funzioni per ogni voce --------------------------------------------- */

static int wrap(int v, int count)
{
    return (v % count + count) % count;
}

static void ch_change(int dir) { cfg->channel_idx = wrap(cfg->channel_idx + dir, ICHNUSA_CHANNEL_COUNT); }
static void ch_text(char *b, int n)
{
    snprintf(b, n, "%d  (%d MHz)", ICHNUSA_CHANNELS[cfg->channel_idx][0], ICHNUSA_CHANNELS[cfg->channel_idx][1]);
}

static void br_change(int dir) { cfg->bitrate_idx = wrap(cfg->bitrate_idx + dir, ICHNUSA_BITRATE_COUNT); }
static void br_text(char *b, int n)
{
    /* con il link adattivo il bitrate scelto è il massimo, non un valore fisso */
    snprintf(b, n, "%s%d Mbps", cfg->adaptive_link ? "MAX " : "", ICHNUSA_BITRATES[cfg->bitrate_idx]);
}
/* potenza di uscita: si ferma agli estremi (non ricomincia da capo, per non
 * passare di colpo da 25 a 1000 mW) */
static void pwr_change(int dir)
{
    int i = cfg->txpower_idx + dir;
    if (i < 0) i = 0;
    if (i >= ICHNUSA_TXPOWER_COUNT) i = ICHNUSA_TXPOWER_COUNT - 1;
    cfg->txpower_idx = i;
}
static void pwr_text(char *b, int n)
{
    int mw = ICHNUSA_TXPOWERS_MW[cfg->txpower_idx];
    /* "!" = sopra il limite di legge UE per i 5,8 GHz. Potenza fissa anche con
     * il link adattivo: sull'unità aria alink non la tocca (allow_set_power=0) */
    snprintf(b, n, "%s%d mW%s", cfg->txpower_auto ? "MAX " : "", mw, mw > ICHNUSA_TXPOWER_LEGAL_MW ? "  !" : "");
}

/* potenza automatica: segue il segnale ricevuto, POTENZA è il massimo (link_power.h) */
static void pauto_change(int dir) { (void)dir; cfg->txpower_auto = !cfg->txpower_auto; }
static void pauto_text(char *b, int n) { snprintf(b, n, "%s", cfg->txpower_auto ? T("SI") : "NO"); }

/* modalità pit: potenza minima con i motori disarmati */
static void pit_change(int dir) { (void)dir; cfg->pit_mode = !cfg->pit_mode; }
static void pit_text(char *b, int n) { snprintf(b, n, "%s", cfg->pit_mode ? T("SI") : "NO"); }


/* camera montata capovolta: l'unità aria ruota l'immagine prima di comprimerla */
static void fmt_change(int dir) { (void)dir; cfg->format_4_3 = !cfg->format_4_3; }
static void fmt_text(char *b, int n) { snprintf(b, n, "%s", cfg->format_4_3 ? "4:3" : "16:9"); }
static void rot_change(int dir) { (void)dir; cfg->rotate180 = !cfg->rotate180; }
static void rot_text(char *b, int n) { snprintf(b, n, "%s", cfg->rotate180 ? T("SI") : "NO"); }

static void al_change(int dir) { (void)dir; cfg->adaptive_link = !cfg->adaptive_link; }
static void al_text(char *b, int n) { snprintf(b, n, "%s", cfg->adaptive_link ? T("SI") : "NO"); }

/* MCS fisso: si sceglie solo con il link adattivo spento, altrimenti lo decide lui */
static void mcs_change(int dir)
{
    if (cfg->adaptive_link) return;
    cfg->mcs = wrap(cfg->mcs + dir, ICHNUSA_MCS_MAX + 1);
}
static void mcs_text(char *b, int n)
{
    if (cfg->adaptive_link) snprintf(b, n, "AUTO");
    else snprintf(b, n, "MCS %d", cfg->mcs);
}

/* Quanti valori di ICHNUSA_FPS sono ammessi alla risoluzione scelta
 * (la tabella fps è in ordine crescente). */
static int fps_allowed(void)
{
    int max = ICHNUSA_RESOLUTIONS[cfg->resolution_idx].max_fps;
    int count = 0;
    while (count < ICHNUSA_FPS_COUNT && ICHNUSA_FPS[count] <= max) count++;
    return count;
}

static void res_change(int dir)
{
    cfg->resolution_idx = wrap(cfg->resolution_idx + dir, ICHNUSA_RESOLUTION_COUNT);
    /* es. 720p120 -> 1080p: gli fps scendono al massimo consentito (90) */
    int allowed = fps_allowed();
    if (cfg->fps_idx >= allowed) cfg->fps_idx = allowed - 1;
}
static void res_text(char *b, int n)
{
    int v = ichnusa_video_resolution_idx(cfg);
    const ichnusa_resolution_t *r = &ICHNUSA_RESOLUTIONS[v];
    /* ridotta: la camera non regge anche la SD a questi fps */
    if (v != cfg->resolution_idx) snprintf(b, n, "%s (SD %s)", r->name, ICHNUSA_RESOLUTIONS[ichnusa_rec_resolution_idx(cfg)].name);
    else snprintf(b, n, "%dx%d", r->width, r->height);
}

static void fps_change(int dir) { cfg->fps_idx = wrap(cfg->fps_idx + dir, fps_allowed()); }
static void fps_text(char *b, int n) { snprintf(b, n, "%d fps", ICHNUSA_FPS[cfg->fps_idx]); }

/* sola lettura: segue gli fps (vedi ichnusa_max_exposure_us in settings.h) */
static void exp_text(char *b, int n)
{
    int tenths_ms = (ichnusa_max_exposure_us(cfg) + 50) / 100; /* arrotondato a 0.1 ms */
    snprintf(b, n, "1/%d s  (%d.%d ms)  AUTO", ICHNUSA_FPS[cfg->fps_idx], tenths_ms / 10, tenths_ms % 10);
}

static void hz_change(int dir) { (void)dir; cfg->show_horizon = !cfg->show_horizon; }
static void hz_text(char *b, int n) { snprintf(b, n, "%s", cfg->show_horizon ? T("SI") : "NO"); }

static void ch_vis_change(int dir) { (void)dir; cfg->show_crosshair = !cfg->show_crosshair; }
static void ch_vis_text(char *b, int n) { snprintf(b, n, "%s", cfg->show_crosshair ? T("SI") : "NO"); }

static void tr_change(int dir)
{
    cfg->osd_transparency = wrap(cfg->osd_transparency / 25 + dir, 5) * 25; /* 0,25,50,75,100 */
}
static void tr_text(char *b, int n) { snprintf(b, n, "%d %%", cfg->osd_transparency); }

static void tc_change(int dir) { cfg->text_color_idx = wrap(cfg->text_color_idx + dir, ICHNUSA_TEXT_COLOR_COUNT); }
static void tc_text(char *b, int n) { snprintf(b, n, "%s", T(ICHNUSA_TEXT_COLORS[cfg->text_color_idx].name)); }
/* il nome del colore è scritto in quel colore, così si vede subito */
static bool tc_color(lv_color_t *c)
{
    *c = lv_color_hex(ICHNUSA_TEXT_COLORS[cfg->text_color_idx].rgb);
    return true;
}

/* SCALA OSD: si ferma ai limiti invece di fare il giro (da 150 % a 50 % sarebbe un salto) */
static void sz_change(int dir)
{
    int v = cfg->osd_scale + dir * ICHNUSA_OSD_SCALE_STEP;
    if (v >= ICHNUSA_OSD_SCALE_MIN && v <= ICHNUSA_OSD_SCALE_MAX) cfg->osd_scale = v;
}
static void sz_text(char *b, int n) { snprintf(b, n, "%d %%", cfg->osd_scale); }
static void st_change(int dir) { cfg->osd_style = wrap(cfg->osd_style + dir, OSD_STYLE_COUNT); }
static void st_text(char *b, int n) { snprintf(b, n, "%s", T(ICHNUSA_OSD_STYLE_NAMES[cfg->osd_style])); }

static void rec_change(int dir) { cfg->rec_mode = wrap(cfg->rec_mode + dir, REC_MODE_COUNT); }
static void rec_text(char *b, int n) { snprintf(b, n, "%s", T(ICHNUSA_REC_MODE_NAMES[cfg->rec_mode])); }
static void rs_change(int dir) { cfg->rec_start = wrap(cfg->rec_start + dir, REC_START_COUNT); }
static void rs_text(char *b, int n) { snprintf(b, n, "%s", T(ICHNUSA_REC_START_NAMES[cfg->rec_start])); }
/* RISOLUZIONE SD ARIA: come il video trasmesso, o sua. Si saltano quelle che
 * agli fps scelti la camera non fa; se gli fps cambiano dopo, si mostra quella usata */
static void rrs_change(int dir)
{
    int v = cfg->rec_res;
    do v = wrap(v + dir, ICHNUSA_RESOLUTION_COUNT + 1);
    while (v > 0 && ICHNUSA_FPS[cfg->fps_idx] > ICHNUSA_RESOLUTIONS[v - 1].max_fps);
    cfg->rec_res = v;
}
static void rrs_text(char *b, int n)
{
    int r = ichnusa_rec_resolution_idx(cfg);
    if (cfg->rec_res == 0 && r == ichnusa_video_resolution_idx(cfg)) snprintf(b, n, "%s", T("COME VIDEO"));
    else if (r != cfg->rec_res - 1) snprintf(b, n, "%s (%d FPS)", ICHNUSA_RESOLUTIONS[r].name, ICHNUSA_FPS[cfg->fps_idx]);
    else snprintf(b, n, "%s", ICHNUSA_RESOLUTIONS[r].name);
}
/* bitrate della SD aria: si ferma agli estremi */
static void rbr_change(int dir)
{
    int v = cfg->rec_bitrate_idx + dir;
    if (v >= 0 && v < ICHNUSA_REC_BITRATE_COUNT) cfg->rec_bitrate_idx = v;
}
static void rbr_text(char *b, int n) { snprintf(b, n, "%d Mbps", ICHNUSA_REC_BITRATES[cfg->rec_bitrate_idx]); }
/* DIVIDI FILE SD: mostra anche i minuti che corrispondono al bitrate scelto */
static void rsp_change(int dir) { cfg->rec_split = wrap(cfg->rec_split + dir, REC_SPLIT_COUNT); }
static void rsp_text(char *b, int n)
{
    if (cfg->rec_split == REC_SPLIT_1MIN) { snprintf(b, n, "%s", T("1 MINUTO")); return; }
    snprintf(b, n, "%s (%d MIN)", ICHNUSA_REC_SPLIT_NAMES[cfg->rec_split],
             ichnusa_rec_split_min(cfg->rec_split, ICHNUSA_REC_BITRATES[cfg->rec_bitrate_idx]));
}
/* FILE OSD: i dati dell'OSD accanto ai video, per rifare l'OSD nel montaggio */
static void osdf_change(int dir) { (void)dir; cfg->rec_osd_file = !cfg->rec_osd_file; }
static void osdf_text(char *b, int n) { snprintf(b, n, "%s", cfg->rec_osd_file ? T("SI") : "NO"); }
/* grigio se la SD aria non registra: il valore non si usa */
static bool rbr_color(lv_color_t *c)
{
    if (ichnusa_rec_air(cfg)) return false;
    *c = lv_color_hex(0x808080);
    return true;
}

/* --- audio: microfono dell'unità aria --- */
static void mic_change(int dir) { (void)dir; cfg->mic_enabled = !cfg->mic_enabled; }
static void mic_text(char *b, int n)
{
    if (!cfg->mic_enabled) snprintf(b, n, "%s", T("SPENTO"));
    else if (cfg->rec_mode == REC_OFF) snprintf(b, n, "%s", T("CON REC (REC SPENTA)"));
    else snprintf(b, n, "%s", T("CON REC"));
}
/* giallo se acceso ma la registrazione è spenta: non partirebbe mai */
static bool mic_color(lv_color_t *c)
{
    if (!cfg->mic_enabled || cfg->rec_mode != REC_OFF) return false;
    *c = lv_color_hex(0xFFC107);
    return true;
}
static void vol_change(int dir)
{
    cfg->mic_volume += dir * 10;
    if (cfg->mic_volume < 0) cfg->mic_volume = 0;
    if (cfg->mic_volume > 100) cfg->mic_volume = 100;
}
static void vol_text(char *b, int n) { snprintf(b, n, "%d %%", cfg->mic_volume); }
static void hdmi_change(int dir) { (void)dir; cfg->audio_hdmi = !cfg->audio_hdmi; }
static void hdmi_text(char *b, int n) { snprintf(b, n, "%s", cfg->audio_hdmi ? T("SI") : "NO"); }
/* risoluzione dell'uscita HDMI: si applica a menu chiuso, PixelPilot riparte (~3 s senza video) */
static void hres_change(int dir) { (void)dir; ichnusa_hdmi_720 = !ichnusa_hdmi_720; }
static void hres_text(char *b, int n) { snprintf(b, n, "%s", ichnusa_hdmi_720 ? "720p" : "1080p"); }

/* righe informative: cosa succede con la scelta attuale */
/* la SD aria registra il video senza OSD: i dati per rimetterlo nel montaggio
 * ci sono solo con FILE OSD acceso */
static void rec_air_text(char *b, int n)
{
    snprintf(b, n, "%s", !ichnusa_rec_air(cfg) ? "NO" : cfg->rec_osd_file ? T("SI (OSD A PARTE)") : T("SI (SENZA OSD)"));
}
/* Registrazioni del VRX: lo script di avvio sceglie la cartella (microSD del
 * VRX se c'è, altrimenti memoria interna) e la passa in ICHNUSA_DVR_DIR;
 * ICHNUSA_DVR_SD=1 se è la microSD. Ritorna i MB liberi, -1 se non si sa. */
static long long dvr_free_mb(void)
{
    const char *dir = getenv("ICHNUSA_DVR_DIR");
    if (!dir || !*dir) return -1;
#ifdef _WIN32
    ULARGE_INTEGER avail;
    if (!GetDiskFreeSpaceExA(dir, &avail, NULL, NULL)) return -1;
    return (long long)(avail.QuadPart / (1024 * 1024));
#else
    struct statvfs v;
    if (statvfs(dir, &v) != 0) return -1;
    return (long long)v.f_bavail * (long long)v.f_frsize / (1024 * 1024);
#endif
}
static bool dvr_on_sd(void)
{
    const char *s = getenv("ICHNUSA_DVR_SD");
    return s && strcmp(s, "1") == 0;
}
static void rec_vrx_text(char *b, int n)
{
    if (!ichnusa_rec_vrx(cfg)) { snprintf(b, n, "NO"); return; }
    const char *where = dvr_on_sd() ? T("MICROSD") : T("INTERNA");
    long long mb = dvr_free_mb();
    if (mb < 0) snprintf(b, n, "%s", where);
    else if (mb < 10 * 1024) snprintf(b, n, "%s  %.1f GB %s", where, mb / 1024.0, T("LIBERI"));
    else snprintf(b, n, "%s  %lld GB %s", where, mb / 1024, T("LIBERI"));
}
/* giallo sotto 1 GB libero: circa 15 minuti di registrazione del VRX */
static bool rec_vrx_color(lv_color_t *c)
{
    if (!ichnusa_rec_vrx(cfg)) return false;
    long long mb = dvr_free_mb();
    if (mb < 0 || mb >= 1024) return false;
    *c = lv_color_hex(0xFFC107);
    return true;
}

/* segnale debole: SPENTO, 10 ... 90 % di qualità link (LQ) */
static void lq_change(int dir)
{
    /* si ferma agli estremi (come la batteria): non si spegne per sbaglio da 90 */
    cfg->warn_lq += dir * 10;
    if (cfg->warn_lq < 0) cfg->warn_lq = 0;
    if (cfg->warn_lq > 90) cfg->warn_lq = 90;
}
static void lq_text(char *b, int n)
{
    if (cfg->warn_lq == 0) snprintf(b, n, "%s", T("SPENTO"));
    else snprintf(b, n, "LQ < %d %%", cfg->warn_lq);
}

/* altezza massima: si ferma agli estremi */
static void alt_change(int dir)
{
    int i = cfg->warn_alt_idx + dir;
    if (i >= 0 && i < ICHNUSA_ALT_LIMIT_COUNT) cfg->warn_alt_idx = i;
}
static void alt_text(char *b, int n)
{
    int m = ICHNUSA_ALT_LIMITS[cfg->warn_alt_idx];
    if (m == 0) snprintf(b, n, "%s", T("SPENTO"));
    else snprintf(b, n, "%d m", m);
}

static void bat_change(int dir)
{
    cfg->warn_cell_cv += dir * 5;
    if (cfg->warn_cell_cv < 320) cfg->warn_cell_cv = 320;
    if (cfg->warn_cell_cv > 380) cfg->warn_cell_cv = 380;
}
static void bat_text(char *b, int n)
{
    snprintf(b, n, T("%d.%02d V/cella"), cfg->warn_cell_cv / 100, cfg->warn_cell_cv % 100);
}

/* --- posizione dei riquadri OSD: una coppia di funzioni per elemento --- */
#define POS_FUNCS(EL)                                                                         \
    static void pos_change_##EL(int dir)                                                      \
    {                                                                                         \
        cfg->osd_pos[EL] = wrap(cfg->osd_pos[EL] + dir, ICHNUSA_OSD_POS_COUNT);               \
    }                                                                                         \
    static void pos_text_##EL(char *b, int n) { snprintf(b, n, "%s", T(ICHNUSA_OSD_POS_NAMES[cfg->osd_pos[EL]])); }
POS_FUNCS(OSD_EL_LINK)
POS_FUNCS(OSD_EL_FLIGHT)
POS_FUNCS(OSD_EL_STATS)
POS_FUNCS(OSD_EL_BATTERY)
POS_FUNCS(OSD_EL_NAV)
POS_FUNCS(OSD_EL_HOME)
POS_FUNCS(OSD_EL_REC)
POS_FUNCS(OSD_EL_MODE)

/* --- visibilità dei riquadri OSD: una coppia di funzioni per elemento --- */
#define SHOW_FUNCS(EL)                                                                        \
    static void show_change_##EL(int dir) { (void)dir; cfg->show_el[EL] = !cfg->show_el[EL]; } \
    static void show_text_##EL(char *b, int n) { snprintf(b, n, "%s", cfg->show_el[EL] ? T("SI") : "NO"); }
SHOW_FUNCS(OSD_EL_LINK)
SHOW_FUNCS(OSD_EL_FLIGHT)
SHOW_FUNCS(OSD_EL_STATS)
SHOW_FUNCS(OSD_EL_BATTERY)
SHOW_FUNCS(OSD_EL_NAV)
SHOW_FUNCS(OSD_EL_HOME)
SHOW_FUNCS(OSD_EL_REC)
SHOW_FUNCS(OSD_EL_MODE)

enum { PAGE_MAIN, PAGE_AIR, PAGE_VRX, PAGE_SYSTEM, PAGE_VIDEO, PAGE_LINK, PAGE_OSD, PAGE_VISIBLE, PAGE_VISIBLE2, PAGE_POSITIONS, PAGE_ALARMS, PAGE_RECORD, PAGE_AUDIO,
       PAGE_MODELS, PAGE_RENAME, PAGE_MEDIA, PAGE_FILES_VRX, PAGE_FILES_AIR, PAGE_FILE, PAGE_SCAN, PAGE_POS, PAGE_COPY };

/* --- modelli: un profilo di impostazioni per ogni drone (ui/models.c) --- */
static bool del_pending;      /* ELIMINA premuto una volta: aspetta la conferma */
static int  del_target = -1;  /* modello da eliminare scelto con sinistra/destra; -1 = l'attivo */
static bool reboot_pending;   /* RIAVVIA VRX premuto una volta: aspetta la conferma */
static bool pair_pending;     /* ABBINA UNITA ARIA premuto una volta: aspetta la conferma */
static void menu_close(void);
static int name_cursor;       /* RINOMINA: posizione del carattere in modifica  */

/* lunghezza del nome senza gli spazi in fondo (durante RINOMINA il nome ne ha) */
static int name_len(void)
{
    int n = (int)strlen(cfg->model_name);
    while (n > 0 && cfg->model_name[n - 1] == ' ') n--;
    return n;
}

static void models_menu_text(char *b, int n) { snprintf(b, n, "%.*s", name_len(), cfg->model_name); }

static void model_change(int dir) { models_switch(dir); }
static void model_text(char *b, int n)
{
    snprintf(b, n, "%.*s  (%d/%d)", name_len(), cfg->model_name, models_position(), models_count());
}

static void new_change(int dir) { if (dir > 0) models_add(); }
static void new_text(char *b, int n)
{
    snprintf(b, n, "%s", T(models_count() < MODELS_MAX ? "INVIO" : "MAX 8 MODELLI"));
}

/* ELIMINA MODELLO: sinistra/destra sceglie quale (si parte dall'attivo),
 * poi in due tempi: primo INVIO chiede conferma, secondo INVIO elimina */
static const menu_item_t *item(int i);
static int del_slot(void) { return del_target >= 0 && models_name(del_target)[0] ? del_target : models_active_slot(); }
static void del_pick(int dir)
{
    if (models_count() > 1) del_target = models_next_slot(del_slot(), dir);
}
static void del_change(int dir)
{
    if (dir <= 0 || models_count() <= 1) return;
    if (!del_pending) { del_pending = true; return; }
    models_delete(del_slot());
    del_pending = false;
    del_target = -1;
}
/* RIAVVIA VRX in due tempi, come ELIMINA: il secondo INVIO chiude il menu
 * (così le impostazioni si salvano) e chiede il riavvio */
static void reboot_change(int dir)
{
    if (dir <= 0) return;
    if (!reboot_pending) { reboot_pending = true; return; }
    reboot_pending = false;
    ichnusa_reboot_request = true;
    menu_close();
}
static void reboot_text(char *b, int n) { snprintf(b, n, "%s", T(reboot_pending ? "SICURO? INVIO" : "INVIO")); }

/* ABBINA UNITA ARIA: in due tempi, come RIAVVIA VRX. Lo fa il VRX (vedi
 * menu_set_pair_backend); qui si mostra solo lo stato. Il risultato si mostra
 * solo se l'abbinamento è partito da questo menu (dopo un riavvio: INVIO). */
static bool (*pair_start_fn)(void);
static void (*pair_status_fn)(char *buf, int n);
static bool pair_started, pair_no_link;
static bool armed_now;            /* menu_set_armed: armato = niente player né abbinamento */

void menu_set_pair_backend(bool (*start)(void), void (*status)(char *buf, int n))
{
    pair_start_fn = start;
    pair_status_fn = status;
}
static void pair_state(char *st, int n)
{
    st[0] = 0;
    if (pair_started && pair_status_fn) pair_status_fn(st, n);
}
static bool pair_running(void)
{
    char st[32];
    pair_state(st, sizeof(st));
    return strncmp(st, "RUN", 3) == 0;
}
static void pair_change(int dir)
{
    if (dir <= 0 || !pair_start_fn || armed_now || pair_running()) return;
    if (!pair_pending) { pair_pending = true; pair_no_link = false; return; }
    pair_pending = false;
    pair_no_link = !pair_start_fn();
    pair_started = !pair_no_link;
}
static void pair_text(char *b, int n)
{
    char st[32];
    pair_state(st, sizeof(st));
    const char *s = "INVIO";
    if (!pair_start_fn) s = "SOLO SUL VRX";
    else if (strncmp(st, "RUN", 3) == 0) s = "IN CORSO...";
    else if (armed_now) s = "DISARMA PRIMA";
    else if (pair_pending) s = "SICURO? INVIO";
    else if (pair_no_link) s = "ARIA NON COLLEGATA";
    else if (strcmp(st, "OK") == 0) s = "FATTO";
    else if (strcmp(st, "ERR ARIA") == 0) s = "ARIA NON RISPONDE";
    else if (strcmp(st, "ERR IN CORSO") == 0) s = "GIA IN CORSO";
    else if (strncmp(st, "ERR", 3) == 0) s = "NON RIUSCITO";
    snprintf(b, n, "%s", T(s));
}
static bool pair_color(lv_color_t *c)
{
    char st[32];
    pair_state(st, sizeof(st));
    if (pair_pending || pair_no_link || (strncmp(st, "ERR", 3) == 0 && !armed_now)) { *c = lv_color_hex(0xFF5252); return true; }
    if (strcmp(st, "OK") == 0) { *c = lv_color_hex(0x4CAF50); return true; }
    if (strncmp(st, "RUN", 3) == 0) { *c = lv_color_hex(0xFFC107); return true; }
    return false;
}

/* COPIA IMPOSTAZIONI: sulla microSD del VRX. La fa il VRX (vedi
 * menu_set_copy_backend); ogni voce mostra il risultato della sua operazione. */
static bool (*copy_start_fn)(const char *op);
static void (*copy_status_fn)(char *buf, int n);
static void (*copy_info_fn)(char *buf, int n);
static void (*copy_pending)(int);     /* voce premuta una volta: aspetta la conferma */
static bool copy_shown;               /* risultato già visto: rientrando nella pagina sparisce */
static bool copy_hide;

void menu_set_copy_backend(bool (*start)(const char *op), void (*status)(char *buf, int n),
                           void (*info)(char *buf, int n))
{
    copy_start_fn = start;
    copy_status_fn = status;
    copy_info_fn = info;
}
/* stato dell'operazione op: "RUN", "OK", "ERR <motivo>" oppure "" */
static void copy_state(const char *op, char *st, int n)
{
    char s[48] = "";
    st[0] = 0;
    if (copy_status_fn) copy_status_fn(s, sizeof(s));
    char *who = strchr(s, ' ');
    if (!who) return;
    *who++ = 0;
    size_t len = strlen(op);
    if (strncmp(who, op, len) != 0 || (who[len] != 0 && who[len] != ' ')) return;
    if (copy_hide && strcmp(s, "RUN") != 0) return;
    snprintf(st, (size_t)n, "%s%s", s, who + len);
}
static bool copy_running(void)
{
    char s[48] = "";
    if (copy_status_fn) copy_status_fn(s, sizeof(s));
    return strncmp(s, "RUN", 3) == 0;
}
typedef struct { char sd[4]; char date[12]; int models; int undo; } copy_info_t;
static bool copy_info(copy_info_t *c)
{
    char s[48] = "";
    memset(c, 0, sizeof(*c));
    if (copy_info_fn) copy_info_fn(s, sizeof(s));
    return sscanf(s, "%3s %11s %d %d", c->sd, c->date, &c->models, &c->undo) == 4;
}
static void copy_enter(void)
{
    copy_pending = NULL;
    if (copy_running()) return;
    copy_hide = copy_shown;
    copy_shown = true;
    if (copy_start_fn) copy_start_fn("stato");
}
static bool copy_blocked(void)
{
    return !copy_start_fn || armed_now || copy_running() || pair_running();
}
static void copy_go(const char *op)
{
    models_save();          /* le modifiche di adesso: di solito si scrivono chiudendo il menu */
    copy_hide = false;
    copy_shown = true;
    copy_start_fn(op);
}
static void copy_save_change(int dir) { if (dir > 0 && !copy_blocked()) copy_go("salva"); }
/* RIPRISTINA e ANNULLA in due tempi, come RIAVVIA VRX; non mentre si registra:
 * l'interfaccia riparte e il video si interromperebbe */
static void copy_confirm(void (*self)(int), const char *op)
{
    if (copy_blocked() || ichnusa_rec_active(cfg, armed_now)) return;
    if (copy_pending != self) { copy_pending = self; copy_hide = true; return; }
    copy_pending = NULL;
    copy_go(op);
}
static void copy_restore_change(int dir) { if (dir > 0) copy_confirm(copy_restore_change, "ripristina"); }
static void copy_undo_change(int dir) { if (dir > 0) copy_confirm(copy_undo_change, "annulla"); }

static void copy_text(void (*self)(int), const char *op, char *b, int n)
{
    char st[48];
    copy_state(op, st, sizeof(st));
    const char *s = "INVIO";
    if (!copy_start_fn) s = "SOLO SUL VRX";
    else if (strncmp(st, "RUN", 3) == 0) s = "IN CORSO...";
    else if (armed_now) s = "DISARMA PRIMA";
    else if (pair_running()) s = "ABBINAMENTO IN CORSO";
    else if (self != copy_save_change && ichnusa_rec_active(cfg, armed_now)) s = "FERMA LA REGISTRAZIONE";
    else if (copy_pending == self) s = "SICURO? INVIO";
    else if (strcmp(st, "OK") == 0) s = "FATTO";
    else if (strcmp(st, "ERR SD") == 0) s = "MANCA LA MICROSD";
    else if (strcmp(st, "ERR SOLA LETTURA") == 0) s = "MICROSD IN SOLA LETTURA";
    else if (strcmp(st, "ERR COPIA") == 0) s = "NESSUNA COPIA";
    else if (strcmp(st, "ERR ROVINATA") == 0) s = "COPIA ROVINATA";
    else if (strncmp(st, "ERR", 3) == 0) s = "NON RIUSCITO";
    snprintf(b, (size_t)n, "%s", T(s));
}
static bool copy_color(void (*self)(int), const char *op, lv_color_t *c)
{
    char st[48];
    copy_state(op, st, sizeof(st));
    if (strncmp(st, "RUN", 3) == 0) { *c = lv_color_hex(0xFFC107); return true; }
    if (armed_now) return false;
    if (copy_pending == self || strncmp(st, "ERR", 3) == 0) { *c = lv_color_hex(0xFF5252); return true; }
    if (strcmp(st, "OK") == 0) { *c = lv_color_hex(0x4CAF50); return true; }
    return false;
}
static void copy_save_text(char *b, int n) { copy_text(copy_save_change, "SALVA", b, n); }
static bool copy_save_color(lv_color_t *c) { return copy_color(copy_save_change, "SALVA", c); }
static void copy_restore_text(char *b, int n) { copy_text(copy_restore_change, "RIPRISTINA", b, n); }
static bool copy_restore_color(lv_color_t *c) { return copy_color(copy_restore_change, "RIPRISTINA", c); }
static bool copy_undo_ok(void) { copy_info_t c; return copy_info(&c) && c.undo; }
static void copy_undo_text(char *b, int n)
{
    if (copy_start_fn && !copy_undo_ok()) snprintf(b, (size_t)n, "-");
    else copy_text(copy_undo_change, "ANNULLA", b, n);
}
static bool copy_undo_color(lv_color_t *c) { return copy_undo_ok() && copy_color(copy_undo_change, "ANNULLA", c); }
static void copy_sd_text(char *b, int n)
{
    copy_info_t c;
    if (!copy_start_fn) snprintf(b, (size_t)n, "-");
    else if (!copy_info(&c)) snprintf(b, (size_t)n, "...");
    else if (strcmp(c.sd, "NO") == 0) snprintf(b, (size_t)n, "%s", T("NON INSERITA"));
    else if (c.date[0] == '-') snprintf(b, (size_t)n, "%s", T("NESSUNA COPIA"));
    else if (c.date[0] == '?') snprintf(b, (size_t)n, "%s", T("COPIA ROVINATA"));
    else if (c.models == 1) snprintf(b, (size_t)n, T("COPIA DEL %s, 1 MODELLO"), c.date);
    else snprintf(b, (size_t)n, T("COPIA DEL %s, %d MODELLI"), c.date, c.models);
}

/* CERCA CANALE: quanto sono occupati i canali. Li misura il VRX in circa 3 s
 * (vedi menu_set_scan_backend) con una radio sola, a drone disarmato. Con il
 * drone acceso i numeri sono falsati dal suo stesso video: si mostrano, ma
 * senza consiglio. INVIO su un canale lo sceglie: il cambio vero lo fa chi già
 * segue la voce CANALE, a menu chiuso e appena l'unità aria risponde. */
#define SCAN_TIMEOUT_MS 40000     /* lo script si ferma da solo molto prima */
#define SCAN_KEEP_MARGIN 5        /* il canale attuale va bene se è libero quasi come il migliore */
enum { SCAN_IDLE, SCAN_RUNNING, SCAN_DONE, SCAN_FAILED };
static bool (*scan_start_fn)(void);
static void (*scan_status_fn)(char *buf, int n);
static int scan_state = SCAN_IDLE;
static uint32_t scan_since;
static int scan_busy[ICHNUSA_CHANNEL_COUNT];   /* occupazione, % */
static int scan_best = -1;                     /* canale consigliato, -1 = nessuno */
static bool scan_air_on;                       /* il drone trasmetteva durante la misura */
static bool scan_picked;                       /* canale scelto da questa pagina */
static bool link_now;                          /* menu_set_link: arriva il video del drone */
static char scan_note[64];                     /* riga di spiegazione, già tradotta */

void menu_set_scan_backend(bool (*start)(void), void (*status)(char *buf, int n))
{
    scan_start_fn = start;
    scan_status_fn = status;
}

/* "OK 149:2 153:0 ..." -> scan_busy; false se manca un canale o un numero è strano */
static bool scan_parse(const char *st)
{
    int found = 0;
    if (strncmp(st, "OK ", 3) != 0) return false;
    for (int i = 0; i < ICHNUSA_CHANNEL_COUNT; i++) {
        char key[8];
        int v;
        snprintf(key, sizeof(key), " %d:", ICHNUSA_CHANNELS[i][0]);
        const char *p = strstr(st, key);
        if (!p || sscanf(p + strlen(key), "%d", &v) != 1 || v < 0 || v > 100) return false;
        scan_busy[i] = v;
        found++;
    }
    return found == ICHNUSA_CHANNEL_COUNT;
}

/* da chiamare spesso: segue la ricerca in corso, anche se si cambia pagina */
static void scan_poll(void)
{
    if (scan_state != SCAN_RUNNING) return;
    if (link_now) scan_air_on = true;
    char st[96] = "";
    if (scan_status_fn) scan_status_fn(st, sizeof(st));
    if (strncmp(st, "RUN", 3) == 0 && lv_tick_elaps(scan_since) < SCAN_TIMEOUT_MS) return;
    scan_best = -1;
    if (!scan_parse(st)) { scan_state = SCAN_FAILED; return; }
    scan_state = SCAN_DONE;
    if (scan_air_on) return;
    scan_best = 0;
    for (int i = 1; i < ICHNUSA_CHANNEL_COUNT; i++)
        if (scan_busy[i] < scan_busy[scan_best]) scan_best = i;
    /* non si fa cambiare canale per pochi punti */
    if (scan_busy[cfg->channel_idx] <= scan_busy[scan_best] + SCAN_KEEP_MARGIN) scan_best = cfg->channel_idx;
}

static void scan_change(int dir)
{
    if (dir <= 0 || !scan_start_fn || armed_now || pair_running() || scan_state == SCAN_RUNNING) return;
    scan_picked = false;
    scan_best = -1;
    scan_air_on = link_now;
    scan_since = lv_tick_get();
    scan_state = scan_start_fn() ? SCAN_RUNNING : SCAN_FAILED;
}
static void scan_text(char *b, int n)
{
    const char *s = "INVIO";
    if (!scan_start_fn) s = "SOLO SUL VRX";
    else if (scan_state == SCAN_RUNNING) s = "IN CORSO...";
    else if (armed_now) s = "DISARMA PRIMA";
    else if (pair_running()) s = "ABBINAMENTO IN CORSO";
    else if (scan_state == SCAN_FAILED) s = "NON RIUSCITO";
    snprintf(b, n, "%s", T(s));
}
static bool scan_color(lv_color_t *c)
{
    if (scan_state == SCAN_RUNNING) { *c = lv_color_hex(0xFFC107); return true; }
    if (scan_state == SCAN_FAILED && !armed_now) { *c = lv_color_hex(0xFF5252); return true; }
    return false;
}

static void scan_pick(int i)
{
    if (scan_state != SCAN_DONE) return;
    cfg->channel_idx = i;
    scan_picked = true;
}
static void scan_row_text(int i, char *b, int n)
{
    if (scan_state != SCAN_DONE) {
        snprintf(b, n, "%s", i == cfg->channel_idx ? T("IN USO") : "-");
        return;
    }
    const char *a = i == scan_best ? T("CONSIGLIATO") : "";
    const char *u = i == cfg->channel_idx ? T(scan_picked ? "SCELTO" : "IN USO") : "";
    snprintf(b, n, "%s%s%s%s%d %%", a, *a && *u ? ", " : "", u, *a || *u ? "    " : "", scan_busy[i]);
}
static bool scan_row_color(int i, lv_color_t *c)
{
    if (scan_state != SCAN_DONE) return false;
    *c = lv_color_hex(scan_air_on ? 0x8090A0 : scan_busy[i] < 20 ? 0x4CAF50 : scan_busy[i] < 50 ? 0xFFC107 : 0xFF5252);
    return true;
}
#define SCAN_ROW(I)                                                                 \
    static void scan_pick_##I(int dir) { if (dir > 0) scan_pick(I); }               \
    static void scan_text_##I(char *b, int n) { scan_row_text(I, b, n); }           \
    static bool scan_color_##I(lv_color_t *c) { return scan_row_color(I, c); }
SCAN_ROW(0)
SCAN_ROW(1)
SCAN_ROW(2)
SCAN_ROW(3)
SCAN_ROW(4)
static bool is_scan_row_fn(void (*f)(int))
{
    return f == scan_pick_0 || f == scan_pick_1 || f == scan_pick_2 || f == scan_pick_3 || f == scan_pick_4;
}
static char scan_name[ICHNUSA_CHANNEL_COUNT][24];
static void scan_note_text(char *b, int n) { (void)n; b[0] = 0; }

/* prepara nomi e riga di spiegazione; true se la spiegazione è cambiata */
static bool scan_sync(void)
{
    for (int i = 0; i < ICHNUSA_CHANNEL_COUNT; i++)
        snprintf(scan_name[i], sizeof(scan_name[i]), "%d  (%d MHz)", ICHNUSA_CHANNELS[i][0], ICHNUSA_CHANNELS[i][1]);
    const char *s;
    if (scan_state == SCAN_DONE && scan_air_on) s = "DRONE ACCESO: NUMERI NON AFFIDABILI";
    else if (scan_state != SCAN_DONE && link_now) s = "MEGLIO CON IL DRONE SPENTO";
    else if (scan_state != SCAN_DONE) s = "MISURA QUANTO SONO OCCUPATI I CANALI";
    else if (scan_picked && !link_now) s = "IL DRONE CAMBIA CANALE QUANDO LO ACCENDI";
    else if (scan_picked) s = "IL CANALE CAMBIA ALLA CHIUSURA DEL MENU";
    else s = "INVIO SU UN CANALE PER SCEGLIERLO";
    if (strcmp(scan_note, T(s)) == 0) return false;
    snprintf(scan_note, sizeof(scan_note), "%s", T(s));
    return true;
}

static void del_text(char *b, int n)
{
    const char *name = models_name(del_slot());
    int len = (int)strlen(name);
    while (len > 0 && name[len - 1] == ' ') len--;
    if (del_pending) snprintf(b, n, "%s %.*s?", T("ELIMINO"), len, name);
    else if (item(selected)->change == del_change && models_count() > 1)   /* selezionata: si sceglie con le frecce */
        snprintf(b, n, LV_SYMBOL_LEFT "  %.*s  " LV_SYMBOL_RIGHT, len, name);
    else snprintf(b, n, "%.*s", len, name);
}
static bool del_color(lv_color_t *c)
{
    /* un solo modello: non si può eliminare, nome in grigio */
    if (models_count() <= 1) { *c = lv_color_hex(0x8090A0); return true; }
    if (!del_pending) return false;
    *c = lv_color_hex(0xFF5252);
    return true;
}

/* RINOMINA: mentre lo si modifica il nome è lungo sempre ICHNUSA_NAME_LEN
 * (spazi in fondo, tolti al salvataggio) */
static void pad_name(void)
{
    int len = (int)strlen(cfg->model_name);
    while (len < ICHNUSA_NAME_LEN) cfg->model_name[len++] = ' ';
    cfg->model_name[ICHNUSA_NAME_LEN] = '\0';
}
static void name_text(char *b, int n)
{
    pad_name();
    int o = 0;
    for (int i = 0; i < ICHNUSA_NAME_LEN && o < n - 4; i++) {
        char c = cfg->model_name[i];
        if (i == name_cursor) {           /* carattere in modifica tra [ ] */
            b[o++] = '[';
            b[o++] = c == ' ' ? '_' : c;
            b[o++] = ']';
        } else {
            b[o++] = c;
        }
    }
    while (o > 0 && b[o - 1] == ' ') o--;
    b[o] = '\0';
}
static bool name_color(lv_color_t *c) { *c = lv_color_white(); return true; }

static void cursor_change(int dir) { name_cursor = wrap(name_cursor + dir, ICHNUSA_NAME_LEN); }
static void cursor_text(char *b, int n) { snprintf(b, n, "%d / %d", name_cursor + 1, ICHNUSA_NAME_LEN); }

static void letter_change(int dir)
{
    static const char chars[] = ICHNUSA_NAME_CHARS;
    pad_name();
    const char *p = strchr(chars, cfg->model_name[name_cursor]);
    int idx = p ? (int)(p - chars) : 0;
    cfg->model_name[name_cursor] = chars[wrap(idx + dir, (int)sizeof(chars) - 1)];
}
static void letter_text(char *b, int n)
{
    pad_name();
    char c = cfg->model_name[name_cursor];
    if (c == ' ') snprintf(b, n, "%s", T("SPAZIO"));
    else snprintf(b, n, "%c", c);
}

/* lingua: vale per tutti i modelli (salvata in ichnusa.conf da models.c) */
static void lang_change(int dir) { ichnusa_lang = wrap(ichnusa_lang + dir, LANG_COUNT); }
static void lang_text(char *b, int n) { snprintf(b, n, "%s", ICHNUSA_LANG_NAMES[ichnusa_lang]); }


/* --- GESTIONE MULTIMEDIA (ui/media.c) ----------------------------------------
 * Le pagine dei file hanno voci che cambiano: FILE_ROWS righe per i file
 * (scorrono con SU/GIU), poi CANCELLA TUTTI e INDIETRO. Senza file una riga
 * di stato (CARICAMENTO, NESSUN VIDEO ...) e INDIETRO. */
#define FILE_ROWS 7
static int file_top;                          /* primo file mostrato */
static int file_total;                        /* file nell'elenco (copia) */
static int file_shown;                        /* righe di file mostrate */
static media_file_t file_cache[FILE_ROWS];    /* file delle righe mostrate */
static char slot_name[FILE_ROWS][40];
static bool delall_pending;
static char status_name[40];
static unsigned seen_version[MEDIA_SRC_COUNT];

static bool is_file_page(void) { return page == PAGE_FILES_VRX || page == PAGE_FILES_AIR; }
static media_src_t file_src(void) { return page == PAGE_FILES_AIR ? MEDIA_AIR : MEDIA_VRX; }

static void fmt_size(char *b, int n, long long bytes)
{
    long long mb = bytes / (1024 * 1024);
    if (bytes < 1024 * 1024) snprintf(b, n, "%lld KB", bytes / 1024);
    else if (mb < 1024) snprintf(b, n, "%lld MB", mb);
    else if (mb < 10 * 1024) snprintf(b, n, "%.1f GB", mb / 1024.0);
    else snprintf(b, n, "%lld GB", mb / 1024);
}

/* nome da mostrare: VRX "14/12/26  21:43" (dal nome del file), unità aria
 * "00021   14/12 22:12" (numero del file e ora di fine) */
static void file_label(char *b, int n, media_src_t src, const media_file_t *f)
{
    int y, mo, d, h, mi, se;
    if (src == MEDIA_VRX &&
        sscanf(f->name, "ichnusa_%d-%d-%d_%d-%d-%d", &y, &mo, &d, &h, &mi, &se) == 6) {
        snprintf(b, n, "%02d/%02d/%02d  %02d:%02d:%02d", d, mo, y % 100, h, mi, se);
        return;
    }
    char num[16];
    snprintf(num, sizeof(num), "%.*s", (int)(strcspn(f->name, ".")), f->name);
    time_t t = (time_t)f->mtime;
    struct tm *tm = localtime(&t);
    if (tm) snprintf(b, n, "%s   %02d/%02d %02d:%02d", num, tm->tm_mday, tm->tm_mon + 1, tm->tm_hour, tm->tm_min);
    else snprintf(b, n, "%.30s", f->name);
}

/* copia dall'elenco le righe da mostrare */
static void file_sync(void)
{
    media_src_t src = file_src();
    seen_version[src] = media_version(src);
    file_total = media_count(src);
    if (file_top > file_total - FILE_ROWS) file_top = file_total - FILE_ROWS;
    if (file_top < 0) file_top = 0;
    file_shown = 0;
    for (int i = 0; i < FILE_ROWS; i++) {
        if (!media_get(src, file_top + i, &file_cache[i])) break;
        file_label(slot_name[i], sizeof(slot_name[i]), src, &file_cache[i]);
        file_shown++;
    }
    media_state_t st = media_state(src);
    const char *msg = st == MEDIA_LOADING || st == MEDIA_NONE ? "CARICAMENTO..."
                    : st == MEDIA_NOSD ? "SD ASSENTE"
                    : st == MEDIA_OFFLINE ? (src == MEDIA_AIR ? "UNITA ARIA NON COLLEGATA" : "CARTELLA NON TROVATA")
                    : "NESSUN VIDEO";
    snprintf(status_name, sizeof(status_name), "%.39s", T(msg));
}

/* --- pagina di un video: DIMENSIONE, DURATA, RIPRODUCI, CANCELLA --- */
static media_file_t act;          /* il video aperto */
static media_src_t act_src;
static long long act_dur_ms;      /* -1 = non si sa */
static bool act_del_pending;
static bool suspended;            /* menu nascosto mentre va il player */
static void enter_page(int p);
static void go_back(void);

static void vrx_path(char *b, int n, const char *name)
{
    const char *dir = getenv("ICHNUSA_DVR_DIR");
    snprintf(b, n, "%s/%s.mp4", dir ? dir : ".", name);
}

static void file_slot_change(int i, int dir)
{
    if (dir <= 0 || i >= file_shown) return;
    act = file_cache[i];
    act_src = file_src();
    act_del_pending = false;
    act_dur_ms = -1;
    if (act_src == MEDIA_VRX && act.video) {
        char path[512];
        vrx_path(path, sizeof(path), act.name);
        act_dur_ms = player_mp4_duration_ms(path);
    }
    enter_page(PAGE_FILE);
}

static bool can_play(void) { return act_src == MEDIA_VRX && act.video && !act.busy && !armed_now; }

static void act_size_text(char *b, int n);
static void act_dur_text(char *b, int n)
{
    if (act_dur_ms < 0) { snprintf(b, n, "--"); return; }
    long long s = act_dur_ms / 1000;
    snprintf(b, n, "%lld:%02lld", s / 60, s % 60);
}
static void play_change(int dir);
static void play_text(char *b, int n)
{
    const char *t = act_src != MEDIA_VRX ? "SOLO SUL PC"
                  : !act.video ? "SOLO OSD"
                  : act.busy ? "IN REGISTRAZIONE"
                  : armed_now ? "DISARMA PRIMA" : "INVIO";
    snprintf(b, n, "%s", T(t));
}
static void actdel_change(int dir)
{
    if (dir <= 0 || act.busy) return;
    if (!act_del_pending) { act_del_pending = true; return; }
    act_del_pending = false;
    media_delete(act_src, act.name);
    go_back();                    /* all'elenco, già riletto (unità aria: in arrivo) */
}
static void actdel_text(char *b, int n)
{
    snprintf(b, n, "%s", T(act.busy ? "IN REGISTRAZIONE" : act_del_pending ? "SICURO? INVIO" : "INVIO"));
}
static bool actdel_color(lv_color_t *c)
{
    if (!act_del_pending) return false;
    *c = lv_color_hex(0xFF5252);
    return true;
}
static void file_slot_text(int i, char *b, int n)
{
    if (i >= file_shown) { b[0] = 0; return; }
    const media_file_t *f = &file_cache[i];
    if (f->busy) { snprintf(b, n, "%s", T("IN REGISTRAZIONE")); return; }
    char sz[24];
    fmt_size(sz, sizeof(sz), f->bytes);
    if (f->video) snprintf(b, n, "%s", sz);
    else snprintf(b, n, "%s  %s", T("SOLO OSD"), sz);
}
static bool file_slot_color(int i, lv_color_t *c)
{
    if (i >= file_shown) return false;
    if (file_cache[i].busy) { *c = lv_color_hex(0xFFC107); return true; }
    return false;
}
#define FILE_SLOT(N)                                                              \
    static void file_change_##N(int dir) { file_slot_change(N, dir); }           \
    static void file_text_##N(char *b, int n) { file_slot_text(N, b, n); }       \
    static bool file_color_##N(lv_color_t *c) { return file_slot_color(N, c); }
FILE_SLOT(0)
FILE_SLOT(1)
FILE_SLOT(2)
FILE_SLOT(3)
FILE_SLOT(4)
FILE_SLOT(5)
FILE_SLOT(6)

static void (*const file_change_fns[FILE_ROWS])(int) = {
    file_change_0, file_change_1, file_change_2, file_change_3, file_change_4, file_change_5, file_change_6};
static bool is_file_slot_fn(void (*f)(int))
{
    for (int i = 0; i < FILE_ROWS; i++)
        if (f == file_change_fns[i]) return true;
    return false;
}

/* CANCELLA TUTTI: in due tempi; quelli in registrazione restano */
static void delall_change(int dir)
{
    if (dir <= 0) return;
    if (!delall_pending) { delall_pending = true; return; }
    delall_pending = false;
    media_delete_all(file_src());
    file_top = 0;
    file_sync();
}
static void delall_text(char *b, int n) { snprintf(b, n, "%s", T(delall_pending ? "SICURO? INVIO" : "INVIO")); }
static bool delall_color(lv_color_t *c)
{
    if (!delall_pending) return false;
    *c = lv_color_hex(0xFF5252);
    return true;
}
static void status_text(char *b, int n) { (void)n; b[0] = 0; }

/* pagina GESTIONE MULTIMEDIA: quanti file e quanto spazio libero (corto: con
 * anche lo spazio occupato la scritta arrivava sopra il nome "UNITA ARIA") */
static void media_text(media_src_t src, char *b, int n)
{
    media_state_t st = media_state(src);
    int c = media_count(src);
    if (st == MEDIA_NONE || (st == MEDIA_LOADING && c == 0)) { snprintf(b, n, "..."); return; }
    if (st == MEDIA_NOSD) { snprintf(b, n, "%s", T("SD ASSENTE")); return; }
    if (st == MEDIA_OFFLINE && c == 0) { snprintf(b, n, "%s", T(src == MEDIA_AIR ? "NON COLLEGATA" : "CARTELLA NON TROVATA")); return; }
    char cnt[24], sz[24];
    snprintf(cnt, sizeof(cnt), T("%d FILE"), c);
    long long mb = media_free_mb(src);
    if (mb >= 0) {
        fmt_size(sz, sizeof(sz), mb * 1024 * 1024);
        snprintf(b, n, "%s   %s %s", cnt, sz, T("LIBERI"));
    } else {
        fmt_size(sz, sizeof(sz), media_total_bytes(src));
        snprintf(b, n, "%s   %s", cnt, sz);
    }
}
static void media_vrx_text(char *b, int n) { media_text(MEDIA_VRX, b, n); }
static void media_air_text(char *b, int n) { media_text(MEDIA_AIR, b, n); }

static const menu_item_t media_items[] = {
    {LV_SYMBOL_DOWNLOAD "  VRX",         NULL, media_vrx_text, NULL, PAGE_FILES_VRX},
    {LV_SYMBOL_UPLOAD "  UNITA ARIA",    NULL, media_air_text, NULL, PAGE_FILES_AIR},
    {"INDIETRO",                         NULL, NULL,           NULL, -1},
};

static const menu_item_t file_slot_items[FILE_ROWS] = {
    {slot_name[0], file_change_0, file_text_0, file_color_0, -1},
    {slot_name[1], file_change_1, file_text_1, file_color_1, -1},
    {slot_name[2], file_change_2, file_text_2, file_color_2, -1},
    {slot_name[3], file_change_3, file_text_3, file_color_3, -1},
    {slot_name[4], file_change_4, file_text_4, file_color_4, -1},
    {slot_name[5], file_change_5, file_text_5, file_color_5, -1},
    {slot_name[6], file_change_6, file_text_6, file_color_6, -1},
};
static const menu_item_t file_status_item = {status_name, NULL, status_text, NULL, -1};
static const menu_item_t file_delall_item = {"CANCELLA TUTTI", delall_change, delall_text, delall_color, -1};
static const menu_item_t file_back_item = {"INDIETRO", NULL, NULL, NULL, -1};

static void act_size_text(char *b, int n)
{
    char sz[24];
    fmt_size(sz, sizeof(sz), act.bytes);
    if (act.video) snprintf(b, n, "%s", sz);
    else snprintf(b, n, "%s  %s", T("SOLO OSD"), sz);
}

/* RIPRODUCI: il menu si nasconde, il player prende i tasti; all'uscita
 * (menu_resume) si torna a questa pagina */
static void play_change(int dir)
{
    if (dir <= 0 || !can_play()) return;
    char path[512], label[40];
    vrx_path(path, sizeof(path), act.name);
    file_label(label, sizeof(label), act_src, &act);
    if (!player_start(path, label)) return;
    suspended = true;
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
}

static const menu_item_t file_items[] = {
    {"DIMENSIONE",                NULL,          act_size_text, NULL,         -1},
    {"DURATA",                    NULL,          act_dur_text,  NULL,         -1},
    {LV_SYMBOL_PLAY "  RIPRODUCI", play_change,  play_text,     NULL,         -1},
    {LV_SYMBOL_TRASH "  CANCELLA", actdel_change, actdel_text,  actdel_color, -1},
    {"INDIETRO",                  NULL,          NULL,          NULL,         -1},
};

/* ULTIMA POSIZIONE: tutto in sola lettura, tranne VOLO che sceglie quale.
 * Si riscrive da sola (media_timer_cb): col segnale presente è quella attuale. */
static int pos_index;             /* 0 = l'ultimo volo */

static void pos_change(int dir)
{
    if (lastpos_count() > 0) pos_index = wrap(pos_index + dir, lastpos_count());
}
static bool pos_now(lastpos_t *p, char *b, int n)
{
    if (lastpos_get(pos_index, p)) return true;
    snprintf(b, n, "-");
    return false;
}
static void pos_text(char *b, int n)
{
    lastpos_t p;
    if (!lastpos_get(pos_index, &p)) snprintf(b, n, "%s", T("NESSUNO CON IL GPS"));
    else snprintf(b, n, "%s  (%d/%d)", p.name, pos_index + 1, lastpos_count());
}
static void pos_dist_text(char *b, int n)
{
    lastpos_t p;
    if (!pos_now(&p, b, n)) return;
    if (!p.home_ok) snprintf(b, n, "-");
    else if (p.dist_m < 1000) snprintf(b, n, "%d m", p.dist_m);
    else snprintf(b, n, "%.2f km", (double)p.dist_m / 1000.0);
}
static void pos_dir_text(char *b, int n)
{
    lastpos_t p;
    if (!pos_now(&p, b, n)) return;
    if (!p.home_ok || p.dist_m == 0) snprintf(b, n, "-");
    else snprintf(b, n, "%s  (%d°)", T(lastpos_compass(p.bearing)), p.bearing);
}
static void pos_alt_text(char *b, int n)
{
    lastpos_t p;
    if (pos_now(&p, b, n)) snprintf(b, n, "%d m", p.alt_m);
}
static void pos_move_text(char *b, int n)
{
    lastpos_t p;
    if (!pos_now(&p, b, n)) return;
    if (p.speed_kmh < 3) snprintf(b, n, "%s", T("FERMO"));     /* da fermo la rotta GPS non vale */
    else snprintf(b, n, T("%d km/h VERSO %s"), p.speed_kmh, T(lastpos_compass(p.course)));
}
static void pos_age_text(char *b, int n)
{
    lastpos_t p;
    if (!pos_now(&p, b, n)) return;
    /* niente data: in campo, senza rete, l'orologio del VRX può essere sbagliato */
    if (!p.session) { snprintf(b, n, "%s", T("PRIMA DEL RIAVVIO")); return; }
    unsigned s = (unsigned)(lv_tick_elaps(p.when_ms) / 1000);
    if (s < 3) snprintf(b, n, "%s", T("ADESSO"));
    else if (s < 120) snprintf(b, n, T("%u SECONDI FA"), s);
    else snprintf(b, n, T("%u MINUTI FA"), s / 60);
}
static void pos_code_text(char *b, int n)
{
    lastpos_t p;
    if (pos_now(&p, b, n)) lastpos_plus_code(p.lat_e7, p.lon_e7, b, n);
}
static void pos_coord_text(char *b, int n)
{
    lastpos_t p;
    if (pos_now(&p, b, n)) snprintf(b, n, "%.6f, %.6f", p.lat_e7 / 1e7, p.lon_e7 / 1e7);
}
/* sola lettura ma da leggere bene: bianco, il codice in verde */
static bool pos_white(lv_color_t *c)
{
    if (lastpos_count() == 0) return false;
    *c = lv_color_white();
    return true;
}
static bool pos_green(lv_color_t *c)
{
    if (lastpos_count() == 0) return false;
    *c = lv_color_hex(0x4CAF50);
    return true;
}

/* CODICE QR: grande, al centro, con l'indirizzo di Google Maps. Serve con un
 * monitor (con gli occhiali si usa il codice). Un tasto qualsiasi lo chiude. */
static lv_obj_t *qr_box, *qr_code, *qr_lbl;

static bool qr_open(void) { return qr_box && !lv_obj_has_flag(qr_box, LV_OBJ_FLAG_HIDDEN); }
static void qr_close(void) { if (qr_box) lv_obj_add_flag(qr_box, LV_OBJ_FLAG_HIDDEN); }
static void qr_change(int dir)
{
    lastpos_t p;
    if (dir <= 0 || !qr_box || !lastpos_get(pos_index, &p)) return;
    char url[80], code[16];
    snprintf(url, sizeof(url), "https://maps.google.com/?q=%.6f,%.6f", p.lat_e7 / 1e7, p.lon_e7 / 1e7);
    if (lv_qrcode_update(qr_code, url, (uint32_t)strlen(url)) != LV_RESULT_OK) return;
    lastpos_plus_code(p.lat_e7, p.lon_e7, code, sizeof(code));
    lv_label_set_text(qr_lbl, code);
    lv_obj_remove_flag(qr_box, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(qr_box);
}
static void qr_text(char *b, int n) { snprintf(b, n, "%s", lastpos_count() ? T("INVIO") : "-"); }

static void qr_create(lv_obj_t *parent)
{
    int32_t side = lv_display_get_vertical_resolution(lv_obj_get_display(parent)) / 2;
    qr_box = lv_obj_create(parent);
    lv_obj_remove_style_all(qr_box);
    lv_obj_set_size(qr_box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(qr_box, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(qr_box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(qr_box, 14, 0);
    lv_obj_set_style_pad_all(qr_box, side / 9, 0);      /* bordo bianco: serve ai telefoni per leggerlo */
    lv_obj_set_style_pad_bottom(qr_box, side / 18, 0);
    lv_obj_set_style_pad_row(qr_box, side / 18, 0);
    lv_obj_set_flex_flow(qr_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(qr_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(qr_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(qr_box);
    qr_code = lv_qrcode_create(qr_box);
    lv_qrcode_set_size(qr_code, side);
    lv_qrcode_set_dark_color(qr_code, lv_color_black());
    lv_qrcode_set_light_color(qr_code, lv_color_white());
    qr_lbl = lv_label_create(qr_box);
    lv_obj_set_style_text_font(qr_lbl, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(qr_lbl, lv_color_black(), 0);
    lv_obj_add_flag(qr_box, LV_OBJ_FLAG_HIDDEN);
}

static const menu_item_t pos_items[] = {
    {"VOLO",                pos_change, pos_text,       NULL,      -1},
    {"DISTANZA DAL DECOLLO", NULL,      pos_dist_text,  pos_white, -1},
    {"DIREZIONE DAL DECOLLO", NULL,     pos_dir_text,   pos_white, -1},
    {"ALTEZZA",             NULL,       pos_alt_text,   pos_white, -1},
    {"SI MUOVEVA A",        NULL,       pos_move_text,  pos_white, -1},
    {"RICEVUTA",            NULL,       pos_age_text,   pos_white, -1},
    {"CODICE GOOGLE MAPS",  NULL,       pos_code_text,  pos_green, -1},
    {"COORDINATE",          NULL,       pos_coord_text, pos_white, -1},
    {"CODICE QR",           qr_change,  qr_text,        NULL,      -1},
    {"INDIETRO",            NULL,       NULL,           NULL,      -1},
};

/* voci "azione": si attivano solo con INVIO, senza frecce */
static bool is_action_fn(void (*f)(int))
{
    return f == new_change || f == del_change || f == reboot_change || f == delall_change || f == pair_change ||
           f == play_change || f == actdel_change || f == scan_change || f == qr_change ||
           f == copy_save_change || f == copy_restore_change || f == copy_undo_change || is_scan_row_fn(f) || is_file_slot_fn(f);
}

/* --- pagina principale: solo le categorie --- */
static const menu_item_t main_items[] = {
    {LV_SYMBOL_UPLOAD "  UNITA ARIA",    NULL, NULL, NULL, PAGE_AIR},
    {LV_SYMBOL_DOWNLOAD "  VRX",         NULL, NULL, NULL, PAGE_VRX},
    {LV_SYMBOL_SD_CARD "  REGISTRAZIONE", NULL, NULL, NULL, PAGE_RECORD},
    {LV_SYMBOL_IMAGE "  GESTIONE MULTIMEDIA", NULL, NULL, NULL, PAGE_MEDIA},
    {LV_SYMBOL_GPS "  ULTIMA POSIZIONE", NULL, NULL, NULL, PAGE_POS},
    {LV_SYMBOL_SETTINGS "  SISTEMA",     NULL, NULL, NULL, PAGE_SYSTEM},
    {"ESCI",                             NULL, NULL, NULL, -1},
};

/* unità aria: camera, radio, microfono */
static const menu_item_t air_items[] = {
    {LV_SYMBOL_VIDEO "  VIDEO",          NULL, NULL, NULL, PAGE_VIDEO},
    {LV_SYMBOL_WIFI "  COLLEGAMENTO",    NULL, NULL, NULL, PAGE_LINK},
    {LV_SYMBOL_AUDIO "  MICROFONO",      NULL, NULL, NULL, PAGE_AUDIO},
    {"INDIETRO",                         NULL, NULL, NULL, -1},
};

/* VRX: quello che si vede e si sente dal ricevitore */
static const menu_item_t vrx_items[] = {
    {LV_SYMBOL_EYE_OPEN "  OSD",         NULL, NULL, NULL, PAGE_OSD},
    {LV_SYMBOL_WARNING "  ALLARMI",      NULL, NULL, NULL, PAGE_ALARMS},
    {LV_SYMBOL_VOLUME_MAX "  AUDIO SU HDMI", hdmi_change, hdmi_text, NULL, -1},
    {LV_SYMBOL_IMAGE "  RISOLUZIONE HDMI", hres_change, hres_text, NULL, -1},
    {"INDIETRO",                         NULL, NULL, NULL, -1},
};

/* sistema: vale per tutte e due le parti */
static const menu_item_t system_items[] = {
    {LV_SYMBOL_LIST "  MODELLI",         NULL, models_menu_text, NULL, PAGE_MODELS},
    /* in tutte e due le lingue: si trova anche senza capire l'italiano */
    {LV_SYMBOL_KEYBOARD "  LINGUA / LANGUAGE", lang_change, lang_text, NULL, -1},
    {LV_SYMBOL_SHUFFLE "  ABBINA UNITA ARIA", pair_change, pair_text, pair_color, -1},
    {LV_SYMBOL_SAVE "  COPIA IMPOSTAZIONI", NULL, NULL, NULL, PAGE_COPY},
    {LV_SYMBOL_REFRESH "  RIAVVIA VRX",  reboot_change, reboot_text, NULL, -1},
    {"INDIETRO",                         NULL, NULL, NULL, -1},
};

static const menu_item_t copy_items[] = {
    {"SALVA SULLA MICROSD",      copy_save_change,    copy_save_text,    copy_save_color,    -1},
    {"RIPRISTINA DALLA MICROSD", copy_restore_change, copy_restore_text, copy_restore_color, -1},
    {"ANNULLA RIPRISTINO",       copy_undo_change,    copy_undo_text,    copy_undo_color,    -1},
    {"MICROSD",                  NULL,                copy_sd_text,      NULL,               -1},
    {"INDIETRO",                 NULL,                NULL,              NULL,               -1},
};

static const menu_item_t video_items[] = {
    {"RISOLUZIONE",     res_change, res_text, NULL, -1},
    {"FORMATO",         fmt_change, fmt_text, NULL, -1},
    {"FPS",             fps_change, fps_text, NULL, -1},
    {"ESPOSIZIONE MAX", NULL,       exp_text, NULL, -1},
    {"RUOTA 180°",      rot_change, rot_text, NULL, -1},
    {"INDIETRO",        NULL,       NULL,     NULL, -1},
};

static const menu_item_t link_items[] = {
    {"CANALE",          ch_change,  ch_text,  NULL, -1},
    {"CERCA CANALE",    NULL,       NULL,     NULL, PAGE_SCAN},
    {"POTENZA",         pwr_change, pwr_text, NULL, -1},
    {"POTENZA AUTO",    pauto_change, pauto_text, NULL, -1},
    {"MODALITA PIT",    pit_change, pit_text, NULL, -1},
    {"LINK ADATTIVO",   al_change,  al_text,  NULL, -1},
    {"MCS",             mcs_change, mcs_text, NULL, -1},
    {"BITRATE VIDEO",   br_change,  br_text,  NULL, -1},
    {"INDIETRO",        NULL,       NULL,     NULL, -1},
};

/* una riga per canale, nello stesso ordine di ICHNUSA_CHANNELS */
static const menu_item_t scan_items[] = {
    {LV_SYMBOL_REFRESH "  CERCA", scan_change, scan_text, scan_color,   -1},
    {scan_name[0],      scan_pick_0, scan_text_0,    scan_color_0, -1},
    {scan_name[1],      scan_pick_1, scan_text_1,    scan_color_1, -1},
    {scan_name[2],      scan_pick_2, scan_text_2,    scan_color_2, -1},
    {scan_name[3],      scan_pick_3, scan_text_3,    scan_color_3, -1},
    {scan_name[4],      scan_pick_4, scan_text_4,    scan_color_4, -1},
    {scan_note,         NULL,        scan_note_text, NULL,         -1},
    {"INDIETRO",        NULL,        NULL,           NULL,         -1},
};
_Static_assert(ICHNUSA_CHANNEL_COUNT == 5, "CERCA CANALE: una riga per canale");

static const menu_item_t osd_items[] = {
    {"STILE OSD",          st_change, st_text, NULL,     -1},
    {"TRASPARENZA",        tr_change, tr_text, NULL,     -1},
    {"COLORE TESTO",       tc_change, tc_text, tc_color, -1},
    {"SCALA OSD",          sz_change, sz_text, NULL,     -1},
    {"ELEMENTI VISIBILI",  NULL,      NULL,    NULL,     PAGE_VISIBLE},
    {"POSIZIONE ELEMENTI", NULL,      NULL,    NULL,     PAGE_POSITIONS},
    {"INDIETRO",           NULL,      NULL,    NULL,     -1},
};

static const menu_item_t record_items[] = {
    {"REGISTRA SU",     rec_change, rec_text,     NULL,      -1},
    {"AVVIO",           rs_change,  rs_text,      NULL,      -1},
    {"SD UNITA ARIA",   NULL,       rec_air_text, NULL,      -1},
    {"RISOLUZIONE SD",  rrs_change, rrs_text,     rbr_color, -1},
    {"BITRATE SD ARIA", rbr_change, rbr_text,     rbr_color, -1},
    {"DIVIDI FILE SD",  rsp_change, rsp_text,     rbr_color, -1},
    {"FILE OSD",        osdf_change, osdf_text,   NULL,      -1},
    {"VRX",             NULL,       rec_vrx_text, rec_vrx_color, -1},
    {"INDIETRO",        NULL,       NULL,         NULL,      -1},
};

static const menu_item_t audio_items[] = {
    {"MICROFONO ARIA",  mic_change, mic_text, mic_color, -1},
    {"VOLUME",          vol_change, vol_text, NULL, -1},
    {"INDIETRO",        NULL,       NULL,     NULL, -1},
};

static const menu_item_t alarm_items[] = {
    {"BATTERIA BASSA",  bat_change, bat_text, NULL, -1},
    {"SEGNALE DEBOLE",  lq_change,  lq_text,  NULL, -1},
    {"ALTEZZA MASSIMA", alt_change, alt_text, NULL, -1},
    {"INDIETRO",        NULL,       NULL,     NULL, -1},
};

static const menu_item_t visible_items[] = {
    {"SEGNALE",          show_change_OSD_EL_LINK,    show_text_OSD_EL_LINK,    NULL, -1},
    {"TEMPO VOLO",       show_change_OSD_EL_FLIGHT,  show_text_OSD_EL_FLIGHT,  NULL, -1},
    {"BITRATE E CANALE", show_change_OSD_EL_STATS,   show_text_OSD_EL_STATS,   NULL, -1},
    {"BATTERIA",         show_change_OSD_EL_BATTERY, show_text_OSD_EL_BATTERY, NULL, -1},
    {"NAVIGAZIONE",      show_change_OSD_EL_NAV,     show_text_OSD_EL_NAV,     NULL, -1},
    {"PAGINA 2",         NULL,                       NULL,                     NULL, PAGE_VISIBLE2},
    {"INDIETRO",         NULL,                       NULL,                     NULL, -1},
};

/* seconda pagina: ci si arriva da "PAGINA 2", ESC torna alla prima */
static const menu_item_t visible2_items[] = {
    {"CASA",             show_change_OSD_EL_HOME,    show_text_OSD_EL_HOME,    NULL, -1},
    {"REC E MIC",        show_change_OSD_EL_REC,     show_text_OSD_EL_REC,     NULL, -1},
    {"MODO VOLO",        show_change_OSD_EL_MODE,    show_text_OSD_EL_MODE,    NULL, -1},
    {"ORIZZONTE",        hz_change,                  hz_text,                  NULL, -1},
    {"MIRINO",           ch_vis_change,              ch_vis_text,              NULL, -1},
    {"INDIETRO",         NULL,                       NULL,                     NULL, -1},
};

static const menu_item_t position_items[] = {
    {"SEGNALE",          pos_change_OSD_EL_LINK,    pos_text_OSD_EL_LINK,    NULL, -1},
    {"TEMPO VOLO",       pos_change_OSD_EL_FLIGHT,  pos_text_OSD_EL_FLIGHT,  NULL, -1},
    {"BITRATE E CANALE", pos_change_OSD_EL_STATS,   pos_text_OSD_EL_STATS,   NULL, -1},
    {"BATTERIA",         pos_change_OSD_EL_BATTERY, pos_text_OSD_EL_BATTERY, NULL, -1},
    {"NAVIGAZIONE",      pos_change_OSD_EL_NAV,     pos_text_OSD_EL_NAV,     NULL, -1},
    {"CASA",             pos_change_OSD_EL_HOME,    pos_text_OSD_EL_HOME,    NULL, -1},
    {"REC E MIC",        pos_change_OSD_EL_REC,     pos_text_OSD_EL_REC,     NULL, -1},
    {"MODO VOLO",        pos_change_OSD_EL_MODE,    pos_text_OSD_EL_MODE,    NULL, -1},
    {"INDIETRO",         NULL,                      NULL,                    NULL, -1},
};

#define COUNT_OF(a) ((int)(sizeof(a) / sizeof((a)[0])))
static const menu_item_t models_items[] = {
    {"MODELLO ATTIVO",  model_change, model_text, NULL,      -1},
    {"RINOMINA",        NULL,         NULL,       NULL,      PAGE_RENAME},
    {"NUOVO MODELLO",   new_change,   new_text,   NULL,      -1},
    {"ELIMINA MODELLO", del_change,   del_text,   del_color, -1},
    {"INDIETRO",        NULL,         NULL,       NULL,      -1},
};

static const menu_item_t rename_items[] = {
    {"NOME",            NULL,          name_text,   name_color, -1},
    {"POSIZIONE",       cursor_change, cursor_text, NULL,       -1},
    {"LETTERA",         letter_change, letter_text, NULL,       -1},
    {"INDIETRO",        NULL,          NULL,        NULL,       -1},
};

static const menu_page_t pages[] = {
    [PAGE_MAIN]      = {LV_SYMBOL_SETTINGS "  IMPOSTAZIONI",       main_items,     COUNT_OF(main_items)},
    [PAGE_AIR]       = {LV_SYMBOL_UPLOAD "  UNITA ARIA",           air_items,      COUNT_OF(air_items)},
    [PAGE_VRX]       = {LV_SYMBOL_DOWNLOAD "  VRX",                vrx_items,      COUNT_OF(vrx_items)},
    [PAGE_SYSTEM]    = {LV_SYMBOL_SETTINGS "  SISTEMA",            system_items,   COUNT_OF(system_items)},
    [PAGE_VIDEO]     = {LV_SYMBOL_VIDEO "  VIDEO",                 video_items,    COUNT_OF(video_items)},
    [PAGE_LINK]      = {LV_SYMBOL_WIFI "  COLLEGAMENTO",           link_items,     COUNT_OF(link_items)},
    [PAGE_OSD]       = {LV_SYMBOL_EYE_OPEN "  OSD",                osd_items,      COUNT_OF(osd_items)},
    [PAGE_ALARMS]    = {LV_SYMBOL_WARNING "  ALLARMI",             alarm_items,    COUNT_OF(alarm_items)},
    [PAGE_RECORD]    = {LV_SYMBOL_SD_CARD "  REGISTRAZIONE",       record_items,   COUNT_OF(record_items)},
    [PAGE_AUDIO]     = {LV_SYMBOL_AUDIO "  MICROFONO",             audio_items,    COUNT_OF(audio_items)},
    [PAGE_VISIBLE]   = {LV_SYMBOL_EYE_OPEN "  ELEMENTI VISIBILI 1/2", visible_items,  COUNT_OF(visible_items)},
    [PAGE_VISIBLE2]  = {LV_SYMBOL_EYE_OPEN "  ELEMENTI VISIBILI 2/2", visible2_items, COUNT_OF(visible2_items)},
    [PAGE_POSITIONS] = {LV_SYMBOL_SETTINGS "  POSIZIONE ELEMENTI", position_items, COUNT_OF(position_items)},
    [PAGE_MODELS]    = {LV_SYMBOL_LIST "  MODELLI",                models_items,   COUNT_OF(models_items)},
    [PAGE_RENAME]    = {LV_SYMBOL_EDIT "  RINOMINA MODELLO",       rename_items,   COUNT_OF(rename_items)},
    [PAGE_MEDIA]     = {LV_SYMBOL_IMAGE "  GESTIONE MULTIMEDIA",   media_items,    COUNT_OF(media_items)},
    /* voci fatte al volo (file_item): count = righe massime */
    [PAGE_FILES_VRX] = {LV_SYMBOL_DOWNLOAD "  VRX",                NULL,           FILE_ROWS + 2},
    [PAGE_FILES_AIR] = {LV_SYMBOL_UPLOAD "  UNITA ARIA",           NULL,           FILE_ROWS + 2},
    [PAGE_FILE]      = {LV_SYMBOL_VIDEO "  VIDEO",                 file_items,     COUNT_OF(file_items)},
    [PAGE_POS]       = {LV_SYMBOL_GPS "  ULTIMA POSIZIONE",        pos_items,      COUNT_OF(pos_items)},
    [PAGE_COPY]      = {LV_SYMBOL_SAVE "  COPIA IMPOSTAZIONI",     copy_items,     COUNT_OF(copy_items)},
    [PAGE_SCAN]      = {LV_SYMBOL_WIFI "  CERCA CANALE",           scan_items,     COUNT_OF(scan_items)},
};

/* righe da creare: quante ne ha la pagina più lunga */
static int max_rows(void)
{
    int m = 0;
    for (int i = 0; i < COUNT_OF(pages); i++)
        if (pages[i].count > m) m = pages[i].count;
    return m;
}

/* voci della pagina: fisse, o fatte al volo nelle pagine dei file */
static int page_count(void)
{
    if (!is_file_page()) return pages[page].count;
    return file_shown > 0 ? file_shown + 2 : 2;
}

static const menu_item_t *item(int i)
{
    if (!is_file_page()) return &pages[page].items[i];
    if (file_shown == 0) return i == 0 ? &file_status_item : &file_back_item;
    if (i < file_shown) return &file_slot_items[i];
    return i == file_shown ? &file_delall_item : &file_back_item;
}

static bool is_readonly(int i)
{
    /* MCS con il link adattivo acceso: grigio e non selezionabile */
    if (item(i)->change == mcs_change && cfg->adaptive_link) return true;
    if ((item(i)->change == pos_change || item(i)->change == qr_change) && lastpos_count() == 0) return true;
    if (item(i)->change == copy_undo_change && !copy_undo_ok()) return true;
    /* canali: si scelgono solo dopo una ricerca riuscita */
    if (is_scan_row_fn(item(i)->change) && scan_state != SCAN_DONE) return true;
    /* video: RIPRODUCI solo se si può, CANCELLA non mentre registra */
    if (item(i)->change == play_change && !can_play()) return true;
    if (item(i)->change == actdel_change && act.busy) return true;
    return item(i)->change == NULL && item(i)->value_text != NULL && item(i)->subpage < 0;
}

/* sposta la selezione di 'dir' saltando le voci di sola lettura */
static void move_selection(int dir)
{
    do {
        selected = wrap(selected + dir, page_count());
    } while (is_readonly(selected));
}

/* --- disegno ------------------------------------------------------------- */

/* scrive titolo e nomi della pagina corrente, nasconde le righe in più */
static void show_page(void)
{
    /* qui ci sono numeri da copiare: SEGNALE PERSO non deve trasparire */
    lv_obj_set_style_bg_opa(panel, page == PAGE_POS ? LV_OPA_90 : LV_OPA_60, 0);
    if (is_file_page()) {
        /* titolo con la posizione nell'elenco: "VRX   1-7 / 22" */
        file_sync();
        char t[80];
        if (file_shown > 0 && file_total > FILE_ROWS)
            snprintf(t, sizeof(t), "%s   %d-%d / %d", T(pages[page].title), file_top + 1, file_top + file_shown, file_total);
        else if (file_shown > 0)
            snprintf(t, sizeof(t), "%s   %d", T(pages[page].title), file_total);
        else
            snprintf(t, sizeof(t), "%s", T(pages[page].title));
        lv_label_set_text(title_lbl, t);
    } else if (page == PAGE_FILE) {
        char t[64], l[40];
        file_label(l, sizeof(l), act_src, &act);
        snprintf(t, sizeof(t), LV_SYMBOL_VIDEO "  %s", l);
        lv_label_set_text(title_lbl, t);
    } else {
        lv_label_set_text(title_lbl, T(pages[page].title));
    }
    lv_label_set_text(hint_lbl, T(is_file_page() ? FILES_HINT : MENU_HINT));
    /* il logo solo sulla pagina principale: nelle altre serve spazio per le voci */
    if (logo_img) {
        if (page == PAGE_MAIN) lv_obj_remove_flag(logo_img, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(logo_img, LV_OBJ_FLAG_HIDDEN);
    }
    for (int i = 0; i < max_rows(); i++) {
        if (i >= page_count()) {
            lv_obj_add_flag(row_obj[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row_obj[i], LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(name_lbl[i], T(item(i)->name));
        lv_obj_set_style_text_color(name_lbl[i], is_readonly(i) ? lv_color_hex(0x8090A0) : lv_color_white(), 0);
        lv_obj_set_style_text_color(value_lbl[i], is_readonly(i) ? lv_color_hex(0x8090A0) : lv_color_hex(0xD0E4FF), 0);
        lv_label_set_text(value_lbl[i], item(i)->subpage >= 0 ? LV_SYMBOL_RIGHT : "");
    }
}

static void refresh(void)
{
    char buf[48];
    for (int i = 0; i < page_count(); i++) {
        bool sel = (i == selected);
        lv_obj_set_style_bg_opa(row_obj[i], sel ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        /* nome grigio se la voce non si puo' cambiare (per MCS dipende dal link adattivo) */
        lv_obj_set_style_text_color(name_lbl[i], is_readonly(i) ? lv_color_hex(0x8090A0) : lv_color_white(), 0);
        /* CERCA CANALE: l'avviso del drone acceso si deve notare */
        if (item(i)->name == scan_note && (scan_state == SCAN_DONE ? scan_air_on : link_now))
            lv_obj_set_style_text_color(name_lbl[i], lv_color_hex(0xFFC107), 0);
        if (item(i)->value_text) {
            item(i)->value_text(buf, sizeof(buf));
            if (item(i)->subpage >= 0) {          /* sottomenu con valore: "valore  >" */
                char tmp[64];
                snprintf(tmp, sizeof(tmp), "%s  " LV_SYMBOL_RIGHT, buf);
                lv_label_set_text(value_lbl[i], tmp);
            } else if (sel && !is_readonly(i) && !is_action_fn(item(i)->change)) {
                char tmp[64];
                snprintf(tmp, sizeof(tmp), LV_SYMBOL_LEFT "  %s  " LV_SYMBOL_RIGHT, buf);
                lv_label_set_text(value_lbl[i], tmp);
            } else {
                lv_label_set_text(value_lbl[i], buf);
            }
            /* colore speciale del valore, altrimenti quello normale */
            lv_color_t c = is_readonly(i) ? lv_color_hex(0x8090A0) : lv_color_hex(0xD0E4FF);
            if (item(i)->value_color) item(i)->value_color(&c);
            if (sel && is_scan_row_fn(item(i)->change)) c = lv_color_white();   /* verde e rosso sul blu non si leggono */
            lv_obj_set_style_text_color(value_lbl[i], c, 0);
        }
    }
}

static void go_to_page(int p, int sel)
{
    page = p;
    selected = sel;
    if (is_file_page()) file_sync();
    if (page == PAGE_SCAN) scan_sync();
    if (selected >= page_count()) selected = page_count() - 1;
    if (is_readonly(selected)) move_selection(+1);   /* mai partire da una riga di sola lettura */
    show_page();
    refresh();
}

/* elenchi dei file che arrivano dopo (unità aria): si ridisegna */
static void media_timer_cb(lv_timer_t *t)
{
    (void)t;
    scan_poll();
    if (!menu_is_open()) return;
    if (page == PAGE_SCAN) {
        if (scan_sync()) show_page();
        if (is_readonly(selected)) move_selection(+1);
        refresh();
        return;
    }
    if (page == PAGE_MEDIA) {
        if (media_version(MEDIA_VRX) != seen_version[MEDIA_VRX] || media_version(MEDIA_AIR) != seen_version[MEDIA_AIR]) {
            seen_version[MEDIA_VRX] = media_version(MEDIA_VRX);
            seen_version[MEDIA_AIR] = media_version(MEDIA_AIR);
            refresh();
        }
    } else if (page == PAGE_POS || page == PAGE_COPY) {
        if (is_readonly(selected)) move_selection(+1);
        refresh();
    } else if (page == PAGE_FILE || page == PAGE_SYSTEM) {
        refresh();                    /* RIPRODUCI e ABBINA dipendono da armato, stato dell'abbinamento */
    } else if (is_file_page() && media_version(file_src()) != seen_version[file_src()]) {
        show_page();
        if (selected >= page_count()) selected = page_count() - 1;
        if (is_readonly(selected)) move_selection(+1);
        refresh();
    }
}

void menu_create(lv_obj_t *parent, ichnusa_settings_t *settings)
{
    cfg = settings;
    int rows = max_rows();
    row_obj = lv_malloc(sizeof(lv_obj_t *) * rows);
    name_lbl = lv_malloc(sizeof(lv_obj_t *) * rows);
    value_lbl = lv_malloc(sizeof(lv_obj_t *) * rows);

    panel = lv_obj_create(parent);
    lv_obj_remove_style_all(panel);
    lv_obj_set_size(panel, 680, LV_SIZE_CONTENT);   /* largo per i nomi dei modelli lunghi */
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x101418), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_60, 0);   /* si vede il video dietro */
    lv_obj_set_style_radius(panel, 14, 0);
    /* niente cornice: solo il riquadro scuro trasparente */
    lv_obj_set_style_pad_all(panel, 16, 0);
    lv_obj_set_style_pad_row(panel, 4, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(panel);

#ifdef ICHNUSA_HAS_LOGO
    /* contenitore largo quanto il menu, con il logo al centro */
    logo_img = lv_obj_create(panel);
    lv_obj_remove_style_all(logo_img);
    lv_obj_set_size(logo_img, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_remove_flag(logo_img, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_bottom(logo_img, 14, 0);   /* spazio tra logo e IMPOSTAZIONI */
    lv_obj_t *img = lv_image_create(logo_img);
    lv_image_set_src(img, &ichnusa_logo);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
#endif

    title_lbl = lv_label_create(panel);
    lv_obj_set_style_text_font(title_lbl, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title_lbl, lv_color_white(), 0);
    lv_obj_set_style_pad_bottom(title_lbl, 8, 0);

    for (int i = 0; i < rows; i++) {
        lv_obj_t *row = lv_obj_create(panel);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, lv_pct(100), 38);
        lv_obj_set_style_bg_color(row, COL_SEL, 0);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_pad_hor(row, 12, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        row_obj[i] = row;

        name_lbl[i] = lv_label_create(row);
        lv_obj_align(name_lbl[i], LV_ALIGN_LEFT_MID, 0, 0);

        value_lbl[i] = lv_label_create(row);
        lv_obj_align(value_lbl[i], LV_ALIGN_RIGHT_MID, 0, 0);
    }

    lv_obj_t *hint = hint_lbl = lv_label_create(panel);
    lv_label_set_text(hint, T(MENU_HINT));
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(0x8090A0), 0);
    lv_obj_set_style_pad_top(hint, 8, 0);
    lv_obj_set_width(hint, lv_pct(100));

    /* versione a destra, sulla stessa riga dei suggerimenti */
    lv_obj_t *ver = lv_label_create(hint);
    lv_label_set_text(ver, "v" ICHNUSA_VERSION);
    lv_obj_set_style_text_color(ver, lv_color_hex(0x606870), 0);
    lv_obj_align(ver, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    qr_create(parent);
    lv_timer_create(media_timer_cb, 300, NULL);
}

void menu_open(void)
{
    depth = 0;
    go_to_page(PAGE_MAIN, 0);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel);
}

void menu_set_armed(bool armed) { armed_now = armed; }
void menu_set_link(bool link) { link_now = link; }

void menu_resume(void)
{
    if (!suspended) return;
    suspended = false;
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel);
    show_page();
    if (is_readonly(selected)) move_selection(+1);
    refresh();
}

bool menu_is_open(void)
{
    return !lv_obj_has_flag(panel, LV_OBJ_FLAG_HIDDEN);
}

void menu_set_close_cb(void (*cb)(void))
{
    close_cb = cb;
}

static void menu_close(void)
{
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    if (close_cb) close_cb();
}

/* apre un sottomenu ricordando dove eravamo */
static void enter_page(int p)
{
    if (depth >= MAX_DEPTH) return;
    stack[depth].page = page;
    stack[depth].sel = selected;
    depth++;
    /* elenchi dei file: si rileggono a ogni ingresso */
    if (p == PAGE_MEDIA) { media_reload(MEDIA_VRX); media_reload(MEDIA_AIR); }
    if (p == PAGE_FILES_VRX) media_reload(MEDIA_VRX);
    if (p == PAGE_FILES_AIR) media_reload(MEDIA_AIR);
    if (p == PAGE_FILES_VRX || p == PAGE_FILES_AIR) file_top = 0;   /* dalla pagina del video si torna allo stesso punto */
    delall_pending = false;
    if (p == PAGE_POS) pos_index = 0;
    if (p == PAGE_COPY) copy_enter();
    if (p == PAGE_SCAN && scan_state != SCAN_RUNNING) scan_state = SCAN_IDLE;   /* numeri di prima: ormai vecchi */
    go_to_page(p, 0);
}

/* ESC, INDIETRO, ESCI: torna alla pagina precedente; dalla principale chiude */
static void go_back(void)
{
    if (depth == 0) {
        menu_close();
        return;
    }
    depth--;
    go_to_page(stack[depth].page, stack[depth].sel);
}

void menu_handle_key(uint32_t key)
{
    if (qr_open()) { qr_close(); return; }
    const menu_item_t *it = item(selected);
    bool action = is_action_fn(it->change);
    /* la conferma di ELIMINA vale solo per il tasto subito dopo */
    if (!(key == LV_KEY_ENTER && it->change == del_change)) del_pending = false;
    if (it->change != del_change) del_target = -1;          /* si riparte dal modello attivo */
    if (it->change == del_change && (key == LV_KEY_LEFT || key == LV_KEY_RIGHT)) {
        del_pick(key == LV_KEY_LEFT ? -1 : +1);
        refresh();
        return;
    }
    if (!(key == LV_KEY_ENTER && it->change == reboot_change)) reboot_pending = false;
    if (!(key == LV_KEY_ENTER && it->change == pair_change)) pair_pending = false;
    if (!(key == LV_KEY_ENTER && it->change == copy_pending)) copy_pending = NULL;
    if (!(key == LV_KEY_ENTER && it->change == actdel_change)) act_del_pending = false;
    if (!(key == LV_KEY_ENTER && it->change == delall_change)) delall_pending = false;
    /* elenco dei file: SU sulla prima riga / GIU sull'ultima fanno scorrere */
    if (is_file_page() && file_shown > 0) {
        if (key == LV_KEY_DOWN && selected == file_shown - 1 && file_top + file_shown < file_total) {
            file_top++;
            show_page();
            refresh();
            return;
        }
        if (key == LV_KEY_UP && selected == 0 && file_top > 0) {
            file_top--;
            show_page();
            refresh();
            return;
        }
        if (key == LV_KEY_DOWN && selected == page_count() - 1 && file_top > 0) {
            file_top = 0;                 /* da INDIETRO si torna in cima all'elenco */
            selected = 0;
            show_page();
            refresh();
            return;
        }
    }
    if (key == LV_KEY_ENTER && it->change == reboot_change && reboot_pending) {
        reboot_change(+1);   /* chiude il menu: niente da ridisegnare dopo */
        return;
    }
    switch (key) {
    case LV_KEY_UP:    move_selection(-1); break;
    case LV_KEY_DOWN:  move_selection(+1); break;
    case LV_KEY_LEFT:  if (it->change && !action) it->change(-1); break;
    case LV_KEY_RIGHT:
        if (it->change && !action) it->change(+1);
        else if (it->subpage >= 0) { enter_page(it->subpage); return; }
        break;
    case LV_KEY_ENTER:
        if (it->subpage >= 0) { enter_page(it->subpage); return; }
        if (it->change == NULL) { go_back(); return; }
        it->change(+1);
        break;
    case LV_KEY_ESC:   go_back(); return;
    default:           return;
    }
    if (page == PAGE_SCAN && scan_sync()) show_page();
    if (it->change == lang_change || is_file_page()) {
        show_page();                  /* nomi e titolo nella nuova lingua / elenco cambiato */
        if (selected >= page_count()) selected = page_count() - 1;
        if (is_readonly(selected)) move_selection(+1);
    }
    refresh();
}
