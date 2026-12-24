/*
 * Sorgente di dati VERI sul VRX: telemetria del flight controller.
 *
 * Percorso: FC --seriale--> unità aria (mavfwd, dati così come sono) --wfb-ng-->
 * VRX: wfb-server ascolta su UDP 127.0.0.1:14560 (vrx/wifibroadcast.cfg).
 * Questo modulo manda le richieste a quella porta e legge le risposte.
 *
 *  - INAV e Betaflight (MSP): le richieste si mandano in formato MSPv2
 *    (INAV con mavfwd risponde solo a MSPv2). Nome, batteria, GPS, assetto,
 *    altitudine e modi di volo (dai nomi dei "box" attivi).
 *  - ArduCopter (MAVLink v1/v2): non serve chiedere, ArduPilot manda da solo
 *    HEARTBEAT, SYS_STATUS, ATTITUDE, GPS... Il protocollo si riconosce dai
 *    primi pacchetti.
 */
#include "fc_source.h"
#include "fc_modes.h"

#include <arpa/inet.h>
#include <math.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define FC_HOST        "127.0.0.1"
#define FC_PORT        14560
#define FC_TIMEOUT_MS  2000      /* senza risposte da 2 s = telemetria persa */
#define POLL_MS        100
#define GPS_MIN_SATS   5         /* sotto, la posizione può sbagliare di molto */

/* comandi MSP */
#define MSP_FC_VARIANT       2
#define MSP_NAME             10
#define MSP_STATUS           101
#define MSP_RAW_GPS          106
#define MSP_COMP_GPS         107
#define MSP_ATTITUDE         108
#define MSP_ALTITUDE         109
#define MSP_ANALOG           110
#define MSP_BOXNAMES         116
#define MSP_BATTERY_STATE    130
#define MSP2_INAV_STATUS     0x2000
#define MSP2_INAV_ANALOG     0x2002

#define MAX_BOXES 64

typedef enum { PROTO_UNKNOWN, PROTO_MSP, PROTO_MAVLINK } proto_t;

/* stato condiviso tra il thread di lettura e data_source_update */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static ichnusa_data_t fc;         /* solo i campi del FC */
static uint32_t last_rx_ms;
static uint32_t last_gps_ms;      /* ultima posizione con GPS agganciato, 0 = mai */
static proto_t proto;

/* stato privato del thread */
static char box_names[MAX_BOXES][24];
static int n_boxes;
static uint64_t box_flags;
static bool have_box_names, have_variant, have_name;
static float yaw_deg;
static int home_bearing = 0;
static uint32_t armed_since_ms, flight_ms_before;
/* MAVLink: casa = prima posizione con GPS dopo l'armo */
static bool mav_home_set;
static double mav_home_lat, mav_home_lon, mav_lat, mav_lon;
static bool mav_fix;

static uint32_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

/* --- lettura little endian ----------------------------------------------- */
static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static int16_t  i16(const uint8_t *p) { return (int16_t)u16(p); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int32_t  i32(const uint8_t *p) { return (int32_t)u32(p); }
static float    f32(const uint8_t *p) { uint32_t v = u32(p); float f; memcpy(&f, &v, 4); return f; }

static void copy_str(char *dst, size_t size, const uint8_t *src, size_t n)
{
    if (n >= size) n = size - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

/* angolo nell'intervallo -180..180 */
static float wrap180(float a)
{
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

/* tempo di volo: conta solo da armato */
static void set_armed(bool armed)
{
    uint32_t t = now_ms();
    if (armed && !fc.armed) armed_since_ms = t;
    if (!armed && fc.armed) flight_ms_before += t - armed_since_ms;
    fc.armed = armed;
    fc.flight_time_s = (flight_ms_before + (armed ? t - armed_since_ms : 0)) / 1000;
}

/* ========================================================================= */
/* MSP                                                                       */
/* ========================================================================= */

static uint8_t crc8_dvb_s2(uint8_t crc, uint8_t b)
{
    crc ^= b;
    for (int i = 0; i < 8; i++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
    return crc;
}

/* richiesta MSPv2 senza dati: $X< flag cmd(2) len(2) crc */
static void msp_request(int fd, const struct sockaddr_in *to, uint16_t cmd)
{
    uint8_t f[9] = {'$', 'X', '<', 0, (uint8_t)cmd, (uint8_t)(cmd >> 8), 0, 0, 0};
    uint8_t crc = 0;
    for (int i = 3; i < 8; i++) crc = crc8_dvb_s2(crc, f[i]);
    f[8] = crc;
    sendto(fd, f, sizeof(f), 0, (const struct sockaddr *)to, sizeof(*to));
}

/* nome del modo di volo dai box attivi, in ordine di importanza */
static void msp_update_mode(void)
{
    static const struct { const char *box, *mode; } prio[] = {
        {"FAILSAFE", "FAILSAFE"},
        {"FLIP OVER AFTER CRASH", "TURTLE"}, {"TURTLE", "TURTLE"},
        {"GPS RESCUE", "GPS RESCUE"},
        {"NAV RTH", "RTH"}, {"NAV WP", "WP"}, {"NAV LAUNCH", "LAUNCH"},
        {"NAV POSHOLD", "POSHOLD"}, {"NAV CRUISE", "CRUISE"},
        {"NAV COURSE HOLD", "COURSE HOLD"}, {"NAV ALTHOLD", "ALTHOLD"},
        {"MANUAL", "MANUAL"}, {"ANGLE", "ANGLE"}, {"HORIZON", "HORIZON"},
        {"AIR MODE", "AIR"}, {"AIRMODE", "AIR"},
    };
    bool armed = false;
    const char *mode = NULL;
    int best = (int)(sizeof(prio) / sizeof(prio[0]));

    for (int i = 0; i < n_boxes && i < MAX_BOXES; i++) {
        if (!(box_flags & ((uint64_t)1 << i))) continue;
        if (strcmp(box_names[i], "ARM") == 0) armed = true;
        for (int k = 0; k < best; k++) {
            if (strcmp(box_names[i], prio[k].box) == 0) {
                best = k;
                mode = prio[k].mode;
                break;
            }
        }
    }
    set_armed(armed);
    snprintf(fc.flight_mode, sizeof(fc.flight_mode), "%s", mode ? mode : "ACRO");
}

static void msp_handle(uint16_t cmd, const uint8_t *p, uint16_t n)
{
    switch (cmd) {
    case MSP_FC_VARIANT:
        if (n >= 4) { copy_str(fc.fc_variant, sizeof(fc.fc_variant), p, 4); have_variant = true; }
        break;
    case MSP_NAME:
        copy_str(fc.craft_name, sizeof(fc.craft_name), p, n);
        have_name = true;
        break;
    case MSP_BOXNAMES: {
        n_boxes = 0;
        size_t start = 0;
        for (size_t i = 0; i <= n && n_boxes < MAX_BOXES; i++) {
            if (i == n || p[i] == ';') {
                if (i > start) copy_str(box_names[n_boxes++], sizeof(box_names[0]), p + start, i - start);
                start = i + 1;
            }
        }
        have_box_names = true;
        break;
    }
    case MSP_STATUS:   /* Betaflight (e INAV): primi 32 box */
        if (n >= 10 && strcmp(fc.fc_variant, "INAV") != 0) {
            box_flags = u32(p + 6);
            msp_update_mode();
        }
        break;
    case MSP2_INAV_STATUS:   /* INAV: 64 box */
        if (n >= 21) {
            box_flags = 0;
            for (int i = 0; i < 8; i++) box_flags |= (uint64_t)p[13 + i] << (8 * i);
            msp_update_mode();
        }
        break;
    case MSP_ATTITUDE:
        if (n >= 6) {
            fc.roll_deg = i16(p) / 10.0f;
            fc.pitch_deg = i16(p + 2) / 10.0f;
            yaw_deg = (float)i16(p + 4);
            fc.home_dir_deg = wrap180((float)home_bearing - yaw_deg);
        }
        break;
    case MSP_ALTITUDE:
        if (n >= 4) fc.altitude_m = i32(p) / 100.0f;
        break;
    case MSP_RAW_GPS:
        if (n >= 14) {
            fc.gps_sats = p[1];
            fc.speed_kmh = u16(p + 12) * 0.036f;   /* cm/s -> km/h */
            if (n >= 16) fc.course_deg = u16(p + 14) / 10.0f;
            /* p[0]: INAV 0 niente, 1 2D, 2 3D; Betaflight 0/1 */
            if (p[0] >= 1 && fc.gps_sats >= GPS_MIN_SATS) {
                fc.lat_e7 = i32(p + 2);
                fc.lon_e7 = i32(p + 6);
                last_gps_ms = now_ms();
            }
        }
        break;
    case MSP_COMP_GPS:
        if (n >= 4) {
            fc.home_dist_m = (float)u16(p);
            home_bearing = i16(p + 2);
            fc.home_bearing_deg = (float)home_bearing;
            fc.home_ok = fc.home_dist_m > 0.0f || home_bearing != 0;
            fc.home_dir_deg = wrap180((float)home_bearing - yaw_deg);
        }
        break;
    case MSP2_INAV_ANALOG:
        if (n >= 13) {
            fc.bat_cells = p[0] >> 4;
            fc.bat_voltage = u16(p + 1) / 100.0f;
            fc.current_a = i16(p + 3) / 100.0f;
            fc.mah_used = u32(p + 9);
        }
        break;
    case MSP_BATTERY_STATE:   /* Betaflight */
        if (n >= 8) {
            fc.bat_cells = p[0];
            fc.mah_used = u16(p + 4);
            fc.current_a = u16(p + 6) / 100.0f;
            fc.bat_voltage = (n >= 11) ? u16(p + 9) / 100.0f : p[3] / 10.0f;
        }
        break;
    case MSP_ANALOG:   /* solo se non c'è niente di meglio */
        if (n >= 7 && strcmp(fc.fc_variant, "INAV") != 0 && fc.bat_cells == 0) {
            fc.bat_voltage = (n >= 9) ? u16(p + 7) / 100.0f : p[0] / 10.0f;
            fc.mah_used = u16(p + 1);
            fc.current_a = i16(p + 5) / 100.0f;
        }
        break;
    }
}

/* ========================================================================= */
/* MAVLink (ArduCopter)                                                      */
/* ========================================================================= */

static double deg2rad(double d) { return d * 3.14159265358979 / 180.0; }

static void mav_update_home(void)
{
    if (fc.gps_sats < 6) return;
    if (!mav_home_set) {
        if (!fc.armed) return;
        mav_home_set = true;
        mav_home_lat = mav_lat;
        mav_home_lon = mav_lon;
    }
    /* distanza e direzione (approssimazione piana, va bene per pochi km) */
    double dlat = deg2rad(mav_home_lat - mav_lat);
    double dlon = deg2rad(mav_home_lon - mav_lon) * cos(deg2rad(mav_lat));
    fc.home_dist_m = (float)(sqrt(dlat * dlat + dlon * dlon) * 6371000.0);
    float bearing = (float)(atan2(dlon, dlat) * 180.0 / 3.14159265358979);
    fc.home_dir_deg = wrap180(bearing - yaw_deg);
    fc.home_bearing_deg = bearing;
    fc.home_ok = true;
}

static void mav_handle(uint32_t msgid, uint8_t sysid, uint8_t compid, const uint8_t *p)
{
    (void)sysid;
    switch (msgid) {
    case 0: {   /* HEARTBEAT */
        uint8_t type = p[4], autopilot = p[5];
        if (compid != 1 || type == 6 /* GCS */ || autopilot == 8 /* INVALID */) return;
        snprintf(fc.fc_variant, sizeof(fc.fc_variant), "%s", autopilot == 3 ? "ARDU" : "MAV");
        /* casa si dimentica al nuovo armo, non al disarmo: di un drone caduto e
         * disarmato la distanza deve continuare ad aggiornarsi */
        bool arm = (p[6] & 0x80) != 0;
        if (arm && !fc.armed) {
            mav_home_set = false;
            fc.home_ok = false;
            fc.home_dist_m = 0;
        }
        set_armed(arm);
        char buf[16];
        snprintf(fc.flight_mode, sizeof(fc.flight_mode), "%s",
                 ichnusa_arducopter_mode_name(u32(p), buf, sizeof(buf)));
        break;
    }
    case 1:   /* SYS_STATUS */
        fc.bat_voltage = u16(p + 14) / 1000.0f;
        fc.current_a = i16(p + 16) / 100.0f;
        if (fc.bat_cells == 0 && fc.bat_voltage > 1.0f)   /* stima: 4,35 V max per cella */
            fc.bat_cells = (uint8_t)ceilf(fc.bat_voltage / 4.35f);
        break;
    case 24:   /* GPS_RAW_INT */
        fc.gps_sats = p[29];
        mav_fix = p[28] >= 2;            /* 2 = 2D, 3 = 3D ... */
        break;
    case 30:   /* ATTITUDE (radianti) */
        fc.roll_deg = f32(p + 4) * 57.2958f;
        fc.pitch_deg = f32(p + 8) * 57.2958f;
        yaw_deg = f32(p + 12) * 57.2958f;
        break;
    case 33:   /* GLOBAL_POSITION_INT */
        mav_lat = i32(p + 4) / 1e7;
        mav_lon = i32(p + 8) / 1e7;
        fc.altitude_m = i32(p + 16) / 1000.0f;
        if (mav_fix && fc.gps_sats >= GPS_MIN_SATS) {
            float vn = i16(p + 20), ve = i16(p + 22);   /* cm/s verso nord e verso est */
            fc.lat_e7 = i32(p + 4);
            fc.lon_e7 = i32(p + 8);
            fc.course_deg = atan2f(ve, vn) * 57.2958f;
            last_gps_ms = now_ms();
        }
        mav_update_home();
        break;
    case 74:   /* VFR_HUD */
        fc.speed_kmh = f32(p + 4) * 3.6f;
        break;
    case 147: {   /* BATTERY_STATUS */
        fc.mah_used = (uint32_t)(i32(p) > 0 ? i32(p) : 0);
        int cells = 0;
        for (int i = 0; i < 10; i++) {
            uint16_t mv = u16(p + 10 + 2 * i);
            if (mv != 0xFFFF && mv != 0) cells++;
        }
        if (cells > 1) fc.bat_cells = (uint8_t)cells;
        break;
    }
    }
}

/* ========================================================================= */
/* lettura del flusso                                                        */
/* ========================================================================= */

static uint8_t sbuf[4096];
static size_t slen;

/* ritorna i byte consumati dall'inizio di sbuf, 0 = servono altri dati */
static size_t parse_one(void)
{
    const uint8_t *b = sbuf;
    if (slen < 3) return 0;

    if (b[0] == '$' && (b[1] == 'X' || b[1] == 'M') && (b[2] == '>' || b[2] == '!')) {
        if (b[1] == 'X') {           /* MSPv2: $X> flag cmd(2) len(2) dati crc */
            if (slen < 9) return 0;
            uint16_t cmd = u16(b + 4), n = u16(b + 6);
            if (n > sizeof(sbuf) - 9) return 1;
            if (slen < 9u + n) return 0;
            uint8_t crc = 0;
            for (size_t i = 3; i < 8u + n; i++) crc = crc8_dvb_s2(crc, b[i]);
            if (crc != b[8 + n]) return 1;
            if (b[2] == '>') { msp_handle(cmd, b + 8, n); proto = PROTO_MSP; last_rx_ms = now_ms(); }
            return 9u + n;
        } else {                     /* MSPv1: $M> len cmd dati crc */
            if (slen < 6) return 0;
            uint8_t n = b[3];
            if (slen < 6u + n) return 0;
            uint8_t crc = 0;
            for (size_t i = 3; i < 5u + n; i++) crc ^= b[i];
            if (crc != b[5 + n]) return 1;
            if (b[2] == '>') { msp_handle(b[4], b + 5, n); proto = PROTO_MSP; last_rx_ms = now_ms(); }
            return 6u + n;
        }
    }

    if (b[0] == 0xFE || b[0] == 0xFD) {   /* MAVLink */
        uint8_t payload[256];
        if (b[0] == 0xFE) {          /* v1: FE len seq sys comp id dati crc(2) */
            if (slen < 8) return 0;
            uint8_t n = b[1];
            if (slen < 8u + n) return 0;
            memset(payload, 0, sizeof(payload));
            memcpy(payload, b + 6, n);
            mav_handle(b[5], b[3], b[4], payload);
            proto = PROTO_MAVLINK; last_rx_ms = now_ms();
            return 8u + n;
        } else {                     /* v2: FD len incompat compat seq sys comp id(3) dati crc(2) [firma 13] */
            if (slen < 12) return 0;
            uint8_t n = b[1];
            size_t total = 12u + n + ((b[2] & 1) ? 13u : 0u);
            if (slen < total) return 0;
            memset(payload, 0, sizeof(payload));   /* v2 toglie gli zeri finali */
            memcpy(payload, b + 10, n);
            uint32_t id = b[7] | (uint32_t)b[8] << 8 | (uint32_t)b[9] << 16;
            mav_handle(id, b[5], b[6], payload);
            proto = PROTO_MAVLINK; last_rx_ms = now_ms();
            return total;
        }
    }
    return 1;   /* byte non riconosciuto: lo salto */
}

static void feed(const uint8_t *data, size_t n)
{
    while (n > 0) {
        size_t room = sizeof(sbuf) - slen;
        size_t k = n < room ? n : room;
        memcpy(sbuf + slen, data, k);
        slen += k;
        data += k;
        n -= k;

        pthread_mutex_lock(&lock);
        for (;;) {
            size_t used = parse_one();
            if (used == 0) break;
            memmove(sbuf, sbuf + used, slen - used);
            slen -= used;
        }
        pthread_mutex_unlock(&lock);

        if (slen == sizeof(sbuf)) slen = 0;   /* spazzatura: ricomincio */
    }
}

static void *fc_thread(void *arg)
{
    (void)arg;
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return NULL;
    struct sockaddr_in to = {0};
    to.sin_family = AF_INET;
    to.sin_port = htons(FC_PORT);
    inet_pton(AF_INET, FC_HOST, &to.sin_addr);
    struct timeval tv = {0, 20 * 1000};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    uint32_t next_poll = 0, tick = 0;
    for (;;) {
        uint8_t buf[2048];
        ssize_t r = recv(fd, buf, sizeof(buf), 0);
        if (r > 0) feed(buf, (size_t)r);

        uint32_t t = now_ms();
        if ((int32_t)(t - next_poll) < 0) continue;
        next_poll = t + POLL_MS;
        tick++;

        pthread_mutex_lock(&lock);
        proto_t p = proto;
        bool is_inav = strcmp(fc.fc_variant, "INAV") == 0;
        pthread_mutex_unlock(&lock);
        if (p == PROTO_MAVLINK) continue;   /* ArduPilot manda tutto da solo */

        /* il pacchetto UDP serve anche ad "aprire" la porta di wfb-server */
        if (tick % 10 == 0) {
            if (!have_variant) msp_request(fd, &to, MSP_FC_VARIANT);
            if (!have_name) msp_request(fd, &to, MSP_NAME);
            if (!have_box_names) msp_request(fd, &to, MSP_BOXNAMES);
        }
        msp_request(fd, &to, is_inav ? MSP2_INAV_STATUS : MSP_STATUS);
        msp_request(fd, &to, MSP_ATTITUDE);
        if (tick % 2 == 0) msp_request(fd, &to, is_inav ? MSP2_INAV_ANALOG : MSP_BATTERY_STATE);
        if (tick % 3 == 0) {
            msp_request(fd, &to, MSP_RAW_GPS);
            msp_request(fd, &to, MSP_COMP_GPS);
            msp_request(fd, &to, MSP_ALTITUDE);
        }
        if (!is_inav && tick % 10 == 5) msp_request(fd, &to, MSP_ANALOG);
    }
    return NULL;
}

/* ========================================================================= */

void fc_source_init(void)
{
    static bool started;
    pthread_t th;
    if (!started && pthread_create(&th, NULL, fc_thread, NULL) == 0) {
        pthread_detach(th);
        started = true;
    }
}

void fc_source_update(ichnusa_data_t *d)
{
    pthread_mutex_lock(&lock);
    bool ok = last_rx_ms != 0 && (now_ms() - last_rx_ms) < FC_TIMEOUT_MS;
    if (fc.armed) fc.flight_time_s = (flight_ms_before + now_ms() - armed_since_ms) / 1000;

    d->fc_ok = ok;
    memcpy(d->fc_variant, fc.fc_variant, sizeof(d->fc_variant));
    memcpy(d->craft_name, fc.craft_name, sizeof(d->craft_name));
    d->armed = fc.armed;
    d->bat_voltage = fc.bat_voltage;
    d->bat_cells = fc.bat_cells;
    d->current_a = fc.current_a;
    d->mah_used = fc.mah_used;
    d->roll_deg = fc.roll_deg;
    d->pitch_deg = fc.pitch_deg;
    d->altitude_m = fc.altitude_m;
    d->speed_kmh = fc.speed_kmh;
    d->gps_sats = fc.gps_sats;
    d->home_dist_m = fc.home_dist_m;
    d->home_dir_deg = fc.home_dir_deg;
    d->gps_ok = ok && last_gps_ms != 0 && now_ms() - last_gps_ms < FC_TIMEOUT_MS;
    d->lat_e7 = fc.lat_e7;
    d->lon_e7 = fc.lon_e7;
    d->course_deg = fc.course_deg;
    d->home_ok = fc.home_ok;
    d->home_bearing_deg = fc.home_bearing_deg;
    d->flight_time_s = fc.flight_time_s;
    memcpy(d->flight_mode, fc.flight_mode, sizeof(d->flight_mode));
    pthread_mutex_unlock(&lock);
}
