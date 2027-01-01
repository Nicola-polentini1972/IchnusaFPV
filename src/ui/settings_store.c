#include "ui/settings_store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h> /* fsync */
#endif

/* toglie spazi e a-capo all'inizio e alla fine */
static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t') s++;
    char *end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) end--;
    *end = '\0';
    return s;
}

/* numero intero valido? (tutta la stringa, niente lettere) */
static bool parse_int(const char *v, int *out)
{
    char *end;
    long n = strtol(v, &end, 10);
    if (end == v || *end != '\0') return false;
    *out = (int)n;
    return true;
}

static bool parse_bool(const char *v, bool *out)
{
    if (strcmp(v, "1") == 0 || strcmp(v, "si") == 0 || strcmp(v, "true") == 0) { *out = true; return true; }
    if (strcmp(v, "0") == 0 || strcmp(v, "no") == 0 || strcmp(v, "false") == 0) { *out = false; return true; }
    return false;
}

/* --- una funzione per chiave: trova l'indice corrispondente al valore ---- */

static void load_channel(ichnusa_settings_t *s, const char *v)
{
    int ch;
    if (!parse_int(v, &ch)) return;
    for (int i = 0; i < ICHNUSA_CHANNEL_COUNT; i++)
        if (ICHNUSA_CHANNELS[i][0] == ch) s->channel_idx = i;
}

static void load_resolution(ichnusa_settings_t *s, const char *v)
{
    int w, h;
    if (sscanf(v, "%dx%d", &w, &h) != 2) return;
    for (int i = 0; i < ICHNUSA_RESOLUTION_COUNT; i++)
        if (ICHNUSA_RESOLUTIONS[i].width == w && ICHNUSA_RESOLUTIONS[i].height == h) s->resolution_idx = i;
}

/* "video" = come il video trasmesso, oppure 1920x1080 */
static void load_rec_resolution(ichnusa_settings_t *s, const char *v)
{
    int w, h;
    if (strcmp(v, "video") == 0) s->rec_res = 0;
    if (sscanf(v, "%dx%d", &w, &h) != 2) return;
    for (int i = 0; i < ICHNUSA_RESOLUTION_COUNT; i++)
        if (ICHNUSA_RESOLUTIONS[i].width == w && ICHNUSA_RESOLUTIONS[i].height == h) s->rec_res = i + 1;
}

static void load_fps(ichnusa_settings_t *s, const char *v)
{
    int fps;
    if (!parse_int(v, &fps)) return;
    for (int i = 0; i < ICHNUSA_FPS_COUNT; i++)
        if (ICHNUSA_FPS[i] == fps) s->fps_idx = i;
}

static void load_bitrate(ichnusa_settings_t *s, const char *v)
{
    int mbps;
    if (!parse_int(v, &mbps)) return;
    for (int i = 0; i < ICHNUSA_BITRATE_COUNT; i++)
        if (ICHNUSA_BITRATES[i] == mbps) s->bitrate_idx = i;
}

static void load_rec_bitrate(ichnusa_settings_t *s, const char *v)
{
    int mbps;
    if (!parse_int(v, &mbps)) return;
    for (int i = 0; i < ICHNUSA_REC_BITRATE_COUNT; i++)
        if (ICHNUSA_REC_BITRATES[i] == mbps) s->rec_bitrate_idx = i;
}

/* potenza in mW: prende il valore della tabella più vicino */
static void load_txpower(ichnusa_settings_t *s, const char *v)
{
    int mw;
    if (!parse_int(v, &mw) || mw <= 0) return;
    int best = 0;
    for (int i = 1; i < ICHNUSA_TXPOWER_COUNT; i++)
        if (abs(ICHNUSA_TXPOWERS_MW[i] - mw) < abs(ICHNUSA_TXPOWERS_MW[best] - mw)) best = i;
    s->txpower_idx = best;
}

static void load_transparency(ichnusa_settings_t *s, const char *v)
{
    int t;
    if (parse_int(v, &t) && t >= 0 && t <= 100 && t % 25 == 0) s->osd_transparency = t;
}

static void load_text_color(ichnusa_settings_t *s, const char *v)
{
    for (int i = 0; i < ICHNUSA_TEXT_COLOR_COUNT; i++)
        if (strcmp(ICHNUSA_TEXT_COLORS[i].name, v) == 0) s->text_color_idx = i;
}

/* SCALA OSD in %: solo valori del menu (50, 60 ... 150) */
/* SCALA OSD: "osd_scale_rel" è relativa allo schermo (100 % = stesse proporzioni
 * a 720p e a 1080p). Le versioni fino alla 1.6 salvavano "osd_scale" in pixel di
 * 1280x720, mentre il VRX esce a 1920x1080: il valore vecchio si divide per 1,5
 * (150 % di prima = 100 % di adesso, stessa misura sullo schermo). */
static int load_osd_pct(const char *v)
{
    int pct = atoi(v);
    if (pct >= ICHNUSA_OSD_SCALE_MIN && pct <= ICHNUSA_OSD_SCALE_MAX && pct % ICHNUSA_OSD_SCALE_STEP == 0)
        return pct;
    return -1;
}

static int osd_pct_from_old(int old)
{
    int step = ICHNUSA_OSD_SCALE_STEP;
    int pct = (old * 2 / 3 + step / 2) / step * step;
    if (pct < ICHNUSA_OSD_SCALE_MIN) pct = ICHNUSA_OSD_SCALE_MIN;
    if (pct > ICHNUSA_OSD_SCALE_MAX) pct = ICHNUSA_OSD_SCALE_MAX;
    return pct;
}

/* chiave delle versioni fino alla 1.3.0: tre misure fisse, diventano una scala */
static int load_osd_size(const char *v)
{
    static const char *const names[] = {"PICCOLO", "MEDIO", "GRANDE"};
    static const int pct[] = {80, 100, 130};
    for (int i = 0; i < 3; i++)
        if (strcmp(names[i], v) == 0) return pct[i];
    return -1;
}

static void load_rec_start(ichnusa_settings_t *s, const char *v)
{
    for (int i = 0; i < REC_START_COUNT; i++)
        if (strcmp(ICHNUSA_REC_START_KEYS[i], v) == 0) s->rec_start = i;
}

static void load_rec_mode(ichnusa_settings_t *s, const char *v)
{
    for (int i = 0; i < REC_MODE_COUNT; i++)
        if (strcmp(ICHNUSA_REC_MODE_KEYS[i], v) == 0) s->rec_mode = i;
}

/* "pos_battery=BASSO SX": chiave -> elemento, valore -> posizione */
static bool load_position(ichnusa_settings_t *s, const char *key, const char *v)
{
    for (int e = 0; e < OSD_EL_COUNT; e++) {
        if (strcmp(ICHNUSA_OSD_ELEMENT_KEYS[e], key) != 0) continue;
        for (int p = 0; p < ICHNUSA_OSD_POS_COUNT; p++)
            if (strcmp(ICHNUSA_OSD_POS_NAMES[p], v) == 0) s->osd_pos[e] = p;
        return true;
    }
    return false;
}

/* "show_battery=0": chiave -> elemento */
static bool load_show(ichnusa_settings_t *s, const char *key, const char *v)
{
    for (int e = 0; e < OSD_EL_COUNT; e++) {
        if (strcmp(ICHNUSA_OSD_ELEMENT_SHOW_KEYS[e], key) != 0) continue;
        parse_bool(v, &s->show_el[e]);
        return true;
    }
    return false;
}

static void load_battery_warn(ichnusa_settings_t *s, const char *v)
{
    /* "3.50" -> 350 centesimi; niente atof per non dipendere dalla lingua del sistema */
    int whole;
    char frac[3] = "";
    if (sscanf(v, "%d.%2[0-9]", &whole, frac) < 1) return;
    int cents = atoi(frac);
    if (strlen(frac) == 1) cents *= 10;              /* "3.5" = 3.50 */
    int cv = whole * 100 + cents;
    if (cv >= 320 && cv <= 380 && cv % 5 == 0) s->warn_cell_cv = cv;
}

/* nome del modello: maiuscolo, solo i caratteri permessi, al massimo ICHNUSA_NAME_LEN */
static void load_name(ichnusa_settings_t *s, const char *v)
{
    int n = 0;
    for (; *v && n < ICHNUSA_NAME_LEN; v++) {
        char c = (*v >= 'a' && *v <= 'z') ? (char)(*v - 'a' + 'A') : *v;
        s->model_name[n++] = strchr(ICHNUSA_NAME_CHARS, c) ? c : ' ';
    }
    s->model_name[n] = '\0';
}

bool settings_load(ichnusa_settings_t *s, const char *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) return false;

    char line[128];
    int osd_rel = -1, osd_old = -1;   /* SCALA OSD: chiave nuova e vecchia */
    while (fgets(line, sizeof(line), f)) {
        char *l = trim(line);
        if (*l == '\0' || *l == '#') continue;      /* riga vuota o commento */
        char *eq = strchr(l, '=');
        if (eq == NULL) continue;
        *eq = '\0';
        char *key = trim(l), *val = trim(eq + 1);

        if (strcmp(key, "name") == 0) load_name(s, val);
        else if (strcmp(key, "channel") == 0) load_channel(s, val);
        else if (strcmp(key, "resolution") == 0) load_resolution(s, val);
        else if (strcmp(key, "fps") == 0) load_fps(s, val);
        else if (strcmp(key, "bitrate") == 0) load_bitrate(s, val);
        else if (strcmp(key, "horizon") == 0) parse_bool(val, &s->show_horizon);
        else if (strcmp(key, "crosshair") == 0) parse_bool(val, &s->show_crosshair);
        else if (strcmp(key, "link_stats") == 0) {
            /* chiave delle versioni precedenti: valeva per segnale + bitrate insieme */
            bool v;
            if (parse_bool(val, &v)) s->show_el[OSD_EL_LINK] = s->show_el[OSD_EL_STATS] = v;
        }
        else if (load_show(s, key, val)) { /* show_... */ }
        else if (strcmp(key, "osd_transparency") == 0) load_transparency(s, val);
        else if (strcmp(key, "text_color") == 0) load_text_color(s, val);
        else if (strcmp(key, "osd_style") == 0) {
            for (int i = 0; i < OSD_STYLE_COUNT; i++)
                if (strcmp(ICHNUSA_OSD_STYLE_NAMES[i], val) == 0) s->osd_style = i;
        }
        else if (strcmp(key, "osd_scale_rel") == 0) osd_rel = load_osd_pct(val);
        else if (strcmp(key, "osd_scale") == 0) osd_old = load_osd_pct(val);
        else if (strcmp(key, "osd_size") == 0) osd_old = load_osd_size(val);
        else if (strcmp(key, "record") == 0) load_rec_mode(s, val);
        else if (strcmp(key, "record_start") == 0) load_rec_start(s, val);
        else if (strcmp(key, "record_resolution") == 0) load_rec_resolution(s, val);
        else if (strcmp(key, "record_bitrate") == 0) load_rec_bitrate(s, val);
        else if (strcmp(key, "record_split") == 0) {
            for (int i = 0; i < REC_SPLIT_COUNT; i++)
                if (strcmp(ICHNUSA_REC_SPLIT_KEYS[i], val) == 0) s->rec_split = i;
        }
        else if (strcmp(key, "adaptive_link") == 0) parse_bool(val, &s->adaptive_link);
        else if (strcmp(key, "txpower_mw") == 0) load_txpower(s, val);
        else if (strcmp(key, "txpower_auto") == 0) parse_bool(val, &s->txpower_auto);
        else if (strcmp(key, "pit_mode") == 0) parse_bool(val, &s->pit_mode);
        else if (strcmp(key, "mcs") == 0) {
            int m = atoi(val);
            if (m >= 0 && m <= ICHNUSA_MCS_MAX) s->mcs = m;
        }
        else if (strcmp(key, "mic") == 0) parse_bool(val, &s->mic_enabled);
        else if (strcmp(key, "audio_hdmi") == 0) parse_bool(val, &s->audio_hdmi);
        else if (strcmp(key, "format") == 0) s->format_4_3 = strcmp(val, "4:3") == 0;
        else if (strcmp(key, "rotate180") == 0) parse_bool(val, &s->rotate180);
        else if (strcmp(key, "record_osd_file") == 0) parse_bool(val, &s->rec_osd_file);
        else if (strcmp(key, "mic_volume") == 0) {
            int v = atoi(val);   /* 0 ... 100, a passi di 10 */
            if (v >= 0 && v <= 100 && v % 10 == 0 && val[0] >= '0' && val[0] <= '9') s->mic_volume = v;
        }
        else if (strcmp(key, "battery_warn") == 0) load_battery_warn(s, val);
        else if (strcmp(key, "altitude_warn") == 0) {
            /* "off" oppure metri, solo i valori della lista */
            int m = strcmp(val, "off") == 0 ? 0 : atoi(val);
            for (int i = 0; i < ICHNUSA_ALT_LIMIT_COUNT; i++)
                if (ICHNUSA_ALT_LIMITS[i] == m && (m > 0 || val[0] == 'o')) s->warn_alt_idx = i;
        }
        else if (strcmp(key, "signal_warn") == 0) {
            /* "off" oppure LQ in % (10 ... 90, a passi di 10) */
            if (strcmp(val, "off") == 0) s->warn_lq = 0;
            else {
                int lq = atoi(val);
                if (lq >= 10 && lq <= 90 && lq % 10 == 0) s->warn_lq = lq;
            }
        }
        else if (load_position(s, key, val)) { /* pos_... */ }
        /* chiavi sconosciute: ignorate */
    }
    fclose(f);
    if (osd_rel > 0) s->osd_scale = osd_rel;
    else if (osd_old > 0) s->osd_scale = osd_pct_from_old(osd_old);

    /* fps oltre il limite della risoluzione (file scritto a mano): scendi al massimo */
    int max = ICHNUSA_RESOLUTIONS[s->resolution_idx].max_fps;
    while (s->fps_idx > 0 && ICHNUSA_FPS[s->fps_idx] > max) s->fps_idx--;
    return true;
}

bool settings_save(const ichnusa_settings_t *s, const char *path)
{
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);

    FILE *f = fopen(tmp, "w");
    if (f == NULL) return false;

    const ichnusa_resolution_t *r = &ICHNUSA_RESOLUTIONS[s->resolution_idx];
    fprintf(f, "# Ichnusa FPV - impostazioni\n");
    fprintf(f, "# Scritto automaticamente alla chiusura del menu; si puo' modificare a mano.\n");
    fprintf(f, "name=%s\n", s->model_name);
    fprintf(f, "channel=%d\n", ICHNUSA_CHANNELS[s->channel_idx][0]);
    fprintf(f, "resolution=%dx%d\n", r->width, r->height);
    fprintf(f, "fps=%d\n", ICHNUSA_FPS[s->fps_idx]);
    fprintf(f, "bitrate=%d\n", ICHNUSA_BITRATES[s->bitrate_idx]);
    fprintf(f, "horizon=%d\n", s->show_horizon ? 1 : 0);
    fprintf(f, "crosshair=%d\n", s->show_crosshair ? 1 : 0);
    for (int e = 0; e < OSD_EL_COUNT; e++)
        fprintf(f, "%s=%d\n", ICHNUSA_OSD_ELEMENT_SHOW_KEYS[e], s->show_el[e] ? 1 : 0);
    fprintf(f, "osd_transparency=%d\n", s->osd_transparency);
    fprintf(f, "text_color=%s\n", ICHNUSA_TEXT_COLORS[s->text_color_idx].name);
    fprintf(f, "osd_style=%s\n", ICHNUSA_OSD_STYLE_NAMES[s->osd_style]);
    fprintf(f, "osd_scale_rel=%d\n", s->osd_scale);   /* relativa allo schermo, vedi load_osd_pct */
    for (int e = 0; e < OSD_EL_COUNT; e++)
        fprintf(f, "%s=%s\n", ICHNUSA_OSD_ELEMENT_KEYS[e], ICHNUSA_OSD_POS_NAMES[s->osd_pos[e]]);
    fprintf(f, "battery_warn=%d.%02d\n", s->warn_cell_cv / 100, s->warn_cell_cv % 100);
    if (ICHNUSA_ALT_LIMITS[s->warn_alt_idx] == 0) fprintf(f, "altitude_warn=off\n");
    else fprintf(f, "altitude_warn=%d\n", ICHNUSA_ALT_LIMITS[s->warn_alt_idx]);
    if (s->warn_lq == 0) fprintf(f, "signal_warn=off\n");
    else fprintf(f, "signal_warn=%d\n", s->warn_lq);
    fprintf(f, "record=%s\n", ICHNUSA_REC_MODE_KEYS[s->rec_mode]);
    fprintf(f, "record_start=%s\n", ICHNUSA_REC_START_KEYS[s->rec_start]);
    if (s->rec_res > 0)
        fprintf(f, "record_resolution=%dx%d\n", ICHNUSA_RESOLUTIONS[s->rec_res - 1].width, ICHNUSA_RESOLUTIONS[s->rec_res - 1].height);
    else fprintf(f, "record_resolution=video\n");
    fprintf(f, "record_bitrate=%d\n", ICHNUSA_REC_BITRATES[s->rec_bitrate_idx]);
    fprintf(f, "record_split=%s\n", ICHNUSA_REC_SPLIT_KEYS[s->rec_split]);
    fprintf(f, "record_osd_file=%d\n", s->rec_osd_file ? 1 : 0);
    fprintf(f, "adaptive_link=%d\n", s->adaptive_link ? 1 : 0);
    fprintf(f, "mcs=%d\n", s->mcs);
    fprintf(f, "txpower_mw=%d\n", ICHNUSA_TXPOWERS_MW[s->txpower_idx]);
    fprintf(f, "txpower_auto=%d\n", s->txpower_auto ? 1 : 0);
    fprintf(f, "pit_mode=%d\n", s->pit_mode ? 1 : 0);
    fprintf(f, "mic=%d\n", s->mic_enabled ? 1 : 0);
    fprintf(f, "mic_volume=%d\n", s->mic_volume);
    fprintf(f, "audio_hdmi=%d\n", s->audio_hdmi ? 1 : 0);
    fprintf(f, "format=%s\n", s->format_4_3 ? "4:3" : "16:9");
    fprintf(f, "rotate180=%d\n", s->rotate180 ? 1 : 0);

    bool ok = (fflush(f) == 0);
#ifndef _WIN32
    /* sul VRX: forza la scrittura fisica prima del rename */
    if (ok && fsync(fileno(f)) != 0) ok = false;
#endif
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        remove(tmp);
        return false;
    }
#ifdef _WIN32
    remove(path); /* su Windows rename() non sovrascrive un file esistente */
#endif
    return rename(tmp, path) == 0;
}
