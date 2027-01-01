/*
 * Impostazioni modificabili dal menu.
 * Per ora vivono solo in memoria; in futuro verranno salvate su file sul VRX
 * e (canale, bitrate) inviate all'air unit.
 */
#ifndef ICHNUSA_SETTINGS_H
#define ICHNUSA_SETTINGS_H

#include <stdbool.h>
#include "ui/rec_control.h"

/* Riquadri dell'OSD che si possono spostare */
typedef enum {
    OSD_EL_LINK,     /* segnale: RSSI e LQ               */
    OSD_EL_FLIGHT,   /* tempo di volo, armato            */
    OSD_EL_STATS,    /* bitrate, canale, pacchetti       */
    OSD_EL_BATTERY,  /* batteria                         */
    OSD_EL_NAV,      /* altitudine, velocita', GPS       */
    OSD_EL_HOME,     /* distanza e freccia verso casa    */
    OSD_EL_REC,      /* indicatori REC e microfono       */
    OSD_EL_MODE,     /* modalita' di volo (ACRO, ANGLE...) */
    OSD_EL_COUNT
} osd_element_t;

/* Nome di un modello (drone): fino a 12 caratteri tra quelli di ICHNUSA_NAME_CHARS */
#define ICHNUSA_NAME_LEN 12
#define ICHNUSA_NAME_CHARS " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-"

typedef struct {
    char model_name[ICHNUSA_NAME_LEN + 1]; /* nome del modello a cui appartengono queste impostazioni */
    int  channel_idx;      /* indice in ICHNUSA_CHANNELS          */
    int  bitrate_idx;      /* indice in ICHNUSA_BITRATES          */
    int  resolution_idx;   /* indice in ICHNUSA_RESOLUTIONS       */
    int  fps_idx;          /* indice in ICHNUSA_FPS               */
    bool show_el[OSD_EL_COUNT]; /* quali riquadri mostrare                */
    bool show_horizon;     /* orizzonte artificiale               */
    bool show_crosshair;   /* mirino al centro                    */
    int  osd_transparency; /* sfondo riquadri OSD: 0 = pieno, 100 = invisibile (passi di 25) */
    int  text_color_idx;   /* indice in ICHNUSA_TEXT_COLORS       */
    int  osd_scale;        /* SCALA OSD in %, da ICHNUSA_OSD_SCALE_MIN a _MAX a passi di _STEP */
    int  osd_style;        /* STILE OSD: OSD_STYLE_BOXES (riquadri) o OSD_STYLE_BARS (due barre) */
    int  osd_pos[OSD_EL_COUNT]; /* posizione di ogni riquadro, indice in ICHNUSA_OSD_POS_NAMES */
    int  warn_cell_cv;     /* allarme batteria, centesimi di V per cella (350 = 3.50 V) */
    int  warn_alt_idx;     /* allarme altezza massima, indice in ICHNUSA_ALT_LIMITS */
    int  warn_lq;          /* allarme segnale debole: LQ in %, 0 = spento */
    int  rec_mode;         /* dove registrare, vedi rec_mode_t    */
    int  rec_start;        /* quando registrare, vedi rec_start_t */
    int  rec_res;          /* RISOLUZIONE SD ARIA: 0 = come il video trasmesso, altrimenti indice in ICHNUSA_RESOLUTIONS + 1 */
    int  rec_bitrate_idx;  /* bitrate della registrazione sulla SD aria, indice in ICHNUSA_REC_BITRATES */
    int  rec_split;        /* DIVIDI FILE SD: ogni quanto majestic apre un file nuovo, vedi rec_split_t */
    bool rec_osd_file;     /* FILE OSD: mentre si registra il VRX salva .osd.csv/.osd.conf per il montaggio */
    bool adaptive_link;    /* link adattivo OpenIPC: bitrate/MCS automatici, il bitrate è un massimo */
    int  mcs;              /* MCS fisso, 0 ... ICHNUSA_MCS_MAX: usato solo con il link adattivo spento */
    int  txpower_idx;      /* potenza di uscita dell'air unit, indice in ICHNUSA_TXPOWERS_MW */
    bool txpower_auto;     /* POTENZA AUTO: txpower_idx è il massimo, vedi link_power_auto_mw */
    bool pit_mode;         /* MODALITA PIT: potenza minima finché i motori non sono armati */
    bool mic_enabled;      /* audio del microfono aria nelle registrazioni */
    int  mic_volume;       /* volume microfono, 0 ... 100 %       */
    bool audio_hdmi;       /* audio ricevuto anche sull'uscita HDMI del VRX */
    bool format_4_3;       /* video trasmesso e SD aria in 4:3: la camera taglia i lati (crop di majestic) */
    bool rotate180;        /* camera montata capovolta: immagine ruotata (image.flip + image.mirror di majestic) */
} ichnusa_settings_t;

/* Canali Wi-Fi nella banda SRD 5725-5875 MHz (uso libero in UE, max 25 mW EIRP).
 * 169 e 173 sono nella banda ma la radio del VRX (regione 'BO') li ha disabilitati:
 * restano solo quelli che vanno bene a tutte e due le radio. */
static const int ICHNUSA_CHANNELS[][2] = {
    {149, 5745}, {153, 5765}, {157, 5785}, {161, 5805}, {165, 5825},
};
#define ICHNUSA_CHANNEL_COUNT ((int)(sizeof(ICHNUSA_CHANNELS) / sizeof(ICHNUSA_CHANNELS[0])))

static const int ICHNUSA_BITRATES[] = {4, 8, 12, 16, 20, 25};
/* Registrazione sulla SD dell'unità aria: secondo flusso video (video1 di
 * majestic), separato da quello trasmesso, a bitrate fisso: non scende col
 * link adattivo. Provato pulito fino a 40 Mbps a 1080p60 (con il JPEG spento; 50 regge
 * ma lascia poco processore libero: non in lista). */
static const int ICHNUSA_REC_BITRATES[] = {12, 16, 20, 25, 30, 40};
#define ICHNUSA_REC_BITRATE_COUNT ((int)(sizeof(ICHNUSA_REC_BITRATES) / sizeof(ICHNUSA_REC_BITRATES[0])))
/* DIVIDI FILE SD: majestic divide i file solo a tempo (records.split, minuti
 * interi). Il bitrate della SD è costante, quindi "1 GB" e "2 GB" diventano
 * i minuti che a quel bitrate fanno circa quella dimensione (40 Mbps: 3 e 7 min).
 * File più corti = meno video perso se la batteria si stacca a metà file. */
typedef enum { REC_SPLIT_1MIN, REC_SPLIT_1GB, REC_SPLIT_2GB, REC_SPLIT_COUNT } rec_split_t;
static const char *const ICHNUSA_REC_SPLIT_NAMES[REC_SPLIT_COUNT] = { "1 MINUTO", "1 GB", "2 GB" };
static const char *const ICHNUSA_REC_SPLIT_KEYS[REC_SPLIT_COUNT] = { "1min", "1gb", "2gb" };
static inline int ichnusa_rec_split_min(int split, int mbps)
{
    if (split == REC_SPLIT_1MIN || mbps <= 0) return 1;
    int mb = split == REC_SPLIT_2GB ? 2000 : 1000;
    int m = (mb * 8 + mbps * 30) / (mbps * 60);   /* MB -> minuti, arrotondato */
    return m < 1 ? 1 : m;
}
/* MCS = velocità della radio: più alto = più Mbps ma serve segnale più forte.
 * Una sola antenna in trasmissione sull'air unit: da MCS 0 a MCS 7. */
#define ICHNUSA_MCS_MAX 7
#define ICHNUSA_BITRATE_COUNT ((int)(sizeof(ICHNUSA_BITRATES) / sizeof(ICHNUSA_BITRATES[0])))

/* Potenza di uscita della radio dell'air unit, in milliwatt.
 * Il driver RTL8812EU non usa i mW: la conversione nel valore "txpower" di
 * /etc/wfb.yaml si farà con una tabella misurata per la radio del WiFiLink.
 * È fissa anche con il link adattivo: sull'unità aria alink non la cambia
 * (allow_set_power=0), la decidono il menu e la modalità pit.
 * In UE, nella banda 5725-5875 MHz, il limite è 25 mW EIRP: sopra il menu avvisa. */
static const int ICHNUSA_TXPOWERS_MW[] = {25, 50, 100, 200, 350, 500};   /* massimo 500 mW */
#define ICHNUSA_TXPOWER_COUNT ((int)(sizeof(ICHNUSA_TXPOWERS_MW) / sizeof(ICHNUSA_TXPOWERS_MW[0])))
#define ICHNUSA_TXPOWER_LEGAL_MW 25

/* Modalità video della camera (air unit): risoluzione e fps si scelgono separatamente.
 * Limiti dalle specifiche RunCam WiFiLink 2 (SSC338Q + IMX415):
 *   1080p fino a 90 fps, 720p fino a 120 fps.
 * Da confermare sulla camera vera con il firmware OpenIPC (majestic.yaml). */
typedef struct {
    int width;
    int height;
    int max_fps;        /* fps massimi supportati a questa risoluzione */
    const char *name;   /* nome breve per l'OSD, es. "720p" */
} ichnusa_resolution_t;

static const ichnusa_resolution_t ICHNUSA_RESOLUTIONS[] = {
    {1280,  720, 120, "720p"},
    {1920, 1080,  90, "1080p"},
};
#define ICHNUSA_RESOLUTION_COUNT ((int)(sizeof(ICHNUSA_RESOLUTIONS) / sizeof(ICHNUSA_RESOLUTIONS[0])))

static const int ICHNUSA_FPS[] = {30, 60, 90, 120};
#define ICHNUSA_FPS_COUNT ((int)(sizeof(ICHNUSA_FPS) / sizeof(ICHNUSA_FPS[0])))

/* Risoluzione della registrazione sulla SD aria (indice in ICHNUSA_RESOLUTIONS).
 * Fps e formato sono quelli del video trasmesso: la camera è una sola. Se agli
 * fps scelti la risoluzione della SD non si può avere (1080p a 120 fps) si usa
 * quella del video, senza perdere la scelta. */
static inline int ichnusa_rec_resolution_idx(const ichnusa_settings_t *s)
{
    int r = s->rec_res - 1;
    if (r < 0 || r >= ICHNUSA_RESOLUTION_COUNT || ICHNUSA_FPS[s->fps_idx] > ICHNUSA_RESOLUTIONS[r].max_fps)
        return s->resolution_idx;
    return r;
}

/* Esposizione massima automatica = durata di un fotogramma (1/fps).
 * Così con poca luce la camera usa tutto il tempo disponibile senza perdere
 * fotogrammi. Restituisce microsecondi (120 fps -> 8333 us).
 * Verrà inviata all'air unit insieme agli fps (parametro di majestic.yaml da verificare). */
static inline int ichnusa_max_exposure_us(const ichnusa_settings_t *s)
{
    return 1000000 / ICHNUSA_FPS[s->fps_idx];
}

/* Colori delle scritte OSD. I colori di stato (verde/giallo/rosso per segnale,
 * batteria, avvisi) restano fissi perché hanno un significato. */
typedef struct {
    const char *name;   /* senza accenti: i font hanno solo ASCII */
    unsigned int rgb;   /* 0xRRGGBB */
} ichnusa_text_color_t;

static const ichnusa_text_color_t ICHNUSA_TEXT_COLORS[] = {
    {"BIANCO",  0xFFFFFF},
    {"GIALLO",  0xFFE14D},
    {"CIANO",   0x4DE1FF},
    {"VERDE",   0x8CFF8C},
    {"ARANCIO", 0xFFA040},
    {"ROSA",    0xFF8AD8},
};
#define ICHNUSA_TEXT_COLOR_COUNT ((int)(sizeof(ICHNUSA_TEXT_COLORS) / sizeof(ICHNUSA_TEXT_COLORS[0])))

/* Dimensione dell'OSD: i font e le spaziature corrispondenti sono in osd.c */
/* SCALA OSD: ingrandisce o rimpicciolisce tutto l'OSD (scritte, riquadri, mirino...) */
#define ICHNUSA_OSD_SCALE_MIN  50
#define ICHNUSA_OSD_SCALE_MAX  150
#define ICHNUSA_OSD_SCALE_STEP 10

/* STILE OSD: riquadri spostabili oppure due barre, in alto e in basso.
 * Nelle barre le posizioni in alto (e a metà altezza) vanno nella barra in
 * alto, quelle in basso nella barra in basso: sinistra, centro, destra. */
enum { OSD_STYLE_BOXES, OSD_STYLE_BARS, OSD_STYLE_COUNT };
static const char *const ICHNUSA_OSD_STYLE_NAMES[OSD_STYLE_COUNT] = {"RIQUADRI", "BARRE"};

/* Registrazione video:
 *  - SD ARIA:  la camera salva il video originale sulla microSD dell'unità aria
 *              (qualità piena, senza disturbi radio, ma niente OSD);
 *  - VRX:      il VRX salva il flusso ricevuto (con eventuali disturbi radio);
 *  - ENTRAMBI: tutte e due. */
/* Allarme altezza massima, in metri (0 = spento).
 * 120 m è il limite della categoria "aperta" EASA (UE / Italia). */
static const int ICHNUSA_ALT_LIMITS[] = {0, 50, 80, 100, 120, 150, 200, 300, 500};
#define ICHNUSA_ALT_LIMIT_COUNT ((int)(sizeof(ICHNUSA_ALT_LIMITS) / sizeof(ICHNUSA_ALT_LIMITS[0])))
#define ICHNUSA_ALT_LIMIT_DEFAULT 4 /* 120 m */

typedef enum { REC_OFF, REC_AIR, REC_VRX, REC_BOTH, REC_MODE_COUNT } rec_mode_t;
static const char *const ICHNUSA_REC_MODE_NAMES[REC_MODE_COUNT] = {
    "SPENTA", "SD ARIA", "VRX", "ENTRAMBI",
};
/* valori nel file impostazioni */
static const char *const ICHNUSA_REC_MODE_KEYS[REC_MODE_COUNT] = {
    "off", "air", "vrx", "both",
};
/* Quando registrare:
 *  - ALL'ARMO: dall'armo al disarmo, un file per ogni volo;
 *  - SEMPRE:   per tutto il tempo in cui il sistema è acceso. */
typedef enum { REC_START_ARM, REC_START_ALWAYS, REC_START_COUNT } rec_start_t;
static const char *const ICHNUSA_REC_START_NAMES[REC_START_COUNT] = { "ALL'ARMO", "SEMPRE" };
static const char *const ICHNUSA_REC_START_KEYS[REC_START_COUNT] = { "arm", "always" };

/* true se in questo momento si deve registrare: in automatico (all'armo o
 * sempre) oppure a mano con il tasto REC del VRX (rec_control.c) */
static inline bool ichnusa_rec_active(const ichnusa_settings_t *s, bool armed)
{
    bool automatic = s->rec_mode != REC_OFF && (s->rec_start == REC_START_ALWAYS || armed);
    return rec_control_apply(automatic);
}

/* dove si registra: REGISTRA SU, oppure il VRX se è SPENTA ma si è premuto REC */
static inline int ichnusa_rec_where(const ichnusa_settings_t *s)
{
    if (s->rec_mode == REC_OFF && rec_control_forced_on()) return REC_VRX;
    return s->rec_mode;
}

/* Il microfono registra solo insieme al video: è attivo quando è abilitato
 * nel menu E in questo momento si sta registrando. */
static inline bool ichnusa_mic_active(const ichnusa_settings_t *s, bool armed)
{
    return s->mic_enabled && ichnusa_rec_active(s, armed);
}

static inline bool ichnusa_rec_air(const ichnusa_settings_t *s) { return ichnusa_rec_where(s) == REC_AIR || ichnusa_rec_where(s) == REC_BOTH; }
static inline bool ichnusa_rec_vrx(const ichnusa_settings_t *s) { return ichnusa_rec_where(s) == REC_VRX || ichnusa_rec_where(s) == REC_BOTH; }

/* Risoluzione del video trasmesso (indice in ICHNUSA_RESOLUTIONS). Se si registra
 * anche sulla SD aria la camera comprime due video, e insieme non passa circa
 * 300 milioni di punti al secondo: con due 1080p a 90 fps in 16:9 ne escono
 * solo 70-75 (misurato il 1/1/2027). Allora la SD tiene la sua risoluzione e
 * scende il video trasmesso, senza perdere la scelta. */
#define ICHNUSA_ENC_MAX_MPIX 290
static inline int ichnusa_video_resolution_idx(const ichnusa_settings_t *s)
{
    int r = s->resolution_idx;
    if (!ichnusa_rec_air(s)) return r;
    const ichnusa_resolution_t *sd = &ICHNUSA_RESOLUTIONS[ichnusa_rec_resolution_idx(s)];
    for (; r > 0; r--) {
        long long px = (long long)sd->width * sd->height + (long long)ICHNUSA_RESOLUTIONS[r].width * ICHNUSA_RESOLUTIONS[r].height;
        if (s->format_4_3) px = px * 3 / 4;
        if (px * ICHNUSA_FPS[s->fps_idx] <= ICHNUSA_ENC_MAX_MPIX * 1000000LL) break;
    }
    return r;
}

/* Nomi dei riquadri (menu e file impostazioni), nello stesso ordine di osd_element_t */
static const char *const ICHNUSA_OSD_ELEMENT_NAMES[OSD_EL_COUNT] = {
    "SEGNALE", "TEMPO VOLO", "BITRATE E CANALE", "BATTERIA", "NAVIGAZIONE", "CASA", "REC E MIC", "MODO VOLO",
};
/* Chiavi nel file impostazioni, stesso ordine */
static const char *const ICHNUSA_OSD_ELEMENT_KEYS[OSD_EL_COUNT] = {
    "pos_link", "pos_flight", "pos_stats", "pos_battery", "pos_nav", "pos_home", "pos_rec", "pos_mode",
};
static const char *const ICHNUSA_OSD_ELEMENT_SHOW_KEYS[OSD_EL_COUNT] = {
    "show_link", "show_flight", "show_stats", "show_battery", "show_nav", "show_home", "show_rec", "show_mode",
};

/* Posizioni possibili: gli 8 punti sul bordo dello schermo (il centro è del mirino).
 * Più riquadri nella stessa posizione vengono impilati uno sotto l'altro.
 * L'allineamento LVGL corrispondente è in osd.c (OSD_POS_ALIGN), stesso ordine. */
static const char *const ICHNUSA_OSD_POS_NAMES[] = {
    "ALTO SX", "ALTO CENTRO", "ALTO DX",
    "SINISTRA", "DESTRA",
    "BASSO SX", "BASSO CENTRO", "BASSO DX",
};
#define ICHNUSA_OSD_POS_COUNT ((int)(sizeof(ICHNUSA_OSD_POS_NAMES) / sizeof(ICHNUSA_OSD_POS_NAMES[0])))
enum { POS_TOP_LEFT, POS_TOP_MID, POS_TOP_RIGHT, POS_LEFT, POS_RIGHT,
       POS_BOTTOM_LEFT, POS_BOTTOM_MID, POS_BOTTOM_RIGHT };

#endif /* ICHNUSA_SETTINGS_H */
