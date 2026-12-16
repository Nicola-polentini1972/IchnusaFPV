/* GESTIONE MULTIMEDIA: vedi media.h */
#include "ui/media.h"

#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

#define BUSY_S 10                     /* modificato da meno: in registrazione */
#define REPLY_MAX (MEDIA_MAX_FILES * 64 + 256)

typedef struct {
    media_state_t state;
    unsigned version;
    int count;
    media_file_t files[MEDIA_MAX_FILES];
    long long free_mb;
} media_list_t;

static media_list_t lists[MEDIA_SRC_COUNT];
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;

/* --- utilità --------------------------------------------------------------- */

static bool ends_with(const char *s, const char *suf)
{
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && strcmp(s + a - b, suf) == 0;
}

/* video di majestic: solo cifre + ".mp4" */
static bool is_air_video(const char *n)
{
    if (!ends_with(n, ".mp4") || strlen(n) <= 4) return false;
    for (const char *p = n; *p != '.'; p++)
        if (*p < '0' || *p > '9') return false;
    return true;
}

static long long dir_free_mb(const char *dir)
{
#ifdef _WIN32
    ULARGE_INTEGER avail;
    if (!GetDiskFreeSpaceExA(dir, &avail, NULL, NULL)) return -1;
    return (long long)(avail.QuadPart / (1024 * 1024));
#else
    struct statvfs v;
    if (statvfs(dir, &v) != 0) return -1;
    return (long long)v.f_bavail * (long long)v.f_frsize / (1024 * 1024);
#endif
}

/* dalla più recente */
static int cmp_files(const void *a, const void *b)
{
    const media_file_t *x = a, *y = b;
    if (x->mtime != y->mtime) return x->mtime < y->mtime ? 1 : -1;
    return -strcmp(x->name, y->name);
}

/* nome della cartella locale: VRX = ICHNUSA_DVR_DIR, unità aria nel simulatore = ICHNUSA_AIR_DIR */
static const char *local_dir(media_src_t s)
{
    const char *d = getenv(s == MEDIA_VRX ? "ICHNUSA_DVR_DIR" : "ICHNUSA_AIR_DIR");
    return d && *d ? d : NULL;
}

/* --- cartella locale --------------------------------------------------------- */

/* VRX: nome base di un file della registrazione, oppure false */
static bool vrx_base(const char *n, char *base, int len, bool *video)
{
    static const char *const suf[] = {".mp4", ".osd.csv", ".osd.conf"};
    if (strncmp(n, "ichnusa_", 8) != 0) return false;
    for (int i = 0; i < 3; i++) {
        if (ends_with(n, suf[i])) {
            int bl = (int)(strlen(n) - strlen(suf[i]));
            if (bl >= len) return false;
            memcpy(base, n, (size_t)bl);
            base[bl] = 0;
            *video = (i == 0);
            return true;
        }
    }
    return false;
}

static void scan_local(media_src_t s, media_list_t *out)
{
    memset(out, 0, sizeof(*out));
    out->free_mb = -1;
    const char *dir = local_dir(s);
    DIR *d = dir ? opendir(dir) : NULL;
    if (!d) { out->state = MEDIA_OFFLINE; return; }
    long long now = (long long)time(NULL);
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        char base[48];
        bool video = true;
        if (s == MEDIA_VRX) {
            if (!vrx_base(e->d_name, base, sizeof(base), &video)) continue;
        } else {
            if (!is_air_video(e->d_name) || strlen(e->d_name) >= sizeof(base)) continue;
            strcpy(base, e->d_name);
        }
        char path[512];
        struct stat st;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        /* stessa registrazione: si sommano i file */
        media_file_t *f = NULL;
        for (int i = 0; i < out->count; i++)
            if (strcmp(out->files[i].name, base) == 0) { f = &out->files[i]; break; }
        if (!f) {
            if (out->count >= MEDIA_MAX_FILES) continue;
            f = &out->files[out->count++];
            memset(f, 0, sizeof(*f));
            strcpy(f->name, base);
        }
        f->bytes += (long long)st.st_size;
        if ((long long)st.st_mtime > f->mtime) f->mtime = (long long)st.st_mtime;
        if (video) f->video = true;
        if (now - (long long)st.st_mtime < BUSY_S) f->busy = true;
    }
    closedir(d);
    qsort(out->files, (size_t)out->count, sizeof(media_file_t), cmp_files);
    out->free_mb = dir_free_mb(dir);
    out->state = MEDIA_READY;
}

/* cancella un file, ma non se è stato modificato adesso (in registrazione) */
static void unlink_idle(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0) return;
    if ((long long)time(NULL) - (long long)st.st_mtime < BUSY_S) return;
    unlink(path);
}

static void delete_local(media_src_t s, const char *name)
{
    const char *dir = local_dir(s);
    if (!dir || strchr(name, '/') || strchr(name, '\\') || strstr(name, "..")) return;
    char path[512];
    if (s == MEDIA_VRX) {
        static const char *const suf[] = {".mp4", ".osd.csv", ".osd.conf"};
        for (int i = 0; i < 3; i++) {
            snprintf(path, sizeof(path), "%s/%s%s", dir, name, suf[i]);
            unlink_idle(path);
        }
    } else if (is_air_video(name)) {
        snprintf(path, sizeof(path), "%s/%s", dir, name);
        unlink_idle(path);
    }
}

/* --- unità aria: risposta di air/ichnusa-files ------------------------------- */

static void parse_air_list(const char *reply, media_list_t *out)
{
    memset(out, 0, sizeof(*out));
    out->free_mb = -1;
    bool end = false, nosd = false;
    const char *p = reply;
    while (*p) {
        const char *nl = strchr(p, '\n');
        int len = nl ? (int)(nl - p) : (int)strlen(p);
        char line[160];
        if (len >= (int)sizeof(line)) len = (int)sizeof(line) - 1;
        memcpy(line, p, (size_t)len);
        line[len] = 0;
        char name[64];
        long long bytes, mtime, age, mb;
        if (sscanf(line, "F %63s %lld %lld %lld", name, &bytes, &mtime, &age) == 4) {
            if (out->count < MEDIA_MAX_FILES && is_air_video(name) && strlen(name) < sizeof(out->files[0].name)) {
                media_file_t *f = &out->files[out->count++];
                memset(f, 0, sizeof(*f));
                strcpy(f->name, name);
                f->bytes = bytes;
                f->mtime = mtime;
                f->video = true;
                f->busy = age < BUSY_S;
            }
        } else if (sscanf(line, "FREE %lld", &mb) == 1) {
            out->free_mb = mb;
        } else if (strcmp(line, "NOSD") == 0) {
            nosd = true;
        } else if (strcmp(line, "END") == 0) {
            end = true;
        }
        if (!nl) break;
        p = nl + 1;
    }
    qsort(out->files, (size_t)out->count, sizeof(media_file_t), cmp_files);
    out->state = !end ? MEDIA_OFFLINE : nosd ? MEDIA_NOSD : MEDIA_READY;
}

/* --- thread delle richieste all'unità aria ---------------------------------- */

typedef enum { OP_NONE, OP_LIST, OP_DEL, OP_DELALL } op_t;

static media_air_request_fn air_request;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static op_t pending_op;
static char pending_name[48];
static bool worker_started;
static media_list_t worker_list;          /* elenco in costruzione (solo il thread) */

static void publish(media_src_t s, const media_list_t *l)
{
    pthread_mutex_lock(&mx);
    unsigned v = lists[s].version;
    /* unità aria non raggiungibile: si tiene l'elenco di prima, ma si dice */
    if (l->state == MEDIA_OFFLINE && s == MEDIA_AIR && lists[s].count > 0) {
        lists[s].state = MEDIA_OFFLINE;
    } else {
        lists[s] = *l;
    }
    lists[s].version = v + 1;
    pthread_mutex_unlock(&mx);
}

static void *air_worker(void *arg)
{
    (void)arg;
    static char reply[REPLY_MAX];
    for (;;) {
        pthread_mutex_lock(&mx);
        while (pending_op == OP_NONE) pthread_cond_wait(&cv, &mx);
        op_t op = pending_op;
        char name[48];
        strcpy(name, pending_name);
        pending_op = OP_NONE;
        pthread_mutex_unlock(&mx);

        if (op == OP_DEL || op == OP_DELALL) {
            char cmd[80];
            if (op == OP_DEL) snprintf(cmd, sizeof(cmd), "DEL %s", name);
            else snprintf(cmd, sizeof(cmd), "DELALL");
            air_request(cmd, reply, sizeof(reply));
        }
        if (air_request("LIST", reply, sizeof(reply)) < 0) {
            memset(&worker_list, 0, sizeof(worker_list));
            worker_list.state = MEDIA_OFFLINE;
            worker_list.free_mb = -1;
        } else {
            parse_air_list(reply, &worker_list);
        }
        publish(MEDIA_AIR, &worker_list);
    }
    return NULL;
}

/* accoda una richiesta all'unità aria: conta solo l'ultima (LIST dopo DEL non
 * cancella la DEL: la cancellazione rilegge comunque l'elenco) */
static void air_op(op_t op, const char *name)
{
    pthread_mutex_lock(&mx);
    if (!worker_started) {
        pthread_t t;
        if (pthread_create(&t, NULL, air_worker, NULL) == 0) {
            pthread_detach(t);
            worker_started = true;
        }
    }
    if (!(op == OP_LIST && pending_op != OP_NONE)) {
        pending_op = op;
        snprintf(pending_name, sizeof(pending_name), "%s", name ? name : "");
    }
    if (lists[MEDIA_AIR].state != MEDIA_LOADING) {
        lists[MEDIA_AIR].state = MEDIA_LOADING;
        lists[MEDIA_AIR].version++;
    }
    pthread_cond_signal(&cv);
    pthread_mutex_unlock(&mx);
}

/* --- interfaccia --------------------------------------------------------------- */

void media_set_air_request(media_air_request_fn fn) { air_request = fn; }

static media_list_t scan_tmp;   /* solo dal thread dell'interfaccia */

static void reload_local(media_src_t s)
{
    scan_local(s, &scan_tmp);
    publish(s, &scan_tmp);
}

void media_reload(media_src_t s)
{
    if (s == MEDIA_AIR && air_request) air_op(OP_LIST, NULL);
    else reload_local(s);
}

void media_delete(media_src_t s, const char *name)
{
    media_file_t f;
    bool found = false;
    pthread_mutex_lock(&mx);
    for (int i = 0; i < lists[s].count; i++)
        if (strcmp(lists[s].files[i].name, name) == 0) { f = lists[s].files[i]; found = true; break; }
    pthread_mutex_unlock(&mx);
    if (!found || f.busy) return;
    if (s == MEDIA_AIR && air_request) { air_op(OP_DEL, f.name); return; }
    delete_local(s, f.name);
    reload_local(s);
}

void media_delete_all(media_src_t s)
{
    if (s == MEDIA_AIR && air_request) { air_op(OP_DELALL, NULL); return; }
    pthread_mutex_lock(&mx);
    int n = lists[s].count;
    static media_file_t copy[MEDIA_MAX_FILES];
    memcpy(copy, lists[s].files, sizeof(media_file_t) * (size_t)n);
    pthread_mutex_unlock(&mx);
    for (int i = 0; i < n; i++)
        if (!copy[i].busy) delete_local(s, copy[i].name);
    reload_local(s);
}

media_state_t media_state(media_src_t s)
{
    pthread_mutex_lock(&mx);
    media_state_t v = lists[s].state;
    pthread_mutex_unlock(&mx);
    return v;
}

unsigned media_version(media_src_t s)
{
    pthread_mutex_lock(&mx);
    unsigned v = lists[s].version;
    pthread_mutex_unlock(&mx);
    return v;
}

int media_count(media_src_t s)
{
    pthread_mutex_lock(&mx);
    int v = lists[s].count;
    pthread_mutex_unlock(&mx);
    return v;
}

bool media_get(media_src_t s, int i, media_file_t *f)
{
    pthread_mutex_lock(&mx);
    bool ok = i >= 0 && i < lists[s].count;
    if (ok) *f = lists[s].files[i];
    pthread_mutex_unlock(&mx);
    return ok;
}

long long media_total_bytes(media_src_t s)
{
    long long t = 0;
    pthread_mutex_lock(&mx);
    for (int i = 0; i < lists[s].count; i++) t += lists[s].files[i].bytes;
    pthread_mutex_unlock(&mx);
    return t;
}

long long media_free_mb(media_src_t s)
{
    pthread_mutex_lock(&mx);
    long long v = lists[s].free_mb;
    pthread_mutex_unlock(&mx);
    return v;
}
