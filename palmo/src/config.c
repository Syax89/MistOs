/* Palmo — impostazioni persistenti. */
#include "config.h"
#include "json.h"
#include "util.h"

#include <pthread.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static json_t *cfg;
static bool loaded;
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;

static void load(void)
{
    if (loaded) return;
    loaded = true;
    cfg = json_parse_file(PALMO_CONFIG);
    if (!cfg || cfg->type != J_OBJ) { json_free(cfg); cfg = json_parse("{}"); }
}

const char *config_get(const char *key, const char *def)
{
    pthread_mutex_lock(&mtx);
    load();
    const char *v = json_str(cfg, key, def);
    pthread_mutex_unlock(&mtx);
    return (v && *v) ? v : def;
}

bool config_bool(const char *key, bool def)
{
    /* accetta sia "1"/"true" (scritti da Palmo) sia true/false JSON (config.json scritto a mano) */
    pthread_mutex_lock(&mtx);
    load();
    json_t *v = json_get(cfg, key);
    bool r = def;
    if (v && v->type == J_BOOL) r = v->num != 0;
    else if (v && v->type == J_STR && v->str && *v->str) r = !strcmp(v->str, "1") || !strcmp(v->str, "true");
    pthread_mutex_unlock(&mtx);
    return r;
}

/* imposta key in obj come stringa; free_old = false lascia vivo il vecchio valore (in memoria
 * config_get può averlo restituito ad altri thread). Un valore non stringa viene sostituito. */
static void set_in(json_t *obj, const char *key, const char *value, bool free_old)
{
    if (!obj) return;
    json_t *v = json_get(obj, key);
    if (!v) {
        v = calloc(1, sizeof *v);
        if (!v) return;
        v->key = xstrdup(key);
        v->next = obj->child;
        obj->child = v;
    }
    if (free_old) { free(v->str); json_free(v->child); }
    v->child = NULL;
    v->type = J_STR;
    v->str = xstrdup(value ? value : "");
}

/* scrive qualunque valore JSON (non solo stringhe: un config.json modificato a mano non perde nulla) */
static void write_value(jbuf_t *b, const json_t *v, int depth)
{
    char num[48];
    switch (v->type) {
    case J_NULL: jb_raw(b, "null"); break;
    case J_BOOL: jb_raw(b, v->num ? "true" : "false"); break;
    case J_NUM:  /* inf/nan non sono JSON valido: meglio null che un file illeggibile */
                 if (!isfinite(v->num)) { jb_raw(b, "null"); break; }
                 snprintf(num, sizeof num, "%.17g", v->num); jb_raw(b, num); break;
    case J_STR:  jb_str(b, v->str ? v->str : ""); break;
    case J_ARR:
    case J_OBJ: {
        bool obj = v->type == J_OBJ, first = true;
        jb_raw(b, obj ? "{" : "[");
        for (const json_t *c = v->child; c; c = c->next) {
            jb_raw(b, first ? "\n" : ",\n");
            first = false;
            for (int i = 0; i <= depth; i++) jb_raw(b, "  ");
            if (obj) { jb_str(b, c->key ? c->key : ""); jb_raw(b, ": "); }
            write_value(b, c, depth + 1);
        }
        if (!first) { jb_raw(b, "\n"); for (int i = 0; i < depth; i++) jb_raw(b, "  "); }
        jb_raw(b, obj ? "}" : "]");
        break;
    }
    }
}

void config_set(const char *key, const char *value)
{
    pthread_mutex_lock(&mtx);
    load();
    /* in memoria: il testo vecchio non si libera, config_get può averlo restituito ad altri thread */
    set_in(cfg, key, value, false);
    /* su file: si riparte dal file attuale, così non si cancellano modifiche fatte da fuori
     * (es. "palmo --imposta" o config.json modificato via USB) mentre Palmo era acceso */
    json_t *disk = json_parse_file(PALMO_CONFIG);
    if (!disk || disk->type != J_OBJ) { json_free(disk); disk = NULL; }
    json_t *src = disk ? disk : cfg;
    if (disk) set_in(disk, key, value, true);
    jbuf_t b = {0};
    write_value(&b, src, 0);
    jb_raw(&b, "\n");
    mkdir_p(PALMO_DIR);
    json_t *check = b.buf ? json_parse(b.buf) : NULL;   /* mai salvare un file che non si rilegge */
    bool valid = check && check->type == J_OBJ;
    json_free(check);
    if (!valid || !file_write(PALMO_CONFIG, b.buf)) log_msg("config: scrittura di %s non riuscita", PALMO_CONFIG);
    free(b.buf);
    json_free(disk);
    pthread_mutex_unlock(&mtx);
}
