/*
 * Lingua dell'interfaccia: italiano (come è scritto il codice) o inglese.
 *
 * I testi nel codice restano in italiano; dove vengono mostrati si passa da
 * T("TESTO"), che in inglese restituisce la traduzione presa dalla tabella
 * di lang.c (se manca, il testo italiano). Così si aggiunge una scritta
 * nuova senza toccare altro: basta una riga nella tabella.
 *
 * La lingua vale per tutti i modelli: è salvata nel file principale
 * (ichnusa.conf, riga language=it / language=en), vedi models.c.
 *
 * Le scritte usate anche come valori nei file impostazioni (colori,
 * posizioni) si traducono solo quando si mostrano: i file restano uguali.
 */
#ifndef ICHNUSA_LANG_H
#define ICHNUSA_LANG_H

typedef enum { LANG_IT, LANG_EN, LANG_COUNT } ichnusa_lang_t;

extern int ichnusa_lang;                                /* LANG_IT o LANG_EN   */
extern const char *const ICHNUSA_LANG_NAMES[LANG_COUNT]; /* "ITALIANO", "ENGLISH" */
extern const char *const ICHNUSA_LANG_KEYS[LANG_COUNT];  /* "it", "en" (file)    */

/* testo nella lingua scelta; 'it' è il testo italiano scritto nel codice */
const char *T(const char *it);

/* "it" / "en" -> indice; -1 se sconosciuta */
int ichnusa_lang_from_key(const char *key);

#endif /* ICHNUSA_LANG_H */
