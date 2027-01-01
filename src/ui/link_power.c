/* Potenza di uscita e modalità pit: vedi link_power.h */
#include "ui/link_power.h"

static bool last_armed;   /* ultimo stato ARMATO conosciuto dal FC */

int link_power_target_mw(const ichnusa_settings_t *cfg, const ichnusa_data_t *d, bool *pit_active)
{
    if (d->fc_ok) last_armed = d->armed;   /* senza telemetria: resta com'era */

    bool pit = cfg->pit_mode && !last_armed;
    if (pit_active) *pit_active = pit;
    return pit ? 0 : ICHNUSA_TXPOWERS_MW[cfg->txpower_idx];
}

int link_power_auto_mw(const ichnusa_settings_t *cfg, const ichnusa_data_t *d, uint32_t now_ms)
{
    static int idx = -1;            /* gradino attuale in ICHNUSA_TXPOWERS_MW, -1 = appena partito */
    static uint32_t strong_ms;      /* da quando il segnale è sempre forte */
    static uint32_t lost;
    static bool armed;

    int max = cfg->txpower_idx;
    bool pit;
    link_power_target_mw(cfg, d, &pit);   /* aggiorna anche last_armed */

    int best = -100;
    for (int i = 0; i < ICHNUSA_ANTENNAS; i++) if (d->rssi_dbm[i] > best) best = d->rssi_dbm[i];

    if (idx < 0 || !cfg->txpower_auto || pit || !d->link_ok || best < AUTO_UP_DBM ||
        d->pkts_lost != lost || last_armed != armed) {
        idx = max;
        strong_ms = now_ms;
    }
    lost = d->pkts_lost;
    armed = last_armed;
    if (idx > max) idx = max;

    if (best < AUTO_DOWN_DBM) strong_ms = now_ms;
    else if (idx > 0 && now_ms - strong_ms >= AUTO_HOLD_MS) {
        idx--;
        strong_ms = now_ms;         /* si riguarda con la potenza nuova prima di scendere ancora */
    }
    return ICHNUSA_TXPOWERS_MW[idx];
}
