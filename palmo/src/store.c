/* Palmo — motore dello Store. Vedi store.h e docs/STORE.md. */
#include "store.h"
#include "lingua.h"
#include "config.h"
#include "json.h"
#include "util.h"

#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define INSTALLED_DB   PALMO_STATO "/installate.json"
#define CATALOG_LOCAL  PALMO_DIR "/catalogo.json"
#define CATALOG_CACHE  PALMO_STATO "/catalogo-cache.json"
#define DEFAULT_CATALOG_URL ""   /* impostabile in config: catalogo_url */

static pthread_mutex_t db_mtx = PTHREAD_MUTEX_INITIALIZER;

/* -------------------------------------------------------------------- rete */
/* il token va SOLO a https://api.github.com/ (mai a server di prova, mirror o host simili) */
static bool is_github_api(const char *url) { return !strncmp(url, "https://api.github.com/", 23); }

static void add_auth(const char *url, char **argv, int *n, char *hdr, size_t hdrlen)
{
    const char *tok = config_get("github_token", NULL);
    if (tok && is_github_api(url)) {
        snprintf(hdr, hdrlen, "Authorization: Bearer %s", tok);
        argv[(*n)++] = "-H";
        argv[(*n)++] = hdr;
    }
}

bool net_download(const char *url, const char *dest, char *err, int errlen)
{
    char hdr[256];
    char *argv[24];
    int n = 0;
    argv[n++] = "curl"; argv[n++] = "-fsSL"; argv[n++] = "--retry"; argv[n++] = "2";
    argv[n++] = "--connect-timeout"; argv[n++] = "20"; argv[n++] = "--max-time"; argv[n++] = "900";
    argv[n++] = "-A"; argv[n++] = "MistOs/" PALMO_VERSION;
    add_auth(url, argv, &n, hdr, sizeof hdr);
    argv[n++] = "-o"; argv[n++] = (char *)dest; argv[n++] = (char *)url; argv[n] = NULL;
    char *out = NULL;
    int rc = run_argv(argv, &out);
    if (rc != 0) {
        snprintf(err, (size_t)errlen, _("Download non riuscito (%s)"), out && *out ? str_trim(out) : _("errore di rete"));
        log_msg("download %s fallito: rc=%d %s", url, rc, out ? out : "");
    }
    free(out);
    return rc == 0;
}

char *github_api(const char *path, char *err, int errlen)
{
    char url[512], hdr[256];
    /* "github_api" in config.json: solo per prove (server locale) o mirror; predefinito GitHub */
    const char *api = config_get("github_api", "");
    snprintf(url, sizeof url, "%s%s", *api ? api : "https://api.github.com", path);
    char *argv[24];
    int n = 0;
    argv[n++] = "curl"; argv[n++] = "-sSL"; argv[n++] = "--connect-timeout"; argv[n++] = "20";
    argv[n++] = "--max-time"; argv[n++] = "60";
    argv[n++] = "-H"; argv[n++] = "Accept: application/vnd.github+json";
    argv[n++] = "-A"; argv[n++] = "MistOs/" PALMO_VERSION;
    add_auth(url, argv, &n, hdr, sizeof hdr);
    argv[n++] = url; argv[n] = NULL;
    char *out = NULL;
    int rc = run_argv(argv, &out);
    if (rc != 0 || !out || (out[0] != '{' && out[0] != '[')) {
        snprintf(err, (size_t)errlen, "%s", _("GitHub non raggiungibile. Controlla il Wi-Fi."));
        log_msg("github %s: rc=%d", path, rc);
        free(out);
        return NULL;
    }
    if (strstr(out, "\"API rate limit exceeded")) {
        snprintf(err, (size_t)errlen, "%s", _("Limite di richieste GitHub raggiunto: riprova tra un'ora o aggiungi un token nelle Impostazioni."));
        free(out);
        return NULL;
    }
    return out;
}

/* ------------------------------------------------------------- catalogo */
static int parse_catalog(const char *text, store_item_t *out, int max)
{
    json_t *j = json_parse(text);
    int n = 0;
    json_each(it, json_get(j, "app")) {
        if (n >= max) break;
        const char *repo = json_str(it, "repo", NULL);
        if (!repo) continue;
        store_item_t *s = &out[n++];
        memset(s, 0, sizeof *s);
        snprintf(s->repo, sizeof s->repo, "%s", repo);
        snprintf(s->name, sizeof s->name, "%s", json_str(it, "nome", repo));
        snprintf(s->desc, sizeof s->desc, "%s", json_str(it, "descrizione", ""));
        snprintf(s->category, sizeof s->category, "%s", json_str(it, "categoria", "App"));
        const char *d = json_str(it, "rileva", "");
        /* solo percorsi nella memoria utente: il catalogo arriva dalla rete */
        snprintf(s->detect, sizeof s->detect, "%s", (!strncmp(d, "/mnt/us/", 8) && !strstr(d, "..")) ? d : "");
        s->from_catalog = true;
    }
    json_free(j);
    return n;
}

int store_catalog_local(store_item_t *out, int max, char *err, int errlen)
{
    const char *files[] = { CATALOG_CACHE, CATALOG_LOCAL };
    for (int i = 0; i < 2; i++) {
        char *t = file_read(files[i], NULL);
        int n = t ? parse_catalog(t, out, max) : 0;
        free(t);
        if (n > 0) return n;
    }
    snprintf(err, (size_t)errlen, "%s", _("Catalogo non disponibile"));
    return 0;
}

int store_catalog(store_item_t *out, int max, char *err, int errlen)
{
    const char *url = config_get("catalogo_url", DEFAULT_CATALOG_URL);
    if (url && *url) {
        char tmp[256];
        snprintf(tmp, sizeof tmp, "%s/catalogo.json", PALMO_TMP);
        mkdir_p(PALMO_TMP);
        if (net_download(url, tmp, err, errlen)) {
            char *t = file_read(tmp, NULL);
            int n = parse_catalog(t, out, max);
            if (n > 0) { mkdir_p(PALMO_STATO); file_write(CATALOG_CACHE, t); }
            free(t);
            if (n > 0) return n;
        }
    }
    /* ripiego: copia in cache, poi catalogo incluso in Palmo */
    return store_catalog_local(out, max, err, errlen);
}

static void fill_from_repo_json(const json_t *r, store_item_t *s)
{
    memset(s, 0, sizeof *s);
    snprintf(s->repo, sizeof s->repo, "%s", json_str(r, "full_name", "?"));
    snprintf(s->name, sizeof s->name, "%s", json_str(r, "name", "?"));
    snprintf(s->desc, sizeof s->desc, "%s", json_str(r, "description", ""));
    snprintf(s->category, sizeof s->category, "App");
    s->stars = (int)json_num(r, "stargazers_count", 0);
}

int store_search(const char *query, store_item_t *out, int max, char *err, int errlen)
{
    /* la ricerca è sempre ristretta all'ecosistema Kindle */
    char q[256], path[512];
    size_t w = 0;
    for (const char *p = query; *p && w < sizeof q - 4; p++) {
        unsigned char c = (unsigned char)*p;
        if (isalnum(c) || c == '-' || c == '_' || c == '.') q[w++] = (char)c;
        else if (c == ' ' && w && q[w - 1] != '+') q[w++] = '+';
    }
    q[w] = 0;
    snprintf(path, sizeof path, "/search/repositories?q=%s+kindle+in:name,description,topics&sort=stars&per_page=%d", q, max > 30 ? 30 : max);
    char *body = github_api(path, err, errlen);
    if (!body) return 0;
    json_t *j = json_parse(body);
    free(body);
    int n = 0;
    json_each(it, json_get(j, "items")) {
        if (n >= max) break;
        if (json_bool(it, "archived", false)) continue;
        fill_from_repo_json(it, &out[n++]);
    }
    json_free(j);
    if (!n) snprintf(err, (size_t)errlen, "%s", _("Nessun risultato"));
    return n;
}

static bool normalize_repo(const char *in, char *out, int len)
{
    const char *p = in;
    const char *gh = strstr(p, "github.com/");
    if (gh) p = gh + 11;
    while (*p == ' ' || *p == '/') p++;
    char tmp[128];
    int w = 0, slashes = 0;
    for (; *p && w < (int)sizeof tmp - 1; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '/') { if (++slashes > 1) break; }
        else if (!(isalnum(c) || c == '-' || c == '_' || c == '.')) break;
        tmp[w++] = (char)c;
    }
    tmp[w] = 0;
    if (str_ends_with(tmp, ".git")) tmp[w - 4] = 0;
    if (slashes < 1 || tmp[0] == '/' || tmp[strlen(tmp) - 1] == '/' || strstr(tmp, "..")) return false;
    snprintf(out, (size_t)len, "%s", tmp);
    return true;
}

bool store_lookup(const char *repo_or_url, store_item_t *out, char *err, int errlen)
{
    char repo[128], path[200];
    if (!normalize_repo(repo_or_url, repo, sizeof repo)) {
        snprintf(err, (size_t)errlen, "%s", _("Scrivi il repo come utente/nome"));
        return false;
    }
    snprintf(path, sizeof path, "/repos/%s", repo);
    char *body = github_api(path, err, errlen);
    if (!body) return false;
    json_t *j = json_parse(body);
    free(body);
    bool ok = j && json_str(j, "full_name", NULL);
    if (ok) fill_from_repo_json(j, out);
    else snprintf(err, (size_t)errlen, _("Repository %s non trovato"), repo);
    json_free(j);
    return ok;
}

/* ----------------------------------------------------- database installate */
static int db_load(store_installed_t *out, int max)
{
    json_t *j = json_parse_file(INSTALLED_DB);
    int n = 0;
    json_each(it, j) {
        if (n >= max) break;
        store_installed_t *s = &out[n++];
        memset(s, 0, sizeof *s);
        snprintf(s->repo, sizeof s->repo, "%s", json_str(it, "repo", ""));
        snprintf(s->name, sizeof s->name, "%s", json_str(it, "nome", ""));
        snprintf(s->tag, sizeof s->tag, "%s", json_str(it, "versione", ""));
        snprintf(s->kind, sizeof s->kind, "%s", json_str(it, "tipo", ""));
        json_each(p, json_get(it, "percorsi"))
            if (p->type == J_STR && s->n_paths < 8) snprintf(s->paths[s->n_paths++], 256, "%s", p->str);
    }
    json_free(j);
    return n;
}

static void db_save(const store_installed_t *v, int n)
{
    jbuf_t b = {0};
    jb_raw(&b, "[\n");
    for (int i = 0; i < n; i++) {
        jb_raw(&b, "  {\"repo\": "); jb_str(&b, v[i].repo);
        jb_raw(&b, ", \"nome\": "); jb_str(&b, v[i].name);
        jb_raw(&b, ", \"versione\": "); jb_str(&b, v[i].tag);
        jb_raw(&b, ", \"tipo\": "); jb_str(&b, v[i].kind);
        jb_raw(&b, ", \"percorsi\": [");
        for (int k = 0; k < v[i].n_paths; k++) { if (k) jb_raw(&b, ", "); jb_str(&b, v[i].paths[k]); }
        jb_raw(&b, i + 1 < n ? "]},\n" : "]}\n");
    }
    jb_raw(&b, "]\n");
    mkdir_p(PALMO_STATO);
    file_write(INSTALLED_DB, b.buf);
    free(b.buf);
}

int store_installed(store_installed_t *out, int max)
{
    pthread_mutex_lock(&db_mtx);
    int n = db_load(out, max);
    pthread_mutex_unlock(&db_mtx);
    return n;
}

bool store_is_installed(const char *repo, store_installed_t *out)
{
    store_installed_t *all = malloc(sizeof(store_installed_t) * 64);
    if (!all) return false;
    int n = store_installed(all, 64);
    bool found = false;
    for (int i = 0; i < n && !found; i++)
        if (!strcasecmp(all[i].repo, repo)) { if (out) *out = all[i]; found = true; }
    free(all);
    return found;
}

static void db_put(const store_installed_t *s)
{
    store_installed_t *all = malloc(sizeof(store_installed_t) * 64);
    if (!all) return;
    pthread_mutex_lock(&db_mtx);
    int n = db_load(all, 63), i;
    for (i = 0; i < n; i++) if (!strcasecmp(all[i].repo, s->repo)) break;
    all[i] = *s;
    if (i == n) n++;
    db_save(all, n);
    pthread_mutex_unlock(&db_mtx);
    free(all);
}

static void db_remove(const char *repo)
{
    store_installed_t *all = malloc(sizeof(store_installed_t) * 64);
    if (!all) return;
    pthread_mutex_lock(&db_mtx);
    int n = db_load(all, 64), m = 0;
    for (int i = 0; i < n; i++) if (strcasecmp(all[i].repo, repo)) all[m++] = all[i];
    db_save(all, m);
    pthread_mutex_unlock(&db_mtx);
    free(all);
}

/* ------------------------------------------------------- scelta del file */
static bool device_is_hf(void) { return file_exists("/lib/ld-linux-armhf.so.3"); }

static int asset_score(const char *name, const json_t *hints)
{
    char n[256];
    snprintf(n, sizeof n, "%s", name);
    for (char *p = n; *p; p++) *p = (char)tolower((unsigned char)*p);
    if (!(str_ends_with(n, ".zip") || str_ends_with(n, ".tar.gz") || str_ends_with(n, ".tgz") || str_ends_with(n, ".tar.xz")))
        return -100;
    static const char *bad[] = { "kobo", "android", "appimage", "pocketbook", "remarkable", "cervantes", "sony",
                                 "macos", "darwin", "win", "linux-x86", "x86_64", "amd64", "aarch64", "arm64",
                                 "debian", "ubuntu", "debug", "source", "-src", "legacy", NULL };
    for (int i = 0; bad[i]; i++) if (strstr(n, bad[i])) return -50;
    bool hf = device_is_hf();
    bool is_hf_asset = strstr(n, "kindlehf") || strstr(n, "armhf");
    if (is_hf_asset != hf && (is_hf_asset || strstr(n, "kindlepw2"))) return -40;
    int s = 1;
    if (strstr(n, "palmo")) s += 20;
    if (strstr(n, "kindle")) s += 8;
    if (strstr(n, "kual")) s += 6;
    if (strstr(n, hf ? "kindlehf" : "kindlepw2")) s += 10;
    json_each(h, hints) if (h->type == J_STR && strstr(n, h->str)) s += 30;
    return s;
}

/* Restituisce l'URL del file migliore della release e la versione. */
static bool pick_release(const char *repo, char *url, int ulen, char *tag, int tlen, char *err, int errlen)
{
    char path[256];
    bool beta = !strcmp(config_get("canale", "stabile"), "beta");
    snprintf(path, sizeof path, beta ? "/repos/%s/releases?per_page=5" : "/repos/%s/releases/latest", repo);
    char *body = github_api(path, err, errlen);
    json_t *j = body ? json_parse(body) : NULL;
    free(body);
    json_t *rel = (j && j->type == J_ARR) ? j->child : j;
    if (rel && json_str(rel, "tag_name", NULL)) {
        snprintf(tag, (size_t)tlen, "%s", json_str(rel, "tag_name", ""));
        int best = 0;
        url[0] = 0;
        json_each(a, json_get(rel, "assets")) {
            int s = asset_score(json_str(a, "name", ""), NULL);
            if (s > best) { best = s; snprintf(url, (size_t)ulen, "%s", json_str(a, "browser_download_url", "")); }
        }
        if (!url[0]) snprintf(url, (size_t)ulen, "https://api.github.com/repos/%s/tarball/%s", repo, tag);
        json_free(j);
        return true;
    }
    json_free(j);
    /* nessuna release: ultimo stato del ramo principale */
    snprintf(path, sizeof path, "/repos/%s", repo);
    body = github_api(path, err, errlen);
    j = body ? json_parse(body) : NULL;
    free(body);
    if (!j || !json_str(j, "default_branch", NULL)) {
        json_free(j);
        if (!err[0]) snprintf(err, (size_t)errlen, _("Repository %s non trovato"), repo);
        return false;
    }
    const char *branch = json_str(j, "default_branch", "main");
    const char *pushed = json_str(j, "pushed_at", "");
    snprintf(tag, (size_t)tlen, "%s@%.10s", branch, pushed);
    snprintf(url, (size_t)ulen, "https://api.github.com/repos/%s/tarball/%s", repo, branch);
    json_free(j);
    return true;
}

/* ------------------------------------------------------------- estrazione */
static bool extract(const char *file, const char *url, const char *dir)
{
    char *qf = sh_quote(file), *qd = sh_quote(dir), cmd[1024];
    if (str_ends_with(url, ".zip")) snprintf(cmd, sizeof cmd, "unzip -o -q %s -d %s", qf, qd);
    else if (str_ends_with(url, ".tar.xz")) snprintf(cmd, sizeof cmd, "xz -dc %s | tar -xf - -C %s", qf, qd);
    else snprintf(cmd, sizeof cmd, "tar -xzf %s -C %s", qf, qd);
    free(qf); free(qd);
    char *out = NULL;
    int rc = run_cmd(cmd, &out);
    if (rc != 0) log_msg("estrazione fallita: %s", out ? out : "");
    free(out);
    return rc == 0;
}

static int only_child_dir(const char *dir, char *child, int len)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    int dirs = 0, files = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || !strcmp(e->d_name, "__MACOSX")) continue;
        char p[700];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (dir_exists(p)) { dirs++; snprintf(child, (size_t)len, "%s", p); }
        else files++;
    }
    closedir(d);
    return (dirs == 1 && files == 0) ? 1 : 0;
}

/* Cerca (fino a profondità 4) una cartella che contiene il file indicato. */
static bool find_dir_with(const char *dir, const char *file, char *found, int len, int depth)
{
    char p[700];
    snprintf(p, sizeof p, "%s/%s", dir, file);
    if (file_exists(p)) { snprintf(found, (size_t)len, "%s", dir); return true; }
    if (depth <= 0) return false;
    DIR *d = opendir(dir);
    if (!d) return false;
    struct dirent *e;
    bool ok = false;
    while (!ok && (e = readdir(d))) {
        if (e->d_name[0] == '.' || !strcmp(e->d_name, "__MACOSX")) continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (dir_exists(p)) ok = find_dir_with(p, file, found, len, depth - 1);
    }
    closedir(d);
    return ok;
}

static bool copy_tree(const char *src, const char *dst)
{
    char *qs = sh_quote(src), *qd = sh_quote(dst), cmd[1100];
    snprintf(cmd, sizeof cmd, "mkdir -p %s && cp -a %s/. %s/", qd, qs, qd);
    free(qs); free(qd);
    return run_cmd(cmd, NULL) == 0;
}

static bool safe_name(const char *n) { return n[0] && n[0] != '.' && !strchr(n, '/') && strcmp(n, "..") != 0; }

static bool install_tree(const char *repo, const char *base, store_installed_t *rec, char *msg, int msglen)
{
    char found[700], dest[512], child[700];
    const char *slash = strrchr(repo, '/');
    const char *rname = slash ? slash + 1 : repo;

    /* 1. app Palmo */
    if (find_dir_with(base, "app.json", found, sizeof found, 4)) {
        char aj[760];
        snprintf(aj, sizeof aj, "%s/app.json", found);
        json_t *j = json_parse_file(aj);
        const char *id = json_str(j, "id", rname);
        if (!safe_name(id)) id = rname;
        snprintf(dest, sizeof dest, "%s/%s", PALMO_APPS, id);
        snprintf(rec->name, sizeof rec->name, "%s", json_str(j, "nome", id));
        json_free(j);
        rm_rf(dest);
        if (!copy_tree(found, dest)) { snprintf(msg, (size_t)msglen, "%s", _("Copia non riuscita")); return false; }
        snprintf(rec->kind, sizeof rec->kind, "palmo");
        snprintf(rec->paths[rec->n_paths++], 256, "%s", dest);
        return true;
    }

    /* 2. pacchetto "da radice" (contiene extensions/ e magari altre cartelle, es. koreader/) */
    char root[700];
    snprintf(root, sizeof root, "%s", base);
    for (int i = 0; i < 2 && only_child_dir(root, child, sizeof child); i++) {
        char ext[760];
        snprintf(ext, sizeof ext, "%s/extensions", root);
        if (dir_exists(ext)) break;
        snprintf(root, sizeof root, "%s", child);
    }
    char extdir[760];
    snprintf(extdir, sizeof extdir, "%s/extensions", root);
    if (dir_exists(extdir)) {
        DIR *d = opendir(root);
        struct dirent *e;
        while (d && (e = readdir(d))) {
            if (!safe_name(e->d_name) || !strcmp(e->d_name, "__MACOSX")) continue;
            char src[1000];
            snprintf(src, sizeof src, "%s/%s", root, e->d_name);
            if (!dir_exists(src)) continue;
            if (!strcmp(e->d_name, "extensions")) {
                DIR *d2 = opendir(src);
                struct dirent *e2;
                while (d2 && (e2 = readdir(d2))) {
                    if (!safe_name(e2->d_name)) continue;
                    char s2[1300];
                    snprintf(s2, sizeof s2, "%s/%s", src, e2->d_name);
                    if (!dir_exists(s2)) continue;
                    snprintf(dest, sizeof dest, "%s/%s", KUAL_EXT_DIR, e2->d_name);
                    copy_tree(s2, dest);
                    if (rec->n_paths < 8) snprintf(rec->paths[rec->n_paths++], 256, "%s", dest);
                }
                if (d2) closedir(d2);
            } else if (strcmp(e->d_name, "documents") && strcmp(e->d_name, "palmo") && strcmp(e->d_name, "system")) {
                snprintf(dest, sizeof dest, "/mnt/us/%s", e->d_name);
                copy_tree(src, dest);
                if (rec->n_paths < 8) snprintf(rec->paths[rec->n_paths++], 256, "%s", dest);
            }
        }
        if (d) closedir(d);
        snprintf(rec->kind, sizeof rec->kind, "radice");
        if (!rec->name[0]) snprintf(rec->name, sizeof rec->name, "%s", rname);
        return rec->n_paths > 0;
    }

    /* 3. singola estensione KUAL */
    if (find_dir_with(base, "config.xml", found, sizeof found, 4)) {
        const char *bn = strrchr(found, '/');
        bn = bn ? bn + 1 : rname;
        /* le cartelle dei tarball GitHub si chiamano "utente-repo-sha": meglio il nome del repo */
        if (!strcmp(found, base) || (strchr(bn, '-') && strstr(bn, rname) && strlen(bn) > strlen(rname) + 6)) bn = rname;
        if (!safe_name(bn)) bn = rname;
        snprintf(dest, sizeof dest, "%s/%s", KUAL_EXT_DIR, bn);
        rm_rf(dest);
        if (!copy_tree(found, dest)) { snprintf(msg, (size_t)msglen, "%s", _("Copia non riuscita")); return false; }
        snprintf(rec->kind, sizeof rec->kind, "kual");
        snprintf(rec->paths[rec->n_paths++], 256, "%s", dest);
        if (!rec->name[0]) snprintf(rec->name, sizeof rec->name, "%s", bn);
        return true;
    }

    snprintf(msg, (size_t)msglen, "%s", _("Questo repository non contiene un'app per Kindle riconoscibile (app.json, estensione KUAL o pacchetto per /mnt/us)."));
    return false;
}

bool store_install(const char *repo_in, char *msg, int msglen)
{
    char repo[128], url[600], tag[64], err[256] = "";
    if (!normalize_repo(repo_in, repo, sizeof repo)) { snprintf(msg, (size_t)msglen, "%s", _("Repository non valido")); return false; }
    if (!pick_release(repo, url, sizeof url, tag, sizeof tag, err, sizeof err)) {
        snprintf(msg, (size_t)msglen, "%s", err[0] ? err : _("Nessuna release trovata"));
        return false;
    }
    log_msg("installo %s %s da %s", repo, tag, url);

    char work[256], file[300], xdir[300];
    snprintf(work, sizeof work, "%s/inst-%d", PALMO_TMP, (int)getpid());
    rm_rf(work);
    snprintf(xdir, sizeof xdir, "%s/x", work);
    mkdir_p(xdir);
    snprintf(file, sizeof file, "%s/pacchetto", work);
    bool ok = net_download(url, file, msg, msglen);
    if (ok && !extract(file, url, xdir)) { snprintf(msg, (size_t)msglen, "%s", _("Archivio danneggiato o formato non supportato")); ok = false; }

    store_installed_t rec;
    memset(&rec, 0, sizeof rec);
    snprintf(rec.repo, sizeof rec.repo, "%s", repo);
    snprintf(rec.tag, sizeof rec.tag, "%s", tag);
    store_installed_t old;
    bool had = store_is_installed(repo, &old);
    if (had) snprintf(rec.name, sizeof rec.name, "%s", old.name);
    else {
        store_item_t *cat = malloc(sizeof(store_item_t) * 64);
        char e2[64];
        int nc = cat ? store_catalog_local(cat, 64, e2, sizeof e2) : 0;
        for (int i = 0; i < nc; i++) if (!strcasecmp(cat[i].repo, repo)) snprintf(rec.name, sizeof rec.name, "%s", cat[i].name);
        free(cat);
    }

    if (ok) ok = install_tree(repo, xdir, &rec, msg, msglen);
    rm_rf(work);
    run_cmd("sync", NULL);
    if (!ok) return false;
    db_put(&rec);
    snprintf(msg, (size_t)msglen, had ? _("%s %s aggiornata") : _("%s %s installata"), rec.name, tag);
    log_msg("%s", msg);
    return true;
}

bool store_uninstall(const char *repo, char *msg, int msglen)
{
    store_installed_t s;
    if (!store_is_installed(repo, &s)) { snprintf(msg, (size_t)msglen, "%s", _("Non installata dallo Store")); return false; }
    for (int i = 0; i < s.n_paths; i++) {
        const char *p = s.paths[i];
        /* mai cancellare cartelle condivise */
        if (!strcmp(p, KUAL_EXT_DIR) || !strcmp(p, "/mnt/us/documents") || !strcmp(p, PALMO_DIR) ||
            !strcmp(p, PALMO_APPS) || strncmp(p, "/mnt/us/", 8) != 0) continue;
        rm_rf(p);
    }
    db_remove(repo);
    run_cmd("sync", NULL);
    snprintf(msg, (size_t)msglen, _("%s rimossa"), s.name);
    return true;
}

bool store_latest_tag(const char *repo, char *tag, int len)
{
    char url[600], err[256] = "";
    return pick_release(repo, url, sizeof url, tag, len, err, sizeof err);
}

bool store_present_in(const store_item_t *it, const store_installed_t *inst, int n)
{
    for (int i = 0; i < n; i++) if (!strcasecmp(inst[i].repo, it->repo)) return true;
    return it->detect[0] && (file_exists(it->detect) || dir_exists(it->detect));
}

bool store_present(const store_item_t *it)
{
    if (store_is_installed(it->repo, NULL)) return true;
    return it->detect[0] && (file_exists(it->detect) || dir_exists(it->detect));
}
