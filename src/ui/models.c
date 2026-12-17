#include "ui/models.h"
#include "ui/settings_store.h"
#include "ui/lang.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ichnusa_settings_t *live;              /* impostazioni in uso (modello attivo) */
static ichnusa_settings_t slot[MODELS_MAX];   /* tutti i modelli                      */
static bool used[MODELS_MAX];
static int active;

/* com'è ogni cosa sul file, per riscrivere solo ciò che cambia */
static ichnusa_settings_t saved_slot[MODELS_MAX];
static bool saved_used[MODELS_MAX];
static int saved_active = -1;
static int saved_lang = -1;                  /* lingua scritta nel file principale */

static const char *main_path;                 /* NULL = niente file */
static char base[400];                        /* main_path senza ".conf" */

static void slot_path(int k, char *buf, size_t n)
{
    snprintf(buf, n, "%s.model%d.conf", base, k + 1);
}

static void default_name(int k, char *dst)
{
    snprintf(dst, ICHNUSA_NAME_LEN + 1, "%s %c", T("MODELLO"), (char)('1' + k % 9));   /* k < MODELS_MAX = 8 */
}

/* toglie gli spazi in fondo al nome; nome vuoto = "MODELLO n" */
static void normalize_name(ichnusa_settings_t *s, int k)
{
    int n = (int)strlen(s->model_name);
    while (n > 0 && s->model_name[n - 1] == ' ') s->model_name[--n] = '\0';
    if (n == 0) default_name(k, s->model_name);
}

static int read_active(void)
{
    FILE *f = fopen(main_path, "r");
    if (f == NULL) return -1;
    char line[128];
    int a = -1;
    while (fgets(line, sizeof(line), f))
        if (strncmp(line, "active_model=", 13) == 0) a = atoi(line + 13) - 1;
        else if (strncmp(line, "language=", 9) == 0) {
            line[strcspn(line, " \t\r\n")] = '\0';
            int l = ichnusa_lang_from_key(line + 9);
            if (l >= 0) ichnusa_lang = saved_lang = l;
        }
    fclose(f);
    return a;
}

static bool write_active(void)
{
    FILE *f = fopen(main_path, "w");
    if (f == NULL) return false;
    fprintf(f, "# Ichnusa FPV - modello attivo (le impostazioni sono nei file .modelN.conf)\n");
    fprintf(f, "active_model=%d\n", active + 1);
    fprintf(f, "language=%s\n", ICHNUSA_LANG_KEYS[ichnusa_lang]);
    return fclose(f) == 0;
}

/* primo modello esistente partendo da k nella direzione dir */
static int next_used(int k, int dir)
{
    for (int i = 0; i < MODELS_MAX; i++) {
        k = (k + dir + MODELS_MAX) % MODELS_MAX;
        if (used[k]) return k;
    }
    return active;
}

void models_init(ichnusa_settings_t *s, const char *config_path)
{
    live = s;
    main_path = config_path;
    const ichnusa_settings_t defaults = *s;
    int found = 0;

    if (main_path) {
        snprintf(base, sizeof(base), "%s", main_path);
        size_t n = strlen(base);
        if (n > 5 && strcmp(base + n - 5, ".conf") == 0) base[n - 5] = '\0';

        for (int k = 0; k < MODELS_MAX; k++) {
            char p[512];
            slot_path(k, p, sizeof(p));
            slot[k] = defaults;
            if (settings_load(&slot[k], p)) {
                used[k] = saved_used[k] = true;
                normalize_name(&slot[k], k);
                saved_slot[k] = slot[k];
                found++;
            }
        }
    }

    if (found == 0) {
        /* primo avvio, o file delle versioni precedenti: diventa il modello 1 */
        slot[0] = defaults;
        if (main_path && settings_load(&slot[0], main_path))
            printf("impostazioni di %s trasferite nel modello 1\n", main_path);
        used[0] = true;
        normalize_name(&slot[0], 0);
    }

    active = main_path ? read_active() : 0;
    if (found > 0) saved_active = active;
    if (saved_lang < 0) saved_lang = ichnusa_lang;   /* file senza language=: italiano, non serve riscriverlo */
    if (active < 0 || active >= MODELS_MAX || !used[active]) active = next_used(MODELS_MAX - 1, +1);

    *live = slot[active];
    printf("modello attivo: %s (%d di %d)\n", live->model_name, models_position(), models_count());
    models_save();   /* scrive subito i file solo se mancavano */
}

void models_save(void)
{
    normalize_name(live, active);
    slot[active] = *live;
    if (main_path == NULL) return;

    for (int k = 0; k < MODELS_MAX; k++) {
        char p[512];
        slot_path(k, p, sizeof(p));
        if (used[k] && (!saved_used[k] || memcmp(&slot[k], &saved_slot[k], sizeof(slot[k])) != 0)) {
            if (settings_save(&slot[k], p)) {
                saved_slot[k] = slot[k];
                saved_used[k] = true;
                printf("modello %d (%s) salvato in %s\n", k + 1, slot[k].model_name, p);
            } else {
                fprintf(stderr, "ERRORE: impossibile salvare il modello in %s\n", p);
            }
        } else if (!used[k] && saved_used[k]) {
            if (remove(p) == 0) printf("modello %d eliminato (%s)\n", k + 1, p);
            saved_used[k] = false;
        }
    }
    if (active != saved_active || ichnusa_lang != saved_lang) {
        if (write_active()) { saved_active = active; saved_lang = ichnusa_lang; }
        else fprintf(stderr, "ERRORE: impossibile scrivere %s\n", main_path);
    }
}

int models_count(void)
{
    int n = 0;
    for (int k = 0; k < MODELS_MAX; k++) n += used[k];
    return n;
}

int models_position(void)
{
    int n = 0;
    for (int k = 0; k <= active; k++) n += used[k];
    return n;
}

static void activate(int k)
{
    normalize_name(live, active);
    slot[active] = *live;
    active = k;
    *live = slot[active];
}

void models_switch(int dir)
{
    activate(next_used(active, dir < 0 ? -1 : +1));
}

bool models_add(void)
{
    for (int k = 0; k < MODELS_MAX; k++) {
        if (used[k]) continue;
        normalize_name(live, active);
        slot[active] = *live;
        slot[k] = *live;               /* parte dalle impostazioni del modello attivo */
        default_name(k, slot[k].model_name);
        used[k] = true;
        active = k;
        *live = slot[k];
        return true;
    }
    return false;
}

int models_active_slot(void) { return active; }

int models_next_slot(int k, int dir)
{
    if (k < 0 || k >= MODELS_MAX || !used[k]) k = active;
    return next_used(k, dir < 0 ? -1 : +1);
}

const char *models_name(int k)
{
    if (k < 0 || k >= MODELS_MAX || !used[k]) return "";
    return k == active ? live->model_name : slot[k].model_name;   /* l'attivo può avere modifiche */
}

bool models_delete(int k)
{
    if (k == active) return models_delete_active();
    if (k < 0 || k >= MODELS_MAX || !used[k] || models_count() <= 1) return false;
    used[k] = false;              /* il file si cancella con models_save, alla chiusura del menu */
    return true;
}

bool models_delete_active(void)
{
    if (models_count() <= 1) return false;
    used[active] = false;
    active = next_used(active, +1);
    *live = slot[active];
    return true;
}
