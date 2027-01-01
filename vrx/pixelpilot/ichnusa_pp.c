/*
 * Collegamento tra l'interfaccia Ichnusa e PixelPilot (sul VRX).
 *
 * PixelPilot decodifica il video e possiede lo schermo (DRM); disegna l'OSD con
 * LVGL 9.2.2 su un piano trasparente sopra il video. Con la patch di
 * apply-ichnusa.py, se la variabile d'ambiente ICHNUSA_UI è impostata,
 * PixelPilot chiama ichnusa_pp_start() al posto del suo menu: OSD e menu
 * diventano quelli di Ichnusa, il video resta quello di PixelPilot.
 *
 * Tasti:
 *  - joystick del RunCam WiFiLink-RX (pin GPIO come "RuncamVRX" in
 *    /etc/pixelpilot.yaml): su/giù/sinistra/destra, centro = INVIO,
 *    tasto REC = INDIETRO (ESC) nel menu, avvia/ferma la registrazione a menu chiuso;
 *  - tastiera collegata al VRX (console tty1): frecce, INVIO, ESC,
 *    oppure w a s d, q = INDIETRO.
 */
#include "ichnusa_pp.h"

#include "ui/ui.h"
#include "data/ichnusa_data.h"
#include "data/fc_source.h"
#include "data/air_source.h"
#include "ui/air_settings.h"
#include "ui/media.h"
#include "ui/player.h"
#include "ui/menu.h"
#include "ui/osd_log.h"

#include <gpiod.h>
#include <glob.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

#define DATA_PERIOD_MS   100
#define DEBOUNCE_MS      40
#define REPEAT_DELAY_MS  450
#define REPEAT_RATE_MS   150

/* ------------------------------------------------------------------------ */
/* coda dei tasti                                                            */
/* ------------------------------------------------------------------------ */

#define QUEUE_LEN 16
static uint32_t queue[QUEUE_LEN];
static int q_head, q_tail;

static void push_key(uint32_t key)
{
    int next = (q_tail + 1) % QUEUE_LEN;
    if (next == q_head) return;   /* coda piena: tasto perso */
    queue[q_tail] = key;
    q_tail = next;
}

/* ------------------------------------------------------------------------ */
/* joystick GPIO                                                              */
/* ------------------------------------------------------------------------ */

typedef struct {
    int pin;                  /* numero di pin sul connettore (nome linea PIN_n) */
    uint32_t key;
    bool repeat;              /* ripete tenendo premuto */
    struct gpiod_chip *chip;
    struct gpiod_line *line;
    int state;
    uint32_t changed_ms, repeat_ms;
} button_t;

static button_t buttons[] = {
    {16, LV_KEY_UP,    true},
    {18, LV_KEY_DOWN,  true},
    {13, LV_KEY_LEFT,  true},
    {38, LV_KEY_RIGHT, true},
    {11, LV_KEY_ENTER, false},
    {32, LV_KEY_ESC,   false},
};
#define N_BUTTONS (sizeof(buttons) / sizeof(buttons[0]))

static uint32_t mono_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

/* cerca la linea GPIO chiamata "PIN_<pin>" in tutti i gpiochip */
static bool open_button(button_t *b)
{
    glob_t g;
    if (glob("/dev/gpiochip*", 0, NULL, &g) != 0) return false;
    char want[16];
    snprintf(want, sizeof(want), "PIN_%d", b->pin);

    for (size_t i = 0; i < g.gl_pathc && !b->line; i++) {
        struct gpiod_chip *chip = gpiod_chip_open(g.gl_pathv[i]);
        if (!chip) continue;
        struct gpiod_line *line = gpiod_chip_find_line(chip, want);
        if (line && gpiod_line_request_input(line, "ichnusa-ui") == 0) {
            b->chip = chip;
            b->line = line;
        } else {
            gpiod_chip_close(chip);
        }
    }
    globfree(&g);
    if (!b->line) fprintf(stderr, "ichnusa: pin %d non trovato\n", b->pin);
    return b->line != NULL;
}

static void poll_buttons(void)
{
    uint32_t now = mono_ms();
    for (size_t i = 0; i < N_BUTTONS; i++) {
        button_t *b = &buttons[i];
        if (!b->line) continue;
        int v = gpiod_line_get_value(b->line);   /* 1 = premuto */
        if (v < 0) continue;
        if (v != b->state && now - b->changed_ms > DEBOUNCE_MS) {
            b->state = v;
            b->changed_ms = now;
            if (v == 1) {
                push_key(b->key);
                b->repeat_ms = now + REPEAT_DELAY_MS;
            }
        } else if (v == 1 && b->repeat && now >= b->repeat_ms) {
            push_key(b->key);
            b->repeat_ms = now + REPEAT_RATE_MS;
        }
    }
}

/* ------------------------------------------------------------------------ */
/* tastiera sulla console                                                     */
/* ------------------------------------------------------------------------ */

static bool stdin_ok;

static void setup_stdin(void)
{
    if (!isatty(STDIN_FILENO)) return;
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t) != 0) return;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
    fcntl(STDIN_FILENO, F_SETFL, fcntl(STDIN_FILENO, F_GETFL) | O_NONBLOCK);
    stdin_ok = true;
}

static void poll_stdin(void)
{
    if (!stdin_ok) return;
    unsigned char c[8];
    ssize_t n = read(STDIN_FILENO, c, sizeof(c));
    if (n <= 0) return;

    if (c[0] == 0x1b) {
        if (n >= 3 && c[1] == '[') {
            switch (c[2]) {
            case 'A': push_key(LV_KEY_UP); break;
            case 'B': push_key(LV_KEY_DOWN); break;
            case 'C': push_key(LV_KEY_RIGHT); break;
            case 'D': push_key(LV_KEY_LEFT); break;
            }
        } else if (n == 1) {
            push_key(LV_KEY_ESC);
        }
        return;
    }
    for (ssize_t i = 0; i < n; i++) {
        switch (c[i]) {
        case 'w': case 'W': push_key(LV_KEY_UP); break;
        case 's': case 'S': push_key(LV_KEY_DOWN); break;
        case 'a': case 'A': push_key(LV_KEY_LEFT); break;
        case 'd': case 'D': push_key(LV_KEY_RIGHT); break;
        case '\n': case '\r': case ' ': push_key(LV_KEY_ENTER); break;
        case 'q': case 'Q': case 'x': case 'X': push_key(LV_KEY_ESC); break;
        }
    }
}

/* ------------------------------------------------------------------------ */
/* dispositivo d'ingresso LVGL                                                */
/* ------------------------------------------------------------------------ */

static uint32_t last_key;
static bool sending;   /* ho appena mandato "premuto": ora va "rilasciato" */

static void keypad_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    if (sending) {
        data->key = last_key;
        data->state = LV_INDEV_STATE_RELEASED;
        sending = false;
        return;
    }
    poll_buttons();
    poll_stdin();
    if (q_head != q_tail) {
        last_key = queue[q_head];
        q_head = (q_head + 1) % QUEUE_LEN;
        data->key = last_key;
        data->state = LV_INDEV_STATE_PRESSED;
        sending = true;
        data->continue_reading = false;
    } else {
        data->key = last_key;
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

/* ------------------------------------------------------------------------ */
/* avvio                                                                      */
/* ------------------------------------------------------------------------ */

static ichnusa_data_t data;

/* --- registrazione sul VRX (DVR di PixelPilot) ---------------------------
 * PixelPilot registra quando riceve SIGUSR1 (lo stesso segnale ferma), ma solo
 * se è partito con --dvr-template: lo script di avvio lo passa e mette
 * ICHNUSA_DVR=1. Senza, SIGUSR1 chiuderebbe il programma: non si manda. */
extern int dvr_enabled;    /* PixelPilot: 1 mentre registra */
extern unsigned ichnusa_dvr_restarts; /* gstrtpreceiver.cpp: volte che la registrazione è ricominciata (cambio di misura) */
extern char ichnusa_dvr_base[];       /* gstrtpreceiver.cpp: il file nuovo, senza .mp4 */
extern unsigned ichnusa_dvr_frames;   /* gstrtpreceiver.cpp: fotogrammi entrati nella registrazione */

static void update_vrx_record(const ichnusa_settings_t *cfg)
{
    static int have_dvr = -1;
    if (have_dvr < 0) have_dvr = getenv("ICHNUSA_DVR") != NULL;
    if (!have_dvr) return;
    if (player_active()) return;      /* si sta riguardando un video: niente diretta da registrare */
    bool want = ichnusa_rec_vrx(cfg) && ichnusa_rec_active(cfg, data.armed);
    if (want != (dvr_enabled != 0)) raise(SIGUSR1);   /* il gestore cambia dvr_enabled subito */
}

/* Per il tempo accanto a REC: dvr_enabled dice solo che il comando è arrivato,
 * i fotogrammi dicono che il video entra davvero nella registrazione. */
static void update_rec_writing(const ichnusa_settings_t *cfg)
{
    static unsigned last;
    static uint32_t t;
    static bool seen;
    unsigned n = __atomic_load_n(&ichnusa_dvr_frames, __ATOMIC_RELAXED);
    if (n != last) { last = n; t = lv_tick_get(); seen = true; }
    if (!dvr_enabled) seen = false;
    rec_control_set_writing(!ichnusa_rec_vrx(cfg) ? REC_WRITING_UNKNOWN
                            : seen && lv_tick_elaps(t) < 1000 ? REC_WRITING_YES : REC_WRITING_NO);
}

/* --- file OSD per la post produzione --------------------------------------
 * Mentre si registra (VRX o SD dell'unità aria) salva i dati dell'OSD accanto
 * ai video del VRX (se FILE OSD è SI): sul PC tools/osd_render.c li ridisegna come video
 * trasparente. Cartella: ICHNUSA_OSD_DIR, altrimenti /home/radxa/Video. */
static void update_osd_log(const ichnusa_settings_t *cfg)
{
    /* registrazione ricominciata (FORMATO o RISOLUZIONE cambiati): file OSD nuovo,
     * con le impostazioni nuove. Lo dice il registratore; se registra solo la SD
     * dell'unità aria, che fa lo stesso, conta la scelta confermata nel menu */
    static unsigned restarts;
    static int video = -1;
    unsigned n = __atomic_load_n(&ichnusa_dvr_restarts, __ATOMIC_ACQUIRE);
    if (n != restarts) { restarts = n; osd_log_restart(ichnusa_dvr_base); }
    int v = ichnusa_rec_resolution_idx(cfg) * 1000 + ichnusa_video_resolution_idx(cfg) * 100 + cfg->fps_idx * 10 + cfg->format_4_3;
    if (!menu_is_open() && v != video) {
        if (video >= 0 && !ichnusa_rec_vrx(cfg)) osd_log_restart(NULL);
        video = v;
    }

    static const char *dir;
    if (!dir) {
        dir = getenv("ICHNUSA_OSD_DIR");
        if (!dir || !*dir) dir = "/home/radxa/Video";
    }
    bool rec = !player_active() && cfg->rec_osd_file &&   /* menu REGISTRAZIONE -> FILE OSD */
               (ichnusa_rec_vrx(cfg) || ichnusa_rec_air(cfg)) && ichnusa_rec_active(cfg, data.armed);
    osd_log_update(cfg, &data, rec, lv_tick_get(), dir,
                   lv_display_get_horizontal_resolution(NULL),
                   lv_display_get_vertical_resolution(NULL));
}

/* --- canale radio ---------------------------------------------------------
 * Cambio in tre passi, con ritorno automatico:
 *  1. quando l'unità aria risponde ai comandi, il canale nuovo va nella riga di
 *     stato: lei lo riceve e cambia. Fino ad allora la riga porta il canale
 *     attuale: un canale scelto a drone spento, mandato subito all'accensione,
 *     la farebbe cambiare da sola prima che il VRX sappia che c'è;
 *  2. il VRX la segue (ichnusa-set-channel riavvia wfb-ng) quando il video
 *     sparisce, e non prima di 3 s. Se dopo 15 s il video c'è ancora, lei non ha
 *     cambiato: si resta sul canale di prima;
 *  3. se entro 40 s l'unità aria non si sente più, il VRX torna al canale di
 *     prima e rimette la voce del menu. L'unità aria fa lo stesso dopo 30 s se
 *     non riceve niente sul canale nuovo: così si ritrovano sempre.
 * Si cambia solo con l'unità aria collegata (bisogna poterglielo dire). */
#define WFB_CFG "/etc/wifibroadcast.cfg"

static int read_vrx_channel(void)
{
    FILE *f = fopen(WFB_CFG, "r");
    if (!f) return -1;
    char line[256];
    int ch = -1;
    while (fgets(line, sizeof(line), f))
        if (sscanf(line, "wifi_channel = %d", &ch) == 1) break;
    fclose(f);
    return ch;
}

static int channel_index(int ch)
{
    for (int i = 0; i < ICHNUSA_CHANNEL_COUNT; i++)
        if (ICHNUSA_CHANNELS[i][0] == ch) return i;
    return -1;
}

static void run_set_channel(int ch)
{
    char cmd[96];
    snprintf(cmd, sizeof(cmd), "/usr/local/bin/ichnusa-set-channel %d >/dev/null 2>&1 &", ch);
    if (system(cmd) != 0) fprintf(stderr, "ichnusa: cambio canale non avviato\n");
}

static int tell_ch = -1;      /* canale scritto nella riga di stato */

static void update_channel(const ichnusa_settings_t *cfg, bool menu_open, bool link_ok)
{
    enum { IDLE, TELL_AIR, WAIT_LINK };
    static int phase = IDLE, vrx_ch = -1, old_ch, new_ch;
    static uint32_t t;
    uint32_t now = lv_tick_get();

    if (vrx_ch < 0) vrx_ch = read_vrx_channel();
    int want = ICHNUSA_CHANNELS[cfg->channel_idx][0];
    if (tell_ch < 0) tell_ch = vrx_ch > 0 ? vrx_ch : want;

    switch (phase) {
    case IDLE:
        if (menu_open || vrx_ch <= 0 || want == vrx_ch || !air_source_cmd_ok()) return;
        old_ch = vrx_ch; new_ch = want; tell_ch = new_ch; t = now; phase = TELL_AIR;
        printf("ichnusa: canale %d -> %d\n", old_ch, new_ch);
        return;
    case TELL_AIR:
        if (now - t < 3000) return;
        if (link_ok) {
            if (now - t < 15000) return;
            printf("ichnusa: l'unità aria non lascia il canale %d, resto qui\n", old_ch);
            tell_ch = old_ch;
            ui_revert_channel(channel_index(old_ch));
            phase = IDLE;
            return;
        }
        run_set_channel(new_ch);
        vrx_ch = new_ch; t = now; phase = WAIT_LINK;
        return;
    case WAIT_LINK:
        /* dopo 8 s il canale vecchio è sicuramente perso: se l'unità aria
         * risponde ai comandi, è sul canale nuovo e l'ha confermato anche lei
         * (la potenza da sola non basta: arriva su un'altra connessione) */
        if (now - t > 8000 && air_source_cmd_ok()) {
            printf("ichnusa: canale %d confermato\n", new_ch);
            phase = IDLE;
        } else if (now - t > 40000) {
            printf("ichnusa: canale %d senza collegamento, torno al %d\n", new_ch, old_ch);
            run_set_channel(old_ch);
            vrx_ch = tell_ch = old_ch;
            ui_revert_channel(channel_index(old_ch));
            phase = IDLE;
        }
        return;
    }
}

/* --- abbinamento (SISTEMA -> ABBINA UNITA ARIA) ---------------------------
 * Lo fa /usr/local/bin/ichnusa-abbina, in sottofondo (circa 15 s, fino a 50 se
 * non riesce e torna indietro); lo stato è una riga in /run/ichnusa-abbina. */
#define PAIR_STATUS "/run/ichnusa-abbina"

static bool pair_start(void)
{
    if (!air_source_cmd_ok()) return false;     /* la chiave nuova passa via radio */
    unlink(PAIR_STATUS);                         /* niente risultato vecchio */
    if (system("setsid /usr/local/bin/ichnusa-abbina >/dev/null 2>&1 &") != 0)
        fprintf(stderr, "ichnusa: abbinamento non avviato\n");
    return true;
}

static void pair_status(char *buf, int n)
{
    buf[0] = 0;
    FILE *f = fopen(PAIR_STATUS, "r");
    if (!f) { snprintf(buf, (size_t)n, "RUN AVVIO"); return; }   /* appena lanciato */
    if (fgets(buf, n, f)) buf[strcspn(buf, "\r\n")] = 0;
    fclose(f);
}

/* --- ricerca del canale (COLLEGAMENTO -> CERCA CANALE) ---------------------
 * La fa /usr/local/bin/ichnusa-cerca-canale, in sottofondo (circa 3 s) e con
 * una sola radio; lo stato è una riga in /run/ichnusa-cerca-canale. */
#define SCAN_CMD "/usr/local/bin/ichnusa-cerca-canale"
#define SCAN_STATUS "/run/ichnusa-cerca-canale"

static bool scan_start(void)
{
    if (access(SCAN_CMD, X_OK) != 0) return false;
    unlink(SCAN_STATUS);                         /* niente risultato vecchio */
    return system("setsid " SCAN_CMD " >/dev/null 2>&1 &") == 0;
}

static void scan_status(char *buf, int n)
{
    buf[0] = 0;
    FILE *f = fopen(SCAN_STATUS, "r");
    if (!f) { snprintf(buf, (size_t)n, "RUN"); return; }   /* appena lanciato */
    if (fgets(buf, n, f)) buf[strcspn(buf, "\r\n")] = 0;
    fclose(f);
}

/* --- copia delle impostazioni (SISTEMA -> COPIA IMPOSTAZIONI) --------------
 * La fa /usr/local/bin/ichnusa-copia, in sottofondo. Dopo un ripristino chiude
 * lei PixelPilot: lo script di avvio lo rilancia con le impostazioni nuove. */
#define COPY_CMD "/usr/local/bin/ichnusa-copia"
#define COPY_STATUS "/run/ichnusa-copia"

static bool copy_start(const char *op)
{
    char cmd[96];
    if (access(COPY_CMD, X_OK) != 0) return false;
    if (strcmp(op, "stato") != 0) {
        /* subito "in corso": lo script ci mette un attimo a scriverlo */
        FILE *f = fopen(COPY_STATUS, "w");
        if (f) {
            fprintf(f, "RUN %s\n", strcmp(op, "salva") == 0 ? "SALVA" : strcmp(op, "annulla") == 0 ? "ANNULLA" : "RIPRISTINA");
            fclose(f);
        }
    }
    snprintf(cmd, sizeof(cmd), "setsid " COPY_CMD " %s >/dev/null 2>&1 &", op);
    return system(cmd) == 0;
}

static void read_line(const char *path, char *buf, int n)
{
    buf[0] = 0;
    FILE *f = fopen(path, "r");
    if (!f) return;
    if (fgets(buf, n, f)) buf[strcspn(buf, "\r\n")] = 0;
    fclose(f);
}
static void copy_status(char *buf, int n) { read_line(COPY_STATUS, buf, n); }
static void copy_info(char *buf, int n) { read_line(COPY_STATUS ".info", buf, n); }

/* --- audio del microfono sull'HDMI --------------------------------------
 * PixelPilot lo suona solo se è partito con --audio: lo script di avvio legge
 * /etc/ichnusa/audio-hdmi (1/0). Se nel menu cambia, si scrive il file e si
 * chiude PixelPilot: lo script lo riavvia subito con la scelta nuova
 * (circa 3 s senza video, solo quando si cambia questa voce). */
#define AUDIO_HDMI_FILE "/etc/ichnusa/audio-hdmi"

static void update_audio_hdmi(const ichnusa_settings_t *cfg, bool menu_open)
{
    static int started_with = -1;       /* come è partito PixelPilot */
    if (started_with < 0) {
        FILE *f = fopen(AUDIO_HDMI_FILE, "r");
        int c = f ? fgetc(f) : '1';
        if (f) fclose(f);
        started_with = c != '0';
    }
    if (menu_open || (int)cfg->audio_hdmi == started_with) return;
    FILE *f = fopen(AUDIO_HDMI_FILE, "w");
    if (!f) return;
    fprintf(f, "%d\n", cfg->audio_hdmi ? 1 : 0);
    fclose(f);
    printf("ichnusa: audio HDMI %s, riavvio PixelPilot\n", cfg->audio_hdmi ? "acceso" : "spento");
    exit(0);
}

/* Il microfono si sente solo mentre si registra, come l'icona nell'OSD. Il muto
 * si fa qui, col volume di PixelPilot: spegnere il microfono sull'unità aria fa
 * ricostruire il video a majestic, e succederebbe proprio all'armo. Così inoltre
 * il suono arriva già quando parte REC, e il file sul VRX ha la sua traccia. */
int  audio_get_enabled(void);           /* main.cpp di PixelPilot */
void audio_set_volume(int percent);

static void update_audio_mute(const ichnusa_settings_t *cfg, bool armed)
{
    static int now = -1;                /* -1 = da mandare */
    if (!audio_get_enabled()) { now = -1; return; }    /* ricevitore non ancora pronto */
    int want = ichnusa_mic_active(cfg, armed) ? 100 : 0;
    if (want == now) return;
    audio_set_volume(want);
    now = want;
}

/* --- risoluzione dell'uscita HDMI ---------------------------------------
 * Lo script di avvio legge /etc/ichnusa/hdmi-mode (720 o 1080) e passa a
 * PixelPilot --screen-mode 1280x720@60, solo se lo schermo collegato lo offre.
 * Il menu mostra la risoluzione con cui PixelPilot è partito davvero; se cambia,
 * si scrive il file e si chiude PixelPilot, che riparte con quella nuova
 * (circa 3 s senza video, solo quando si cambia questa voce). */
#define HDMI_MODE_FILE "/etc/ichnusa/hdmi-mode"

static void update_hdmi_mode(bool menu_open)
{
    static int started_720 = -1;
    if (started_720 < 0) {
        started_720 = lv_display_get_vertical_resolution(NULL) <= 720;
        ichnusa_hdmi_720 = started_720;
    }
    if (menu_open || (int)ichnusa_hdmi_720 == started_720) return;
    FILE *f = fopen(HDMI_MODE_FILE, "w");
    if (!f) return;
    fprintf(f, "%s\n", ichnusa_hdmi_720 ? "720" : "1080");
    fclose(f);
    printf("ichnusa: uscita HDMI a %s, riavvio PixelPilot\n", ichnusa_hdmi_720 ? "720p" : "1080p");
    exit(0);
}

/* --- RIAVVIA VRX dal menu ------------------------------------------------
 * Il menu si è già chiuso e ha salvato le impostazioni: si scrive tutto
 * sulla memoria e si riavvia (PixelPilot gira come root). */
static void update_reboot(void)
{
    static bool done;
    if (!ichnusa_reboot_request || done) return;
    done = true;
    printf("ichnusa: riavvio del VRX chiesto dal menu\n");
    fflush(stdout);
    sync();
    if (system("systemctl reboot") != 0) done = false;   /* non riuscito: si può riprovare */
    ichnusa_reboot_request = false;
}

static void data_timer_cb(lv_timer_t *t)
{
    (void)t;
    data_source_update(&data, lv_tick_get());   /* link radio (wfb-ng) */
    fc_source_update(&data);                     /* flight controller   */
    air_source_update(&data);                    /* potenza air unit    */
    ui_update(&data);

    /* impostazioni del menu verso l'unità aria */
    update_channel(ui_settings(), menu_is_open(), data.link_ok);   /* prima: decide tell_ch */
    char line[256];
    air_settings_line(line, sizeof(line), ui_settings(), &data, menu_is_open(), tell_ch, lv_tick_get());
    air_source_set_state(line);

    update_vrx_record(ui_settings());
    update_rec_writing(ui_settings());
    update_osd_log(ui_settings());
    update_audio_hdmi(ui_settings(), menu_is_open());
    update_audio_mute(ui_settings(), data.armed);
    update_hdmi_mode(menu_is_open());
    update_reboot();
}

/* --- player dei video del VRX (ui/player.c) -------------------------------
 * Usa il lettore di file di PixelPilot (main.cpp): switch_pipeline_source
 * passa dal video in diretta al file e viceversa, con la stessa decodifica. */
void switch_pipeline_source(const char *source_type, const char *source_path);
void skip_duration(int64_t skip_ms);
void pause_playback(void);
void resume_playback(void);

static bool pl_start(const char *path)
{
    if (access(path, R_OK) != 0) return false;
    if (dvr_enabled) raise(SIGUSR1);           /* ferma (e chiude) la registrazione in corso */
    switch_pipeline_source("file", path);
    return true;
}
static void pl_stop(void) { switch_pipeline_source("stream", NULL); }
static void pl_pause(void) { pause_playback(); }
static void pl_resume(void) { resume_playback(); }
static void pl_seek(int64_t ms) { skip_duration(ms); }
static const player_backend_t pp_player = {pl_start, pl_stop, pl_pause, pl_resume, pl_seek};

void ichnusa_pp_start(const char *config_path)
{
    data_source_init();
    fc_source_init();
    air_source_init();
    media_set_air_request(air_source_files_request);   /* GESTIONE MULTIMEDIA */
    menu_set_pair_backend(pair_start, pair_status);    /* SISTEMA -> ABBINA UNITA ARIA */
    menu_set_scan_backend(scan_start, scan_status);    /* COLLEGAMENTO -> CERCA CANALE */
    menu_set_copy_backend(copy_start, copy_status, copy_info);   /* SISTEMA -> COPIA IMPOSTAZIONI */
    player_set_backend(&pp_player);

    ui_init(config_path);
    ui_show_splash(2500);

    for (size_t i = 0; i < N_BUTTONS; i++) open_button(&buttons[i]);
    setup_stdin();

    lv_indev_t *kp = lv_indev_create();
    lv_indev_set_type(kp, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(kp, keypad_read);
    lv_indev_set_group(kp, ui_input_group());

    lv_timer_create(data_timer_cb, DATA_PERIOD_MS, NULL);
    printf("ichnusa: interfaccia " ICHNUSA_VERSION " avviata\n");
}
