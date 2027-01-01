/*
 * Potenza di uscita reale dell'unità aria.
 *
 * Sull'unità aria /usr/bin/ichnusa-txpower (avviato da nc sulla porta TCP 5610,
 * vedi air/) scrive una riga al secondo "TXPWR <dBm>": la potenza che il driver
 * della radio usa adesso. Ci colleghiamo nel tunnel di wfb-ng (air 10.5.0.10).
 * Quando il segnale traballa le righe arrivano a scatti (il TCP le ritrasmette
 * in ritardo, o la connessione si riapre): l'ultimo valore resta valido per
 * HOLD_MS, poi l'OSD scrive "POTENZA --". La potenza cambia di rado (menu,
 * pit all'armo), quindi tenerla qualche secondo in più non inganna.
 * Ogni secondo arriva anche "SD <MB liberi>" / "SD NO" / "SD RO": lo stato della SD,
 * e "TEMP <°C>": la temperatura del processore dell'unità aria.
 */
#include "air_source.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define AIR_HOST        "10.5.0.10"
#define VRX_TUN_HOST    "10.5.0.1"   /* indirizzo del VRX nel tunnel */
#define AIR_TXPWR_PORT  5610
#define HOLD_MS         15000    /* ultimo valore di potenza e SD ancora valido */
#define AIR_CMD_PORT    5611     /* air/ichnusa-cmd: riceve le impostazioni */
#define AIR_FILES_PORT  5612     /* air/ichnusa-files: video della SD */

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static float    txpwr_dbm;
static uint32_t txpwr_when_ms;
static bool     txpwr_valid;
static uint8_t  sd_state = AIR_SD_UNKNOWN;   /* riga "SD ..." */
static uint32_t sd_free_mb;
static uint32_t sd_when_ms;
static float    temp_c;
static uint32_t temp_when_ms;
static bool     temp_valid;
static bool     started;
static char     state_line[256];   /* ultima riga di stato da mandare */

static uint32_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

static void handle_sd(const char *v)
{
    uint8_t st;
    uint32_t mb = 0;
    if (strcmp(v, "NO") == 0) st = AIR_SD_MISSING;
    else if (strcmp(v, "RO") == 0) st = AIR_SD_READONLY;
    else {
        char *end;
        unsigned long n = strtoul(v, &end, 10);
        if (end == v) return;
        st = AIR_SD_OK;
        mb = (uint32_t)n;
    }
    pthread_mutex_lock(&lock);
    sd_state = st;
    sd_free_mb = mb;
    sd_when_ms = now_ms();
    pthread_mutex_unlock(&lock);
}

static void handle_line(const char *line)
{
    if (strncmp(line, "SD ", 3) == 0) { handle_sd(line + 3); return; }
    if (strncmp(line, "TEMP ", 5) == 0) {
        char *e;
        float t = strtof(line + 5, &e);
        if (e == line + 5 || t < -40.0f || t > 200.0f) return;   /* "TEMP NA" */
        pthread_mutex_lock(&lock);
        temp_c = t;
        temp_when_ms = now_ms();
        temp_valid = true;
        pthread_mutex_unlock(&lock);
        return;
    }
    if (strncmp(line, "TXPWR ", 6) != 0) return;
    char *end;
    float v = strtof(line + 6, &end);
    if (end == line + 6) return;            /* "TXPWR NA": driver non leggibile */
    pthread_mutex_lock(&lock);
    txpwr_dbm = v;
    txpwr_when_ms = now_ms();
    txpwr_valid = true;
    pthread_mutex_unlock(&lock);
}

static int connect_air(int port);

static void *air_thread(void *arg)
{
    (void)arg;
    for (;;) {
        int s = connect_air(AIR_TXPWR_PORT);
        if (s < 0) { sleep(2); continue; }
        {
            char buf[256];
            size_t len = 0;
            for (;;) {
                ssize_t n = recv(s, buf + len, sizeof(buf) - 1 - len, 0);
                if (n <= 0) break;               /* chiuso o 5 s di silenzio */
                len += (size_t)n;
                buf[len] = 0;
                char *nl;
                while ((nl = strchr(buf, '\n')) != NULL) {
                    *nl = 0;
                    handle_line(buf);
                    len -= (size_t)(nl + 1 - buf);
                    memmove(buf, nl + 1, len + 1);
                }
                if (len >= sizeof(buf) - 1) len = 0;   /* riga troppo lunga */
            }
        }
        close(s);
        sleep(2);                                /* riprova */
    }
    return NULL;
}

static int connect_air(int port)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return -1;
    struct timeval tv = {.tv_sec = 5};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    /* sempre dal tunnel di wfb-ng (10.5.0.1): mentre wfb-ng si riavvia il
     * tunnel non c'è e senza questo la connessione passerebbe dalla rete di
     * casa, che in campo non esiste */
    struct sockaddr_in me = {.sin_family = AF_INET};
    inet_pton(AF_INET, VRX_TUN_HOST, &me.sin_addr);
    if (bind(s, (struct sockaddr *)&me, sizeof(me)) != 0) { close(s); return -1; }
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    inet_pton(AF_INET, AIR_HOST, &a.sin_addr);
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) != 0) { close(s); return -1; }
    return s;
}

/* Manda all'unità aria la riga di stato ogni secondo, o appena cambia. L'unità aria risponde
 * "OK" a ogni riga che ha applicato: se gli OK smettono di arrivare per 8 s la
 * connessione è morta (per esempio dopo un cambio di canale: il TCP non se ne
 * accorge da solo) e se ne apre una nuova. Se la connessione cade l'unità aria
 * toglie da sola la pit (potenza di volo). */
#define CMD_DEAD_MS 8000
static uint32_t last_ok_ms;        /* ultimo OK ricevuto (protetto da lock) */
static bool     have_ok;

static void *cmd_thread(void *arg)
{
    (void)arg;
    for (;;) {
        int s = connect_air(AIR_CMD_PORT);
        if (s < 0) { sleep(2); continue; }
        uint32_t alive_ms = now_ms();   /* connessione appena aperta: conta come viva */
        for (;;) {
            char line[260];
            pthread_mutex_lock(&lock);
            snprintf(line, sizeof(line), "%s\n", state_line);
            pthread_mutex_unlock(&lock);
            if (line[0] != '\n' && send(s, line, strlen(line), MSG_NOSIGNAL | MSG_DONTWAIT) < 0
                && errno != EAGAIN && errno != EWOULDBLOCK) break;
            char buf[64];
            ssize_t n;
            while ((n = recv(s, buf, sizeof(buf), MSG_DONTWAIT)) > 0) {
                if (memchr(buf, 'K', (size_t)n)) {      /* "OK\n" */
                    alive_ms = now_ms();
                    pthread_mutex_lock(&lock);
                    last_ok_ms = alive_ms;
                    have_ok = true;
                    pthread_mutex_unlock(&lock);
                }
            }
            if (n == 0) break;                           /* chiusa dall'unità aria */
            if (now_ms() - alive_ms > CMD_DEAD_MS) break;
            /* la prossima tra 1 s, o subito se cambia qualcosa (potenza, armo) */
            line[strcspn(line, "\n")] = 0;
            for (int i = 0; i < 10; i++) {
                usleep(100000);
                pthread_mutex_lock(&lock);
                bool same = strcmp(line, state_line) == 0;
                pthread_mutex_unlock(&lock);
                if (!same) break;
            }
        }
        close(s);
        sleep(2);
    }
    return NULL;
}

int air_source_files_request(const char *cmd, char *out, int n)
{
    if (n < 1) return -1;
    out[0] = 0;
    int s = connect_air(AIR_FILES_PORT);
    if (s < 0) return -1;
    char line[160];
    snprintf(line, sizeof(line), "%s\n", cmd);
    if (send(s, line, strlen(line), MSG_NOSIGNAL) < 0) { close(s); return -1; }
    int len = 0;
    uint32_t start = now_ms();
    while (len < n - 1 && now_ms() - start < 15000) {
        ssize_t r = recv(s, out + len, (size_t)(n - 1 - len), 0);
        if (r <= 0) break;                       /* finito (o 5 s di silenzio) */
        len += (int)r;
    }
    out[len] = 0;
    close(s);
    return len > 0 ? len : -1;
}

bool air_source_cmd_ok(void)
{
    pthread_mutex_lock(&lock);
    bool ok = have_ok && now_ms() - last_ok_ms < 3000;
    pthread_mutex_unlock(&lock);
    return ok;
}

void air_source_set_state(const char *line)
{
    pthread_mutex_lock(&lock);
    snprintf(state_line, sizeof(state_line), "%s", line);
    pthread_mutex_unlock(&lock);
}

void air_source_init(void)
{
    if (started) return;
    pthread_t t;
    if (pthread_create(&t, NULL, air_thread, NULL) == 0) pthread_detach(t);
    if (pthread_create(&t, NULL, cmd_thread, NULL) == 0) pthread_detach(t);
    started = true;
}

void air_source_update(ichnusa_data_t *d)
{
    pthread_mutex_lock(&lock);
    d->txpower_ok = txpwr_valid && now_ms() - txpwr_when_ms < HOLD_MS;
    d->txpower_dbm = txpwr_dbm;
    /* stato della SD: vale solo se arriva da poco (stessa tenuta della potenza,
     * così gli avvisi della SD non vanno e vengono) */
    bool sd_fresh = sd_state != AIR_SD_UNKNOWN && now_ms() - sd_when_ms < HOLD_MS;
    d->air_sd = sd_fresh ? sd_state : AIR_SD_UNKNOWN;
    d->air_sd_free_mb = sd_free_mb;
    d->air_temp_ok = temp_valid && now_ms() - temp_when_ms < HOLD_MS;
    d->air_temp_c = temp_c;
    pthread_mutex_unlock(&lock);
}
