/*
 * Dati mostrati dall'interfaccia.
 *
 * Questa struttura è il "contratto" tra chi produce i dati e chi li disegna:
 * - sul PC la riempie fake_source.c con valori inventati;
 * - sul VRX la riempiranno wfb_source.c (link radio) e msp_source.c (flight controller).
 * L'interfaccia (src/ui) legge solo questa struttura e non sa da dove arrivano i dati.
 */
#ifndef ICHNUSA_DATA_H
#define ICHNUSA_DATA_H

#include <stdbool.h>
#include <stdint.h>

#define ICHNUSA_ANTENNAS 2

/* SD dell'unità aria (riga "SD ..." di air/ichnusa-txpower) */
typedef enum {
    AIR_SD_UNKNOWN,   /* l'unità aria non lo dice (non collegata, script vecchio) */
    AIR_SD_OK,        /* inserita e scrivibile: vedi air_sd_free_mb */
    AIR_SD_MISSING,   /* non c'è */
    AIR_SD_READONLY,  /* in sola lettura: non si registra */
} air_sd_t;
#define AIR_TEMP_WARM_C 75   /* temperatura unità aria: da qui gialla        */
#define AIR_TEMP_HOT_C  85   /* da qui rossa e avviso: la radio può bloccarsi */
#define AIR_SD_FULL_MB 500   /* sotto questo spazio libero: "SD ARIA PIENA" (~1,5 min a 40 Mbps) */

typedef struct {
    /* --- link radio (da wfb-ng) --- */
    bool     link_ok;                      /* sto ricevendo pacchetti?          */
    int8_t   rssi_dbm[ICHNUSA_ANTENNAS];   /* segnale per antenna, es. -45 dBm  */
    bool     radio_silent[ICHNUSA_ANTENNAS]; /* scheda del VRX che non riceve più niente
                                              mentre l'altra riceve (solo con due) */
    uint8_t  link_quality;                 /* 0..100 %                          */
    float    bitrate_mbps;                 /* bitrate video ricevuto            */
    uint8_t  mcs;                          /* modulazione radio in uso (MCS 0..7):
                                              col link adattivo cambia da sola  */
    uint32_t pkts_fec_recovered;           /* pacchetti riparati dal FEC        */
    uint32_t pkts_lost;                    /* pacchetti persi definitivamente   */
    bool     txpower_ok;                   /* arriva la potenza dall'air unit?  */
    float    txpower_dbm;                  /* potenza di uscita reale, dBm      */
    uint8_t  air_sd;                       /* SD dell'unità aria, vedi air_sd_t */
    uint32_t air_sd_free_mb;               /* spazio libero sulla SD aria, MB   */
    bool     air_temp_ok;                  /* arriva la temperatura dell'air?   */
    float    air_temp_c;                   /* temperatura del processore, °C    */

    /* --- flight controller (MSP / MAVLink) --- */
    bool     fc_ok;                        /* arriva telemetria dal FC?          */
    char     fc_variant[8];                /* "INAV", "BTFL", "ARDU"...          */
    char     craft_name[17];               /* nome del drone impostato nel FC    */
    bool     armed;
    float    bat_voltage;                  /* tensione totale, V                */
    uint8_t  bat_cells;                    /* numero celle (es. 4 = 4S)         */
    float    current_a;                    /* corrente, A                       */
    uint32_t mah_used;                     /* consumo, mAh                      */
    float    roll_deg;                     /* inclinazione laterale             */
    float    pitch_deg;                    /* inclinazione avanti/indietro      */
    float    altitude_m;
    float    speed_kmh;
    uint8_t  gps_sats;
    float    home_dist_m;                  /* distanza dal punto di decollo, m  */
    float    home_dir_deg;                 /* dove si trova casa rispetto al muso:
                                              0 = davanti, 90 = a destra,
                                              -90 = a sinistra, 180 = dietro    */
    /* posizione, per ULTIMA POSIZIONE (ui/lastpos.c) */
    bool     gps_ok;                       /* posizione valida e fresca          */
    int32_t  lat_e7, lon_e7;               /* gradi * 10^7                       */
    float    course_deg;                   /* rotta: verso dove si muove         */
    bool     home_ok;                      /* il punto di decollo è noto         */
    float    home_bearing_deg;             /* dal drone verso casa, 0 = nord     */
    uint32_t flight_time_s;
    char     flight_mode[16];              /* modalità di volo come la manda il FC:
                                              "ACRO", "ANGLE", "HORIZON", "AIR",
                                              "RTH", "FAILSAFE", "TURTLE"...     */
} ichnusa_data_t;

/* Interfaccia comune a tutte le sorgenti dati */
void data_source_init(void);
void data_source_update(ichnusa_data_t *d, uint32_t now_ms);

#endif /* ICHNUSA_DATA_H */
