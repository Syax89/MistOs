/* Palmo — aggiornamento interno. Vedi updater.h e docs/AGGIORNAMENTI.md.
 *
 * Struttura su disco:
 *   /mnt/us/palmo/versioni/<versione>/{bin/palmo, sistema/, catalogo.json, VERSION}
 *   /mnt/us/palmo/versioni/attuale     -> testo con la versione in uso
 *   /mnt/us/palmo/versioni/precedente  -> versione a cui tornare se la nuova non parte
 * Gli script di avvio leggono "attuale"; se Palmo cade più volte di fila tornano a "precedente".
 */
#include "updater.h"
#include "lingua.h"
#include "config.h"
#include "json.h"
#include "store.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define VERS_DIR   PALMO_DIR "/versioni"
#define CHECK_FILE PALMO_STATO "/aggiornamento.json"

const char *updater_current(void) { return PALMO_VERSION; }

bool updater_available(void)
{
    /* coerente con la pagina Aggiornamenti: niente avviso senza repository, né per una versione
     * già scartata dopo 3 crash (l'ultimo controllo può essere vecchio o fatto con un altro repository) */
    const char *repo = config_get("repo_palmo", PALMO_REPO);
    if (!repo || !*repo) return false;
    json_t *j = json_parse_file(CHECK_FILE);
    const char *v = j ? json_str(j, "versione", "0") : "0";
    bool a = version_cmp(v, PALMO_VERSION) > 0;
    if (a) {
        char *scartata = file_read(VERS_DIR "/scartata", NULL);
        if (scartata && !strcmp(str_trim(scartata), v)) a = false;
        free(scartata);
    }
    json_free(j);
    return a;
}

/* Trova nella release l'archivio palmo-*.tar.gz e il suo .sha256 */
static bool release_assets(json_t *rel, char *tgz, int tl, char *sha, int sl)
{
    tgz[0] = sha[0] = 0;
    json_each(a, json_get(rel, "assets")) {
        const char *n = json_str(a, "name", ""), *u = json_str(a, "browser_download_url", "");
        if (!strncmp(n, "palmo-", 6) && str_ends_with(n, ".tar.gz")) snprintf(tgz, (size_t)tl, "%s", u);
        else if (!strncmp(n, "palmo-", 6) && str_ends_with(n, ".tar.gz.sha256")) snprintf(sha, (size_t)sl, "%s", u);
    }
    return tgz[0] && sha[0];
}

static json_t *fetch_release(char *err, int errlen)
{
    const char *repo = config_get("repo_palmo", PALMO_REPO);
    if (!repo || !*repo) { snprintf(err, (size_t)errlen, "%s", _("Repository degli aggiornamenti non impostato (Impostazioni › Aggiornamenti e Store)")); return NULL; }
    bool beta = !strcmp(config_get("canale", "stabile"), "beta");
    char path[256];
    snprintf(path, sizeof path, beta ? "/repos/%s/releases?per_page=1" : "/repos/%s/releases/latest", repo);
    char *body = github_api(path, err, errlen);
    json_t *j = body ? json_parse(body) : NULL;
    free(body);
    if (j && j->type == J_ARR) {          /* canale beta: prima della lista */
        json_t *first = j->child;
        if (first) { j->child = first->next; first->next = NULL; }
        json_free(j);
        j = first;
    }
    if (!j || !json_str(j, "tag_name", NULL)) {
        json_free(j);
        if (!err[0]) snprintf(err, (size_t)errlen, "%s", _("Nessuna release pubblicata"));
        return NULL;
    }
    return j;
}

bool updater_check(update_info_t *out, char *err, int errlen)
{
    memset(out, 0, sizeof *out);
    err[0] = 0;
    json_t *rel = fetch_release(err, errlen);
    if (!rel) return false;
    const char *tag = json_str(rel, "tag_name", "");
    snprintf(out->version, sizeof out->version, "%s", tag[0] == 'v' ? tag + 1 : tag);
    snprintf(out->notes, sizeof out->notes, "%s", json_str(rel, "body", ""));
    char tgz[600], sha[600];
    out->available = version_cmp(out->version, PALMO_VERSION) > 0 && release_assets(rel, tgz, sizeof tgz, sha, sizeof sha);
    /* una versione già tornata indietro da sola (3 crash, vedi avvio.sh) non viene riproposta */
    char *scartata = file_read(VERS_DIR "/scartata", NULL);
    if (out->available && scartata && !strcmp(str_trim(scartata), out->version)) {
        log_msg("aggiornamento %s ignorato: versione scartata dopo 3 crash", out->version);
        out->available = false;
    }
    free(scartata);
    json_free(rel);
    jbuf_t b = {0};
    jb_raw(&b, "{\"versione\": ");
    jb_str(&b, out->available ? out->version : PALMO_VERSION);
    jb_raw(&b, "}\n");
    mkdir_p(PALMO_STATO);
    file_write(CHECK_FILE, b.buf);
    free(b.buf);
    return true;
}

bool updater_install(char *msg, int msglen)
{
    char err[256] = "";
    json_t *rel = fetch_release(err, sizeof err);
    if (!rel) { snprintf(msg, (size_t)msglen, "%s", err); return false; }
    const char *tag = json_str(rel, "tag_name", "");
    char ver[32];
    snprintf(ver, sizeof ver, "%s", tag[0] == 'v' ? tag + 1 : tag);
    char tgz[600], sha[600];
    bool ok = release_assets(rel, tgz, sizeof tgz, sha, sizeof sha);
    json_free(rel);
    if (!ok) { snprintf(msg, (size_t)msglen, _("La release %s non contiene il pacchetto di MistOs"), ver); return false; }
    /* la versione diventa un nome di cartella: solo [A-Za-z0-9._-], mai "." o ".." */
    bool ver_ok = ver[0] && strcmp(ver, ".") && strcmp(ver, "..");
    for (char *p = ver; *p && ver_ok; p++)
        if (!isalnum((unsigned char)*p) && *p != '.' && *p != '_' && *p != '-') ver_ok = false;
    if (!ver_ok) { snprintf(msg, (size_t)msglen, "%s", _("Pacchetto non valido")); return false; }
    /* stesse regole del controllo: solo versioni più nuove e mai una già scartata dopo 3 crash
     * (la release può essere cambiata tra il controllo e l'installazione) */
    char *scartata = file_read(VERS_DIR "/scartata", NULL);
    bool discarded = scartata && !strcmp(str_trim(scartata), ver);
    free(scartata);
    /* già installata e in attesa del riavvio: non riscaricare (rm_rf cancellerebbe la versione attiva) */
    char *att = file_read(VERS_DIR "/attuale", NULL);
    bool pending = att && !strcmp(str_trim(att), ver) && !discarded && version_cmp(ver, PALMO_VERSION) > 0;
    free(att);
    if (pending) {
        snprintf(msg, (size_t)msglen, _("MistOs %s installato. Riavvio di MistOs…"), ver);
        return true;
    }
    if (discarded || version_cmp(ver, PALMO_VERSION) <= 0) {
        if (discarded) snprintf(msg, (size_t)msglen, _("La versione %s è stata scartata: non partiva (3 avvii falliti)"), ver);
        else snprintf(msg, (size_t)msglen, _("La versione %s non è più disponibile: MistOs %s è aggiornato"), ver, PALMO_VERSION);
        /* toglie l'avviso "aggiornamento disponibile" */
        char line[64];
        snprintf(line, sizeof line, "{\"versione\": \"%s\"}\n", PALMO_VERSION);
        file_write(CHECK_FILE, line);
        return false;
    }

    char work[256], file[300], shaf[300], dest[300], cmd[1400];
    snprintf(work, sizeof work, "%s/agg-%s", PALMO_TMP, ver);
    rm_rf(work);
    mkdir_p(work);
    snprintf(file, sizeof file, "%s/palmo.tar.gz", work);
    snprintf(shaf, sizeof shaf, "%s/palmo.tar.gz.sha256", work);
    if (!net_download(tgz, file, msg, msglen) || !net_download(sha, shaf, msg, msglen)) { rm_rf(work); return false; }

    /* verifica dell'integrità: lo SHA-256 deve coincidere */
    char *expected = file_read(shaf, NULL), *actual = NULL;
    char *qf = sh_quote(file);
    snprintf(cmd, sizeof cmd, "sha256sum %s", qf);
    free(qf);
    run_cmd(cmd, &actual);
    ok = expected && actual && strlen(expected) >= 64 && !strncmp(str_trim(expected), actual, 64);
    free(expected);
    free(actual);
    if (!ok) { snprintf(msg, (size_t)msglen, "%s", _("Pacchetto danneggiato (SHA-256 non corrisponde): aggiornamento annullato")); rm_rf(work); return false; }

    snprintf(dest, sizeof dest, "%s/%s", VERS_DIR, ver);
    rm_rf(dest);
    mkdir_p(dest);
    char *qd = sh_quote(dest);
    qf = sh_quote(file);
    snprintf(cmd, sizeof cmd, "tar -xzf %s -C %s && test -x %s/bin/palmo", qf, qd, qd);
    ok = run_cmd(cmd, NULL) == 0;
    free(qf);
    rm_rf(work);
    if (!ok) { free(qd); snprintf(msg, (size_t)msglen, "%s", _("Pacchetto non valido")); rm_rf(dest); return false; }

    /* 1. prima i puntatori di versione: se non si possono scrivere non si tocca nient'altro */
    char *cur = file_read(VERS_DIR "/attuale", NULL);
    char prev[64];
    snprintf(prev, sizeof prev, "%s", cur ? str_trim(cur) : "dev");
    free(cur);
    char line[64];
    snprintf(line, sizeof line, "%s\n", ver);
    if (!file_write(VERS_DIR "/precedente", prev) || !file_write(VERS_DIR "/attuale", line)) {
        file_write(VERS_DIR "/attuale", prev);   /* best effort: resta la versione di prima */
        free(qd);
        rm_rf(dest);
        snprintf(msg, (size_t)msglen, "%s", _("Impossibile attivare la nuova versione (memoria piena o in sola lettura)"));
        log_msg("aggiornamento: scrittura dei puntatori di versione non riuscita");
        return false;
    }

    /* 2. script di sistema, catalogo e rete nella posizione fissa usata da KUAL e dall'avvio
     *    (compatibili con la versione precedente: un ritorno indietro automatico funziona lo stesso) */
    snprintf(cmd, sizeof cmd,
             "if [ -d %s/sistema ]; then cp -a %s/sistema/. " PALMO_DIR "/sistema/ || exit 1; fi; "
             "if [ -f %s/catalogo.json ]; then cp %s/catalogo.json " PALMO_DIR "/catalogo.json || exit 1; fi; "
             "if [ -d %s/rete ]; then mkdir -p " PALMO_DIR "/rete && cp -a %s/rete/. " PALMO_DIR "/rete/ || exit 1; fi",
             qd, qd, qd, qd, qd, qd);
    free(qd);
    if (run_cmd(cmd, NULL) != 0) log_msg("aggiornamento: copia di sistema/catalogo/rete non completa");
    /* 3. servizio di avvio in /etc/upstart: aggiornato solo se l'avvio diretto è attivo */
    char *out = NULL;
    int rc = run_cmd("/bin/sh " PALMO_DIR "/sistema/avvio-diretto.sh aggiorna", &out);
    log_msg("servizio di avvio: %s%s", out ? str_trim(out) : "", rc ? " (ERRORE)" : "");
    free(out);
    unlink("/var/local/palmo-crash");   /* contatore dei crash di avvio.sh: la nuova versione riparte da zero */
    run_cmd("sync", NULL);
    snprintf(msg, (size_t)msglen, _("MistOs %s installato. Riavvio di MistOs…"), ver);
    log_msg("aggiornato a %s", ver);
    return true;
}

int updater_check_apps(app_update_t *out, int max)
{
    store_installed_t *inst = malloc(sizeof(store_installed_t) * 64);
    if (!inst) return 0;
    int n = store_installed(inst, 64), m = 0;
    for (int i = 0; i < n && m < max; i++) {
        char tag[64];
        if (!store_latest_tag(inst[i].repo, tag, sizeof tag)) continue;
        if (!strcmp(tag, inst[i].tag)) continue;
        app_update_t *u = &out[m++];
        snprintf(u->repo, sizeof u->repo, "%s", inst[i].repo);
        snprintf(u->name, sizeof u->name, "%s", inst[i].name);
        snprintf(u->installed, sizeof u->installed, "%s", inst[i].tag);
        snprintf(u->latest, sizeof u->latest, "%s", tag);
    }
    free(inst);
    return m;
}
