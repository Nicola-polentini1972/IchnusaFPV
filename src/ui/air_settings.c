/* Riga di stato per l'unità aria: vedi air_settings.h */
#include "ui/air_settings.h"
#include "ui/link_power.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int air_mw_to_mbm(int mw)
{
    if (mw < 1) mw = 1;
    return (int)lroundf(1000.0f * log10f((float)mw));
}

void air_settings_line(char *buf, int n, const ichnusa_settings_t *cfg,
                       const ichnusa_data_t *d, bool menu_open, int channel, uint32_t now_ms)
{
    static ichnusa_settings_t sent;   /* ultime impostazioni confermate (menu chiuso) */
    static bool have_sent;
    if (!menu_open || !have_sent) { sent = *cfg; have_sent = true; }

    bool pit;
    link_power_target_mw(&sent, d, &pit);
    const ichnusa_resolution_t *r = &ICHNUSA_RESOLUTIONS[ichnusa_video_resolution_idx(&sent)];
    const ichnusa_resolution_t *rr = &ICHNUSA_RESOLUTIONS[ichnusa_rec_resolution_idx(&sent)];
    int exp_ms = ichnusa_max_exposure_us(&sent) / 1000;   /* majestic: millisecondi interi */
    bool rec_air = ichnusa_rec_air(&sent);

    /* dis=0: la stabilizzazione digitale non si usa (stringe l'immagine); si manda
     * lo stesso, così si spegne dove era rimasta accesa */
    snprintf(buf, (size_t)n,
             "S size=%dx%d fps=%d exp=%d bitrate=%d txmbm=%d pit=%d mcs=%d alink=%d "
             "recair=%d rec=%d recbr=%d split=%d mic=%d vol=%d ch=%d dis=0 rot=%d fmt=%d recsize=%dx%d",
             r->width, r->height, ICHNUSA_FPS[sent.fps_idx], exp_ms,
             ICHNUSA_BITRATES[sent.bitrate_idx] * 1000,
             air_mw_to_mbm(ICHNUSA_TXPOWERS_MW[sent.txpower_idx]), pit ? 1 : 0,
             sent.mcs, sent.adaptive_link ? 1 : 0,
             rec_air ? 1 : 0, rec_air && ichnusa_rec_active(&sent, d->armed) ? 1 : 0,
             ICHNUSA_REC_BITRATES[sent.rec_bitrate_idx] * 1000,
             ichnusa_rec_split_min(sent.rec_split, ICHNUSA_REC_BITRATES[sent.rec_bitrate_idx]),
             sent.mic_enabled ? 1 : 0, sent.mic_volume, channel,
             sent.rotate180 ? 1 : 0, sent.format_4_3 ? 43 : 169, rr->width, rr->height);

    int now_mw = link_power_auto_mw(&sent, d, now_ms);   /* sempre: tiene il conto del segnale */
    size_t len = strlen(buf);
    if (sent.txpower_auto) snprintf(buf + len, (size_t)n - len, " pwr=%d", air_mw_to_mbm(now_mw));
}
