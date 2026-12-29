/* Registrazione a mano con il tasto REC: vedi rec_control.h */
#include "ui/rec_control.h"

#include <stdio.h>

typedef enum { MAN_NONE, MAN_ON, MAN_OFF } manual_t;

static manual_t manual = MAN_NONE;
static bool last_auto;

bool rec_control_apply(bool auto_active)
{
    /* fermata a mano: vale finché l'automatico non cambia (prossimo armo) */
    if (auto_active != last_auto) {
        last_auto = auto_active;
        if (manual == MAN_OFF) manual = MAN_NONE;
    }
    if (manual == MAN_ON) return true;
    if (manual == MAN_OFF) return false;
    return auto_active;
}

void rec_control_toggle(bool active_now)
{
    manual = active_now ? MAN_OFF : MAN_ON;
    printf("ichnusa: tasto REC: registrazione %s\n", active_now ? "ferma" : "avviata");
}

bool rec_control_forced_on(void)
{
    return manual == MAN_ON;
}

static rec_writing_t writing = REC_WRITING_UNKNOWN;

void rec_control_set_writing(rec_writing_t w) { writing = w; }
rec_writing_t rec_control_writing(void) { return writing; }

uint32_t rec_control_seconds(bool recording, uint32_t now_ms)
{
    static bool was;
    static uint32_t last_ms, total_ms;
    if (!recording) { was = false; return 0; }
    if (!was) { was = true; total_ms = 0; last_ms = now_ms; }
    if (writing != REC_WRITING_NO) total_ms += now_ms - last_ms;
    last_ms = now_ms;
    return total_ms / 1000;
}
