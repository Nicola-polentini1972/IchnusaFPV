/*
 * Sorgente di dati VERI sul VRX: statistiche del link radio da wfb-ng.
 *
 * wfb-server (servizio wifibroadcast@gs) pubblica ogni secondo le statistiche
 * su TCP 127.0.0.1:8003, la porta che usa anche "wfb-cli gs". Ogni messaggio è:
 *   4 byte di lunghezza (big endian) + un oggetto msgpack.
 * Ci interessano i messaggi {"type": "rx", "id": "video rx", ...}:
 *   packets:      {"data": [delta, totale], "lost": [...], "fec_rec": [...],
 *                  "out_bytes": [...], ...}
 *   rx_ant_stats: {[[freq, mcs, banda], antenna]: [n, rssi_min, rssi_media,
 *                  rssi_max, snr_min, snr_media, snr_max]}
 *
 * Un thread separato legge la porta; data_source_update copia i valori con un
 * mutex. I campi del flight controller restano a zero (arriveranno da MSP/MAVLink).
 */
#include "ichnusa_data.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <msgpack.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define WFB_HOST        "127.0.0.1"
#ifndef WFB_STATS_PORT
#define WFB_STATS_PORT  8003
#endif
#ifndef RADIO_PROC             /* una cartella wlanN per ogni scheda radio */
#define RADIO_PROC      "/proc/net/rtl88x2eu"
#endif
#define RADIO_SILENT_MS 3000   /* una scheda che tace da 3 s, mentre l'altra riceve, è ferma */
#define LINK_TIMEOUT_MS 2500   /* senza statistiche video da 2,5 s = link perso */
#define MAX_MSG         (256 * 1024)

typedef struct {
    bool     valid;
    uint32_t when_ms;          /* quando è arrivato l'ultimo messaggio video */
    int8_t   rssi[ICHNUSA_ANTENNAS];
    bool     silent[ICHNUSA_ANTENNAS];
    uint8_t  mcs;
    float    bitrate_mbps;
    uint32_t data_delta, lost_delta;
    uint32_t fec_total, lost_total;
} link_stats_t;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static link_stats_t shared;
static pthread_t thread;
static bool thread_started;

static uint32_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

/* --- piccoli aiuti per leggere msgpack ------------------------------------ */

static bool str_is(const msgpack_object *o, const char *s)
{
    size_t n = strlen(s);
    return o->type == MSGPACK_OBJECT_STR && o->via.str.size == n &&
           memcmp(o->via.str.ptr, s, n) == 0;
}

static const msgpack_object *map_get(const msgpack_object *map, const char *key)
{
    if (map->type != MSGPACK_OBJECT_MAP) return NULL;
    for (uint32_t i = 0; i < map->via.map.size; i++)
        if (str_is(&map->via.map.ptr[i].key, key)) return &map->via.map.ptr[i].val;
    return NULL;
}

static int64_t as_int(const msgpack_object *o)
{
    if (!o) return 0;
    if (o->type == MSGPACK_OBJECT_POSITIVE_INTEGER) return (int64_t)o->via.u64;
    if (o->type == MSGPACK_OBJECT_NEGATIVE_INTEGER) return o->via.i64;
    if (o->type == MSGPACK_OBJECT_FLOAT32 || o->type == MSGPACK_OBJECT_FLOAT64) return (int64_t)o->via.f64;
    return 0;
}

/* elemento i di un array, o NULL */
static const msgpack_object *at(const msgpack_object *a, uint32_t i)
{
    if (!a || a->type != MSGPACK_OBJECT_ARRAY || i >= a->via.array.size) return NULL;
    return &a->via.array.ptr[i];
}

/* packets[name] = [delta, totale] */
static void packet_counter(const msgpack_object *packets, const char *name,
                           int64_t *delta, int64_t *total)
{
    const msgpack_object *v = map_get(packets, name);
    *delta = as_int(at(v, 0));
    *total = as_int(at(v, 1));
}

/* quante schede radio ha il VRX: wfb-ng elenca solo quelle che stanno ricevendo,
 * quindi una scheda ferma da lì non si vede */
static int count_radios(void)
{
    DIR *dir = opendir(RADIO_PROC);
    if (!dir) return 0;
    int n = 0;
    const struct dirent *e;
    while ((e = readdir(dir)) != NULL) if (strncmp(e->d_name, "wl", 2) == 0) n++;
    closedir(dir);
    return n;
}

/* --- un messaggio di statistiche ----------------------------------------- */

static void handle_message(const msgpack_object *m)
{
    const msgpack_object *type = map_get(m, "type");
    if (!type || !str_is(type, "rx")) return;
    const msgpack_object *id = map_get(m, "id");
    if (!id || !str_is(id, "video rx")) return;

    link_stats_t s = {0};
    s.valid = true;
    s.when_ms = now_ms();

    const msgpack_object *packets = map_get(m, "packets");
    int64_t d, t;
    packet_counter(packets, "data", &d, &t);      s.data_delta = (uint32_t)d;
    packet_counter(packets, "lost", &d, &t);      s.lost_delta = (uint32_t)d; s.lost_total = (uint32_t)t;
    packet_counter(packets, "fec_rec", &d, &t);   s.fec_total = (uint32_t)t;
    /* bitrate su circa 1 s: i messaggi possono arrivare più spesso (log_interval
     * di wfb-ng a 200 ms per il link adattivo), quindi si conta il tempo vero */
    static int64_t  br_bytes0 = -1;
    static uint32_t br_ms0;
    static float    br_last;
    packet_counter(packets, "out_bytes", &d, &t);
    if (br_bytes0 < 0 || t < br_bytes0) { br_bytes0 = t; br_ms0 = s.when_ms; }
    else if (s.when_ms - br_ms0 >= 900) {
        br_last = (float)(t - br_bytes0) * 8.0f / 1e6f / ((float)(s.when_ms - br_ms0) / 1000.0f);
        br_bytes0 = t; br_ms0 = s.when_ms;
    }
    s.bitrate_mbps = br_last;

    /* antenne: il numero d'antenna di wfb-ng è (scheda << 8) | antenna.
     * Con una scheda sola A1 e A2 sono le sue due antenne; con due schede
     * (il VRX ne ha due) A1 e A2 sono le schede, ognuna con la sua antenna
     * migliore: così si vede se una scheda o le sue antenne ricevono male.
     * Le schede restano due anche se una tace: altrimenti A1 e A2 diventerebbero
     * le antenne di quella rimasta, e il guasto non si vedrebbe. */
    static bool     two_cards;
    static uint32_t heard_ms[ICHNUSA_ANTENNAS];     /* ultima volta che ha ricevuto */
    static int8_t   last_rssi[ICHNUSA_ANTENNAS];
    for (int i = 0; i < ICHNUSA_ANTENNAS; i++) s.rssi[i] = -100;
    const msgpack_object *ants = map_get(m, "rx_ant_stats");
    enum { MAX_ANTS = 16 };
    int64_t ant_ids[MAX_ANTS], ant_rssi[MAX_ANTS];
    int n_ants = 0;
    if (ants && ants->type == MSGPACK_OBJECT_MAP) {
        for (uint32_t i = 0; i < ants->via.map.size && n_ants < MAX_ANTS; i++) {
            const msgpack_object *key = &ants->via.map.ptr[i].key;
            const msgpack_object *val = &ants->via.map.ptr[i].val;
            ant_ids[n_ants] = as_int(at(key, 1));
            ant_rssi[n_ants] = as_int(at(val, 2));
            if ((ant_ids[n_ants] >> 8) != (ant_ids[0] >> 8)) two_cards = true;
            s.mcs = (uint8_t)as_int(at(at(key, 0), 1));
            n_ants++;
        }
    }
    if (!two_cards && n_ants > 0) two_cards = count_radios() > 1;
    for (int i = 0; i < n_ants; i++) {
        int64_t slot = two_cards ? ant_ids[i] >> 8 : ant_ids[i] & 0xff;
        if (slot < 0 || slot >= ICHNUSA_ANTENNAS) continue;
        int64_t r = ant_rssi[i] < -127 ? -127 : ant_rssi[i] > 0 ? 0 : ant_rssi[i];
        if (s.rssi[slot] == -100 || r > s.rssi[slot]) s.rssi[slot] = (int8_t)r;
    }
    if (two_cards) {
        for (int i = 0; i < ICHNUSA_ANTENNAS; i++) {
            if (heard_ms[i] == 0) { heard_ms[i] = s.when_ms; last_rssi[i] = -100; }   /* all'avvio */
            /* n_ants == 0: non arriva niente a nessuna (drone spento o lontano),
             * non dice nulla sulle schede e il conto riparte */
            if (n_ants == 0 || s.rssi[i] != -100) { heard_ms[i] = s.when_ms; last_rssi[i] = s.rssi[i]; }
            else if (s.when_ms - heard_ms[i] < RADIO_SILENT_MS) s.rssi[i] = last_rssi[i];
            else s.silent[i] = true;
        }
    }

    pthread_mutex_lock(&lock);
    shared = s;
    pthread_mutex_unlock(&lock);
}

/* --- thread di lettura ---------------------------------------------------- */

static bool read_all(int fd, void *buf, size_t n)
{
    uint8_t *p = buf;
    while (n > 0) {
        ssize_t r = recv(fd, p, n, 0);
        if (r <= 0) return false;
        p += r;
        n -= (size_t)r;
    }
    return true;
}

static void *reader_thread(void *arg)
{
    (void)arg;
    char *buf = malloc(MAX_MSG);
    if (!buf) return NULL;

    for (;;) {
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        struct sockaddr_in addr = {0};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(WFB_STATS_PORT);
        inet_pton(AF_INET, WFB_HOST, &addr.sin_addr);

        if (fd >= 0 && connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == 0) {
            for (;;) {
                uint32_t len_be;
                if (!read_all(fd, &len_be, 4)) break;
                uint32_t len = ntohl(len_be);
                if (len == 0 || len > MAX_MSG) break;
                if (!read_all(fd, buf, len)) break;

                msgpack_unpacked msg;
                msgpack_unpacked_init(&msg);
                size_t off = 0;
                if (msgpack_unpack_next(&msg, buf, len, &off) == MSGPACK_UNPACK_SUCCESS)
                    handle_message(&msg.data);
                msgpack_unpacked_destroy(&msg);
            }
        }
        if (fd >= 0) close(fd);
        sleep(1);   /* wfb-ng non ancora partito o riavviato: riprovo */
    }
    return NULL;
}

/* --- interfaccia comune delle sorgenti dati ------------------------------- */

void data_source_init(void)
{
    if (!thread_started && pthread_create(&thread, NULL, reader_thread, NULL) == 0) {
        pthread_detach(thread);
        thread_started = true;
    }
}

void data_source_update(ichnusa_data_t *d, uint32_t unused_ms)
{
    (void)unused_ms;
    link_stats_t s;
    pthread_mutex_lock(&lock);
    s = shared;
    pthread_mutex_unlock(&lock);

    bool fresh = s.valid && (now_ms() - s.when_ms) < LINK_TIMEOUT_MS;
    d->link_ok = fresh && s.data_delta > 0;

    if (!d->link_ok) {
        for (int i = 0; i < ICHNUSA_ANTENNAS; i++) { d->rssi_dbm[i] = -100; d->radio_silent[i] = false; }
        d->link_quality = 0;
        d->bitrate_mbps = 0.0f;
    } else {
        int8_t best = -100;
        for (int i = 0; i < ICHNUSA_ANTENNAS; i++) {
            d->rssi_dbm[i] = s.rssi[i];
            d->radio_silent[i] = s.silent[i];
            if (s.rssi[i] > best) best = s.rssi[i];
        }
        /* qualità: segnale (100 % sopra -50 dBm, 0 % sotto -90 dBm)
         * peggiorata dalla percentuale di pacchetti persi */
        float q = ((float)best + 90.0f) / 40.0f * 100.0f;
        if (q > 100.0f) q = 100.0f;
        if (q < 0.0f) q = 0.0f;
        float tot = (float)(s.data_delta + s.lost_delta);
        if (tot > 0.0f) q *= 1.0f - (float)s.lost_delta / tot;
        d->link_quality = (uint8_t)q;
        d->bitrate_mbps = s.bitrate_mbps;
        d->mcs = s.mcs;
    }
    d->pkts_fec_recovered = s.fec_total;
    d->pkts_lost = s.lost_total;
}
