/* Interfaccia Ichnusa dentro PixelPilot: vedi ichnusa_pp.c */
#ifndef ICHNUSA_PP_H
#define ICHNUSA_PP_H

#ifdef __cplusplus
extern "C" {
#endif

/* Da chiamare nel thread OSD di PixelPilot, dopo lv_init e la creazione del
 * display: crea OSD e menu Ichnusa, la lettura dei tasti e dei dati wfb-ng. */
void ichnusa_pp_start(const char *config_path);

#ifdef __cplusplus
}
#endif

#endif /* ICHNUSA_PP_H */
