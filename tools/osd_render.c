/*
 * Ridisegna l'OSD Ichnusa di una registrazione come video TRASPARENTE, da
 * mettere sopra il video in DaVinci Resolve, Premiere, Final Cut...
 *
 *   ichnusa-osd-render ichnusa_2026-12-09_21-03-12.osd.csv [opzioni]
 *
 * Usa i due file che il VRX salva accanto a ogni registrazione:
 *   .osd.csv   i dati dell'OSD nel tempo
 *   .osd.conf  le impostazioni dell'OSD (posizioni, colori, scala...)
 * e scrive un .mov ProRes 4444 con canale alfa (serve ffmpeg nel PATH).
 *
 * Opzioni:
 *   --fps N        fotogrammi al secondo del video OSD (predefinito 60,
 *                  come la registrazione)
 *   --size LxA     dimensione del video OSD (predefinito 1920x1080);
 *                  l'OSD si disegna alla dimensione dello schermo del VRX e
 *                  poi si scala, così le proporzioni restano quelle viste in volo
 *   --out FILE     file di uscita (predefinito: stesso nome, .osd.mov)
 *   --start S      salta i primi S secondi (per sincronizzare con il video
 *                  della SD dell'unità aria, se parte un po' dopo)
 *   --lang it|en   lingua delle scritte dell'OSD (predefinito it)
 *   --msg it|en    lingua dei messaggi (predefinito: come --lang)
 *
 * Il video OSD comincia nell'istante in cui è iniziata la registrazione: si
 * mette sulla traccia sopra al video, allineato all'inizio.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "ui/ui.h"
#include "ui/lang.h"
#include "ui/osd_log.h"
#include "ui/settings_store.h"

static uint32_t sim_ms;                       /* tempo del video, per i lampeggi */
static uint32_t sim_tick(void) { return sim_ms; }

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    (void)a; (void)px;
    lv_display_flush_ready(d);
}

/* messaggi del programma: le scritte dell'OSD le traduce lang.c */
static int msg_lang = -1;                     /* --msg; -1 = come --lang */
static const char *M(const char *it, const char *en)
{
    return (msg_lang < 0 ? ichnusa_lang : msg_lang) == LANG_EN ? en : it;
}

static void usage(void)
{
    fprintf(stderr,
            "%s: ichnusa-osd-render FILE.osd.csv [--fps 60] [--size 1920x1080] [--out FILE.mov] [--start S] [--lang it|en] [--msg it|en]\n",
            M("uso", "usage"));
    exit(2);
}

int main(int argc, char **argv)
{
    const char *csv = NULL, *out_arg = NULL;
    int fps = 60, out_w = 1920, out_h = 1080;
    double start_s = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--fps") && i + 1 < argc) fps = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--size") && i + 1 < argc) {
            if (sscanf(argv[++i], "%dx%d", &out_w, &out_h) != 2) usage();
        }
        else if (!strcmp(argv[i], "--out") && i + 1 < argc) out_arg = argv[++i];
        else if (!strcmp(argv[i], "--start") && i + 1 < argc) start_s = atof(argv[++i]);
        else if ((!strcmp(argv[i], "--lang") || !strcmp(argv[i], "--msg")) && i + 1 < argc) {
            bool msg = argv[i][2] == 'm';
            int l = ichnusa_lang_from_key(argv[++i]);
            if (l < 0) usage();
            if (msg) msg_lang = l; else ichnusa_lang = l;
        }
        else if (argv[i][0] == '-') usage();
        else csv = argv[i];
    }
    if (!csv || fps <= 0 || fps > 240 || out_w <= 0 || out_h <= 0) usage();

    /* nomi dei file: xxx.osd.csv -> xxx.osd.conf, xxx.osd.mov */
    char base[1024], conf[1100], out[1100], tmp[1120];
    snprintf(base, sizeof(base), "%s", csv);
    char *dot = strrchr(base, '.');
    if (dot && !strcmp(dot, ".csv")) *dot = 0;
    snprintf(conf, sizeof(conf), "%s.conf", base);
    snprintf(out, sizeof(out), "%s", out_arg ? out_arg : "");
    if (!out_arg) snprintf(out, sizeof(out), "%s.mov", base);

    /* finché non è finito ha un altro nome: un .mov a metà non si apre, e il
     * programma di montaggio direbbe che il file è rovinato */
    snprintf(tmp, sizeof(tmp), "%s.in-corso", out);

    osd_log_reader_t r;
    FILE *test = fopen(csv, "r");
    if (!test) { fprintf(stderr, "%s: %s\n", M("file non trovato", "file not found"), csv); return 1; }
    fclose(test);
    if (!osd_log_open(&r, csv)) { fprintf(stderr, "%s: %s\n", M("non e' un file OSD Ichnusa", "not an Ichnusa OSD file"), csv); return 1; }
    const int w = r.screen_w, h = r.screen_h;

    /* LVGL senza finestra: si disegna solo nelle istantanee */
    lv_init();
    lv_tick_set_cb(sim_tick);
    static uint8_t buf[1920 * 40 * 4];
    lv_display_t *disp = lv_display_create(w, h);
    lv_display_set_buffers(disp, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_obj_set_style_bg_opa(lv_screen_active(), LV_OPA_TRANSP, 0);

    /* impostazioni: quelle predefinite, poi quelle salvate con la registrazione */
    ichnusa_settings_t s = *ui_settings();
    if (!settings_load(&s, conf))
        fprintf(stderr, M("attenzione: %s non trovato, uso le impostazioni predefinite\n",
                          "warning: %s not found, using the default settings\n"), conf);
    ui_init_playback(&s);

    /* ffmpeg riceve i fotogrammi grezzi (BGRA) e scrive ProRes 4444 con alfa.
     * prores_aw: stesso formato di prores_ks, a occhio identico, 3-4 volte più veloce */
    char cmd[2600];
    snprintf(cmd, sizeof(cmd),
             "ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgra -s %dx%d -r %d -i - "
             "-vf scale=%d:%d:flags=lanczos -c:v prores_aw -profile:v 4 "
             "-pix_fmt yuva444p10le -vendor apl0 -f mov \"%s\"",
             w, h, fps, out_w, out_h, tmp);
#ifdef _WIN32
    FILE *ff = _popen(cmd, "wb");
#else
    FILE *ff = popen(cmd, "w");
#endif
    if (!ff) { fprintf(stderr, "%s\n", M("ffmpeg non trovato: serve nel PATH", "ffmpeg not found: it must be in the PATH")); return 1; }

    ichnusa_data_t d;
    memset(&d, 0, sizeof(d));
    ichnusa_data_t next;
    uint32_t next_t = 0;
    bool have_next;
    memset(&next, 0, sizeof(next));
    have_next = osd_log_next(&r, &next, &next_t);

    uint8_t *frame = calloc((size_t)w * h, 4);
    uint32_t start_ms = (uint32_t)(start_s * 1000.0);
    uint32_t last_blink = UINT32_MAX;
    bool dirty = true;
    long frames = 0;

    for (;;) {
        sim_ms = start_ms + (uint32_t)((uint64_t)frames * 1000 / (uint64_t)fps);
        /* tutte le righe fino a questo istante */
        while (have_next && next_t <= sim_ms) {
            d = next;                              /* next tiene anche i valori precedenti */
            have_next = osd_log_next(&r, &next, &next_t);
            dirty = true;
        }
        if (!have_next && sim_ms > next_t) break;   /* finito */

        /* i lampeggi (allarmi, REC) cambiano ogni 250 ms */
        uint32_t blink = sim_ms / 250;
        if (blink != last_blink) { last_blink = blink; dirty = true; }

        if (dirty) {
            ui_update(&d);
            lv_draw_buf_t *img = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_ARGB8888);
            if (!img) { fprintf(stderr, "%s\n", M("memoria finita", "out of memory")); break; }
            for (int y = 0; y < h; y++)
                memcpy(frame + (size_t)y * w * 4, img->data + (size_t)y * img->header.stride, (size_t)w * 4);
            lv_draw_buf_destroy(img);
            dirty = false;
        }
        if (fwrite(frame, 4, (size_t)w * h, ff) != (size_t)w * h) {
            fprintf(stderr, "%s\n", M("ffmpeg si e' fermato", "ffmpeg stopped"));
            break;
        }
        frames++;
        if (frames % (fps * 10) == 0) {
            fprintf(stderr, "\r%ld s", frames / fps);
            fflush(stderr);
        }
    }

#ifdef _WIN32
    int rc = _pclose(ff);
#else
    int rc = pclose(ff);
#endif
    osd_log_close(&r);
    free(frame);
    if (rc) remove(tmp);
    else {
        remove(out);                               /* su Windows rename non sostituisce */
        if (rename(tmp, out)) {
            fprintf(stderr, M("\nnon riesco a scrivere %s: e' aperto in un altro programma?\n",
                              "\ncannot write %s: is it open in another program?\n"), out);
            return 1;
        }
    }
    fprintf(stderr, "\r%ld %s (%.1f s) -> %s%s\n", frames, M("fotogrammi", "frames"), (double)frames / fps, out,
            rc ? M("  (ffmpeg ha dato un errore)", "  (ffmpeg reported an error)") : "");
    return rc ? 1 : 0;
}
