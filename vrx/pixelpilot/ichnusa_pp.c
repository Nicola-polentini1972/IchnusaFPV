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
 *    tasto REC = INDIETRO (ESC);
 *  - tastiera collegata al VRX (console tty1): frecce, INVIO, ESC,
 *    oppure w a s d, q = INDIETRO.
 */
#include "ichnusa_pp.h"

#include "ui/ui.h"
#include "data/ichnusa_data.h"
#include "data/fc_source.h"

#include <gpiod.h>
#include <glob.h>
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

static void data_timer_cb(lv_timer_t *t)
{
    (void)t;
    data_source_update(&data, lv_tick_get());   /* link radio (wfb-ng) */
    fc_source_update(&data);                     /* flight controller   */
    ui_update(&data);
}

void ichnusa_pp_start(const char *config_path)
{
    data_source_init();
    fc_source_init();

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
