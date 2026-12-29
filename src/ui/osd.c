/*
 * OSD: le informazioni disegnate sopra il video.
 *
 * Disposizione (schermo 16:9):
 *   alto-sinistra  : segnale (RSSI per antenna, qualità link)
 *   alto-centro    : tempo di volo, stato armato
 *   alto-destra    : bitrate, canale, pacchetti FEC/persi
 *   centro         : mirino + orizzonte artificiale, avvisi
 *   basso-sinistra : batteria
 *   basso-destra   : altitudine, velocità, distanza casa, GPS
 *
 * STILE OSD "BARRE": gli stessi riquadri, messi in fila dentro due barre a
 * tutta larghezza (in alto e in basso), al posto dei riquadri sparsi. Ogni
 * riquadro diventa una riga: valore grande + colonne di dati piccoli.
 *
 * Nota: i font integrati in LVGL contengono solo caratteri ASCII,
 * quindi nei testi a schermo niente lettere accentate.
 */
#include "ui/osd.h"
#include "ui/link_power.h"
#include "data/fc_modes.h"
#include "ui/lang.h"
#include "ui/lastpos.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* --- Colori --------------------------------------------------------------- */
/* Colore delle scritte, scelto dal menu (COLORE TESTO): text_col per i valori,
 * dim_col (una versione più scura) per titoli e dati secondari. */
static lv_color_t text_col, dim_col;
#define COL_TEXT   text_col
#define COL_DIM    dim_col
/* colori di stato: fissi, perché hanno un significato */
#define COL_GOOD   lv_color_hex(0x3DDC84)
#define COL_WARN   lv_color_hex(0xFFC107)
#define COL_BAD    lv_color_hex(0xFF4D4D)
#define COL_PANEL  lv_color_black()
#define COL_STALE  lv_color_hex(0x8A8A8A)   /* dato fermo, non più aggiornato */

#define RSSI_MIN (-90)
#define RSSI_MAX (-30)

static const ichnusa_settings_t *cfg;
/* area dell'OSD: tutto lo schermo, o con FORMATO 4:3 solo la parte centrale
 * dove PixelPilot mostra l'immagine (ai lati ci sono le bande nere) */
static lv_obj_t *osd_area;
static int32_t scr_w, scr_h;           /* misure dell'area */
static int applied_format = -1;        /* ultimo FORMATO applicato */

/* pannelli */
static lv_obj_t *link_panel, *stats_panel;
static lv_obj_t *el_panel[OSD_EL_COUNT]; /* riquadro di ogni elemento spostabile */
#define MAX_PANELS 9
static lv_obj_t *panels[MAX_PANELS];   /* tutti i riquadri, per la trasparenza */
static int panel_count;
static int applied_transparency = -1;  /* ultimo valore applicato */

/* STILE OSD a barre: due barre (in alto, in basso), ognuna con tre posti
 * (sinistra, centro, destra) in cui si mettono in fila i riquadri */
static lv_obj_t *osd_parent;           /* dove stanno i riquadri nello stile a riquadri */
static lv_obj_t *bar[2];               /* 0 = in alto, 1 = in basso */
static lv_obj_t *bar_slot[2][3];       /* sinistra, centro, destra */
static int applied_style = -1;         /* ultimo STILE OSD applicato */
static bool bars_mode(void) { return cfg->osd_style == OSD_STYLE_BARS; }

/* colonne di dati dentro i riquadri (es. V/cella sopra ampere): nei riquadri
 * si impilano come il resto, nelle barre stanno accanto al valore grande */
#define MAX_COLS 8
static lv_obj_t *cols[MAX_COLS];
static int col_count;

/* Ruolo di ogni scritta: decide quale colore riceve quando cambia COLORE TESTO */
typedef enum {
    ROLE_TEXT,   /* valore principale: colore scelto              */
    ROLE_DIM,    /* titolo o dato secondario: colore scelto, scuro */
    ROLE_STATUS, /* colore di stato (verde/giallo/rosso): non cambia */
} text_role_t;

/* Grandezza di ogni scritta: il font vero dipende da SCALA OSD */
typedef enum {
    SZ_SMALL,  /* titoli, dati secondari  */
    SZ_BODY,   /* valori normali          */
    SZ_BIG,    /* valori importanti       */
    SZ_HUGE,   /* tensione, avvisi        */
    SZ_COUNT
} text_size_t;

/* misura in pixel di ogni grandezza di scritta a SCALA OSD 100 % */
static const int32_t BASE_FONT_PX[SZ_COUNT] = {14, 20, 28, 40};

/* font disponibili (devono essere attivi in lv_conf.h), dal più piccolo */
static const struct { int32_t px; const lv_font_t *font; } FONTS[] = {
    {10, &lv_font_montserrat_10}, {12, &lv_font_montserrat_12}, {14, &lv_font_montserrat_14},
    {16, &lv_font_montserrat_16}, {18, &lv_font_montserrat_18}, {20, &lv_font_montserrat_20},
    {22, &lv_font_montserrat_22}, {24, &lv_font_montserrat_24}, {26, &lv_font_montserrat_26},
    {28, &lv_font_montserrat_28}, {30, &lv_font_montserrat_30}, {32, &lv_font_montserrat_32},
    {34, &lv_font_montserrat_34}, {36, &lv_font_montserrat_36}, {38, &lv_font_montserrat_38},
    {40, &lv_font_montserrat_40}, {42, &lv_font_montserrat_42}, {44, &lv_font_montserrat_44},
    {48, &lv_font_montserrat_48},
};

/* Tutte le misure dell'OSD (spazi, angoli, barre, mirino...) seguono SCALA OSD
 * e l'altezza dello schermo: le misure di base sono per 1280x720, a 1920x1080
 * diventano 1,5 volte più grandi. Così 100 % ha le stesse proporzioni a 720p e a
 * 1080p (RISOLUZIONE HDMI nel menu VRX). */
#define OSD_BASE_H 720
static int fit_scale = 100;   /* SCALA OSD usata davvero: quella scelta, o meno se in 4:3 non ci sta (fit_osd) */
static int32_t scaled(int32_t v)
{
    int32_t h = scr_h > 0 ? scr_h : OSD_BASE_H;
    return (v * fit_scale * h + 50 * OSD_BASE_H) / (100 * OSD_BASE_H);
}

/* il font più vicino alla misura giusta per questa grandezza di scritta */
static const lv_font_t *font_for(text_size_t size)
{
    if (bars_mode() && size == SZ_HUGE) size = SZ_BIG;   /* le barre restano basse */
    int32_t want = scaled(BASE_FONT_PX[size]);
    int best = 0;
    for (int i = 1; i < (int)(sizeof(FONTS) / sizeof(FONTS[0])); i++) {
        int32_t d = FONTS[i].px - want, bd = FONTS[best].px - want;
        if ((d < 0 ? -d : d) < (bd < 0 ? -bd : bd)) best = i;
    }
    return FONTS[best].font;
}

#define MAX_ROWS 16
static lv_obj_t *rows[MAX_ROWS];      /* righe orizzontali: spazio tra le colonne */
static int row_count;

#define MAX_LABELS 32
static lv_obj_t *labels[MAX_LABELS];
static text_role_t label_roles[MAX_LABELS];
static text_size_t label_sizes[MAX_LABELS];
static int label_count;
static int applied_text_color = -1;    /* ultimo colore applicato */
static int applied_scale = -1;         /* ultima SCALA OSD applicata */

/* widget aggiornati a ogni frame */
static lv_obj_t *rssi_bar[ICHNUSA_ANTENNAS];
static lv_obj_t *rssi_lbl[ICHNUSA_ANTENNAS];
static lv_obj_t *lq_lbl;
static lv_obj_t *time_lbl, *armed_lbl;
static lv_obj_t *rec_row, *rec_dot, *rec_lbl;   /* indicatore "REC" */
static lv_obj_t *mode_lbl;                       /* modalità di volo */
static lv_obj_t *mic_lbl;                        /* microfono acceso (nel riquadro REC) */
static lv_obj_t *stab_panel, *stab_lbl;          /* stabilizzazione, a destra del tempo volo */
static lv_obj_t *link_title, *battery_title, *home_title;   /* titoli fissi dei riquadri */
static int applied_lang = -1;                    /* lingua dei titoli fissi */

/* REC nella stessa posizione del TEMPO VOLO (visibile): non si impila ma sta
 * al suo fianco, vedi place_rec_beside() */
static bool rec_beside(void)
{
    return cfg->osd_pos[OSD_EL_REC] == cfg->osd_pos[OSD_EL_FLIGHT] && cfg->show_el[OSD_EL_FLIGHT];
}
static lv_obj_t *bitrate_lbl, *mcs_lbl, *channel_lbl, *pkts_lbl, *power_lbl, *temp_lbl;
static lv_obj_t *volt_lbl, *cell_lbl, *amp_lbl;
static lv_obj_t *alt_lbl, *spd_lbl, *gps_lbl;
static lv_obj_t *home_lbl, *home_arrow_box, *home_arrow_head, *home_arrow_shaft;
static lv_point_precise_t home_head_pts[3], home_shaft_pts[2];
static lv_obj_t *warn_lbl;
static lv_obj_t *warn_pos_lbl;   /* sotto SEGNALE PERSO: dov'era il drone */
static lv_obj_t *horizon;
static lv_obj_t *crosshair[3];   /* trattino sinistro, destro, punto */
static lv_point_precise_t horizon_pts[2];

/* ------------------------------------------------------------------------- */
/* Funzioni di supporto                                                       */
/* ------------------------------------------------------------------------- */

/* Come printf, ma scrive in una label. Usiamo vsnprintf della libreria C
 * perché la printf interna di LVGL, di default, non gestisce i float (%f). */
static void label_printf(lv_obj_t *lbl, const char *fmt, ...)
{
    char buf[64];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    lv_label_set_text(lbl, buf);
}

/* Riquadro semitrasparente che impila il contenuto in colonna */
static lv_obj_t *panel_create(lv_obj_t *parent, int el)   /* el < 0: riquadro che non sta in el_panel */
{
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(p, COL_PANEL, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_50, 0); /* poi impostata da apply_transparency() */
    lv_obj_set_style_radius(p, scaled(10), 0);   /* aggiornati da apply_osd_scale() */
    lv_obj_set_style_pad_all(p, scaled(12), 0);
    lv_obj_set_style_pad_row(p, scaled(4), 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(p, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    /* la posizione la decide apply_positions() */
    if (el >= 0) el_panel[el] = p;
    if (panel_count < MAX_PANELS) panels[panel_count++] = p;
    return p;
}

/* Contorno scuro intorno alle lettere, così il testo si legge anche quando
 * lo sfondo dei riquadri è trasparente e il video dietro è chiaro.
 * LVGL non ha un contorno per il testo: prima che la label disegni il suo
 * testo, lo disegniamo noi in nero spostato di 1-2 pixel nelle 8 direzioni.
 * Spessore: 1 px per i font piccoli (altrimenti le lettere si impastano),
 * 2 px da 28 punti in su. */
#define OUTLINE_PX 2   /* spessore massimo */

static int32_t outline_width(lv_obj_t *label)
{
    const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    return lv_font_get_line_height(font) >= 30 ? 2 : 1;
}

static void outline_event_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);

    /* il contorno esce di OUTLINE_PX dal bordo della label: LVGL deve saperlo
     * per non tagliarlo e per ridisegnare l'area giusta */
    if (lv_event_get_code(e) == LV_EVENT_REFR_EXT_DRAW_SIZE) {
        lv_event_set_ext_draw_size(e, OUTLINE_PX);
        return;
    }

    /* con lo sfondo pieno il contorno non si vede: risparmiamo il lavoro */
    if (cfg->osd_transparency == 0) return;

    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    lv_obj_init_draw_label_dsc(obj, LV_PART_MAIN, &dsc);
    dsc.text = lv_label_get_text(obj);
    dsc.color = lv_color_black();
    /* 80% di nero, ma rispettando l'opacità del testo/oggetto (es. il REC
     * che lampeggia): un testo invisibile non deve lasciare il contorno */
    dsc.opa = (lv_opa_t)((dsc.opa * LV_OPA_80) / 255);
    if (dsc.opa < LV_OPA_MIN) return;

    int32_t w = outline_width(obj);
    lv_area_t coords;
    lv_obj_get_content_coords(obj, &coords);
    static const int8_t dirs[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0},
                                      {1, 0},   {-1, 1}, {0, 1},  {1, 1}};
    lv_layer_t *layer = lv_event_get_layer(e);
    for (int i = 0; i < 8; i++) {
        lv_area_t a = coords;
        lv_area_move(&a, dirs[i][0] * w, dirs[i][1] * w);
        lv_draw_label(layer, &dsc, &a);
    }
}

static lv_obj_t *label_create(lv_obj_t *parent, text_size_t size, text_role_t role)
{
    const lv_font_t *font = font_for(size);
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_add_event_cb(l, outline_event_cb, LV_EVENT_DRAW_MAIN_BEGIN, NULL);
    lv_obj_add_event_cb(l, outline_event_cb, LV_EVENT_REFR_EXT_DRAW_SIZE, NULL);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, role == ROLE_DIM ? COL_DIM : COL_TEXT, 0);
    lv_label_set_text(l, "");
    if (label_count < MAX_LABELS) {
        labels[label_count] = l;
        label_roles[label_count] = role;
        label_sizes[label_count] = size;
        label_count++;
    }
    return l;
}

/* Riga orizzontale senza sfondo (per affiancare barra e testo) */
static lv_obj_t *row_create(lv_obj_t *parent)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, scaled(10), 0);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    if (row_count < MAX_ROWS) rows[row_count++] = r;
    return r;
}

/* Colonna senza sfondo (dati piccoli uno sopra l'altro) */
static lv_obj_t *col_create(lv_obj_t *parent)
{
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(c, scaled(4), 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    if (col_count < MAX_COLS) cols[col_count++] = c;
    return c;
}

static lv_obj_t *line_create(lv_obj_t *parent, lv_color_t color, int32_t width)
{
    lv_obj_t *ln = lv_line_create(parent);
    lv_obj_set_style_line_color(ln, color, 0);
    lv_obj_set_style_line_width(ln, width, 0);
    lv_obj_set_style_line_rounded(ln, true, 0);
    lv_obj_remove_flag(ln, LV_OBJ_FLAG_CLICKABLE);
    return ln;
}

/* verde / giallo / rosso in base a una percentuale */
static lv_color_t quality_color(int pct)
{
    if (pct >= 70) return COL_GOOD;
    if (pct >= 40) return COL_WARN;
    return COL_BAD;
}

/* Colore della barra di un'antenna, in dBm (non in percentuale della barra:
 * con le schede RTL8812 il video è perfetto fino a circa -70 dBm e regge fin
 * verso -85). Verde fino a -65, giallo fino a -78, poi rosso. */
#define RSSI_WARN (-65)
#define RSSI_BAD  (-78)
static lv_color_t rssi_color(int dbm)
{
    if (dbm >= RSSI_WARN) return COL_GOOD;
    if (dbm >= RSSI_BAD) return COL_WARN;
    return COL_BAD;
}

/* ------------------------------------------------------------------------- */
/* Creazione                                                                  */
/* ------------------------------------------------------------------------- */

static void create_link_panel(lv_obj_t *parent)
{
    link_panel = panel_create(parent, OSD_EL_LINK);

    lv_obj_t *title = link_title = label_create(link_panel, SZ_SMALL, ROLE_DIM);
    lv_label_set_text(title, T(LV_SYMBOL_WIFI "  SEGNALE"));

    lv_obj_t *ant = col_create(link_panel);
    for (int i = 0; i < ICHNUSA_ANTENNAS; i++) {
        lv_obj_t *row = row_create(ant);
        lv_obj_t *name = label_create(row, SZ_SMALL, ROLE_DIM);
        label_printf(name, "A%d", i + 1);

        rssi_bar[i] = lv_bar_create(row);
        lv_obj_set_size(rssi_bar[i], scaled(140), scaled(10));
        lv_bar_set_range(rssi_bar[i], RSSI_MIN, RSSI_MAX);
        lv_obj_set_style_bg_color(rssi_bar[i], lv_color_hex(0x404850), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(rssi_bar[i], LV_OPA_COVER, LV_PART_MAIN);

        rssi_lbl[i] = label_create(row, SZ_SMALL, ROLE_TEXT);
    }

    lq_lbl = label_create(link_panel, SZ_BIG, ROLE_STATUS);
}

static void create_stats_panel(lv_obj_t *parent)
{
    stats_panel = panel_create(parent, OSD_EL_STATS);

    bitrate_lbl = label_create(stats_panel, SZ_BIG, ROLE_TEXT);
    lv_obj_t *c1 = col_create(stats_panel), *c2 = col_create(stats_panel);
    mcs_lbl = label_create(c1, SZ_SMALL, ROLE_DIM);
    channel_lbl = label_create(c1, SZ_SMALL, ROLE_DIM);
    pkts_lbl = label_create(c2, SZ_SMALL, ROLE_DIM);
    power_lbl = label_create(c2, SZ_SMALL, ROLE_STATUS);
    temp_lbl = label_create(c2, SZ_SMALL, ROLE_STATUS);   /* temperatura unità aria */
}

static void create_flight_panel(lv_obj_t *parent)
{
    lv_obj_t *p = panel_create(parent, OSD_EL_FLIGHT);
    time_lbl = label_create(p, SZ_BIG, ROLE_TEXT);
    armed_lbl = label_create(p, SZ_SMALL, ROLE_STATUS);
}

/* Stabilizzazione della camera: "STAB" verde se accesa, "STAB OFF" se spenta.
 * Non è un riquadro spostabile: segue il tempo volo, vedi place_stab_beside() */
static void create_stab_panel(lv_obj_t *parent)
{
    stab_panel = panel_create(parent, -1);
    stab_lbl = label_create(stab_panel, SZ_BODY, ROLE_STATUS);
}

/* Modalità di volo: una parola sola, colorata in base al pericolo */
static void create_mode_panel(lv_obj_t *parent)
{
    lv_obj_t *p = panel_create(parent, OSD_EL_MODE);
    mode_lbl = label_create(p, SZ_BODY, ROLE_STATUS);
}

/* colore della modalità: normale per i modi di volo manuali/assistiti,
 * giallo per i modi automatici (il drone vola da solo), rosso per le emergenze */
/* colore del modo di volo: nomi di Betaflight, INAV e ArduCopter (data/fc_modes.c) */
static lv_color_t mode_color(const char *m)
{
    switch (ichnusa_mode_kind(m)) {
    case FC_MODE_DANGER:   return COL_BAD;
    case FC_MODE_ASSISTED: return COL_WARN;
    default:               return COL_TEXT;
    }
}

/* REC: riquadro a sé con pallino rosso + scritta; compare solo mentre si registra */
static void create_rec_panel(lv_obj_t *parent)
{
    lv_obj_t *p = panel_create(parent, OSD_EL_REC);
    lv_obj_t *line = row_create(p);           /* [● REC]  [♪ MIC] sulla stessa riga */
    lv_obj_set_style_pad_column(line, 16, 0);
    rec_row = row_create(line);
    lv_obj_set_style_pad_column(rec_row, 6, 0);
    rec_dot = lv_obj_create(rec_row);
    lv_obj_remove_style_all(rec_dot);
    lv_obj_set_style_bg_color(rec_dot, COL_BAD, 0);
    lv_obj_set_style_bg_opa(rec_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(rec_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_remove_flag(rec_dot, LV_OBJ_FLAG_CLICKABLE);
    rec_lbl = label_create(rec_row, SZ_BODY, ROLE_STATUS);
    lv_obj_set_style_text_color(rec_lbl, COL_BAD, 0);

    mic_lbl = label_create(line, SZ_BODY, ROLE_STATUS);
    lv_obj_set_style_text_color(mic_lbl, COL_GOOD, 0);
    lv_label_set_text(mic_lbl, LV_SYMBOL_AUDIO " MIC");
}

static void create_battery_panel(lv_obj_t *parent)
{
    lv_obj_t *p = panel_create(parent, OSD_EL_BATTERY);
    lv_obj_t *title = battery_title = label_create(p, SZ_SMALL, ROLE_DIM);
    lv_label_set_text(title, T(LV_SYMBOL_BATTERY_FULL "  BATTERIA"));
    volt_lbl = label_create(p, SZ_HUGE, ROLE_TEXT);
    lv_obj_t *c = col_create(p);
    cell_lbl = label_create(c, SZ_SMALL, ROLE_DIM);
    amp_lbl = label_create(c, SZ_BODY, ROLE_TEXT);
}

static void create_nav_panel(lv_obj_t *parent)
{
    lv_obj_t *p = panel_create(parent, OSD_EL_NAV);
    alt_lbl = label_create(p, SZ_BODY, ROLE_TEXT);
    spd_lbl = label_create(p, SZ_BODY, ROLE_TEXT);
    gps_lbl = label_create(p, SZ_SMALL, ROLE_DIM);
}

/* Casa: freccia che punta verso il punto di decollo + distanza */
static void create_home_panel(lv_obj_t *parent)
{
    lv_obj_t *p = panel_create(parent, OSD_EL_HOME);
    lv_obj_t *row = row_create(p);

    home_arrow_box = lv_obj_create(row);
    lv_obj_remove_style_all(home_arrow_box);
    lv_obj_remove_flag(home_arrow_box, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    home_arrow_shaft = line_create(home_arrow_box, COL_TEXT, 4);
    home_arrow_head = line_create(home_arrow_box, COL_TEXT, 4);
    lv_obj_set_style_line_rounded(home_arrow_shaft, true, 0);
    lv_obj_set_style_line_rounded(home_arrow_head, true, 0);

    lv_obj_t *col = lv_obj_create(row);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(col, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *title = home_title = label_create(col, SZ_SMALL, ROLE_DIM);
    lv_label_set_text(title, T(LV_SYMBOL_HOME "  CASA"));
    home_lbl = label_create(col, SZ_BIG, ROLE_TEXT);
}

#define HOME_AHEAD_DEG 15.0f /* tolleranza per "muso verso casa" */

/* Ridisegna la freccia: grande quanto il testo della distanza, ruotata di dir_deg
 * (0 = in alto = davanti, senso orario). */
static void update_home_arrow(float dir_deg)
{
    int32_t box = lv_font_get_line_height(lv_obj_get_style_text_font(home_lbl, 0)) * 3 / 2;
    lv_obj_set_size(home_arrow_box, box, box);
    float c = box / 2.0f, r = box * 0.42f;
    float a = dir_deg * 3.14159265f / 180.0f;
    float dx = sinf(a), dy = -cosf(a);            /* versore della direzione */
    float tipx = c + dx * r, tipy = c + dy * r;
    home_shaft_pts[0] = (lv_point_precise_t){c - dx * r, c - dy * r};
    home_shaft_pts[1] = (lv_point_precise_t){tipx, tipy};
    for (int s = -1; s <= 1; s += 2) {            /* le due alette, a ±35° dalla punta */
        float wa = a + 3.14159265f + s * 0.61f;
        home_head_pts[s < 0 ? 0 : 2] = (lv_point_precise_t){tipx + sinf(wa) * r * 0.6f, tipy - cosf(wa) * r * 0.6f};
    }
    home_head_pts[1] = home_shaft_pts[1];
    lv_line_set_points(home_arrow_shaft, home_shaft_pts, 2);
    lv_line_set_points(home_arrow_head, home_head_pts, 3);
    int32_t w = box >= 48 ? 5 : (box >= 36 ? 4 : 3);
    lv_obj_set_style_line_width(home_arrow_shaft, w, 0);
    lv_obj_set_style_line_width(home_arrow_head, w, 0);
    /* verde quando il muso è puntato verso casa (entro HOME_AHEAD_DEG) */
    float off = fmodf(fabsf(dir_deg), 360.0f);
    if (off > 180.0f) off = 360.0f - off;
    lv_color_t col = off <= HOME_AHEAD_DEG ? COL_GOOD : COL_TEXT;
    lv_obj_set_style_line_color(home_arrow_shaft, col, 0);
    lv_obj_set_style_line_color(home_arrow_head, col, 0);
}

static void create_center(lv_obj_t *parent)
{
    /* Orizzonte: una linea lunga che ruota con il roll e si sposta con il pitch.
     * L'oggetto linea copre tutto lo schermo, così i punti sono in coordinate schermo. */
    horizon = line_create(parent, COL_TEXT, 3); /* segue COLORE TESTO */
    lv_obj_set_style_line_opa(horizon, LV_OPA_70, 0);
    lv_obj_set_pos(horizon, 0, 0);
    lv_obj_set_size(horizon, scr_w, scr_h);

    /* Mirino fisso al centro: due trattini e un punto (misure in apply_crosshair) */
    lv_obj_t *l = line_create(parent, COL_WARN, 4);
    crosshair[0] = l;
    lv_obj_set_pos(l, 0, 0);
    lv_obj_set_size(l, scr_w, scr_h);

    lv_obj_t *r = line_create(parent, COL_WARN, 4);
    crosshair[1] = r;
    lv_obj_set_pos(r, 0, 0);
    lv_obj_set_size(r, scr_w, scr_h);

    lv_obj_t *dot = lv_obj_create(parent);
    crosshair[2] = dot;
    lv_obj_remove_style_all(dot);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, COL_WARN, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_align(dot, LV_ALIGN_CENTER, 0, 0);

    /* Avvisi grandi, sopra il mirino */
    warn_lbl = label_create(parent, SZ_HUGE, ROLE_STATUS);
    lv_obj_set_style_text_color(warn_lbl, COL_BAD, 0);
    lv_obj_set_style_bg_color(warn_lbl, COL_PANEL, 0);
    lv_obj_set_style_bg_opa(warn_lbl, LV_OPA_60, 0);
    lv_obj_add_flag(warn_lbl, LV_OBJ_FLAG_HIDDEN);
    warn_pos_lbl = label_create(parent, SZ_BIG, ROLE_TEXT);
    lv_obj_set_style_bg_color(warn_pos_lbl, COL_PANEL, 0);
    lv_obj_set_style_bg_opa(warn_pos_lbl, LV_OPA_60, 0);
    lv_obj_add_flag(warn_pos_lbl, LV_OBJ_FLAG_HIDDEN);
    /* misure di mirino, orizzonte e avvisi: apply_osd_scale() */
}

/* mirino: lunghezza dei trattini, spessore e punto seguono SCALA OSD */
static void apply_crosshair(void)
{
    static lv_point_precise_t left[2], right[2];
    int32_t cx = scr_w / 2, cy = scr_h / 2;
    int32_t outer = scaled(50), inner = scaled(15);
    int32_t w = scaled(4) < 2 ? 2 : scaled(4);
    left[0] = (lv_point_precise_t){cx - outer, cy};
    left[1] = (lv_point_precise_t){cx - inner, cy};
    right[0] = (lv_point_precise_t){cx + inner, cy};
    right[1] = (lv_point_precise_t){cx + outer, cy};
    lv_line_set_points(crosshair[0], left, 2);
    lv_line_set_points(crosshair[1], right, 2);
    lv_obj_set_style_line_width(crosshair[0], w, 0);
    lv_obj_set_style_line_width(crosshair[1], w, 0);
    int32_t dot = scaled(8) < 4 ? 4 : scaled(8);
    lv_obj_set_size(crosshair[2], dot, dot);
    lv_obj_align(crosshair[2], LV_ALIGN_CENTER, 0, 0);
}

/* avviso al centro (SEGNALE PERSO...): margini, angoli e distanza dal mirino */
static void apply_warning_box(void)
{
    lv_obj_set_style_pad_hor(warn_lbl, scaled(16), 0);
    lv_obj_set_style_pad_ver(warn_lbl, scaled(6), 0);
    lv_obj_set_style_radius(warn_lbl, scaled(8), 0);
    lv_obj_align(warn_lbl, LV_ALIGN_CENTER, 0, -scaled(140));
    lv_obj_set_style_pad_hor(warn_pos_lbl, scaled(12), 0);
    lv_obj_set_style_pad_ver(warn_pos_lbl, scaled(4), 0);
    lv_obj_set_style_radius(warn_pos_lbl, scaled(8), 0);
    lv_obj_align(warn_pos_lbl, LV_ALIGN_CENTER, 0, -scaled(82));
}

static void apply_osd_scale(void);

static void measure_area(void)
{
    lv_display_t *disp = lv_obj_get_display(osd_area);
    int32_t w = lv_display_get_horizontal_resolution(disp);
    scr_h = lv_display_get_vertical_resolution(disp);
    scr_w = cfg->format_4_3 && scr_h * 4 / 3 < w ? scr_h * 4 / 3 : w;
    applied_format = cfg->format_4_3;
    lv_obj_set_size(osd_area, scr_w, scr_h);
    lv_obj_align(osd_area, LV_ALIGN_CENTER, 0, 0);
}

void osd_create(lv_obj_t *parent, const ichnusa_settings_t *settings)
{
    cfg = settings;
    text_col = lv_color_hex(ICHNUSA_TEXT_COLORS[cfg->text_color_idx].rgb);
    dim_col = lv_color_mix(text_col, lv_color_black(), 180); /* ~70% di luminosità */
    applied_text_color = cfg->text_color_idx;
    fit_scale = cfg->osd_scale;
    osd_area = lv_obj_create(parent);
    lv_obj_remove_style_all(osd_area);
    lv_obj_remove_flag(osd_area, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    parent = osd_area;
    measure_area();

    create_center(parent); /* per primo: resta sotto i pannelli */
    create_link_panel(parent);
    create_stats_panel(parent);
    create_flight_panel(parent);
    create_battery_panel(parent);
    create_nav_panel(parent);
    create_home_panel(parent);
    create_rec_panel(parent);
    create_mode_panel(parent);
    create_stab_panel(parent);
    osd_parent = parent;
    for (int b = 0; b < 2; b++) {
        bar[b] = lv_obj_create(parent);
        lv_obj_remove_style_all(bar[b]);
        lv_obj_set_style_bg_color(bar[b], COL_PANEL, 0);
        lv_obj_remove_flag(bar[b], LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(bar[b], LV_OBJ_FLAG_HIDDEN);
        for (int k = 0; k < 3; k++) {
            lv_obj_t *sl = bar_slot[b][k] = lv_obj_create(bar[b]);
            lv_obj_remove_style_all(sl);
            lv_obj_set_size(sl, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(sl, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(sl, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_remove_flag(sl, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        }
    }
    apply_osd_scale();     /* misure di mirino, orizzonte e avvisi (applied_scale = -1) */
}

/* ------------------------------------------------------------------------- */
/* Aggiornamento                                                              */
/* ------------------------------------------------------------------------- */

/* Trasparenza dello sfondo dei riquadri: 0% = nero pieno, 100% = solo testo.
 * Si applica solo quando il valore cambia, per non ridisegnare a ogni frame. */
static void apply_transparency(void)
{
    if (cfg->osd_transparency == applied_transparency) return;
    applied_transparency = cfg->osd_transparency;
    lv_opa_t opa = (lv_opa_t)(LV_OPA_COVER * (100 - applied_transparency) / 100);
    for (int i = 0; i < panel_count; i++) {
        lv_obj_set_style_bg_opa(panels[i], bars_mode() ? LV_OPA_TRANSP : opa, 0);
        lv_obj_invalidate(panels[i]); /* ridisegna anche il contorno delle scritte */
    }
    for (int b = 0; b < 2; b++) {
        lv_obj_set_style_bg_opa(bar[b], bars_mode() ? opa : LV_OPA_TRANSP, 0);
        lv_obj_invalidate(bar[b]);
    }
}

/* Colore delle scritte: ricolora tutte le label con ruolo TEXT o DIM e
 * l'orizzonte. Anche qui, solo quando il valore cambia. */
static void apply_text_color(void)
{
    if (cfg->text_color_idx == applied_text_color) return;
    applied_text_color = cfg->text_color_idx;
    text_col = lv_color_hex(ICHNUSA_TEXT_COLORS[applied_text_color].rgb);
    dim_col = lv_color_mix(text_col, lv_color_black(), 180);
    for (int i = 0; i < label_count; i++) {
        if (label_roles[i] == ROLE_TEXT) lv_obj_set_style_text_color(labels[i], text_col, 0);
        else if (label_roles[i] == ROLE_DIM) lv_obj_set_style_text_color(labels[i], dim_col, 0);
    }
    lv_obj_set_style_line_color(horizon, text_col, 0);
}

/* SCALA OSD: cambia il font di ogni scritta secondo la sua grandezza e, in
 * proporzione, spaziature e angoli dei riquadri, barre RSSI, mirino, orizzonte,
 * avvisi e distanze dal bordo. La freccia di casa e il pallino del REC seguono
 * già da soli la misura del loro testo. */
static void apply_osd_scale(void)
{
    if (fit_scale == applied_scale) return;
    applied_scale = fit_scale;
    for (int i = 0; i < label_count; i++) {
        lv_obj_set_style_text_font(labels[i], font_for(label_sizes[i]), 0);
        lv_obj_refresh_ext_draw_size(labels[i]);
    }
    for (int i = 0; i < row_count; i++) lv_obj_set_style_pad_column(rows[i], scaled(10), 0);
    apply_crosshair();
    apply_warning_box();
    lv_obj_set_style_line_width(horizon, scaled(3) < 2 ? 2 : scaled(3), 0);
    bool bars = bars_mode();
    for (int i = 0; i < panel_count; i++) {
        lv_obj_set_style_radius(panels[i], bars ? 0 : scaled(10), 0);
        lv_obj_set_style_pad_all(panels[i], bars ? 0 : scaled(12), 0);
        lv_obj_set_style_pad_row(panels[i], scaled(4), 0);
        lv_obj_set_style_pad_column(panels[i], scaled(12), 0);
    }
    for (int i = 0; i < col_count; i++) lv_obj_set_style_pad_row(cols[i], scaled(4), 0);
    for (int b = 0; b < 2; b++)
        for (int k = 0; k < 3; k++) lv_obj_set_style_pad_column(bar_slot[b][k], scaled(22), 0);
    for (int i = 0; i < ICHNUSA_ANTENNAS; i++)
        lv_obj_set_size(rssi_bar[i], scaled(bars ? 60 : 140), scaled(10));
}

/* --- Posizione dei riquadri ------------------------------------------------ */

#define OSD_MARGIN scaled(20)   /* distanza dal bordo dello schermo */
#define OSD_GAP    scaled(10)   /* spazio tra riquadri impilati     */

/* stesso ordine di ICHNUSA_OSD_POS_NAMES in settings.h */
static const lv_align_t OSD_POS_ALIGN[ICHNUSA_OSD_POS_COUNT] = {
    LV_ALIGN_TOP_LEFT,    LV_ALIGN_TOP_MID,    LV_ALIGN_TOP_RIGHT,
    LV_ALIGN_LEFT_MID,    LV_ALIGN_RIGHT_MID,
    LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_MID, LV_ALIGN_BOTTOM_RIGHT,
};

/* ciò da cui dipende la disposizione: se non cambia, non si ricalcola */
typedef struct {
    int pos[OSD_EL_COUNT];
    int size;
    bool hidden[OSD_EL_COUNT];
    bool rec_parts[2];       /* REC e MIC cambiano la misura del loro riquadro */
    int style;               /* STILE OSD */
} layout_key_t;
static layout_key_t applied_layout;
static bool layout_valid;

/* Mette ogni riquadro nella sua posizione. Più riquadri nella stessa posizione
 * vengono impilati nell'ordine di osd_element_t, a OSD_GAP di distanza.
 * Il testo dentro il riquadro si allinea verso il bordo più vicino. */
/* REC nella stessa posizione del TEMPO VOLO: non si impila, sta al suo fianco
 * (a sinistra; a destra se il tempo volo è sul bordo sinistro dello schermo). */

static bool outside_area(const lv_area_t *r)
{
    lv_area_t a;
    lv_obj_get_coords(osd_area, &a);
    return r->x1 < a.x1 || r->y1 < a.y1 || r->x2 > a.x2 || r->y2 > a.y2;
}

/* tiene REC attaccato al tempo volo (chiamata a ogni aggiornamento: la
 * larghezza del tempo volo cambia un poco con le cifre) */
/* il riquadro REC esce dallo schermo o copre un altro riquadro visibile? */
static bool rec_collides(void)
{
    lv_obj_t *rec = el_panel[OSD_EL_REC];
    lv_obj_update_layout(rec);
    lv_area_t r;
    lv_obj_get_coords(rec, &r);
    if (outside_area(&r)) return true;
    for (int e = 0; e < OSD_EL_COUNT; e++) {
        if (e == OSD_EL_REC || lv_obj_has_flag(el_panel[e], LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t o;
        lv_obj_get_coords(el_panel[e], &o);
        if (r.x1 <= o.x2 && o.x1 <= r.x2 && r.y1 <= o.y2 && o.y1 <= r.y2) return true;
    }
    return false;
}

/* REC accanto al tempo di volo: a sinistra (a destra se il tempo di volo è sul
 * bordo sinistro). Se lì non c'è posto (es. SCALA OSD grande) prova l'altro
 * lato, e se non c'è nemmeno lì si mette in fondo alla pila del tempo di volo. */
static void place_rec_beside(void)
{
    if (!rec_beside() || lv_obj_has_flag(el_panel[OSD_EL_REC], LV_OBJ_FLAG_HIDDEN)) return;
    lv_obj_t *rec = el_panel[OSD_EL_REC], *flight = el_panel[OSD_EL_FLIGHT];
    int pos = cfg->osd_pos[OSD_EL_FLIGHT];
    bool on_left_edge = (pos == POS_TOP_LEFT || pos == POS_LEFT || pos == POS_BOTTOM_LEFT);
    for (int side = 0; side < 2; side++) {
        bool right = on_left_edge ? side == 0 : side == 1;
        if (right) lv_obj_align_to(rec, flight, LV_ALIGN_OUT_RIGHT_MID, OSD_GAP, 0);
        else lv_obj_align_to(rec, flight, LV_ALIGN_OUT_LEFT_MID, -OSD_GAP, 0);
        if (!rec_collides()) return;
    }

    /* in fondo alla pila: sotto l'ultimo riquadro (sopra il primo se la pila è in basso) */
    bool bottom = pos >= POS_BOTTOM_LEFT;
    lv_obj_t *end = flight;
    lv_area_t ea;
    lv_obj_get_coords(end, &ea);
    for (int e = 0; e < OSD_EL_COUNT; e++) {
        if (e == OSD_EL_REC || cfg->osd_pos[e] != pos || lv_obj_has_flag(el_panel[e], LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_get_coords(el_panel[e], &a);
        if (bottom ? a.y1 < ea.y1 : a.y2 > ea.y2) { end = el_panel[e]; ea = a; }
    }
    lv_align_t al = bottom ? LV_ALIGN_OUT_TOP_MID : LV_ALIGN_OUT_BOTTOM_MID;
    if (on_left_edge) al = bottom ? LV_ALIGN_OUT_TOP_LEFT : LV_ALIGN_OUT_BOTTOM_LEFT;
    else if (pos == POS_TOP_RIGHT || pos == POS_RIGHT || pos == POS_BOTTOM_RIGHT)
        al = bottom ? LV_ALIGN_OUT_TOP_RIGHT : LV_ALIGN_OUT_BOTTOM_RIGHT;
    lv_obj_align_to(rec, end, al, 0, bottom ? -OSD_GAP : OSD_GAP);
}

static void set_visible(lv_obj_t *obj, bool visible);

/* l'oggetto esce dallo schermo o copre un riquadro visibile? */
static bool obj_collides(lv_obj_t *obj)
{
    lv_obj_update_layout(obj);
    lv_area_t r;
    lv_obj_get_coords(obj, &r);
    if (outside_area(&r)) return true;
    for (int e = 0; e < OSD_EL_COUNT; e++) {
        if (el_panel[e] == obj || lv_obj_has_flag(el_panel[e], LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t o;
        lv_obj_get_coords(el_panel[e], &o);
        if (r.x1 <= o.x2 && o.x1 <= r.x2 && r.y1 <= o.y2 && o.y1 <= r.y2) return true;
    }
    return false;
}

/* STAB a destra del tempo volo (o a destra di REC, se REC è lì). Se a destra
 * non c'è posto (tempo volo sul bordo destro) prova a sinistra; se non c'è
 * posto da nessuna parte non si mostra, per non coprire altro. */
static void place_stab_beside(void)
{
    lv_obj_t *flight = el_panel[OSD_EL_FLIGHT], *rec = el_panel[OSD_EL_REC];
    if (lv_obj_has_flag(flight, LV_OBJ_FLAG_HIDDEN)) { set_visible(stab_panel, false); return; }
    set_visible(stab_panel, true);
    bool rec_here = rec_beside() && !lv_obj_has_flag(rec, LV_OBJ_FLAG_HIDDEN);
    lv_area_t f, r;
    lv_obj_get_coords(flight, &f);
    if (rec_here) lv_obj_get_coords(rec, &r);
    bool rec_right = rec_here && r.x1 > f.x1;
    lv_obj_t *right_of = rec_right ? rec : flight;
    lv_obj_t *left_of = (rec_here && !rec_right) ? rec : flight;
    lv_obj_align_to(stab_panel, right_of, LV_ALIGN_OUT_RIGHT_MID, OSD_GAP, 0);
    if (!obj_collides(stab_panel)) return;
    lv_obj_align_to(stab_panel, left_of, LV_ALIGN_OUT_LEFT_MID, -OSD_GAP, 0);
    if (!obj_collides(stab_panel)) return;
    set_visible(stab_panel, false);
}

/* allinea il contenuto di un riquadro (e delle sue colonne) verso un bordo */
static void set_cross(lv_obj_t *panel, lv_flex_align_t cross)
{
    lv_obj_set_style_flex_cross_place(panel, cross, 0);
    for (int i = 0; i < col_count; i++)
        if (lv_obj_get_parent(cols[i]) == panel) lv_obj_set_style_flex_cross_place(cols[i], cross, 0);
}

/* FORMATO: l'OSD sta dentro l'immagine. Si applica solo quando cambia. */
static void apply_format(void)
{
    if (cfg->format_4_3 == applied_format) return;
    measure_area();
    lv_obj_set_size(horizon, scr_w, scr_h);
    lv_obj_set_size(crosshair[0], scr_w, scr_h);
    lv_obj_set_size(crosshair[1], scr_w, scr_h);
    applied_scale = -1;      /* mirino da rimettere al centro */
    layout_valid = false;    /* riquadri e barre da ridisporre */
}

/* STILE OSD: riquadri in colonna (sparsi sullo schermo) o in riga (dentro
 * le barre). Si applica solo quando cambia. */
static void apply_style(void)
{
    if (cfg->osd_style == applied_style) return;
    applied_style = cfg->osd_style;
    bool bars = bars_mode();
    for (int i = 0; i < panel_count; i++) {
        lv_obj_t *p = panels[i];
        if (!bars) lv_obj_set_parent(p, osd_parent);
        lv_obj_set_flex_flow(p, bars ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(p, LV_FLEX_ALIGN_START,
                              bars ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        set_cross(p, bars ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START);
    }
    /* nelle barre i dati in colonna stanno allineati a sinistra */
    if (bars)
        for (int i = 0; i < col_count; i++) lv_obj_set_style_flex_cross_place(cols[i], LV_FLEX_ALIGN_START, 0);
    /* nelle barre i titoli SEGNALE e BATTERIA non servono: si capisce dai valori */
    set_visible(link_title, !bars);
    set_visible(battery_title, !bars);
    for (int b = 0; b < 2; b++) set_visible(bar[b], bars);
    applied_transparency = applied_scale = -1;   /* sfondi, font e misure da rifare */
    layout_valid = false;
}

/* in quale barra (0 in alto, 1 in basso) e in quale posto (0 sinistra,
 * 1 centro, 2 destra) va una posizione dello stile a riquadri */
static void bar_place(int pos, int *b, int *k)
{
    *b = pos >= POS_BOTTOM_LEFT;
    if (pos == POS_TOP_LEFT || pos == POS_LEFT || pos == POS_BOTTOM_LEFT) *k = 0;
    else if (pos == POS_TOP_MID || pos == POS_BOTTOM_MID) *k = 1;
    else *k = 2;
}

#define BAR_PAD_X  scaled(16)   /* spazio tra il bordo della barra e le scritte */
#define BAR_MARGIN scaled(40)   /* distanza delle barre dal bordo dello schermo */
static int32_t bar_width(void) { return scr_w - 2 * BAR_MARGIN; }

static bool stab_wanted;     /* STAB da mostrare nelle barre (c'è il tempo volo) */
static bool bar_overlap;     /* il centro di una barra copre i lati anche con gli spazi stretti */
static bool stab_no_room;    /* STAB tolto perché il centro della barra non ci stava */

/* Il gruppo al centro di una barra tocca quelli ai lati? Allora si mette a
 * metà dello spazio libero tra i due (le misure cambiano con le cifre: si
 * ricontrolla a ogni aggiornamento). Se non ci sta proprio, invece di finire
 * sopra LQ o sopra i dati a destra: prima si toglie STAB, poi si stringono gli
 * spazi tra le sue scritte. */
static void center_bar_slots(void)
{
    if (!bars_mode()) return;
    bar_overlap = false;
    for (int b = 0; b < 2; b++) {
        lv_obj_t *l = bar_slot[b][0], *c = bar_slot[b][1], *rr = bar_slot[b][2];
        bool stab_here = stab_wanted && lv_obj_get_parent(stab_panel) == c;
        lv_obj_set_style_pad_column(c, scaled(22), 0);
        if (stab_here) set_visible(stab_panel, true);
        lv_obj_update_layout(bar[b]);
        int32_t lw = lv_obj_get_width(l), cw = lv_obj_get_width(c), rw = lv_obj_get_width(rr);
        int32_t gap = scaled(24);
        int32_t w = bar_width();                      /* misure dentro la barra */
        int32_t free_x1 = BAR_PAD_X + (lw > 0 ? lw + gap : 0);
        int32_t free_x2 = w - BAR_PAD_X - (rw > 0 ? rw + gap : 0);
        int32_t room = free_x2 - free_x1;
        if (stab_here) {
            /* un margine per tornare a mostrarlo: niente STAB che appare e
             * sparisce quando cambia una cifra */
            stab_no_room = cw > room - (stab_no_room ? scaled(30) : 0);
            if (stab_no_room) {
                set_visible(stab_panel, false);
                lv_obj_update_layout(bar[b]);
                cw = lv_obj_get_width(c);
            }
        }
        if (cw > room) {                              /* ancora troppo largo */
            lv_obj_set_style_pad_column(c, scaled(8), 0);
            lv_obj_update_layout(bar[b]);
            cw = lv_obj_get_width(c);
        }
        if (cw > room) bar_overlap = true;
        int32_t x = (w - cw) / 2;                     /* al centro della barra */
        if (x < free_x1 || x + cw > free_x2) x = (free_x1 + free_x2 - cw) / 2;
        lv_obj_align(c, LV_ALIGN_LEFT_MID, x, 0);
    }
}

/* Mette i riquadri nelle barre, in fila nell'ordine di osd_element_t.
 * REC sta subito prima del tempo di volo, STAB subito dopo. */
static void apply_bar_positions(const bool *hidden)
{
    int idx[2][3] = {{0}};
    for (int e = 0; e < OSD_EL_COUNT; e++) {
        if (e == OSD_EL_REC) continue;   /* lo mette il tempo di volo */
        int b, k;
        bar_place(cfg->osd_pos[e], &b, &k);
        lv_obj_t *sl = bar_slot[b][k];
        if (e == OSD_EL_FLIGHT) {
            lv_obj_set_parent(el_panel[OSD_EL_REC], sl);
            lv_obj_move_to_index(el_panel[OSD_EL_REC], idx[b][k]++);
        }
        lv_obj_set_parent(el_panel[e], sl);
        lv_obj_move_to_index(el_panel[e], idx[b][k]++);
        if (e == OSD_EL_FLIGHT) {
            lv_obj_set_parent(stab_panel, sl);
            lv_obj_move_to_index(stab_panel, idx[b][k]++);
            stab_wanted = !hidden[OSD_EL_FLIGHT];
            set_visible(stab_panel, stab_wanted);
        }
    }

    lv_obj_update_layout(osd_parent);
    int32_t pad = scaled(8);
    for (int b = 0; b < 2; b++) {
        int32_t h = 0;
        bool any = false;
        for (int k = 0; k < 3; k++) {
            lv_obj_t *sl = bar_slot[b][k];
            int32_t sh = lv_obj_get_height(sl);
            if (sh > h) h = sh;
            for (uint32_t i = 0; i < lv_obj_get_child_count(sl); i++)
                if (!lv_obj_has_flag(lv_obj_get_child(sl, (int32_t)i), LV_OBJ_FLAG_HIDDEN)) any = true;
        }
        set_visible(bar[b], any);
        /* staccate dal bordo come i riquadri (alcuni schermi e occhiali tagliano
         * un poco i bordi), con gli angoli arrotondati */
        lv_obj_set_size(bar[b], bar_width(), h + 2 * pad);
        lv_obj_set_style_radius(bar[b], scaled(10), 0);
        lv_obj_align(bar[b], b == 0 ? LV_ALIGN_TOP_MID : LV_ALIGN_BOTTOM_MID, 0,
                     b == 0 ? BAR_MARGIN : -BAR_MARGIN);
        lv_obj_align(bar_slot[b][0], LV_ALIGN_LEFT_MID, BAR_PAD_X, 0);
        lv_obj_align(bar_slot[b][1], LV_ALIGN_CENTER, 0, 0);
        lv_obj_align(bar_slot[b][2], LV_ALIGN_RIGHT_MID, -BAR_PAD_X, 0);
    }
    center_bar_slots();
}

static void apply_positions(void)
{
    layout_key_t key;
    memset(&key, 0, sizeof(key));
    for (int e = 0; e < OSD_EL_COUNT; e++) {
        key.pos[e] = cfg->osd_pos[e];
        key.hidden[e] = lv_obj_has_flag(el_panel[e], LV_OBJ_FLAG_HIDDEN);
    }
    key.size = fit_scale;
    key.style = cfg->osd_style;
    key.rec_parts[0] = !lv_obj_has_flag(rec_row, LV_OBJ_FLAG_HIDDEN);
    key.rec_parts[1] = !lv_obj_has_flag(mic_lbl, LV_OBJ_FLAG_HIDDEN);
    if (layout_valid && memcmp(&key, &applied_layout, sizeof(key)) == 0) return;
    applied_layout = key;
    layout_valid = true;
    if (bars_mode()) { apply_bar_positions(key.hidden); return; }

    /* le altezze servono aggiornate (es. dopo un cambio di DIMENSIONE OSD) */
    lv_obj_update_layout(lv_obj_get_parent(el_panel[0]));

    for (int pos = 0; pos < ICHNUSA_OSD_POS_COUNT; pos++) {
        lv_obj_t *stack[OSD_EL_COUNT];
        int n = 0;
        int32_t total = 0;
        for (int e = 0; e < OSD_EL_COUNT; e++) {
            if (cfg->osd_pos[e] != pos || key.hidden[e]) continue;
            if (e == OSD_EL_REC && rec_beside()) continue;   /* lo mette place_rec_beside */
            stack[n++] = el_panel[e];
            total += lv_obj_get_height(el_panel[e]);
        }
        if (n == 0) continue;
        total += OSD_GAP * (n - 1);

        bool left = (pos == POS_TOP_LEFT || pos == POS_LEFT || pos == POS_BOTTOM_LEFT);
        bool right = (pos == POS_TOP_RIGHT || pos == POS_RIGHT || pos == POS_BOTTOM_RIGHT);
        bool top = (pos <= POS_TOP_RIGHT);
        bool bottom = (pos >= POS_BOTTOM_LEFT);
        int32_t x = left ? OSD_MARGIN : (right ? -OSD_MARGIN : 0);
        lv_flex_align_t cross = left ? LV_FLEX_ALIGN_START : (right ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_CENTER);
        lv_align_t align = OSD_POS_ALIGN[pos];

        if (top) {                       /* dall'alto verso il basso */
            int32_t y = OSD_MARGIN;
            for (int i = 0; i < n; i++) {
                set_cross(stack[i], cross);
                lv_obj_align(stack[i], align, x, y);
                y += lv_obj_get_height(stack[i]) + OSD_GAP;
            }
        } else if (bottom) {             /* dal basso verso l'alto, l'ultimo in fondo */
            int32_t y = -OSD_MARGIN;
            for (int i = n - 1; i >= 0; i--) {
                set_cross(stack[i], cross);
                lv_obj_align(stack[i], align, x, y);
                y -= lv_obj_get_height(stack[i]) + OSD_GAP;
            }
        } else {                         /* a metà altezza: gruppo centrato */
            int32_t y = -total / 2;
            for (int i = 0; i < n; i++) {
                int32_t h = lv_obj_get_height(stack[i]);
                set_cross(stack[i], cross);
                lv_obj_align(stack[i], align, x, y + h / 2);
                y += h + OSD_GAP;
            }
        }
    }
}

static void arrange(void)
{
    apply_osd_scale();
    apply_positions();
    lv_obj_update_layout(osd_parent);
    if (!bars_mode()) {
        place_rec_beside();
        place_stab_beside();
        lv_obj_update_layout(osd_parent);
    } else center_bar_slots();
}

/* due riquadri si coprono, o uno esce dall'immagine? */
static bool osd_overlaps(void)
{
    if (bars_mode()) return bar_overlap;
    for (int e = 0; e < OSD_EL_COUNT; e++)
        if (!lv_obj_has_flag(el_panel[e], LV_OBJ_FLAG_HIDDEN) && obj_collides(el_panel[e])) return true;
    return false;
}

/* In 4:3 lo spazio in larghezza è un quarto in meno: se con la SCALA OSD scelta
 * le scritte si coprono, si rimpicciolisce quel tanto che basta. Si torna a
 * provare la scala scelta solo quando cambia una scelta del menu: così la
 * misura non va su e giù con le cifre durante il volo. */
static void fit_osd(void)
{
    static struct { int scale, style, pos[OSD_EL_COUNT]; bool narrow, show[OSD_EL_COUNT]; } key, last;
    memset(&key, 0, sizeof(key));
    key.scale = cfg->osd_scale;
    key.style = cfg->osd_style;
    key.narrow = cfg->format_4_3;
    for (int e = 0; e < OSD_EL_COUNT; e++) { key.pos[e] = cfg->osd_pos[e]; key.show[e] = cfg->show_el[e]; }
    if (memcmp(&key, &last, sizeof(key)) != 0) { last = key; fit_scale = cfg->osd_scale; }

    arrange();
    while (cfg->format_4_3 && fit_scale > ICHNUSA_OSD_SCALE_MIN && osd_overlaps()) {
        fit_scale -= ICHNUSA_OSD_SCALE_STEP;
        if (fit_scale < ICHNUSA_OSD_SCALE_MIN) fit_scale = ICHNUSA_OSD_SCALE_MIN;
        arrange();
    }
}

static void update_horizon(const ichnusa_data_t *d)
{
    if (!cfg->show_horizon || !d->fc_ok) {   /* fermo ingannerebbe: meglio niente */
        lv_obj_add_flag(horizon, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(horizon, LV_OBJ_FLAG_HIDDEN);

    const float px_per_deg = 6.0f;   /* quanto si sposta la linea per grado di pitch */
    const float half_len = (float)scaled(220);   /* metà lunghezza della linea (segue SCALA OSD) */
    float a = d->roll_deg * 3.14159265f / 180.0f;
    float cx = (float)scr_w / 2.0f;
    float cy = (float)scr_h / 2.0f + d->pitch_deg * px_per_deg;
    float dx = cosf(a) * half_len, dy = sinf(a) * half_len;

    /* il drone si inclina a destra -> l'orizzonte visto dalla camera ruota a sinistra */
    horizon_pts[0] = (lv_point_precise_t){(int32_t)(cx - dx), (int32_t)(cy + dy)};
    horizon_pts[1] = (lv_point_precise_t){(int32_t)(cx + dx), (int32_t)(cy - dy)};
    lv_line_set_points(horizon, horizon_pts, 2);
}

/* Problema con la SD dell'unità aria, se si deve registrare lì; NULL se va
 * bene o se l'unità aria non lo dice (non collegata) */
static const char *air_sd_problem(const ichnusa_data_t *d)
{
    if (!ichnusa_rec_air(cfg)) return NULL;
    switch (d->air_sd) {
    case AIR_SD_MISSING:  return T("SD ARIA ASSENTE");
    case AIR_SD_READONLY: return T("SD ARIA SOLA LETTURA");
    case AIR_SD_OK:       return d->air_sd_free_mb < AIR_SD_FULL_MB ? T("SD ARIA PIENA") : NULL;
    default:              return NULL;
    }
}

/* la SD aria non può registrare (manca o è in sola lettura) */
static bool air_sd_unusable(const ichnusa_data_t *d)
{
    return d->air_sd == AIR_SD_MISSING || d->air_sd == AIR_SD_READONLY;
}

/* a segnale perso: "340 m A NORD-EST DEL DECOLLO", fisso (non lampeggia). Non
 * si mostra vicino al decollo: lì di solito il drone si è solo spento */
#define LOST_MIN_M 20
static void update_lost_position(const ichnusa_data_t *d)
{
    lastpos_t p;
    if (d->link_ok || d->gps_ok || !lastpos_current(&p) || !p.home_ok || p.dist_m < LOST_MIN_M) {
        lv_obj_add_flag(warn_pos_lbl, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    char dist[16];
    if (p.dist_m < 1000) snprintf(dist, sizeof(dist), "%d m", p.dist_m);
    else snprintf(dist, sizeof(dist), "%.2f km", (double)p.dist_m / 1000.0);
    label_printf(warn_pos_lbl, T("%s A %s DEL DECOLLO"), dist, T(lastpos_compass(p.bearing)));
    lv_obj_remove_flag(warn_pos_lbl, LV_OBJ_FLAG_HIDDEN);
}

/* Una delle due radio del VRX tace: si vola con la riserva già consumata. Solo
 * se l'altra riceve bene: se è debole anche lei è la distanza, non un guasto, e
 * bastano i trattini nel riquadro SEGNALE. */
#define RADIO_FAULT_DBM (-70)
static const char *radio_problem(const ichnusa_data_t *d)
{
    if (d->radio_silent[0] && d->rssi_dbm[1] >= RADIO_FAULT_DBM) return T("A1 NON RICEVE");
    if (d->radio_silent[1] && d->rssi_dbm[0] >= RADIO_FAULT_DBM) return T("A2 NON RICEVE");
    return NULL;
}

/* Il drone non sente più il VRX, ma il VRX riceve ancora il drone: LQ resta
 * 100%, però i comandi non arrivano e i dati del FC (chiesti dal VRX) si
 * fermano. Dopo 1 s senza notizie l'unità aria scende da sola a MCS 0
 * (fallback_ms in /etc/alink.conf). Con segnale buono il link adattivo non
 * sceglie mai MCS 0: se lo si vede, è quel ripiego. */
#define UPLINK_DBM      (-70)
#define UPLINK_LOST_MS  3000   /* dopo un calo vero l'MCS ci mette fino a 3 s a risalire */
#define UPLINK_BACK_MS  3000   /* quanto resta VRX RIPRISTINATA */
typedef enum { UPLINK_OK, UPLINK_LOST, UPLINK_BACK } uplink_t;

static uplink_t uplink_state(const ichnusa_data_t *d)
{
    static uplink_t state;
    static uint32_t since;      /* inizio di MCS 0, o del ritorno */
    static bool low;
    uint32_t now = lv_tick_get();

    if (!d->link_ok || !cfg->adaptive_link) {   /* qui vale SEGNALE PERSO; MCS fisso: non si può sapere */
        low = false;
        return state = UPLINK_OK;
    }
    int best = -127;
    for (int i = 0; i < ICHNUSA_ANTENNAS; i++) if (d->rssi_dbm[i] > best) best = d->rssi_dbm[i];

    if (state == UPLINK_LOST) {
        if (d->mcs > 0) { state = UPLINK_BACK; since = now; low = false; }
        return state;
    }
    if (d->mcs == 0 && best >= UPLINK_DBM) {
        if (!low) { low = true; since = now; state = UPLINK_OK; }
        else if (now - since >= UPLINK_LOST_MS) state = UPLINK_LOST;
    } else {
        if (low) { low = false; state = UPLINK_OK; }
        if (state == UPLINK_BACK && now - since >= UPLINK_BACK_MS) state = UPLINK_OK;
    }
    return state;
}

static void update_warning(const ichnusa_data_t *d, bool bat_low, bool too_high)
{
    update_lost_position(d);
    const char *msg = NULL;
    bool good = false;                       /* buona notizia: verde e fissa */
    uplink_t uplink = uplink_state(d);
    /* in ordine di urgenza: il segnale che cala è più urgente della batteria */
    if (!d->link_ok) msg = T("SEGNALE PERSO");
    else if (cfg->warn_lq > 0 && d->link_quality < cfg->warn_lq) msg = T("SEGNALE DEBOLE");
    else if (uplink == UPLINK_LOST) msg = T("VRX PERSA");
    else if (bat_low) msg = T("BATTERIA BASSA");
    else if (radio_problem(d)) msg = radio_problem(d);
    else if (too_high) msg = T("ALTEZZA MASSIMA");
    else if (d->air_temp_ok && d->air_temp_c >= AIR_TEMP_HOT_C) msg = T("UNITA ARIA CALDA");
    else if (uplink == UPLINK_BACK) { msg = T("VRX RIPRISTINATA"); good = true; }
    /* la SD solo a terra: in volo il centro resta agli allarmi di volo
     * (il riquadro REC dice comunque NO SD) */
    else if (!d->armed) msg = air_sd_problem(d);

    if (msg == NULL) {
        lv_obj_add_flag(warn_lbl, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_label_set_text(warn_lbl, msg);
    lv_obj_set_style_text_color(warn_lbl, good ? COL_GOOD : COL_BAD, 0);
    /* lampeggio: una volta al secondo, acceso più a lungo che spento (0,7 s
     * acceso, 0,3 s spento): si legge bene ed è meno frenetico */
    bool on = good || lv_tick_get() % 1000 < 700;
    if (on) lv_obj_remove_flag(warn_lbl, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(warn_lbl, LV_OBJ_FLAG_HIDDEN);
}

static void set_visible(lv_obj_t *obj, bool visible)
{
    if (visible) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

/* Indicatore REC con il tempo registrato: acceso quando si registra (vedi
 * ichnusa_rec_active). Se tutto va bene lampeggia solo il pallino, così il tempo
 * si legge sempre; se manca la SD o il video non entra nel file lampeggia tutto.
 * Si spegne con l'opacità (non nascondendo) così il riquadro non cambia misura. */
static void update_rec(const ichnusa_data_t *d)
{
    bool recording = ichnusa_rec_active(cfg, d->armed);
    bool mic = ichnusa_mic_active(cfg, d->armed);   /* solo durante il REC */
    /* il riquadro c'è se l'utente lo vuole E si sta registrando */
    lv_obj_t *panel = el_panel[OSD_EL_REC];
    set_visible(panel, cfg->show_el[OSD_EL_REC] && recording);
    set_visible(rec_row, recording);
    set_visible(mic_lbl, mic);
    lv_label_set_text(mic_lbl, bars_mode() ? LV_SYMBOL_AUDIO : LV_SYMBOL_AUDIO " MIC");
    lv_obj_set_style_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(rec_row, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(rec_dot, LV_OPA_COVER, 0);
    uint32_t sec = rec_control_seconds(recording, lv_tick_get());
    if (!recording) return;

    static const char *const where[REC_MODE_COUNT] = {"", "ARIA", "VRX", "ARIA+VRX"};
    /* accanto al tempo volo lo spazio è poco: solo "REC" */
    int w = ichnusa_rec_where(cfg);
    bool no_sd = (w == REC_AIR || w == REC_BOTH) && air_sd_unusable(d);
    bool narrow = rec_beside() || bars_mode();
    char t[16];
    snprintf(t, sizeof(t), "%02u:%02u", (unsigned)(sec / 60), (unsigned)(sec % 60));
    if (no_sd && w == REC_AIR) lv_label_set_text(rec_lbl, narrow ? "NO SD" : T("NO SD ARIA"));
    else if (narrow) label_printf(rec_lbl, "%s %s", no_sd ? "NO SD" : "REC", t);
    else if (no_sd) label_printf(rec_lbl, "%s  %s", T("REC VRX  NO SD ARIA"), t);
    else label_printf(rec_lbl, "REC %s  %s", T(where[w]), t);
    int32_t dot = lv_font_get_line_height(lv_obj_get_style_text_font(rec_lbl, 0)) / 2;
    lv_obj_set_size(rec_dot, dot, dot);
    bool on = (lv_tick_get() / 500) % 2 == 0;
    /* quando lampeggia tutto: se nel riquadro c'è anche MIC il riquadro resta,
     * altrimenti lampeggia il riquadro intero (niente scatola vuota) */
    bool trouble = no_sd || rec_control_writing() == REC_WRITING_NO;
    lv_obj_set_style_opa(!trouble ? rec_dot : mic ? rec_row : panel, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

/* titoli fissi nella lingua scelta (cambia dal menu) */
static void apply_lang(void)
{
    if (applied_lang == ichnusa_lang) return;
    applied_lang = ichnusa_lang;
    lv_label_set_text(link_title, T(LV_SYMBOL_WIFI "  SEGNALE"));
    lv_label_set_text(battery_title, T(LV_SYMBOL_BATTERY_FULL "  BATTERIA"));
    lv_label_set_text(home_title, T(LV_SYMBOL_HOME "  CASA"));
}

/* Il FC non risponde (video perso, o drone che non sente il VRX): restano gli
 * ultimi valori ricevuti, ma in grigio, perché non sembrino di adesso. Il tempo
 * di volo no: lo conta il VRX e continua ad andare avanti.
 * Va dopo apply_text_color(), che ricolora le scritte quando cambia il colore. */
static void mark_stale(bool stale)
{
    /* questi hanno il colore scelto e nessun altro lo rimette a ogni frame */
    lv_obj_set_style_text_color(cell_lbl, stale ? COL_STALE : COL_DIM, 0);
    lv_obj_t *const plain[] = {amp_lbl, spd_lbl, home_lbl};
    for (size_t i = 0; i < sizeof(plain) / sizeof(plain[0]); i++)
        lv_obj_set_style_text_color(plain[i], stale ? COL_STALE : COL_TEXT, 0);
    if (!stale) return;
    /* questi ricevono il loro colore di stato a ogni frame, in osd_update() */
    lv_obj_t *const status[] = {armed_lbl, mode_lbl, volt_lbl, alt_lbl, gps_lbl};
    for (size_t i = 0; i < sizeof(status) / sizeof(status[0]); i++)
        lv_obj_set_style_text_color(status[i], COL_STALE, 0);
    lv_obj_set_style_line_color(home_arrow_shaft, COL_STALE, 0);
    lv_obj_set_style_line_color(home_arrow_head, COL_STALE, 0);
}

void osd_update(const ichnusa_data_t *d)
{
    apply_lang();
    /* --- quali elementi mostrare (gli avvisi al centro restano sempre attivi) --- */
    for (int e = 0; e < OSD_EL_COUNT; e++) set_visible(el_panel[e], cfg->show_el[e]);
    for (int i = 0; i < 3; i++) set_visible(crosshair[i], cfg->show_crosshair);

    /* --- segnale --- */

    for (int i = 0; i < ICHNUSA_ANTENNAS; i++) {
        lv_bar_set_value(rssi_bar[i], d->rssi_dbm[i], LV_ANIM_OFF);
        lv_obj_set_style_bg_color(rssi_bar[i], rssi_color(d->rssi_dbm[i]), LV_PART_INDICATOR);
        if (d->radio_silent[i]) lv_label_set_text(rssi_lbl[i], " --- dBm");
        else label_printf(rssi_lbl[i], "%4d dBm", d->rssi_dbm[i]);
    }
    label_printf(lq_lbl, "LQ %u%%", d->link_quality);
    lv_obj_set_style_text_color(lq_lbl, quality_color(d->link_quality), 0);

    /* --- statistiche link --- */

    label_printf(bitrate_lbl, "%.1f Mbps", d->bitrate_mbps);
    /* con il link adattivo l'MCS arriva dalla radio; fisso e' quello scelto nel menu */
    if (bars_mode()) label_printf(mcs_lbl, "MCS %u", cfg->adaptive_link ? d->mcs : (unsigned)cfg->mcs);
    else label_printf(mcs_lbl, "MCS %u  -  %s", cfg->adaptive_link ? d->mcs : (unsigned)cfg->mcs,
                      T(cfg->adaptive_link ? "ADATTIVO" : "FISSO"));
    bool bars = bars_mode();   /* nelle barre lo spazio è poco: testi più corti */
    if (bars)
        label_printf(channel_lbl, "%s%d   CH %d",
                     ICHNUSA_RESOLUTIONS[cfg->resolution_idx].name, ICHNUSA_FPS[cfg->fps_idx],
                     ICHNUSA_CHANNELS[cfg->channel_idx][0]);
    else
        label_printf(channel_lbl, "%s%d   CH %d  -  %d MHz",
                     ICHNUSA_RESOLUTIONS[cfg->resolution_idx].name, ICHNUSA_FPS[cfg->fps_idx],
                     ICHNUSA_CHANNELS[cfg->channel_idx][0], ICHNUSA_CHANNELS[cfg->channel_idx][1]);
    label_printf(pkts_lbl, T("FEC %lu   PERSI %lu"),
                 (unsigned long)d->pkts_fec_recovered, (unsigned long)d->pkts_lost);
    lv_obj_set_style_text_color(pkts_lbl, d->pkts_lost > 0 ? COL_WARN : COL_DIM, 0);
    /* potenza: in modalita' pit (motori disarmati) e' al minimo, in giallo */
    bool pit;
    int mw = link_power_target_mw(cfg, d, &pit);
    (void)mw;
    if (pit) label_printf(power_lbl, "%s", bars ? "PIT" : T("PIT  -  POTENZA MINIMA"));
    else if (d->txpower_ok)   /* potenza vera che la radio sta usando adesso */
        label_printf(power_lbl, bars ? "%d mW" : T("POTENZA %d mW"),
                     (int)lroundf(powf(10.0f, d->txpower_dbm / 10.0f)));
    else label_printf(power_lbl, "%s", bars ? "-- mW" : T("POTENZA --"));
    lv_obj_set_style_text_color(power_lbl, pit ? COL_WARN : COL_DIM, 0);
    /* temperatura dell'unità aria: troppo calda la radio smette di trasmettere */
    if (d->air_temp_ok) {
        int tc = (int)lroundf(d->air_temp_c);
        label_printf(temp_lbl, bars ? "%d°C" : T("ARIA %d°C"), tc);
        lv_obj_set_style_text_color(temp_lbl, tc >= AIR_TEMP_HOT_C ? COL_BAD
                                    : tc >= AIR_TEMP_WARM_C ? COL_WARN : COL_DIM, 0);
    } else {
        label_printf(temp_lbl, "%s", bars ? "--°C" : T("ARIA --°C"));
        lv_obj_set_style_text_color(temp_lbl, COL_DIM, 0);
    }

    /* --- volo --- */
    label_printf(time_lbl, "%02lu:%02lu",
                 (unsigned long)(d->flight_time_s / 60), (unsigned long)(d->flight_time_s % 60));
    lv_label_set_text(armed_lbl, T(d->armed ? "ARMATO" : "DISARMATO"));
    lv_obj_set_style_text_color(armed_lbl, d->armed ? COL_BAD : COL_GOOD, 0);
    update_rec(d);
    lv_label_set_text(stab_lbl, cfg->stabilization ? "STAB" : "STAB OFF");
    lv_obj_set_style_text_color(stab_lbl, cfg->stabilization ? COL_GOOD : COL_DIM, 0);

    /* --- modalità di volo --- */
    char mode[sizeof(d->flight_mode) + 1];
    memcpy(mode, d->flight_mode, sizeof(d->flight_mode));
    mode[sizeof(d->flight_mode)] = '\0';           /* per sicurezza */
    lv_label_set_text(mode_lbl, mode[0] ? mode : "---");
    lv_obj_set_style_text_color(mode_lbl, mode_color(mode), 0);

    /* --- batteria --- */
    float cell = d->bat_cells ? d->bat_voltage / (float)d->bat_cells : 0.0f;
    bool bat_low = cell * 100.0f < (float)cfg->warn_cell_cv;
    label_printf(volt_lbl, "%.1f V", d->bat_voltage);
    lv_obj_set_style_text_color(volt_lbl, bat_low ? COL_BAD : COL_TEXT, 0);
    label_printf(cell_lbl, T("%uS  -  %.2f V/cella"), d->bat_cells, cell);
    label_printf(amp_lbl, "%.1f A   %lu mAh", d->current_a, (unsigned long)d->mah_used);

    /* --- navigazione --- */
    label_printf(alt_lbl, "ALT %.0f m", d->altitude_m);
    int alt_limit = ICHNUSA_ALT_LIMITS[cfg->warn_alt_idx];
    bool too_high = alt_limit > 0 && d->altitude_m > (float)alt_limit;
    lv_obj_set_style_text_color(alt_lbl, too_high ? COL_BAD : COL_TEXT, 0);
    label_printf(spd_lbl, T("VEL %.0f km/h"), d->speed_kmh);
    /* --- casa --- */
    if (d->home_dist_m < 1000.0f) label_printf(home_lbl, "%.0f m", d->home_dist_m);
    else label_printf(home_lbl, "%.2f km", d->home_dist_m / 1000.0f);
    update_home_arrow(d->home_dir_deg);
    label_printf(gps_lbl, T(LV_SYMBOL_GPS " %u satelliti"), d->gps_sats);
    /* verde da 8 satelliti (fix buono per il ritorno a casa), giallo 6-7, rosso sotto */
    lv_obj_set_style_text_color(gps_lbl, d->gps_sats >= 8 ? COL_GOOD : d->gps_sats >= 6 ? COL_WARN : COL_BAD, 0);

    apply_format();
    apply_style();
    apply_transparency();
    apply_text_color();
    mark_stale(!d->fc_ok);
    fit_osd();
    update_horizon(d);
    update_warning(d, bat_low, too_high);
}
