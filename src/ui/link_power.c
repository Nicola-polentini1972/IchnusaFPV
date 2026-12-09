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
