#include "ui/lang.h"

#include "lvgl.h"   /* LV_SYMBOL_... nei titoli */

#include <string.h>

int ichnusa_lang = LANG_IT;

const char *const ICHNUSA_LANG_NAMES[LANG_COUNT] = {"ITALIANO", "ENGLISH"};
const char *const ICHNUSA_LANG_KEYS[LANG_COUNT] = {"it", "en"};

/* Testo italiano -> inglese. Solo ASCII: i font hanno solo quello.
 * I testi con %d, %s ... devono avere gli stessi segnaposto, nello stesso ordine. */
static const struct { const char *it, *en; } EN[] = {
    /* --- menu: titoli delle pagine --- */
    {LV_SYMBOL_SETTINGS "  IMPOSTAZIONI",          LV_SYMBOL_SETTINGS "  SETTINGS"},
    {LV_SYMBOL_WIFI "  COLLEGAMENTO",              LV_SYMBOL_WIFI "  LINK"},
    {LV_SYMBOL_UPLOAD "  UNITA ARIA",              LV_SYMBOL_UPLOAD "  AIR UNIT"},
    {LV_SYMBOL_SETTINGS "  SISTEMA",               LV_SYMBOL_SETTINGS "  SYSTEM"},
    {LV_SYMBOL_AUDIO "  MICROFONO",                LV_SYMBOL_AUDIO "  MICROPHONE"},
    {LV_SYMBOL_VOLUME_MAX "  AUDIO SU HDMI",       LV_SYMBOL_VOLUME_MAX "  AUDIO ON HDMI"},
    {LV_SYMBOL_WARNING "  ALLARMI",                LV_SYMBOL_WARNING "  ALARMS"},
    {LV_SYMBOL_SD_CARD "  REGISTRAZIONE",          LV_SYMBOL_SD_CARD "  RECORDING"},
    {LV_SYMBOL_EYE_OPEN "  ELEMENTI VISIBILI 1/2", LV_SYMBOL_EYE_OPEN "  VISIBLE ELEMENTS 1/2"},
    {LV_SYMBOL_EYE_OPEN "  ELEMENTI VISIBILI 2/2", LV_SYMBOL_EYE_OPEN "  VISIBLE ELEMENTS 2/2"},
    {LV_SYMBOL_SETTINGS "  POSIZIONE ELEMENTI",    LV_SYMBOL_SETTINGS "  ELEMENT POSITIONS"},
    {LV_SYMBOL_LIST "  MODELLI",                   LV_SYMBOL_LIST "  MODELS"},
    {LV_SYMBOL_EDIT "  RINOMINA MODELLO",          LV_SYMBOL_EDIT "  RENAME MODEL"},
    {LV_SYMBOL_IMAGE "  GESTIONE MULTIMEDIA",      LV_SYMBOL_IMAGE "  MEDIA MANAGER"},
    /* suggerimenti in fondo al menu */
    {LV_SYMBOL_UP LV_SYMBOL_DOWN " scegli    " LV_SYMBOL_LEFT LV_SYMBOL_RIGHT " cambia    REC indietro",
     LV_SYMBOL_UP LV_SYMBOL_DOWN " select    " LV_SYMBOL_LEFT LV_SYMBOL_RIGHT " change    REC back"},
    {LV_SYMBOL_UP LV_SYMBOL_DOWN " scegli    INVIO apri    REC indietro",
     LV_SYMBOL_UP LV_SYMBOL_DOWN " select    ENTER open    REC back"},
    {"INVIO pausa    " LV_SYMBOL_LEFT LV_SYMBOL_RIGHT " 10 s    REC esci",
     "ENTER pause    " LV_SYMBOL_LEFT LV_SYMBOL_RIGHT " 10 s    REC exit"},

    /* --- menu: voci --- */
    {"ESCI", "EXIT"},
    {"INDIETRO", "BACK"},
    {"RISOLUZIONE", "RESOLUTION"},
    {"ESPOSIZIONE MAX", "MAX EXPOSURE"},
    {LV_SYMBOL_IMAGE "  RISOLUZIONE HDMI", LV_SYMBOL_IMAGE "  HDMI RESOLUTION"},
    {"STABILIZZAZIONE", "STABILIZATION"},
    {"RUOTA 180°", "ROTATE 180°"},
    {"CANALE", "CHANNEL"},
    {"POTENZA", "POWER"},
    {"MODALITA PIT", "PIT MODE"},
    {"LINK ADATTIVO", "ADAPTIVE LINK"},
    {"BITRATE VIDEO", "VIDEO BITRATE"},
    {"TRASPARENZA", "TRANSPARENCY"},
    {"COLORE TESTO", "TEXT COLOR"},
    {"SCALA OSD", "OSD SCALE"},
    {"STILE OSD", "OSD STYLE"},
    {LV_SYMBOL_REFRESH "  RIAVVIA VRX", LV_SYMBOL_REFRESH "  RESTART VRX"},
    {"RIQUADRI", "BOXES"},
    {"BARRE", "BARS"},
    {"ELEMENTI VISIBILI", "VISIBLE ELEMENTS"},
    {"POSIZIONE ELEMENTI", "ELEMENT POSITIONS"},
    {"REGISTRA SU", "RECORD TO"},
    {"AVVIO", "START"},
    {"SD UNITA ARIA", "AIR UNIT SD"},
    {"BITRATE SD ARIA", "AIR SD BITRATE"},
    {"DIVIDI FILE SD", "SPLIT SD FILES"},
    {"FILE OSD", "OSD FILES"},
    {"1 MINUTO", "1 MINUTE"},
    {"MICROFONO ARIA", "AIR MICROPHONE"},
    {"AUDIO SU HDMI", "AUDIO ON HDMI"},
    {"BATTERIA BASSA", "LOW BATTERY"},
    {"SEGNALE DEBOLE", "WEAK SIGNAL"},
    {"ALTEZZA MASSIMA", "MAX ALTITUDE"},
    {"SEGNALE", "SIGNAL"},
    {"TEMPO VOLO", "FLIGHT TIME"},
    {"BITRATE E CANALE", "BITRATE & CHANNEL"},
    {"BATTERIA", "BATTERY"},
    {"NAVIGAZIONE", "NAVIGATION"},
    {"PAGINA 2", "PAGE 2"},
    {"CASA", "HOME"},
    {"REC E MIC", "REC & MIC"},
    {"MODO VOLO", "FLIGHT MODE"},
    {"ORIZZONTE", "HORIZON"},
    {"MIRINO", "CROSSHAIR"},
    {"MODELLO ATTIVO", "ACTIVE MODEL"},
    {"RINOMINA", "RENAME"},
    {"NUOVO MODELLO", "NEW MODEL"},
    {"ELIMINA MODELLO", "DELETE MODEL"},
    {"ELIMINO", "DELETE"},
    {"NOME", "NAME"},
    {"POSIZIONE", "POSITION"},
    {"LETTERA", "LETTER"},
    {"MODELLO", "MODEL"},              /* nome predefinito dei modelli nuovi */

    /* --- menu: valori --- */
    {"SI", "YES"},
    {"MICROSD", "MICROSD"},
    {"INTERNA", "INTERNAL"},
    {"LIBERI", "FREE"},
    {"SPENTO", "OFF"},
    {"CON REC", "WITH REC"},
    {"CON REC (REC SPENTA)", "WITH REC (REC OFF)"},
    {"SI (OSD A PARTE)", "YES (OSD SEPARATE)"},
    {"%d.%02d V/cella", "%d.%02d V/cell"},
    {"INVIO", "ENTER"},
    {"MAX 8 MODELLI", "MAX 8 MODELS"},
    {"SICURO? INVIO", "SURE? ENTER"},
    {LV_SYMBOL_SHUFFLE "  ABBINA UNITA ARIA", LV_SYMBOL_SHUFFLE "  PAIR AIR UNIT"},
    {"SOLO SUL VRX", "VRX ONLY"},
    {"IN CORSO...", "IN PROGRESS..."},
    {"ARIA NON COLLEGATA", "AIR NOT CONNECTED"},
    {"FATTO", "DONE"},
    {"ARIA NON RISPONDE", "AIR NOT ANSWERING"},
    {"GIA IN CORSO", "ALREADY RUNNING"},
    /* CERCA CANALE */
    {"CERCA CANALE", "FIND CHANNEL"},
    {LV_SYMBOL_WIFI "  CERCA CANALE", LV_SYMBOL_WIFI "  FIND CHANNEL"},
    {LV_SYMBOL_REFRESH "  CERCA", LV_SYMBOL_REFRESH "  SEARCH"},
    {"ABBINAMENTO IN CORSO", "PAIRING IN PROGRESS"},
    {"CONSIGLIATO", "BEST"},
    {"IN USO", "IN USE"},
    {"SCELTO", "SELECTED"},
    {"MISURA QUANTO SONO OCCUPATI I CANALI", "MEASURES HOW BUSY THE CHANNELS ARE"},
    {"MEGLIO CON IL DRONE SPENTO", "BETTER WITH THE DRONE OFF"},
    {"DRONE ACCESO: NUMERI NON AFFIDABILI", "DRONE ON: NUMBERS NOT RELIABLE"},
    {"INVIO SU UN CANALE PER SCEGLIERLO", "PRESS ENTER ON A CHANNEL TO SELECT IT"},
    {"IL DRONE CAMBIA CANALE QUANDO LO ACCENDI", "THE DRONE SWITCHES WHEN YOU POWER IT ON"},
    {"IL CANALE CAMBIA ALLA CHIUSURA DEL MENU", "THE CHANNEL CHANGES WHEN THE MENU CLOSES"},
    {"NON RIUSCITO", "FAILED"},
    {"SOLO SUL VRX", "ONLY ON THE VRX"},
    /* GESTIONE MULTIMEDIA */
    {"CANCELLA TUTTI", "DELETE ALL"},
    {LV_SYMBOL_PLAY "  RIPRODUCI", LV_SYMBOL_PLAY "  PLAY"},
    {LV_SYMBOL_TRASH "  CANCELLA", LV_SYMBOL_TRASH "  DELETE"},
    {"DIMENSIONE", "SIZE"},
    {"DURATA", "DURATION"},
    {"SOLO SUL PC", "PC ONLY"},
    {"DISARMA PRIMA", "DISARM FIRST"},
    {"FINE  -  INVIO ricomincia", "END  -  ENTER restarts"},
    {LV_SYMBOL_PAUSE "  PAUSA", LV_SYMBOL_PAUSE "  PAUSED"},
    {"IN REGISTRAZIONE", "RECORDING"},
    {"SOLO OSD", "OSD ONLY"},
    {"NESSUN VIDEO", "NO VIDEOS"},
    {"CARICAMENTO...", "LOADING..."},
    {"SD ASSENTE", "NO SD CARD"},
    {"NON COLLEGATA", "NOT CONNECTED"},
    {"UNITA ARIA NON COLLEGATA", "AIR UNIT NOT CONNECTED"},
    {"CARTELLA NON TROVATA", "FOLDER NOT FOUND"},
    {"%d FILE", "%d FILES"},
    {"SPAZIO", "SPACE"},
    /* REGISTRA SU / AVVIO */
    {"SPENTA", "OFF"},
    {"SD ARIA", "AIR SD"},
    {"ENTRAMBI", "BOTH"},
    {"ALL'ARMO", "ON ARM"},
    {"SEMPRE", "ALWAYS"},
    /* colori */
    {"BIANCO", "WHITE"},
    {"GIALLO", "YELLOW"},
    {"CIANO", "CYAN"},
    {"VERDE", "GREEN"},
    {"ARANCIO", "ORANGE"},
    {"ROSA", "PINK"},
    /* posizioni */
    {"ALTO SX", "TOP LEFT"},
    {"ALTO CENTRO", "TOP CENTER"},
    {"ALTO DX", "TOP RIGHT"},
    {"SINISTRA", "LEFT"},
    {"DESTRA", "RIGHT"},
    {"BASSO SX", "BOTTOM LEFT"},
    {"BASSO CENTRO", "BOTTOM CENTER"},
    {"BASSO DX", "BOTTOM RIGHT"},

    /* --- OSD --- */
    {LV_SYMBOL_WIFI "  SEGNALE", LV_SYMBOL_WIFI "  SIGNAL"},
    {LV_SYMBOL_BATTERY_FULL "  BATTERIA", LV_SYMBOL_BATTERY_FULL "  BATTERY"},
    {LV_SYMBOL_HOME "  CASA", LV_SYMBOL_HOME "  HOME"},
    {"SD ARIA ASSENTE", "NO AIR SD"},
    {"SD ARIA SOLA LETTURA", "AIR SD READ-ONLY"},
    {"SD ARIA PIENA", "AIR SD FULL"},
    {"SEGNALE PERSO", "SIGNAL LOST"},
    {"ARIA", "AIR"},
    {"ARIA+VRX", "AIR+VRX"},
    {"NO SD ARIA", "NO AIR SD"},
    {"REC VRX  NO SD ARIA", "REC VRX  NO AIR SD"},
    {"ADATTIVO", "ADAPTIVE"},
    {"FISSO", "FIXED"},
    {"FEC %lu   PERSI %lu", "FEC %lu   LOST %lu"},
    {"PIT  -  POTENZA MINIMA", "PIT  -  MIN POWER"},
    {"POTENZA %d mW", "POWER %d mW"},
    {"ARIA %d°C", "AIR %d°C"},
    {"ARIA --°C", "AIR --°C"},
    {"UNITA ARIA CALDA", "AIR UNIT HOT"},
    {"POTENZA --", "POWER --"},
    {"ARMATO", "ARMED"},
    {"DISARMATO", "DISARMED"},
    {"%uS  -  %.2f V/cella", "%uS  -  %.2f V/cell"},
    {"VEL %.0f km/h", "SPD %.0f km/h"},
    {LV_SYMBOL_GPS " %u satelliti", LV_SYMBOL_GPS " %u sats"},
    {"MODO %u", "MODE %u"},
    {"versione ", "version "},
};

const char *T(const char *it)
{
    if (ichnusa_lang != LANG_EN || it == NULL) return it;
    for (size_t i = 0; i < sizeof(EN) / sizeof(EN[0]); i++)
        if (strcmp(EN[i].it, it) == 0) return EN[i].en;
    return it;   /* non tradotto: resta in italiano */
}

int ichnusa_lang_from_key(const char *key)
{
    for (int i = 0; i < LANG_COUNT; i++)
        if (strcmp(ICHNUSA_LANG_KEYS[i], key) == 0) return i;
    return -1;
}
