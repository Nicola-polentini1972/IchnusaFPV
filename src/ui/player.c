/* Player dei video del VRX: vedi player.h */
#include "ui/player.h"
#include "ui/lang.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#define fseek64 _fseeki64
#else
#define fseek64 fseeko
#endif

#define SKIP_MS      10000     /* SINISTRA / DESTRA */
#define HIDE_MS      4000      /* la barra sparisce dopo, mentre il video va */
#define SIM_DUR_MS   90000     /* simulatore: durata finta se il file non ha intestazione */
#define PLAYER_HINT  "INVIO pausa    " LV_SYMBOL_LEFT LV_SYMBOL_RIGHT " 10 s    REC esci"

static const player_backend_t *backend;
static void (*exit_cb)(void);

static lv_obj_t *bar_panel, *name_lbl, *state_lbl, *time_lbl, *hint_lbl, *progress;

static bool active, playing, ended;
static long long dur_ms;          /* -1 = non si sa */
static long long lead_ms;         /* attesa prima del primo fotogramma (vedi mp4_info) */
static long long base_ms;         /* posizione all'ultimo avvio / salto / pausa */
static uint32_t base_tick;        /* lv_tick a base_ms (se playing) */
static uint32_t last_key_tick;

/* --- durata dall'intestazione mp4 -------------------------------------------- */

static bool rd32(FILE *f, uint32_t *v)
{
    unsigned char b[4];
    if (fread(b, 1, 4, f) != 4) return false;
    *v = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3];
    return true;
}
static bool rd64(FILE *f, uint64_t *v)
{
    uint32_t hi, lo;
    if (!rd32(f, &hi) || !rd32(f, &lo)) return false;
    *v = ((uint64_t)hi << 32) | lo;
    return true;
}

/* cerca il box "type" tra start e end; mette in *body l'inizio del contenuto
 * e in *bend la fine */
static bool find_box(FILE *f, long long start, long long end, const char *type,
                     long long *body, long long *bend)
{
    long long pos = start;
    while (end < 0 || pos + 8 <= end) {
        if (fseek64(f, pos, SEEK_SET) != 0) return false;
        uint32_t size32;
        char t[4];
        if (!rd32(f, &size32) || fread(t, 1, 4, f) != 4) return false;
        long long hdr = 8, size = size32;
        if (size32 == 1) {
            uint64_t s64;
            if (!rd64(f, &s64)) return false;
            size = (long long)s64;
            hdr = 16;
        } else if (size32 == 0) {
            size = -1;                       /* fino alla fine del file */
        }
        if (memcmp(t, type, 4) == 0) {
            *body = pos + hdr;
            *bend = size < 0 ? -1 : pos + size;
            return true;
        }
        if (size < hdr) return false;        /* box rotto o ultimo senza dimensione */
        pos += size;
    }
    return false;
}

/* Durata del video. Due tipi di mp4:
 *  - normale (per esempio i _zero.mp4 fatti da ffmpeg): durata in moov/mvhd;
 *  - a frammenti (le registrazioni del VRX, scritte da PixelPilot): mvhd dice
 *    0 e i tempi del video non partono da zero (~4 minuti: l'orologio del
 *    flusso). Si leggono i frammenti (moof/traf) della traccia video: tfdt =
 *    tempo d'inizio del frammento, trun = durata dei fotogrammi. Durata =
 *    fine dell'ultimo frammento - inizio del primo. */
#define MAX_TRACKS 4
typedef struct {
    uint32_t video_id, timescale, trex_dur;
    bool have_first;
    uint64_t first, end;
    /* tutte le tracce (video e audio): il lettore parte dalla prima che inizia */
    int ntracks;
    uint32_t tid[MAX_TRACKS], tscale[MAX_TRACKS];
    bool tseen[MAX_TRACKS];
    uint64_t tfirst[MAX_TRACKS];
} frag_t;

static uint32_t box_u32(FILE *f, long long at)
{
    uint32_t v = 0;
    if (fseek64(f, at, SEEK_SET) == 0) rd32(f, &v);
    return v;
}

/* moov: traccia video (tkhd + hdlr "vide"), sua scala dei tempi, durata predefinita (trex) */
static void read_moov(FILE *f, long long mb, long long me, frag_t *st)
{
    long long pos = mb, b, e;
    while (find_box(f, pos, me, "trak", &b, &e) && e > 0) {
        long long tb, te, db, de, hb, he, mhb, mhe;
        if (find_box(f, b, e, "tkhd", &tb, &te) && find_box(f, b, e, "mdia", &db, &de) &&
            find_box(f, db, de, "hdlr", &hb, &he) && find_box(f, db, de, "mdhd", &mhb, &mhe)) {
            char h[4] = {0};
            fseek64(f, tb, SEEK_SET);
            int tv = fgetc(f);
            uint32_t id = box_u32(f, tb + (tv == 1 ? 4 + 16 : 4 + 8));
            fseek64(f, mhb, SEEK_SET);
            int mv = fgetc(f);
            uint32_t ts = box_u32(f, mhb + (mv == 1 ? 4 + 16 : 4 + 8));
            if (st->ntracks < MAX_TRACKS) {
                st->tid[st->ntracks] = id;
                st->tscale[st->ntracks] = ts;
                st->ntracks++;
            }
            if (fseek64(f, hb + 8, SEEK_SET) == 0 && fread(h, 1, 4, f) == 4 && memcmp(h, "vide", 4) == 0) {
                st->video_id = id;
                st->timescale = ts;
            }
        }
        pos = e;
    }
    long long xb, xe, rb, re;
    if (find_box(f, mb, me, "mvex", &xb, &xe)) {
        long long p2 = xb;
        while (find_box(f, p2, xe, "trex", &rb, &re) && re > 0) {
            if (box_u32(f, rb + 4) == st->video_id) st->trex_dur = box_u32(f, rb + 12);
            p2 = re;
        }
    }
}

static void read_traf(FILE *f, long long b, long long e, frag_t *st)
{
    long long hb, he, db, de, rb, re;
    if (!find_box(f, b, e, "tfhd", &hb, &he)) return;
    uint32_t flags = box_u32(f, hb) & 0xFFFFFF;
    uint32_t id = box_u32(f, hb + 4);
    if (id != st->video_id) {             /* audio: serve solo il suo inizio */
        for (int i = 0; i < st->ntracks; i++) {
            if (st->tid[i] != id || st->tseen[i]) continue;
            long long ab, ae;
            if (!find_box(f, b, e, "tfdt", &ab, &ae)) return;
            fseek64(f, ab, SEEK_SET);
            uint64_t t;
            if (fgetc(f) == 1) { fseek64(f, ab + 4, SEEK_SET); if (!rd64(f, &t)) return; }
            else t = box_u32(f, ab + 4);
            st->tfirst[i] = t;
            st->tseen[i] = true;
        }
        return;
    }
    long long o = hb + 8;
    uint32_t def_dur = st->trex_dur;
    if (flags & 0x1) o += 8;                      /* base_data_offset */
    if (flags & 0x2) o += 4;                      /* sample_description_index */
    if (flags & 0x8) def_dur = box_u32(f, o);     /* default_sample_duration */
    if (!find_box(f, b, e, "tfdt", &db, &de)) return;
    uint64_t t;
    fseek64(f, db, SEEK_SET);
    if (fgetc(f) == 1) { fseek64(f, db + 4, SEEK_SET); if (!rd64(f, &t)) return; }
    else t = box_u32(f, db + 4);
    if (!st->have_first) { st->first = t; st->have_first = true; }
    uint64_t sum = 0;
    long long pos = b;
    while (find_box(f, pos, e, "trun", &rb, &re) && re > 0) {
        uint32_t tf = box_u32(f, rb) & 0xFFFFFF, n = box_u32(f, rb + 4);
        long long q = rb + 8;
        if (tf & 0x1) q += 4;                     /* data_offset */
        if (tf & 0x4) q += 4;                     /* first_sample_flags */
        int per = ((tf & 0x100) ? 4 : 0) + ((tf & 0x200) ? 4 : 0) + ((tf & 0x400) ? 4 : 0) + ((tf & 0x800) ? 4 : 0);
        if (tf & 0x100) {
            for (uint32_t i = 0; i < n && i < 100000; i++) sum += box_u32(f, q + (long long)i * per);
        } else {
            sum += (uint64_t)n * def_dur;
        }
        pos = re;
    }
    if (t + sum > st->end) st->end = t + sum;
}

/* durata e attesa iniziale (lead): nelle registrazioni del VRX l'audio parte
 * qualche secondo prima del video; il lettore di PixelPilot parte dal primo
 * dei due, quindi il primo fotogramma arriva dopo lead ms */
static long long mp4_info(const char *path, long long *lead_ms)
{
    *lead_ms = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    long long ms = -1, mb, me, hb, he;
    if (find_box(f, 0, -1, "moov", &mb, &me) && find_box(f, mb, me, "mvhd", &hb, &he)) {
        fseek64(f, hb, SEEK_SET);
        int ver = fgetc(f);
        uint32_t ts = 0;
        uint64_t d = 0;
        bool ok;
        if (ver == 1) {                      /* creazione e modifica a 64 bit */
            ok = fseek64(f, hb + 4 + 16, SEEK_SET) == 0 && rd32(f, &ts) && rd64(f, &d);
        } else {
            uint32_t d32 = 0;
            ok = fseek64(f, hb + 4 + 8, SEEK_SET) == 0 && rd32(f, &ts) && rd32(f, &d32);
            d = d32;
        }
        if (ok && ts > 0 && d > 0) ms = (long long)(d * 1000 / ts);
        if (ms <= 0 && me > 0) {             /* a frammenti */
            frag_t st = {0};
            read_moov(f, mb, me, &st);
            long long pos = me, b, e;
            while (st.video_id && st.timescale && find_box(f, pos, -1, "moof", &b, &e) && e > 0) {
                long long tb, te, p2 = b;
                while (find_box(f, p2, e, "traf", &tb, &te) && te > 0) {
                    read_traf(f, tb, te, &st);
                    p2 = te;
                }
                pos = e;
            }
            if (st.have_first && st.end > st.first) {
                ms = (long long)((st.end - st.first) * 1000 / st.timescale);
                long long vfirst = (long long)(st.first * 1000 / st.timescale), earliest = vfirst;
                for (int i = 0; i < st.ntracks; i++) {
                    if (!st.tseen[i] || st.tscale[i] == 0) continue;
                    long long t = (long long)(st.tfirst[i] * 1000 / st.tscale[i]);
                    if (t < earliest) earliest = t;
                }
                if (vfirst - earliest < 60000) *lead_ms = vfirst - earliest;   /* oltre: dato strano, si ignora */
            }
        }
    }
    fclose(f);
    return ms;
}

long long player_mp4_duration_ms(const char *path)
{
    long long lead;
    return mp4_info(path, &lead);
}

/* --- tempo ----------------------------------------------------------------- */

static long long pos_now(void)
{
    long long p = base_ms;
    if (playing) p += lv_tick_elaps(base_tick);
    if (p < 0) p = 0;
    if (dur_ms > 0 && p > dur_ms) p = dur_ms;
    return p;
}

/* ancora nell'attesa iniziale: il primo fotogramma non è arrivato */
static bool in_lead(void) { return playing && base_ms + (long long)lv_tick_elaps(base_tick) < 0; }

/* posizione di partenza anche negativa (attesa iniziale) */
static void set_base_raw(long long p)
{
    base_ms = p;
    base_tick = lv_tick_get();
}

static void set_base(long long p)
{
    if (p < 0) p = 0;
    if (dur_ms > 0 && p > dur_ms) p = dur_ms;
    base_ms = p;
    base_tick = lv_tick_get();
}

static void fmt_time(char *b, int n, long long ms)
{
    if (ms < 0) { snprintf(b, n, "--:--"); return; }
    long long s = ms / 1000;
    if (s >= 3600) snprintf(b, n, "%lld:%02lld:%02lld", s / 3600, (s / 60) % 60, s % 60);
    else snprintf(b, n, "%02lld:%02lld", s / 60, s % 60);
}

/* --- disegno ---------------------------------------------------------------- */

static void redraw(void)
{
    if (!active) return;
    long long p = pos_now();
    char a[24], d[24], t[56];
    fmt_time(a, sizeof(a), p);
    fmt_time(d, sizeof(d), dur_ms);
    snprintf(t, sizeof(t), "%s / %s", a, d);
    lv_label_set_text(time_lbl, t);
    lv_bar_set_value(progress, dur_ms > 0 ? (int32_t)(p * 1000 / dur_ms) : 0, LV_ANIM_OFF);
    lv_label_set_text(state_lbl, ended ? T("FINE  -  INVIO ricomincia")
                               : in_lead() ? T("CARICAMENTO...")
                               : playing ? LV_SYMBOL_PLAY : T(LV_SYMBOL_PAUSE "  PAUSA"));
    /* barra visibile in pausa, alla fine e per qualche secondo dopo un tasto */
    bool show = !playing || ended || lv_tick_elaps(last_key_tick) < HIDE_MS;
    if (show) lv_obj_remove_flag(bar_panel, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(bar_panel, LV_OBJ_FLAG_HIDDEN);
}

static void timer_cb(lv_timer_t *t)
{
    (void)t;
    if (!active) return;
    if (playing && dur_ms > 0 && pos_now() >= dur_ms) {   /* fine del video: si ferma */
        set_base(dur_ms);
        playing = false;
        ended = true;
        if (backend) backend->pause();
    }
    redraw();
}

void player_create(lv_obj_t *parent)
{
    lv_display_t *disp = lv_obj_get_display(parent);
    int w = lv_display_get_horizontal_resolution(disp);

    bar_panel = lv_obj_create(parent);
    lv_obj_remove_style_all(bar_panel);
    lv_obj_set_size(bar_panel, w * 70 / 100, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(bar_panel, lv_color_hex(0x101418), 0);
    lv_obj_set_style_bg_opa(bar_panel, LV_OPA_70, 0);
    lv_obj_set_style_radius(bar_panel, 14, 0);
    lv_obj_set_style_pad_all(bar_panel, 16, 0);
    lv_obj_set_style_pad_row(bar_panel, 10, 0);
    lv_obj_set_flex_flow(bar_panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(bar_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(bar_panel, LV_ALIGN_BOTTOM_MID, 0, -30);

    /* riga 1: nome a sinistra, stato a destra */
    lv_obj_t *row = lv_obj_create(bar_panel);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    name_lbl = lv_label_create(row);
    lv_obj_set_style_text_color(name_lbl, lv_color_white(), 0);
    lv_obj_align(name_lbl, LV_ALIGN_LEFT_MID, 0, 0);
    state_lbl = lv_label_create(row);
    lv_obj_set_style_text_color(state_lbl, lv_color_hex(0xD0E4FF), 0);
    lv_obj_align(state_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    progress = lv_bar_create(bar_panel);
    lv_obj_set_size(progress, lv_pct(100), 10);
    lv_bar_set_range(progress, 0, 1000);
    lv_obj_set_style_bg_color(progress, lv_color_hex(0x404850), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(progress, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(progress, lv_color_hex(0x2F7DF6), LV_PART_INDICATOR);

    /* riga 3: tempo a sinistra, comandi a destra */
    lv_obj_t *row2 = lv_obj_create(bar_panel);
    lv_obj_remove_style_all(row2);
    lv_obj_set_size(row2, lv_pct(100), LV_SIZE_CONTENT);
    time_lbl = lv_label_create(row2);
    lv_obj_set_style_text_color(time_lbl, lv_color_white(), 0);
    lv_obj_align(time_lbl, LV_ALIGN_LEFT_MID, 0, 0);
    hint_lbl = lv_label_create(row2);
    lv_obj_set_style_text_font(hint_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(hint_lbl, lv_color_hex(0x8090A0), 0);
    lv_obj_align(hint_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_add_flag(bar_panel, LV_OBJ_FLAG_HIDDEN);
    lv_timer_create(timer_cb, 250, NULL);
}

/* --- comandi ------------------------------------------------------------------- */

void player_set_backend(const player_backend_t *b) { backend = b; }
void player_set_exit_cb(void (*cb)(void)) { exit_cb = cb; }
bool player_active(void) { return active; }

bool player_start(const char *path, const char *title)
{
    if (active) return false;
    dur_ms = mp4_info(path, &lead_ms);
    if (backend) {
        if (!backend->start(path)) return false;
    } else if (dur_ms <= 0) {
        dur_ms = SIM_DUR_MS;               /* simulatore: niente video, barra finta */
    }
    active = true;
    playing = true;
    ended = false;
    set_base_raw(-lead_ms);              /* il tempo parte quando arriva il primo fotogramma */
    last_key_tick = lv_tick_get();
    lv_label_set_text(name_lbl, title);
    lv_label_set_text(hint_lbl, T(PLAYER_HINT));
    lv_obj_move_foreground(bar_panel);
    redraw();
    return true;
}

static void player_stop(void)
{
    if (!active) return;
    active = false;
    playing = false;
    lv_obj_add_flag(bar_panel, LV_OBJ_FLAG_HIDDEN);
    if (backend) backend->stop();
    if (exit_cb) exit_cb();
}

static void seek_rel(long long d)
{
    long long p = pos_now();
    long long target = p + d;
    if (target < 0) target = 0;
    if (dur_ms > 0 && target > dur_ms - 1000) target = dur_ms - 1000;   /* non oltre la fine */
    if (target < 0) target = 0;
    if (target == p) return;
    if (backend) backend->seek(target - p);
    set_base(target);
    if (ended && target < dur_ms) {            /* indietro dalla fine: riparte */
        ended = false;
        playing = true;
        if (backend) backend->resume();
        set_base(target);
    }
}

void player_handle_key(uint32_t key)
{
    if (!active) return;
    last_key_tick = lv_tick_get();
    /* durante l'attesa iniziale pausa e salti sbaglierebbero i tempi: solo ESC */
    if (in_lead() && key != LV_KEY_ESC) { redraw(); return; }
    switch (key) {
    case LV_KEY_ENTER:
        if (ended) {                           /* ricomincia dall'inizio */
            if (backend) { backend->seek(-(dur_ms + lead_ms + 5000)); backend->resume(); }
            ended = false;
            playing = true;
            set_base_raw(-lead_ms);          /* dall'inizio del file: di nuovo l'attesa */
        } else if (playing) {
            if (backend) backend->pause();
            set_base(pos_now());
            playing = false;
        } else {
            if (backend) backend->resume();
            playing = true;
            set_base(base_ms);
        }
        break;
    case LV_KEY_LEFT:  seek_rel(-SKIP_MS); break;
    case LV_KEY_RIGHT: seek_rel(SKIP_MS); break;
    case LV_KEY_ESC:   player_stop(); return;
    default: break;
    }
    redraw();
}

void player_update(bool armed)
{
    if (active && armed) player_stop();       /* armato: subito la diretta */
}
