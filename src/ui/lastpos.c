#include "ui/lastpos.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>   /* fsync */
#endif

#define GAP_MS        10000   /* telemetria muta più a lungo: dopo può essere un altro drone */
#define SAVE_EVERY_MS 10000
#define REAL_FLIGHT_M 20      /* volo mai uscito da qui: il posto si riusa */

static lastpos_t pos[LASTPOS_MAX];    /* 0 = più recente */
static int count;
static char file_path[420];           /* vuoto = niente file */

static bool tracking, new_flight, was_armed, was_ok, dirty;
static uint32_t last_ok_ms, last_save_ms;

/* --- file ----------------------------------------------------------------- */

static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static char pending[LASTPOS_MAX * 128 + 64];   /* testo da scrivere, vuoto = niente */

static void write_file(const char *text)
{
    char tmp[440];
    snprintf(tmp, sizeof(tmp), "%s.tmp", file_path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    bool ok = fputs(text, f) >= 0 && fflush(f) == 0;
#ifndef _WIN32
    if (ok && fsync(fileno(f)) != 0) ok = false;   /* subito dopo si può togliere la corrente */
#endif
    if (fclose(f) != 0) ok = false;
    if (!ok) { remove(tmp); return; }
#ifdef _WIN32
    remove(file_path);
#endif
    rename(tmp, file_path);
}

static void *save_thread(void *arg)
{
    (void)arg;
    char text[sizeof(pending)];
    for (;;) {
        pthread_mutex_lock(&mx);
        while (!pending[0]) pthread_cond_wait(&cv, &mx);
        memcpy(text, pending, sizeof(text));
        pending[0] = 0;
        pthread_mutex_unlock(&mx);
        write_file(text);
    }
    return NULL;
}

static void save(void)
{
    static bool started;
    dirty = false;
    if (!file_path[0]) return;
    char text[sizeof(pending)];
    int o = snprintf(text, sizeof(text), "# Ichnusa FPV - ultime posizioni, dalla piu' recente\n");
    for (int i = 0; i < count; i++) {
        const lastpos_t *p = &pos[i];
        o += snprintf(text + o, sizeof(text) - (size_t)o, "pos=%d %d %d %d %d %d %d %d %d %s\n",
                      (int)p->lat_e7, (int)p->lon_e7, p->alt_m, p->home_ok ? 1 : 0, p->dist_m, p->bearing,
                      p->speed_kmh, p->course, p->max_dist_m, p->name);
        if (o >= (int)sizeof(text)) return;
    }
    pthread_mutex_lock(&mx);
    memcpy(pending, text, sizeof(pending));
    if (!started) {
        pthread_t t;
        started = pthread_create(&t, NULL, save_thread, NULL) == 0;
        if (started) pthread_detach(t);
    }
    pthread_cond_signal(&cv);
    pthread_mutex_unlock(&mx);
}

static bool valid(int32_t lat, int32_t lon)
{
    return (lat != 0 || lon != 0) && lat >= -900000000 && lat <= 900000000 &&
           lon >= -1800000000 && lon <= 1800000000;
}

void lastpos_init(const char *config_path)
{
    count = 0;
    file_path[0] = 0;
    if (!config_path) return;
    snprintf(file_path, sizeof(file_path) - 12, "%s", config_path);
    size_t n = strlen(file_path);
    if (n > 5 && strcmp(file_path + n - 5, ".conf") == 0) file_path[n - 5] = 0;
    strcat(file_path, ".posizioni");

    FILE *f = fopen(file_path, "r");
    if (!f) return;
    char line[160];
    while (count < LASTPOS_MAX && fgets(line, sizeof(line), f)) {
        lastpos_t p = {0};
        int lat, lon, home, at = 0;
        if (sscanf(line, "pos=%d %d %d %d %d %d %d %d %d %n", &lat, &lon, &p.alt_m, &home, &p.dist_m,
                   &p.bearing, &p.speed_kmh, &p.course, &p.max_dist_m, &at) != 9 || at == 0 || !valid(lat, lon))
            continue;
        p.lat_e7 = lat;
        p.lon_e7 = lon;
        p.home_ok = home != 0;
        line[strcspn(line, "\r\n")] = 0;
        snprintf(p.name, sizeof(p.name), "%.*s", LASTPOS_NAME - 1, line + at);
        pos[count++] = p;
    }
    fclose(f);
}

/* --- registrazione --------------------------------------------------------- */

static int norm360(float deg)
{
    int d = (int)lroundf(deg) % 360;
    return d < 0 ? d + 360 : d;
}

void lastpos_update(const ichnusa_data_t *d, const char *model_name, uint32_t now_ms)
{
    if (d->fc_ok) {
        if (!d->armed && last_ok_ms && now_ms - last_ok_ms > GAP_MS) tracking = false;
        if (d->armed) {
            if (!was_armed) new_flight = true;
            tracking = true;
        }
        if (was_armed && !d->armed && dirty) { save(); last_save_ms = now_ms; }
        was_armed = d->armed;
        last_ok_ms = now_ms;
    } else if (was_ok && dirty) {              /* segnale appena perso: è il momento che conta */
        save();
        last_save_ms = now_ms;
    }
    was_ok = d->fc_ok;
    if (!d->fc_ok || !d->gps_ok || !tracking || !valid(d->lat_e7, d->lon_e7)) return;

    if (new_flight) {
        new_flight = false;
        /* armato e disarmato sul posto: non deve mandare via un volo vero */
        if (count == 0 || pos[0].max_dist_m >= REAL_FLIGHT_M) {
            int keep = count < LASTPOS_MAX ? count : LASTPOS_MAX - 1;
            memmove(&pos[1], &pos[0], (size_t)keep * sizeof(pos[0]));
            count = keep + 1;
        }
        memset(&pos[0], 0, sizeof(pos[0]));
        snprintf(pos[0].name, sizeof(pos[0].name), "%s", model_name);
    }
    lastpos_t *p = &pos[0];
    p->lat_e7 = d->lat_e7;
    p->lon_e7 = d->lon_e7;
    p->alt_m = (int)lroundf(d->altitude_m);
    p->home_ok = d->home_ok;
    p->dist_m = d->home_ok ? (int)lroundf(d->home_dist_m) : 0;
    p->bearing = norm360(d->home_bearing_deg + 180.0f);   /* il FC dice da drone a casa */
    p->speed_kmh = (int)lroundf(d->speed_kmh);
    p->course = norm360(d->course_deg);
    if (p->dist_m > p->max_dist_m) p->max_dist_m = p->dist_m;
    p->session = true;
    p->when_ms = now_ms;
    dirty = true;
    if (now_ms - last_save_ms >= SAVE_EVERY_MS) { save(); last_save_ms = now_ms; }
}

int lastpos_count(void) { return count; }

bool lastpos_get(int i, lastpos_t *p)
{
    if (i < 0 || i >= count) return false;
    *p = pos[i];
    return true;
}

bool lastpos_current(lastpos_t *p)
{
    /* new_flight: armato di nuovo ma ancora senza GPS, pos[0] è del volo prima */
    return !new_flight && lastpos_get(0, p) && p->session;
}

/* --- per chi legge ---------------------------------------------------------- */

void lastpos_plus_code(int32_t lat_e7, int32_t lon_e7, char *buf, int n)
{
    static const char A[] = "23456789CFGHJMPQRVWX";
    /* conti interi: l'ultima cifra vale 1/40000 di grado di latitudine
     * (250 unità) e 1/32000 di longitudine (312,5 unità) */
    int64_t lat = ((int64_t)lat_e7 + 900000000) / 250;
    int64_t lon = ((int64_t)lon_e7 + 1800000000) * 2 / 625;
    if (lat < 0) lat = 0;
    if (lat > 180LL * 40000 - 1) lat = 180LL * 40000 - 1;   /* polo nord */
    lon = (lon % (360LL * 32000) + 360LL * 32000) % (360LL * 32000);

    char c[13];
    c[12] = 0;
    c[11] = A[(lat % 5) * 4 + lon % 4];
    lat /= 5;
    lon /= 4;
    static const int at[5] = {9, 6, 4, 2, 0};   /* coppie dall'ultima; il + è al posto 8 */
    for (int i = 0; i < 5; i++) {
        c[at[i]] = A[lat % 20];
        c[at[i] + 1] = A[lon % 20];
        lat /= 20;
        lon /= 20;
    }
    c[8] = '+';
    snprintf(buf, (size_t)n, "%s", c);
}

const char *lastpos_compass(int degrees)
{
    static const char *const NAMES[8] = {"NORD", "NORD-EST", "EST", "SUD-EST", "SUD", "SUD-OVEST", "OVEST", "NORD-OVEST"};
    int d = ((degrees % 360) + 360) % 360;
    return NAMES[((d * 2 + 45) / 90) % 8];
}
