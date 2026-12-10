#include "data/fc_modes.h"
#include "ui/lang.h"

#include <stdio.h>
#include <string.h>

#define COUNT_OF(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* ArduCopter: numero del modo (custom_mode) -> nome.
 * Fonte: enum Mode::Number di ArduCopter (mode.h). I numeri mancanti
 * (8, 10, 12) non esistono più. Gli spazi al posto di "_" sono solo per l'OSD. */
static const struct { uint32_t num; const char *name; } ARDUCOPTER_MODES[] = {
    {0, "STABILIZE"},   {1, "ACRO"},        {2, "ALT HOLD"},     {3, "AUTO"},
    {4, "GUIDED"},      {5, "LOITER"},      {6, "RTL"},          {7, "CIRCLE"},
    {9, "LAND"},        {11, "DRIFT"},      {13, "SPORT"},       {14, "FLIP"},
    {15, "AUTOTUNE"},   {16, "POSHOLD"},    {17, "BRAKE"},       {18, "THROW"},
    {19, "AVOID ADSB"}, {20, "GUIDED NOGPS"}, {21, "SMART RTL"}, {22, "FLOWHOLD"},
    {23, "FOLLOW"},     {24, "ZIGZAG"},     {25, "SYSTEMID"},    {26, "AUTOROTATE"},
    {27, "AUTO RTL"},   {28, "TURTLE"},
};

const char *ichnusa_arducopter_mode_name(uint32_t custom_mode, char *buf, int n)
{
    for (int i = 0; i < COUNT_OF(ARDUCOPTER_MODES); i++)
        if (ARDUCOPTER_MODES[i].num == custom_mode) return ARDUCOPTER_MODES[i].name;
    snprintf(buf, (size_t)n, T("MODO %u"), (unsigned)custom_mode);
    return buf;
}

/* rosso: emergenza o drone capovolto */
static const char *const DANGER[] = {
    "FAILSAFE",                     /* tutti */
    "TURTLE",                       /* Betaflight, ArduCopter */
};

/* giallo: il drone vola (in parte) da solo */
static const char *const ASSISTED[] = {
    /* Betaflight */
    "GPS RESCUE", "RESCUE",
    /* INAV */
    "RTH", "POSHOLD", "ALTHOLD", "CRUISE", "LAUNCH", "WP", "COURSE HOLD", "LAND",
    /* ArduCopter (POSHOLD, LAND, RTL... già sopra o qui) */
    "ALT HOLD", "AUTO", "GUIDED", "LOITER", "RTL", "CIRCLE", "BRAKE", "THROW",
    "AVOID ADSB", "GUIDED NOGPS", "SMART RTL", "FLOWHOLD", "FOLLOW", "ZIGZAG",
    "AUTOTUNE", "AUTO RTL", "AUTOROTATE",
};

fc_mode_kind_t ichnusa_mode_kind(const char *name)
{
    for (int i = 0; i < COUNT_OF(DANGER); i++)
        if (strcmp(name, DANGER[i]) == 0) return FC_MODE_DANGER;
    for (int i = 0; i < COUNT_OF(ASSISTED); i++)
        if (strcmp(name, ASSISTED[i]) == 0) return FC_MODE_ASSISTED;
    return FC_MODE_NORMAL;
}
