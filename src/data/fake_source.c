/*
 * Sorgente di dati FINTI per il simulatore.
 * Genera valori che si muovono in modo realistico (onde lente + rumore)
 * e ogni tanto simula un calo di segnale, per vedere come reagisce l'OSD.
 */
#include "ichnusa_data.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint32_t start_ms;
static bool started;

/* rumore casuale tra -1 e +1 */
static float noise(void)
{
    return ((float)rand() / (float)RAND_MAX) * 2.0f - 1.0f;
}

void data_source_init(void)
{
    started = false;
    srand(1234);
}

void data_source_update(ichnusa_data_t *d, uint32_t now_ms)
{
    if (!started) {
        started = true;
        start_ms = now_ms;
        memset(d, 0, sizeof(*d));
        d->bat_cells = 4;
    }
    float t = (float)(now_ms - start_ms) / 1000.0f; /* secondi dall'avvio */

    /* --- Link: ogni 20 s c'è un calo di segnale di circa 3 s --- */
    float cycle = fmodf(t, 20.0f);
    float fade = (cycle > 14.0f && cycle < 17.0f) ? sinf((cycle - 14.0f) / 3.0f * 3.14159f) : 0.0f;

    for (int i = 0; i < ICHNUSA_ANTENNAS; i++) {
        float base = -42.0f - 6.0f * sinf(t * 0.3f + (float)i * 1.7f);
        d->rssi_dbm[i] = (int8_t)(base - fade * 45.0f + noise() * 2.0f);
    }
    int8_t best = d->rssi_dbm[0] > d->rssi_dbm[1] ? d->rssi_dbm[0] : d->rssi_dbm[1];
    d->link_ok = best > -88;

    /* qualità: 100% sopra -50 dBm, 0% sotto -90 dBm */
    float q = ((float)best + 90.0f) / 40.0f * 100.0f;
    if (q > 100.0f) q = 100.0f;
    if (q < 0.0f) q = 0.0f;
    d->link_quality = (uint8_t)q;

    /* come il link adattivo: col segnale che cala scendono MCS e bitrate */
    d->mcs = q > 90.0f ? 5 : q > 70.0f ? 4 : q > 50.0f ? 3 : q > 30.0f ? 2 : q > 10.0f ? 1 : 0;
    d->bitrate_mbps = d->link_ok ? (12.0f + 3.0f * sinf(t * 0.5f)) * (1.0f - 0.6f * fade) + noise() * 0.5f : 0.0f;
    if (fade > 0.2f) d->pkts_fec_recovered += (uint32_t)(fade * 20.0f);
    if (fade > 0.7f) d->pkts_lost += (uint32_t)(fade * 5.0f);

    /* --- Volo: armato dopo 3 s --- */
    d->fc_ok = true;
    d->armed = t > 3.0f;
    d->txpower_ok = true;
    d->txpower_dbm = d->armed ? 20.0f : 0.5f;   /* 100 mW in volo, pit ai box */
    /* SD dell'unità aria: inserita con 28 GB liberi; per provare gli avvisi
     * ICHNUSA_SIM_SD=NO (manca), RO (sola lettura) o FULL (quasi piena) */
    const char *sd = getenv("ICHNUSA_SIM_SD");
    d->air_sd = AIR_SD_OK;
    d->air_sd_free_mb = 28000;
    if (sd && strcmp(sd, "NO") == 0) d->air_sd = AIR_SD_MISSING;
    else if (sd && strcmp(sd, "RO") == 0) d->air_sd = AIR_SD_READONLY;
    else if (sd && strcmp(sd, "FULL") == 0) d->air_sd_free_mb = 120;
    d->flight_time_s = d->armed ? (uint32_t)(t - 3.0f) : 0;
    /* temperatura dell'unità aria: 62 °C, ICHNUSA_SIM_TEMP=<°C> per provare i colori */
    const char *tc = getenv("ICHNUSA_SIM_TEMP");
    d->air_temp_ok = true;
    d->air_temp_c = tc ? (float)atof(tc) : 62.0f;

    /* modalità di volo: il pilota cambia modo durante il ciclo di 20 s;
     * quando il segnale cade il FC va in FAILSAFE */
    const char *mode = "ACRO";
    if (!d->link_ok || fade > 0.85f) mode = "FAILSAFE";
    else if (cycle >= 6.0f && cycle < 10.0f) mode = "ANGLE";
    else if (cycle >= 10.0f && cycle < 13.0f) mode = "HORIZON";
    else if (cycle >= 17.0f && cycle < 19.0f) mode = "RTH";
    strncpy(d->flight_mode, mode, sizeof(d->flight_mode) - 1);

    /* batteria 4S: da 16.8 V scende lentamente, con calo sotto carico */
    float load = d->armed ? 15.0f + 10.0f * sinf(t * 0.7f) + noise() * 2.0f : 0.5f;
    d->current_a = load;
    d->bat_voltage = 16.8f - t * 0.006f - load * 0.02f;
    if (d->bat_voltage < 13.2f) d->bat_voltage = 13.2f;
    d->mah_used = (uint32_t)(t * 4.5f);

    d->roll_deg = 25.0f * sinf(t * 0.6f) + noise() * 1.0f;
    d->pitch_deg = 10.0f * sinf(t * 0.4f + 1.0f) + noise() * 0.5f;
    d->altitude_m = d->armed ? 40.0f + 15.0f * sinf(t * 0.2f) : 0.0f;
    d->speed_kmh = d->armed ? 55.0f + 25.0f * sinf(t * 0.25f) : 0.0f;
    d->gps_sats = (uint8_t)(12 + (int)(2.0f * sinf(t * 0.1f)));
    d->home_dist_m = d->armed ? 300.0f + 950.0f * (0.5f + 0.5f * sinf(t * 0.05f)) : 0.0f;
    d->home_dir_deg = 170.0f * sinf(t * 0.15f);   /* casa che gira attorno al drone */

    /* posizione: a nord-est del decollo (Cagliari, Poetto), sempre più a est */
    float brg = 48.0f + 10.0f * sinf(t * 0.1f);
    float rad = brg * 3.14159265f / 180.0f;
    d->gps_ok = true;
    d->home_ok = d->armed;
    d->home_bearing_deg = brg - 180.0f;
    d->lat_e7 = 392000000 + (int32_t)(d->home_dist_m * cosf(rad) / 111195.0f * 1e7f);
    d->lon_e7 = 91600000 + (int32_t)(d->home_dist_m * sinf(rad) / 111195.0f / 0.775f * 1e7f);
    d->course_deg = brg + 40.0f;
}
