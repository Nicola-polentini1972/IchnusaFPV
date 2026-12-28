/*
 * Simulatore su PC: apre una finestra delle dimensioni dello schermo del VRX,
 * disegna uno sfondo che imita il video e fa girare l'interfaccia con dati finti.
 *
 * Opzioni:
 *   --menu                 apre subito il menu
 *   --shot FILE.bmp MS     dopo MS millisecondi salva lo schermo in FILE.bmp ed esce
 *   --config FILE          file delle impostazioni (predefinito: ichnusa.conf
 *                          nella cartella da cui si avvia il simulatore)
 *   --no-config            non legge e non salva impostazioni
 *   --no-splash            salta la schermata di avvio con il logo
 *   --size LxA             dimensione dello schermo, come l'uscita HDMI del VRX
 *                          (1280x720 predefinita, oppure 1920x1080)
 *   --no-air               unità aria spenta: nessun segnale, drone disarmato
 *   --armed                drone sempre armato
 *   --lost S               dopo S secondi si perdono video e telemetria
 *   --radio N              la radio N (1 o 2) del VRX non riceve più
 *   --sordo A B            dal secondo A al secondo B il drone non sente il VRX
 *   --scan "OK 149:2 ..."  risultato finto di CERCA CANALE (dopo 2,7 s; "RUN" = mai)
 */
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "ui/ui.h"
#include "data/ichnusa_data.h"
#include "ui/menu.h"

static int sim_w = 1280, sim_h = 720;
#define DATA_PERIOD_MS 50   /* 20 aggiornamenti al secondo, come una telemetria reale */

static ichnusa_data_t data;
static int sim_no_air, sim_armed, sim_radio, sim_deaf_from, sim_deaf_to;
static uint32_t sim_lost_ms;

/* CERCA CANALE finta: risponde dopo 2,7 s, come sul VRX */
static const char *scan_result = "OK 149:12 153:4 157:35 161:60 165:22";
static uint32_t scan_t0;
static bool scan_start(void) { scan_t0 = lv_tick_get(); return true; }
static void scan_status(char *b, int n)
{
    snprintf(b, (size_t)n, "%s", lv_tick_elaps(scan_t0) < 2700 ? "RUN" : scan_result);
}

/* COPIA IMPOSTAZIONI finta: dura 1 s. Per provare i casi:
 * ICHNUSA_SIM_COPIA="NO - 0 0" (microSD e copia, vedi ui/menu.h) e
 * ICHNUSA_SIM_COPIA_ERR="ROVINATA" (motivo dell'errore) */
static char copy_op[16];
static uint32_t copy_t0;
static bool copy_start(const char *op)
{
    if (strcmp(op, "stato") == 0) return true;
    snprintf(copy_op, sizeof(copy_op), "%s", strcmp(op, "salva") == 0 ? "SALVA" : strcmp(op, "annulla") == 0 ? "ANNULLA" : "RIPRISTINA");
    copy_t0 = lv_tick_get();
    return true;
}
static void copy_status(char *b, int n)
{
    const char *err = getenv("ICHNUSA_SIM_COPIA_ERR");
    if (!copy_op[0]) b[0] = 0;
    else if (lv_tick_elaps(copy_t0) < 1000) snprintf(b, (size_t)n, "RUN %s", copy_op);
    else if (err) snprintf(b, (size_t)n, "ERR %s %s", copy_op, err);
    else snprintf(b, (size_t)n, "OK %s", copy_op);
}
static void copy_info(char *b, int n)
{
    const char *i = getenv("ICHNUSA_SIM_COPIA");
    snprintf(b, (size_t)n, "%s", i ? i : "OK 27/12/2026 2 1");
}

static void data_timer_cb(lv_timer_t *t)
{
    (void)t;
    static uint32_t t0;
    if (t0 == 0) t0 = lv_tick_get() + 1;
    if (sim_lost_ms && lv_tick_elaps(t0) >= sim_lost_ms && lv_tick_elaps(t0) < 0x80000000u) {
        data.link_ok = data.fc_ok = data.gps_ok = false;    /* il resto resta fermo, come sul VRX */
        ui_update(&data);
        return;
    }
    uint32_t sec = lv_tick_get() / 1000;
    bool deaf = sim_deaf_to > 0 && (int)sec >= sim_deaf_from && (int)sec < sim_deaf_to;
    ichnusa_data_t before = data;
    data_source_update(&data, lv_tick_get());
    if (sim_no_air) { data.link_ok = data.fc_ok = data.gps_ok = data.armed = false; }
    if (sim_armed) data.armed = true;
    if (deaf) {
        data.mcs = 0;                    /* come l'unità aria dopo fallback_ms */
        data.bitrate_mbps = 1.2f;
        /* il FC non riceve più domande: i suoi dati restano fermi, e dopo 2 s
         * sono dichiarati vecchi (FC_TIMEOUT_MS). Il tempo di volo va avanti */
        size_t from = offsetof(ichnusa_data_t, fc_ok);
        uint32_t flight = data.flight_time_s;
        memcpy((char *)&data + from, (char *)&before + from, sizeof(data) - from);
        data.flight_time_s = flight;
        if ((int)sec >= sim_deaf_from + 2) data.fc_ok = data.gps_ok = false;
    }
    if (sim_radio > 0 && sim_radio <= ICHNUSA_ANTENNAS && data.link_ok) {
        data.radio_silent[sim_radio - 1] = true;
        data.rssi_dbm[sim_radio - 1] = -100;
    } else memset(data.radio_silent, 0, sizeof(data.radio_silent));
    ui_update(&data);
}

/* Sfondo finto "cielo sopra, terra sotto" al posto del video della camera */
static void fake_video_background(void)
{
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x5A8FC0), 0);
    lv_obj_set_style_bg_grad_color(scr, lv_color_hex(0x3E5A2E), 0);
    lv_obj_set_style_bg_grad_dir(scr, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_main_stop(scr, 110, 0);
    lv_obj_set_style_bg_grad_stop(scr, 150, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
}

/* Salva lo schermo come BMP a 32 bit (formato semplice, si apre ovunque) */
static void save_screenshot(const char *path)
{
    lv_draw_buf_t *img = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_ARGB8888);
    if (img == NULL) {
        fprintf(stderr, "snapshot fallito\n");
        return;
    }
    uint32_t w = img->header.w, h = img->header.h, stride = img->header.stride;
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        fprintf(stderr, "impossibile scrivere %s\n", path);
        lv_draw_buf_destroy(img);
        return;
    }
    uint32_t data_size = w * h * 4;
    uint8_t hdr[54] = {'B', 'M'};
    uint32_t file_size = 54 + data_size;
    int32_t neg_h = -(int32_t)h; /* altezza negativa = righe dall'alto in basso */
    memcpy(hdr + 2, &file_size, 4);
    hdr[10] = 54;
    hdr[14] = 40;
    memcpy(hdr + 18, &w, 4);
    memcpy(hdr + 22, &neg_h, 4);
    hdr[26] = 1;
    hdr[28] = 32;
    memcpy(hdr + 34, &data_size, 4);
    fwrite(hdr, 1, sizeof(hdr), f);
    for (uint32_t y = 0; y < h; y++) fwrite(img->data + y * stride, 4, w, f);
    fclose(f);
    lv_draw_buf_destroy(img);
    printf("schermata salvata in %s\n", path);
}

int main(int argc, char **argv)
{
    const char *shot_path = NULL;
    uint32_t shot_ms = 0;
    int open_menu = 0;
    const char *keys = NULL;   /* --keys: tasti da premere subito (U D L R E=invio B=esc, W=aspetta 1 s) */
    const char *config_path = "ichnusa.conf";
    int splash = 1;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--menu") == 0) open_menu = 1;
        else if (strcmp(argv[i], "--keys") == 0 && i + 1 < argc) { keys = argv[++i]; open_menu = 1; }
        else if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) config_path = argv[++i];
        else if (strcmp(argv[i], "--no-config") == 0) config_path = NULL;
        else if (strcmp(argv[i], "--no-splash") == 0) splash = 0;
        else if (strcmp(argv[i], "--no-air") == 0) sim_no_air = 1;
        else if (strcmp(argv[i], "--armed") == 0) sim_armed = 1;
        else if (strcmp(argv[i], "--radio") == 0 && i + 1 < argc) sim_radio = atoi(argv[++i]);
        else if (strcmp(argv[i], "--sordo") == 0 && i + 2 < argc) { sim_deaf_from = atoi(argv[++i]); sim_deaf_to = atoi(argv[++i]); }
        else if (strcmp(argv[i], "--lost") == 0 && i + 1 < argc) sim_lost_ms = (uint32_t)(atof(argv[++i]) * 1000);
        else if (strcmp(argv[i], "--scan") == 0 && i + 1 < argc) scan_result = argv[++i];
        else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
            if (sscanf(argv[++i], "%dx%d", &sim_w, &sim_h) != 2 || sim_w < 320 || sim_h < 240) {
                sim_w = 1280; sim_h = 720;
            }
        }
        else if (strcmp(argv[i], "--shot") == 0 && i + 2 < argc) {
            shot_path = argv[++i];
            shot_ms = (uint32_t)atoi(argv[++i]);
        }
    }

    SDL_SetMainReady();
    lv_init();

    lv_display_t *disp = lv_sdl_window_create(sim_w, sim_h);
    lv_sdl_window_set_title(disp, "Ichnusa FPV - simulatore VRX");

    fake_video_background();
    ui_init(config_path);
    ichnusa_hdmi_720 = sim_h <= 720;
    if (splash) ui_show_splash(2500);

    lv_indev_t *kb = lv_sdl_keyboard_create();
    lv_indev_set_group(kb, ui_input_group());

    data_source_init();
    lv_timer_create(data_timer_cb, DATA_PERIOD_MS, NULL);
    data_timer_cb(NULL);
    menu_set_scan_backend(scan_start, scan_status);
    menu_set_copy_backend(copy_start, copy_status, copy_info);
    if (open_menu) menu_open();
    for (const char *k = keys; k && *k; k++) {
        static const char map[] = "UDLREB";
        static const uint32_t codes[] = {LV_KEY_UP, LV_KEY_DOWN, LV_KEY_LEFT, LV_KEY_RIGHT, LV_KEY_ENTER, LV_KEY_ESC};
        const char *m = strchr(map, *k);
        if (m) { ui_handle_key(codes[m - map]); lv_timer_handler(); }
        if (*k == 'W') {                       /* aspetta 1 s (barra del player che avanza) */
            uint32_t t0 = lv_tick_get();
            while (lv_tick_elaps(t0) < 1000) { lv_timer_handler(); SDL_Delay(10); }
        }
    }

    uint32_t start = lv_tick_get();
    while (1) {
        if (shot_path && lv_tick_get() - start >= shot_ms) {
            lv_refr_now(NULL);
            save_screenshot(shot_path);
            return 0;
        }
        uint32_t wait_ms = lv_timer_handler();
        if (wait_ms > 10) wait_ms = 10;
        SDL_Delay(wait_ms);
    }
    return 0;
}
