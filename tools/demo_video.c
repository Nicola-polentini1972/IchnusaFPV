/*
 * Una scena del video dimostrativo: l'interfaccia vera (menu e OSD) sopra un
 * paesaggio finto che si muove con il volo. Lo usa tools/crea-demo.py.
 *
 *   ichnusa-demo --out SCENA.mp4 --ms DURATA [opzioni]
 *
 *   --keys "1000:E,2500:D"  tasti: istante in ms e U D L R E=invio B=REC
 *   --flight S              il volo comincia già a S secondi dal decollo
 *   --shift E:N             sposta il volo: metri a est e a nord
 *   --ground                drone a terra, disarmato
 *   --no-air                drone spento: niente video né telemetria
 *   --zoom T0:T1:P          tra T0 e T1 ms ingrandisce il centro al P %
 *                           (si può ripetere, fino a 4 volte)
 *   --modes "0:ACRO,4000:ANGLE"   modi di volo
 *   --weak T0:T1            tra T0 e T1 ms il segnale cala e poi torna
 *   --lost MS               da MS si perdono video e telemetria
 *   --high T0:T1            tra T0 e T1 ms il drone sale di 25 m
 *   --lowbat MS             da MS la batteria si scarica in fretta
 *   --splash                comincia con la schermata di avvio
 *   --bars                  OSD con le due barre
 *   --lang en               interfaccia in inglese
 *
 * Il tempo è finto (un fotogramma = 1/FPS s), quindi il video è fluido anche
 * se il PC è lento. Serve ffmpeg nel PATH.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#undef popen
#undef pclose
#define popen(c, m) _popen(c, "wb")
#define pclose _pclose
#define nap(ms) Sleep(ms)
#else
#include <unistd.h>
#define nap(ms) usleep((ms) * 1000)
#endif

#include "lvgl.h"
#include "ui/lang.h"
#include "ui/menu.h"
#include "ui/player.h"
#include "ui/ui.h"

#define W 1920
#define H 1080
#define BW (W / 2)       /* paesaggio a metà risoluzione, poi si ingrandisce */
#define BH (H / 2)
#define FPS 30
#define PI 3.14159265f

static uint32_t sim_ms;
static uint32_t sim_tick(void) { return sim_ms; }
static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    (void)a; (void)px;
    lv_display_flush_ready(d);
}

/* --- volo ------------------------------------------------------------------ */

static float px_, py_, psi;            /* metri a est e a nord del decollo, rotta (rad) */
static float roll, pitch, alt, speed;  /* gradi, gradi, m, m/s */

static void fly_step(float t, float dt)
{
    float k = t < 4 ? t / 4 : 1;       /* decollo morbido */
    roll = k * (9 + 13 * sinf(t * 0.42f) + 6 * sinf(t * 0.97f + 1));
    pitch = k * (2.5f * sinf(t * 0.5f) + 1.5f * sinf(t * 1.3f));
    speed = k * (17 + 5 * sinf(t * 0.23f));
    alt = k * (38 + 12 * sinf(t * 0.19f));
    psi += dt * 9.81f * tanf(roll * PI / 180) / (speed < 6 ? 6 : speed);
    px_ += dt * speed * sinf(psi);
    py_ += dt * speed * cosf(psi);
}

/* --- paesaggio --------------------------------------------------------------- */

static float hash2(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}
static float noise(float x, float y)
{
    float fx = floorf(x), fy = floorf(y);
    int ix = (int)fx, iy = (int)fy;
    float u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    float a = hash2(ix, iy), b = hash2(ix + 1, iy), c = hash2(ix, iy + 1), d = hash2(ix + 1, iy + 1);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
/* rumore che sparisce quando i suoi dettagli sono più piccoli di un pixel */
static float detail(float x, float y, float size, float foot)
{
    float k = 1.5f - foot / size * 2;
    if (k <= 0) return 0.5f;
    if (k > 1) k = 1;
    return 0.5f + (noise(x / size, y / size) - 0.5f) * k;
}

typedef struct { float r, g, b; } col_t;
static col_t mix(col_t a, col_t b, float k)
{
    if (k < 0) k = 0;
    if (k > 1) k = 1;
    return (col_t){a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k};
}
static float step01(float a, float b, float x)
{
    x = (x - a) / (b - a);
    return x < 0 ? 0 : x > 1 ? 1 : x * x * (3 - 2 * x);
}

static const col_t HAZE = {196, 212, 226};

static bool ground_scene;

static col_t ground(float x, float y, float foot)
{
    if (ground_scene && hypotf(x - px_, y - py_) < 60) {      /* da terra: prato, senza alberi piatti */
        float g = detail(x, y, 0.25f, foot) + detail(x, y + 9, 0.06f, foot) + detail(x, y, 1.7f, foot) - 1.5f;
        float p = noise(x / 6, y / 6) - 0.5f;
        return (col_t){112 + g * 52 + p * 34, 132 + g * 54 + p * 16, 66 + g * 34 + p * 14};
    }
    /* il mare sta a sud-est, la spiaggia in mezzo */
    float coast = (x - y) * 0.7071f - 330 - 70 * (noise((x + y) / 260, 3.7f) - 0.5f);
    if (coast > 0) {
        col_t c = mix((col_t){74, 168, 176}, (col_t){22, 82, 128}, coast / 260);
        float w = detail(x + sim_ms * 0.0012f, y, 5, foot) - 0.5f;
        c.r += w * 24; c.g += w * 28; c.b += w * 28;
        float foam = step01(9, 0, fabsf(coast - 5 - 3 * sinf(sim_ms * 0.0011f + x * 0.05f)));
        return mix(c, (col_t){238, 244, 246}, foam * 0.8f);
    }
    float n = detail(x, y, 14, foot), f = detail(x + 91, y, 3, foot), s = detail(x, y + 47, 0.6f, foot);
    if (coast > -38) {
        col_t c = {222, 203, 162};
        float k = (n - 0.5f) * 22 + (f - 0.5f) * 14 + (s - 0.5f) * 14;
        return (col_t){c.r + k, c.g + k, c.b + k};
    }
    /* campi: rettangoli di colori diversi, separati da siepi e strade sterrate */
    float a = 0.32f, gx = x * cosf(a) + y * sinf(a), gy = y * cosf(a) - x * sinf(a);
    int cx = (int)floorf(gx / 95), cy = (int)floorf(gy / 62);
    float ex = gx - cx * 95.0f, ey = gy - cy * 62.0f;
    static const col_t FIELD[] = {{104, 132, 62}, {128, 146, 74}, {168, 158, 96}, {92, 118, 58},
                                  {146, 126, 84}, {116, 142, 70}, {184, 170, 108}, {84, 110, 56}};
    col_t c = FIELD[(int)(hash2(cx + 11, cy + 5) * 7.99f)];
    if (hash2(cx, cy + 77) > 0.45f && foot < 3) {         /* filari */
        float k = sinf(gy * 2 * PI / 4) * 9 * (1 - foot / 3);
        c.r += k; c.g += k; c.b += k * 0.6f;
    }
    float k = (n - 0.5f) * 34 + (f - 0.5f) * 26 + (s - 0.5f) * 30;
    c.r += k; c.g += k; c.b += k * 0.7f;
    float edge = fminf(fminf(ex, 95 - ex), fminf(ey, 62 - ey));
    float soft = 0.4f + foot;
    if ((cy & 1) && ey < 31) c = mix(c, (col_t){186, 172, 142}, step01(2.6f + soft, 2.6f, ey));
    else c = mix(c, (col_t){56, 82, 42}, step01(1.8f + soft, 1.2f, edge) * (0.55f + 0.45f * noise(x / 5, y / 5)));
    /* alberi: chioma tonda con l'ombra di fianco */
    int tx = (int)floorf(x / 13), ty = (int)floorf(y / 13);
    if (hash2(tx * 3 + 1, ty * 5 + 2) > 0.80f - 0.35f * step01(0.55f, 0.75f, noise(x / 120, y / 120))) {
        float ox = (tx + 0.35f + 0.3f * hash2(tx, ty)) * 13, oy = (ty + 0.35f + 0.3f * hash2(ty, tx)) * 13;
        float r = 1.8f + 1.8f * hash2(tx + 9, ty);
        float ds = hypotf(x - ox - 1.6f, y - oy - 1.2f), d = hypotf(x - ox, y - oy);
        c = mix(c, (col_t){42, 56, 34}, step01(r + soft, r - 0.4f, ds) * 0.7f);
        float lit = 1 + 0.35f * ((ox - x) * 0.7f + (oy - y) * 0.5f) / r;
        c = mix(c, (col_t){52 * lit, 86 * lit, 40 * lit}, step01(r + soft, r - 0.4f, d));
    }
    return c;
}

static void landscape(uint8_t *out)
{
    /* la stessa inclinazione dell'orizzonte artificiale dell'OSD (6 px per grado) */
    const float a = roll * PI / 180, ca = cosf(a), sa = sinf(a), f = 640.0f;
    const float cp = cosf(psi), sp = sinf(psi), eye = alt < 1.3f ? 1.3f : alt;
    for (int j = 0; j < BH; j++) {
        for (int i = 0; i < BW; i++) {
            float X = i * 2 + 1 - W / 2.0f, Y = j * 2 + 1 - H / 2.0f;
            float v = X * sa + Y * ca - pitch * 6, u = X * ca - Y * sa;
            float az = psi + atan2f(u, f);
            col_t c;
            /* colline all'orizzonte, ferme rispetto alla bussola */
            float m = az * 57.3f + 720;
            float hill = 10 + 34 * noise(m / 17, 1.5f) + 12 * noise(m / 5, 8.5f);
            hill *= 0.35f + 0.65f * step01(20, 70, fabsf(remainderf(m - 720 - 135, 360)));  /* basse sul mare */
            if (v > 0.5f) {
                float t = eye / v, fwd = f * t, rgt = u * t;
                float x = px_ + fwd * sp + rgt * cp, y = py_ + fwd * cp - rgt * sp;
                float dist = hypotf(fwd, rgt);
                float foot = 2 * dist / f * (0.6f + 0.4f * fminf(dist / eye, 12));   /* lato di un pixel sul terreno */
                c = mix(ground(x, y, foot), HAZE, 1 - expf(-dist / 1700));
            } else if (-v < hill) {
                float k = noise(m / 1.7f, -v / 9) - 0.5f;
                c = mix((col_t){116 + k * 14, 136 + k * 14, 146 + k * 10}, HAZE, 0.62f - (-v) / 90);
            } else {
                float e = -v / 620;
                c = mix((col_t){206, 222, 236}, (col_t){70, 128, 196}, powf(e < 1 ? e : 1, 0.6f));
                float cl = 620 / (-v + 60);                      /* nuvole su un piano alto */
                float qx = sinf(az) * cl * 2.2f, qy = cosf(az) * cl * 2.2f;
                float q = noise(qx + 40, qy) * 0.6f + noise(qx * 2.3f, qy * 2.3f + 9) * 0.27f + noise(qx * 5.1f + 3, qy * 5.1f) * 0.13f;
                c = mix(c, (col_t){247, 249, 252}, step01(0.52f, 0.78f, q) * 0.8f * step01(20, 130, -v));
            }
            uint8_t *p = out + (j * BW + i) * 3;
            float ch[3] = {c.b, c.g, c.r};
            for (int k = 0; k < 3; k++) p[k] = (uint8_t)(ch[k] < 0 ? 0 : ch[k] > 255 ? 255 : ch[k]);
        }
    }
}

/* paesaggio ingrandito 2x (bilineare) + interfaccia sopra */
static void compose(const uint8_t *bg, const uint8_t *ui, uint8_t *out, int dim)
{
    for (int y = 0; y < H; y++) {
        int y0 = y >> 1, y1 = (y & 1) && y0 < BH - 1 ? y0 + 1 : y0;
        for (int x = 0; x < W; x++) {
            int x0 = x >> 1, x1 = (x & 1) && x0 < BW - 1 ? x0 + 1 : x0;
            const uint8_t *u = ui + (y * W + x) * 4;
            uint8_t *o = out + (y * W + x) * 4;
            int al = u[3];
            for (int k = 0; k < 3; k++) {
                int b = (bg[(y0 * BW + x0) * 3 + k] + bg[(y0 * BW + x1) * 3 + k] +
                         bg[(y1 * BW + x0) * 3 + k] + bg[(y1 * BW + x1) * 3 + k]) / 4 * dim / 100;
                o[k] = (uint8_t)((u[k] * al + b * (255 - al)) / 255);
            }
            o[3] = 255;
        }
    }
}

/* --- dati dell'OSD ------------------------------------------------------------ */

static int weak0 = -1, weak1 = -1, lost_ms = -1;
static bool no_air;
static int high0 = -1, high1 = -1, lowbat_ms = -1;
static const char *modes = "0:ACRO";

static void fill_data(ichnusa_data_t *d, float t, uint32_t ms)
{
    if (no_air) {
        d->rssi_dbm[0] = d->rssi_dbm[1] = -95;
        return;
    }
    if (lost_ms >= 0 && (int)ms >= lost_ms) {
        d->link_ok = d->fc_ok = d->gps_ok = false;
        d->rssi_dbm[0] = d->rssi_dbm[1] = -95;
        d->link_quality = 0;
        d->bitrate_mbps = 0;
        return;
    }
    float w = 0;
    if (weak0 >= 0) w = step01(weak0, weak0 + 1500, ms) * (1 - step01(weak1 - 1500, weak1, ms));
    if (lost_ms >= 0) w = fmaxf(w, 0.9f * step01(lost_ms - 1800, lost_ms, ms));   /* cala e poi sparisce */
    d->link_ok = true;
    d->rssi_dbm[0] = (int8_t)(-47 - 4 * sinf(t * 0.7f) - 36 * w);
    d->rssi_dbm[1] = (int8_t)(-51 - 4 * sinf(t * 0.5f + 2) - 34 * w);
    int best = d->rssi_dbm[0] > d->rssi_dbm[1] ? d->rssi_dbm[0] : d->rssi_dbm[1];
    float q = (best + 90) * 2.5f;
    d->link_quality = (uint8_t)(q > 100 ? 100 : q < 0 ? 0 : q);
    d->mcs = q > 90 ? 5 : q > 70 ? 4 : q > 50 ? 3 : q > 30 ? 2 : 1;      /* link adattivo */
    d->bitrate_mbps = (11.5f + sinf(t * 0.6f)) * (1 - 0.72f * w);
    d->pkts_fec_recovered += w > 0.5f ? 2 : 0;
    d->txpower_ok = true;
    const ichnusa_settings_t *s = ui_settings();
    d->txpower_dbm = ground_scene && s->pit_mode ? 0.5f : 10 * log10f((float)ICHNUSA_TXPOWERS_MW[s->txpower_idx]);
    d->air_sd = AIR_SD_OK;
    d->air_sd_free_mb = 28000;
    d->air_temp_ok = true;
    d->air_temp_c = 58 + 3 * sinf(t * 0.02f);

    d->fc_ok = true;
    d->armed = !ground_scene;
    d->flight_time_s = ground_scene ? 0 : (uint32_t)t;
    d->bat_cells = 4;
    d->current_a = ground_scene ? 0.5f : 14 + 5 * sinf(t * 0.6f);
    d->mah_used = ground_scene ? 0 : (uint32_t)(t * 4.2f);
    d->bat_voltage = ground_scene ? 16.7f : 16.4f - t * 0.006f - d->current_a * 0.015f;
    if (lowbat_ms >= 0) d->bat_voltage -= 1.6f * step01(lowbat_ms, lowbat_ms + 2500, ms);
    d->roll_deg = roll;
    d->pitch_deg = pitch;
    d->altitude_m = ground_scene ? 0 : alt;
    d->speed_kmh = speed * 3.6f;
    d->gps_sats = 14;
    d->home_dist_m = hypotf(px_, py_);
    d->home_bearing_deg = atan2f(-px_, -py_) * 180 / PI;
    d->home_dir_deg = remainderf(d->home_bearing_deg - psi * 180 / PI, 360);
    d->course_deg = psi * 180 / PI;
    d->gps_ok = d->home_ok = true;
    d->lat_e7 = 388980000 + (int32_t)(py_ / 111195.0f * 1e7f);
    d->lon_e7 = 88800000 + (int32_t)(px_ / 111195.0f / 0.778f * 1e7f);
    snprintf(d->fc_variant, sizeof(d->fc_variant), "INAV");
    for (const char *p = modes; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
        int at;
        char name[16];
        if (sscanf(p, "%d:%15[^,]", &at, name) == 2 && (int)ms >= at) snprintf(d->flight_mode, sizeof(d->flight_mode), "%s", name);
    }
}

/* ingrandisce il centro del fotogramma (bilineare) */
static void zoom_center(const uint8_t *in, uint8_t *out, float z)
{
    for (int y = 0; y < H; y++) {
        float fy = (y + 0.5f - H / 2.0f) / z + H / 2.0f - 0.5f;
        int y0 = (int)fy, wy = (int)((fy - y0) * 256);
        for (int x = 0; x < W; x++) {
            float fx = (x + 0.5f - W / 2.0f) / z + W / 2.0f - 0.5f;
            int x0 = (int)fx, wx = (int)((fx - x0) * 256);
            const uint8_t *p = in + (y0 * W + x0) * 4;
            for (int k = 0; k < 4; k++)
                out[(y * W + x) * 4 + k] = (uint8_t)(((p[k] * (256 - wx) + p[k + 4] * wx) * (256 - wy) +
                                                     (p[W * 4 + k] * (256 - wx) + p[W * 4 + k + 4] * wx) * wy) >> 16);
        }
    }
}

/* CERCA CANALE finta: risponde dopo 2,7 s, come sul VRX */
static uint32_t scan_t0;
static bool scan_start(void) { scan_t0 = sim_ms; return true; }
static void scan_status(char *b, int n)
{
    snprintf(b, (size_t)n, "%s", sim_ms - scan_t0 < 2700 ? "RUN" : "OK 149:12 153:4 157:35 161:60 165:22");
}

int main(int argc, char **argv)
{
    const char *out = NULL, *keys = "";
    int dur = 5000;
    float flight = 0;
    bool splash = false, bars = false;
    float shift_e = 0, shift_n = 0;
    int zoom[4][3], n_zoom = 0;
    for (int i = 1; i < argc; i++) {
        const char *v = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(argv[i], "--splash")) splash = true;
        else if (!strcmp(argv[i], "--bars")) bars = true;
        else if (!strcmp(argv[i], "--ground")) ground_scene = true;
        else if (!strcmp(argv[i], "--no-air")) no_air = ground_scene = true;
        else if (!strcmp(argv[i], "--shift")) { sscanf(v, "%f:%f", &shift_e, &shift_n); i++; }
        else if (!strcmp(argv[i], "--zoom")) {
            if (n_zoom < 4 && sscanf(v, "%d:%d:%d", &zoom[n_zoom][0], &zoom[n_zoom][1], &zoom[n_zoom][2]) == 3) n_zoom++;
            i++;
        }
        else if (!strcmp(argv[i], "--out")) { out = v; i++; }
        else if (!strcmp(argv[i], "--ms")) { dur = atoi(v); i++; }
        else if (!strcmp(argv[i], "--keys")) { keys = v; i++; }
        else if (!strcmp(argv[i], "--flight")) { flight = (float)atof(v); i++; }
        else if (!strcmp(argv[i], "--modes")) { modes = v; i++; }
        else if (!strcmp(argv[i], "--weak")) { sscanf(v, "%d:%d", &weak0, &weak1); i++; }
        else if (!strcmp(argv[i], "--lost")) { lost_ms = atoi(v); i++; }
        else if (!strcmp(argv[i], "--high")) { sscanf(v, "%d:%d", &high0, &high1); i++; }
        else if (!strcmp(argv[i], "--lowbat")) { lowbat_ms = atoi(v); i++; }
        else if (!strcmp(argv[i], "--lang")) { ichnusa_lang = !strcmp(v, "en") ? LANG_EN : LANG_IT; i++; }
        else { fprintf(stderr, "opzione sconosciuta: %s\n", argv[i]); return 2; }
    }
    if (!out) { fprintf(stderr, "manca --out\n"); return 2; }

    lv_init();
    lv_tick_set_cb(sim_tick);
    static uint8_t buf[W * 40 * 4];
    lv_display_t *disp = lv_display_create(W, H);
    lv_display_set_buffers(disp, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_delete_refr_timer(disp);            /* si disegna solo nelle istantanee */
    lv_obj_set_style_bg_opa(lv_screen_active(), LV_OPA_TRANSP, 0);
    if (bars) ((ichnusa_settings_t *)ui_settings())->osd_style = OSD_STYLE_BARS;
    ui_init(NULL);
    ichnusa_hdmi_720 = false;
    menu_set_scan_backend(scan_start, scan_status);

    char cmd[1400];
    snprintf(cmd, sizeof(cmd), "ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgra -s %dx%d -r %d -i - "
             "-c:v libx264 -preset ultrafast -crf 10 -pix_fmt yuv420p \"%s\"", W, H, FPS, out);
    FILE *ff = popen(cmd, "w");
    if (!ff) { fprintf(stderr, "ffmpeg non trovato\n"); return 1; }

    static uint8_t bg[BW * BH * 3], frame[W * H * 4], zoomed[W * H * 4];
    static uint8_t bg_ground[BW * BH * 3];
    bool have_ground = false, was_playing = false;
    ichnusa_data_t d;
    memset(&d, 0, sizeof(d));
    /* il volo fino all'inizio della scena, senza disegnarlo */
    float t = 0;
    if (ground_scene) { psi = 0.9f; px_ = -2; }
    else for (; t < flight; t += 0.01f) fly_step(t, 0.01f);
    px_ += shift_e;
    py_ += shift_n;
    sim_ms = 1000;
    const uint32_t zero = sim_ms;
    if (splash) ui_show_splash(2600);

    const char *k = keys;
    uint32_t next_data = 0;
    int frames = dur * FPS / 1000;
    for (int n = 0; n < frames; n++) {
        uint32_t ms = (uint32_t)((int64_t)n * 1000 / FPS);
        /* nel player si rivede un volo; quando si chiude si torna a terra */
        bool playing = player_active();
        if (playing && !was_playing) {
            ground_scene = false;
            for (px_ = py_ = psi = t = 0; t < 36; t += 0.01f) fly_step(t, 0.01f);
        } else if (!playing && was_playing) {
            ground_scene = true;
            roll = pitch = alt = speed = 0;
            px_ = -2; py_ = 0; psi = 0.9f;
        }
        was_playing = playing;
        bool lost = lost_ms >= 0 && (int)ms >= lost_ms;
        sim_ms = zero + ms;
        if (!ground_scene && !lost) for (int s = 0; s < 4; s++) { fly_step(t, 1.0f / FPS / 4); t += 1.0f / FPS / 4; }
        if (high0 >= 0) alt += 25 * step01(high0, high0 + 2000, ms) * (1 - step01(high1 - 1500, high1, ms));
        if (ms >= next_data && !playing) {                      /* telemetria: 10 volte al secondo */
            fill_data(&d, t, ms);
            ui_update(&d);
            next_data += 100;
        }
        if (!playing) {                             /* l'orizzonte segue ogni fotogramma */
            d.roll_deg = roll;
            d.pitch_deg = pitch;
        }
        ui_update(&d);
        while (*k) {
            int at;
            char c;
            if (sscanf(k, "%d:%c", &at, &c) != 2 || (int)ms < at) break;
            static const char MAP[] = "UDLREB";
            static const uint32_t CODES[] = {LV_KEY_UP, LV_KEY_DOWN, LV_KEY_LEFT, LV_KEY_RIGHT, LV_KEY_ENTER, LV_KEY_ESC};
            const char *m = strchr(MAP, c);
            if (m) ui_handle_key(CODES[m - MAP]);
            if (playing && c == 'R') for (int s = 0; s < 1000; s++) { fly_step(t, 0.01f); t += 0.01f; }   /* +10 s */
            nap(30);                                /* gli elenchi dei video si leggono in un thread */
            k = strchr(k, ',') ? strchr(k, ',') + 1 : "";
        }
        lv_timer_handler();
        if (ground_scene && !have_ground) { landscape(bg_ground); have_ground = true; }
        if (ground_scene) memcpy(bg, bg_ground, sizeof(bg));
        else if (!lost) landscape(bg);              /* segnale perso: resta l'ultima immagine */
        lv_draw_buf_t *img = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_ARGB8888);
        if (!img || img->header.stride != W * 4) { fprintf(stderr, "istantanea fallita\n"); break; }
        compose(bg, img->data, frame, no_air ? 0 : lost ? 45 : 100);
        lv_draw_buf_destroy(img);
        const uint8_t *send = frame;
        float z = 1;
        for (int i = 0; i < n_zoom; i++)
            z += (zoom[i][2] - 100) / 100.0f * step01(zoom[i][0], zoom[i][0] + 700, ms) * (1 - step01(zoom[i][1] - 700, zoom[i][1], ms));
        if (z > 1) {
            zoom_center(frame, zoomed, z);
            send = zoomed;
        }
        if (fwrite(send, 4, W * H, ff) != W * H) { fprintf(stderr, "ffmpeg si e' fermato\n"); break; }
    }
    int rc = pclose(ff);
    printf("%s: casa %.0f m, est %.0f nord %.0f, quota %.0f\n", out, hypotf(px_, py_), px_, py_, alt);
    return rc ? 1 : 0;
}
