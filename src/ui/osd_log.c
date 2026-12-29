/* File OSD per la post produzione: vedi osd_log.h */
#include "ui/osd_log.h"
#include "ui/settings_store.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* --- campi del file: nome della colonna, tipo, posizione in ichnusa_data_t --- */

typedef enum { T_BOOL, T_I8, T_U8, T_U32, T_FLOAT, T_STR } field_type_t;

typedef struct {
    const char  *name;
    field_type_t type;
    size_t       off;
    size_t       size;     /* per le stringhe */
} field_t;

#define F(name, type, member) { name, type, offsetof(ichnusa_data_t, member), sizeof(((ichnusa_data_t *)0)->member) }

static const field_t FIELDS[] = {
    F("link_ok",       T_BOOL,  link_ok),
    F("rssi0",         T_I8,    rssi_dbm[0]),
    F("rssi1",         T_I8,    rssi_dbm[1]),
    F("lq",            T_U8,    link_quality),
    F("bitrate_mbps",  T_FLOAT, bitrate_mbps),
    F("mcs",           T_U8,    mcs),
    F("fec_rec",       T_U32,   pkts_fec_recovered),
    F("lost",          T_U32,   pkts_lost),
    F("txpower_ok",    T_BOOL,  txpower_ok),
    F("txpower_dbm",   T_FLOAT, txpower_dbm),
    F("fc_ok",         T_BOOL,  fc_ok),
    F("fc_variant",    T_STR,   fc_variant),
    F("craft_name",    T_STR,   craft_name),
    F("armed",         T_BOOL,  armed),
    F("bat_v",         T_FLOAT, bat_voltage),
    F("bat_cells",     T_U8,    bat_cells),
    F("current_a",     T_FLOAT, current_a),
    F("mah",           T_U32,   mah_used),
    F("roll_deg",      T_FLOAT, roll_deg),
    F("pitch_deg",     T_FLOAT, pitch_deg),
    F("alt_m",         T_FLOAT, altitude_m),
    F("speed_kmh",     T_FLOAT, speed_kmh),
    F("gps_sats",      T_U8,    gps_sats),
    F("home_dist_m",   T_FLOAT, home_dist_m),
    F("home_dir_deg",  T_FLOAT, home_dir_deg),
    F("flight_time_s", T_U32,   flight_time_s),
    F("flight_mode",   T_STR,   flight_mode),
    F("air_sd",        T_U8,    air_sd),
    F("air_sd_free_mb", T_U32,  air_sd_free_mb),
    F("air_temp_ok",   T_BOOL,  air_temp_ok),
    F("air_temp_c",    T_FLOAT, air_temp_c),
};
#define NFIELDS ((int)(sizeof(FIELDS) / sizeof(FIELDS[0])))

static void write_field(FILE *f, const field_t *fl, const ichnusa_data_t *d)
{
    const char *p = (const char *)d + fl->off;
    switch (fl->type) {
    case T_BOOL:  fprintf(f, "%d", *(const bool *)p ? 1 : 0); break;
    case T_I8:    fprintf(f, "%d", *(const int8_t *)p); break;
    case T_U8:    fprintf(f, "%u", *(const uint8_t *)p); break;
    case T_U32:   fprintf(f, "%lu", (unsigned long)*(const uint32_t *)p); break;
    case T_FLOAT: fprintf(f, "%.2f", *(const float *)p); break;
    case T_STR:
        /* niente virgole né a capo dentro le stringhe */
        for (size_t i = 0; i < fl->size && p[i]; i++)
            fputc(p[i] == ',' || p[i] == '\n' || p[i] == '\r' ? ' ' : p[i], f);
        break;
    }
}

static void read_field(const field_t *fl, ichnusa_data_t *d, const char *v)
{
    char *p = (char *)d + fl->off;
    switch (fl->type) {
    case T_BOOL:  *(bool *)p = atoi(v) != 0; break;
    case T_I8:    *(int8_t *)p = (int8_t)atoi(v); break;
    case T_U8:    *(uint8_t *)p = (uint8_t)atoi(v); break;
    case T_U32:   *(uint32_t *)p = (uint32_t)strtoul(v, NULL, 10); break;
    case T_FLOAT: *(float *)p = strtof(v, NULL); break;
    case T_STR:
        snprintf(p, fl->size, "%s", v);
        break;
    }
}

/* --- scrittura (VRX) ----------------------------------------------------- */

static FILE    *out;
static uint32_t start_ms;
static char     next_name[64];   /* nome chiesto da osd_log_restart, vuoto = dall'ora */

static void start_log(const ichnusa_settings_t *cfg, uint32_t now_ms, const char *dir,
                      int screen_w, int screen_h)
{
    /* stesso nome del video del VRX (PixelPilot: ichnusa_%Y-%m-%d_%H-%M-%S.mp4) */
    char stamp[64];
    time_t t = time(NULL);
    if (next_name[0]) snprintf(stamp, sizeof(stamp), "%s", next_name);
    else strftime(stamp, sizeof(stamp), "ichnusa_%Y-%m-%d_%H-%M-%S", localtime(&t));
    next_name[0] = '\0';

    char path[512];
    snprintf(path, sizeof(path), "%s/%s.osd.conf", dir, stamp);
    settings_save(cfg, path);

    snprintf(path, sizeof(path), "%s/%s.osd.csv", dir, stamp);
    out = fopen(path, "w");
    if (!out) { fprintf(stderr, "ichnusa: impossibile scrivere %s\n", path); return; }
    fprintf(out, "# ichnusa-osd 1\n# screen=%dx%d\nt_ms", screen_w, screen_h);
    for (int i = 0; i < NFIELDS; i++) fprintf(out, ",%s", FIELDS[i].name);
    fputc('\n', out);
    start_ms = now_ms;
    printf("ichnusa: file OSD %s\n", path);
}

void osd_log_restart(const char *video)
{
    if (!out) return;
    fclose(out);
    out = NULL;
    const char *slash = video ? strrchr(video, '/') : NULL;
    if (video) snprintf(next_name, sizeof(next_name), "%s", slash ? slash + 1 : video);
}

void osd_log_update(const ichnusa_settings_t *cfg, const ichnusa_data_t *d, bool recording,
                    uint32_t now_ms, const char *dir, int screen_w, int screen_h)
{
    if (recording && !out) start_log(cfg, now_ms, dir, screen_w, screen_h);
    if (!recording && out) { fclose(out); out = NULL; }
    if (!out) return;

    fprintf(out, "%lu", (unsigned long)(now_ms - start_ms));
    for (int i = 0; i < NFIELDS; i++) {
        fputc(',', out);
        write_field(out, &FIELDS[i], d);
    }
    fputc('\n', out);
    /* ogni secondo sul disco: se si spegne la batteria si perde al massimo 1 s */
    static uint32_t last_flush;
    if (now_ms - last_flush >= 1000) { fflush(out); last_flush = now_ms; }
}

/* --- lettura (PC) -------------------------------------------------------- */

static int field_index(const char *name)
{
    for (int i = 0; i < NFIELDS; i++)
        if (strcmp(FIELDS[i].name, name) == 0) return i;
    return -1;
}

/* divide la riga alle virgole (la modifica); ritorna quante colonne */
static int split(char *line, char **cols, int max)
{
    int n = 0;
    line[strcspn(line, "\r\n")] = 0;
    char *p = line;
    while (n < max) {
        cols[n++] = p;
        char *c = strchr(p, ',');
        if (!c) break;
        *c = 0;
        p = c + 1;
    }
    return n;
}

bool osd_log_open(osd_log_reader_t *r, const char *csv_path)
{
    memset(r, 0, sizeof(*r));
    r->screen_w = 1280;
    r->screen_h = 720;
    r->f = fopen(csv_path, "r");
    if (!r->f) return false;

    char line[1024];
    while (fgets(line, sizeof(line), r->f)) {
        if (line[0] == '#') {
            int w, h;
            if (sscanf(line, "# screen=%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
                r->screen_w = w;
                r->screen_h = h;
            }
            continue;
        }
        char *cols[64];
        int n = split(line, cols, 64);
        if (n < 2 || strcmp(cols[0], "t_ms") != 0) break;
        r->ncol = n;
        r->col[0] = -1;
        for (int i = 1; i < n; i++) r->col[i] = field_index(cols[i]);
        return true;
    }
    fclose(r->f);
    r->f = NULL;
    return false;
}

bool osd_log_next(osd_log_reader_t *r, ichnusa_data_t *d, uint32_t *t_ms)
{
    char line[1024];
    while (fgets(line, sizeof(line), r->f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char *cols[64];
        int n = split(line, cols, 64);
        if (n > r->ncol) n = r->ncol;
        *t_ms = (uint32_t)strtoul(cols[0], NULL, 10);
        for (int i = 1; i < n; i++)
            if (r->col[i] >= 0) read_field(&FIELDS[r->col[i]], d, cols[i]);
        return true;
    }
    return false;
}

void osd_log_close(osd_log_reader_t *r)
{
    if (r->f) fclose(r->f);
    r->f = NULL;
}
