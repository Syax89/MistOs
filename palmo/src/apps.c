/* Palmo — elenco delle app. */
#include "apps.h"
#include "lingua.h"
#include "json.h"
#include "util.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

app_t *APPS;
int    N_APPS;

#define MAX_SYS 12
static app_t sys_apps[MAX_SYS];
static int   n_sys;

/* Estensioni KUAL che Palmo nasconde (sono sue o duplicano un'app di sistema). */
static const char *kual_hidden[] = { "palmo", "palmo-ssh", "koreader", NULL };  /* KOReader = app Libri */

static app_t *push(void)
{
    APPS = realloc(APPS, sizeof(app_t) * (size_t)(N_APPS + 1));
    app_t *a = &APPS[N_APPS++];
    memset(a, 0, sizeof *a);
    return a;
}

static void add_action(app_t *a, const char *name, const char *cmd)
{
    a->actions = realloc(a->actions, sizeof(app_action_t) * (size_t)(a->n_actions + 1));
    a->actions[a->n_actions].name = xstrdup(name);
    a->actions[a->n_actions].cmd  = xstrdup(cmd);
    a->n_actions++;
}

static void free_app(app_t *a)
{
    if (a->kind == APP_SYSTEM) return;   /* i campi sono statici */
    free(a->name); free(a->version); free(a->category); free(a->icon); free(a->dir); free(a->source);
    for (int i = 0; i < a->n_actions; i++) { free(a->actions[i].name); free(a->actions[i].cmd); }
    free(a->actions);
}

void apps_register_system(const char *id, const char *name, const char *icon, void (*open)(void))
{
    if (n_sys >= MAX_SYS) return;
    app_t *a = &sys_apps[n_sys++];
    memset(a, 0, sizeof *a);
    snprintf(a->id, sizeof a->id, "%s", id);
    a->name = (char *)name;
    a->icon = (char *)icon;
    a->category = "Sistema";
    a->kind = APP_SYSTEM;
    a->open_system = open;
}

/* ---------- app Palmo (app.json) ---------- */
static void scan_native(void)
{
    DIR *d = opendir(PALMO_APPS);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char dir[512], path[600];
        snprintf(dir, sizeof dir, "%s/%s", PALMO_APPS, e->d_name);
        snprintf(path, sizeof path, "%s/app.json", dir);
        json_t *j = json_parse_file(path);
        if (!j) continue;
        const char *avvia = json_str(j, "avvia", NULL);
        if (avvia) {
            app_t *a = push();
            a->kind = APP_NATIVE;
            snprintf(a->id, sizeof a->id, "%s", json_str(j, "id", e->d_name));
            a->name     = xstrdup(json_str(j, "nome", e->d_name));
            a->version  = xstrdup(json_str(j, "versione", ""));
            a->category = xstrdup(json_str(j, "categoria", "App"));
            a->source   = xstrdup(json_str(j, "sorgente", NULL));
            a->dir      = xstrdup(dir);
            const char *ic = json_str(j, "icona", "icon.png");
            snprintf(path, sizeof path, "%s/%s", dir, ic);
            if (file_exists(path)) a->icon = xstrdup(path);
            json_t *req = json_get(j, "richiede");
            json_each(r, req) if (r->type == J_STR && !strcmp(r->str, "x")) a->needs_x = true;
            char *qd = sh_quote(dir);
            char cmd[1024];
            snprintf(cmd, sizeof cmd, "cd %s && %s%s", qd, avvia[0] == '/' ? "" : "./", avvia);
            free(qd);
            add_action(a, a->name, cmd);
        }
        json_free(j);
    }
    closedir(d);
}

/* ---------- estensioni KUAL ---------- */
static char *xml_tag(const char *xml, const char *tag)
{
    char open[64], close[64];
    snprintf(open, sizeof open, "<%s>", tag);
    snprintf(close, sizeof close, "</%s>", tag);
    const char *s = strstr(xml, open);
    if (!s) return NULL;
    s += strlen(open);
    const char *e = strstr(s, close);
    if (!e) return NULL;
    char *r = strndup(s, (size_t)(e - s));
    char *t = str_trim(r);
    if (t != r) memmove(r, t, strlen(t) + 1);
    return r;
}

static char *kual_menu_file(const char *xml)
{
    /* <menu type="json" ...>menu.json</menu>  (attenzione: prima c'è <menus>) */
    const char *s = strstr(xml, "<menu ");
    if (!s) s = strstr(xml, "<menu>");
    if (!s) return NULL;
    s = strchr(s, '>');
    if (!s) return NULL;
    const char *e = strstr(++s, "</menu>");
    if (!e) return NULL;
    char *r = strndup(s, (size_t)(e - s));
    char *t = str_trim(r);
    if (t != r) memmove(r, t, strlen(t) + 1);
    return r;
}

/* Valuta le condizioni "if" dei menu KUAL più comuni:
 *   "percorso" -f   il file esiste          "nome" -ext   esiste l'estensione KUAL
 *   "Modello" -m    il modello corrisponde  ...con "!" finale la condizione è negata.
 * Condizioni sconosciute = vere (meglio mostrare una voce in più che nasconderne una utile). */
static bool kual_if(const char *cond)
{
    if (!cond || !*cond) return true;
    const char *q1 = strchr(cond, '"');
    const char *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
    if (!q1 || !q2) return true;
    char arg[256];
    snprintf(arg, sizeof arg, "%.*s", (int)(q2 - q1 - 1), q1 + 1);
    const char *op = q2 + 1;
    while (*op == ' ') op++;
    bool neg = strchr(op, '!') != NULL;
    bool r = true;
    if (!strncmp(op, "-f", 2) || (!strncmp(op, "-e", 2) && strncmp(op, "-ext", 4))) r = file_exists(arg) || dir_exists(arg);
    else if (!strncmp(op, "-d", 2)) r = dir_exists(arg);
    else if (!strncmp(op, "-ext", 4)) { char p[400]; snprintf(p, sizeof p, "%s/%s", KUAL_EXT_DIR, arg); r = dir_exists(p); }
    else if (!strncmp(op, "-m", 2)) r = str_icontains(arg, "PaperWhite3") || str_icontains(arg, "PW3");
    return neg ? !r : r;
}

static void kual_items(app_t *a, const json_t *items, const char *prefix)
{
    json_each(it, items) {
        if (!kual_if(json_str(it, "if", NULL))) continue;
        const char *name = json_str(it, "name", "?");
        json_t *sub = json_get(it, "items");
        char label[256];
        if (prefix && *prefix) snprintf(label, sizeof label, "%s › %s", prefix, name);
        else snprintf(label, sizeof label, "%s", name);
        if (sub && sub->type == J_ARR) {
            /* il primo livello col nome dell'estensione non aggiunge informazione */
            kual_items(a, sub, (prefix || strcmp(name, a->name)) ? label : NULL);
            continue;
        }
        const char *action = json_str(it, "action", NULL);
        if (!action || !*action) continue;
        const char *params = json_str(it, "params", "");
        char *qd = sh_quote(a->dir);
        char cmd[2048];
        snprintf(cmd, sizeof cmd, "cd %s && %s%s %s", qd,
                 (action[0] == '/' || strchr(action, ' ')) ? "" : "./", action, params);
        free(qd);
        add_action(a, label, cmd);
    }
}

static void scan_kual(void)
{
    DIR *d = opendir(KUAL_EXT_DIR);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        bool hidden = false;
        for (int i = 0; kual_hidden[i]; i++) if (!strcmp(e->d_name, kual_hidden[i])) hidden = true;
        if (hidden) continue;
        char dir[512], path[700];
        snprintf(dir, sizeof dir, "%s/%s", KUAL_EXT_DIR, e->d_name);
        snprintf(path, sizeof path, "%s/config.xml", dir);
        char *xml = file_read(path, NULL);
        if (!xml) continue;
        char *menu = kual_menu_file(xml);
        char *name = xml_tag(xml, "name");
        free(xml);
        if (!menu) { free(name); continue; }
        snprintf(path, sizeof path, "%s/%s", dir, menu);
        free(menu);
        json_t *j = json_parse_file(path);
        app_t *a = push();
        a->kind = APP_KUAL;
        snprintf(a->id, sizeof a->id, "kual.%s", e->d_name);
        a->name     = name ? name : xstrdup(e->d_name);
        a->category = xstrdup("KUAL");
        a->dir      = xstrdup(dir);
        snprintf(path, sizeof path, "%s/icon.png", dir);
        if (file_exists(path)) a->icon = xstrdup(path);
        if (j) kual_items(a, json_get(j, "items"), NULL);
        json_free(j);
        if (a->n_actions == 0) { free_app(a); N_APPS--; }   /* menu dinamici non supportati */
    }
    closedir(d);
}

static int cmp_name(const void *x, const void *y)
{
    const app_t *a = x, *b = y;
    if (a->kind == APP_SYSTEM && b->kind != APP_SYSTEM) return -1;
    if (b->kind == APP_SYSTEM && a->kind != APP_SYSTEM) return 1;
    if (a->kind == APP_SYSTEM) return 0;     /* ordine di registrazione */
    return strcasecmp(a->name, b->name);
}

void apps_scan(void)
{
    for (int i = 0; i < N_APPS; i++) free_app(&APPS[i]);
    free(APPS);
    APPS = NULL;
    N_APPS = 0;
    for (int i = 0; i < n_sys; i++) *push() = sys_apps[i];
    scan_native();
    scan_kual();
    qsort(APPS + n_sys, (size_t)(N_APPS - n_sys), sizeof(app_t), cmp_name);
    log_msg("app trovate: %d (sistema %d)", N_APPS, n_sys);
}

app_t *apps_find(const char *id)
{
    for (int i = 0; i < N_APPS; i++) if (!strcmp(APPS[i].id, id)) return &APPS[i];
    return NULL;
}

int apps_categories(const char **out, int max)
{
    int n = 0;
    out[n++] = "Tutte";
    for (int i = 0; i < N_APPS && n < max; i++) {
        bool seen = false;
        for (int k = 1; k < n; k++) if (!strcmp(out[k], APPS[i].category)) seen = true;
        if (!seen) out[n++] = APPS[i].category;
    }
    return n;
}

/* nome mostrato di una categoria (le chiavi restano in italiano: si traducono solo qui) */
const char *apps_category_label(const char *key)
{
    if (!key) return "";
    if (!strcmp(key, "KUAL")) return _("Estensioni");
    return _(key);
}
