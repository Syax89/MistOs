/* Palmo — informazioni e comandi di sistema. Usa sysfs e lipc (bus interno Amazon). */
#include "sys.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

#define BAT "/sys/class/power_supply/max77696-battery"

static int read_int(const char *path, int def)
{
    char *s = file_read(path, NULL);
    int v = s ? atoi(s) : def;
    free(s);
    return v;
}

int sys_battery_percent(void) { return read_int(BAT "/capacity", -1); }

bool sys_charging(void)
{
    char *s = file_read(BAT "/status", NULL);
    bool c = s && (strstr(s, "Charging") || strstr(s, "Full"));
    free(s);
    return c;
}

static int lipc_get_int(const char *pub, const char *prop, int def)
{
    char cmd[256], *out = NULL;
    snprintf(cmd, sizeof cmd, "lipc-get-prop %s %s", pub, prop);
    int v = (run_cmd(cmd, &out) == 0 && out) ? atoi(out) : def;
    free(out);
    return v;
}

static void lipc_set(const char *pub, const char *prop, const char *val)
{
    char *q = sh_quote(val);
    char cmd[512];
    snprintf(cmd, sizeof cmd, "lipc-set-prop %s %s %s", pub, prop, q);
    free(q);
    run_cmd(cmd, NULL);
}

bool sys_wifi_enabled(void) { return lipc_get_int("com.lab126.cmd", "wirelessEnable", 0) == 1; }

void sys_wifi_set_enabled(bool on)
{
    run_cmd(on ? "lipc-set-prop com.lab126.cmd wirelessEnable 1" : "lipc-set-prop com.lab126.cmd wirelessEnable 0", NULL);
}

/* Estrae il valore di "chiave = ..." da una riga dell'output di lipc-hash-prop. */
static bool hash_field(const char *line, const char *key, char *out, int len)
{
    const char *p = line;
    while (*p == ' ' || *p == '\t') p++;
    size_t k = strlen(key);
    if (strncmp(p, key, k) || strncmp(p + k, " = ", 3)) return false;
    p += k + 3;
    if (*p == '"' || *p == '(') {
        char end = (*p == '"') ? '"' : ')';
        p++;
        const char *e = strrchr(p, end);
        if (!e) e = p + strlen(p);
        snprintf(out, (size_t)len, "%.*s", (int)(e - p), p);
    } else {
        snprintf(out, (size_t)len, "%s", p);
    }
    return true;
}

/* Legge una hasharray (es. scanList) e chiama cb per ogni elemento. */
static int read_hash(const char *prop, wifi_net_t *out, int max)
{
    char cmd[128], *txt = NULL;
    snprintf(cmd, sizeof cmd, "lipc-hash-prop -n com.lab126.wifid %s", prop);
    if (run_cmd(cmd, &txt) != 0 || !txt) { free(txt); return 0; }
    int n = -1;
    char val[128];
    for (char *line = strtok(txt, "\n"); line; line = strtok(NULL, "\n")) {
        if (!strncmp(line, "Hash Index:", 11)) {
            if (n + 1 >= max) break;
            n++;
            memset(&out[n], 0, sizeof out[n]);
            continue;
        }
        if (n < 0) continue;
        wifi_net_t *w = &out[n];
        if (hash_field(line, "essid", val, sizeof val)) snprintf(w->essid, sizeof w->essid, "%s", val);
        else if (hash_field(line, "bssid", val, sizeof val)) snprintf(w->bssid, sizeof w->bssid, "%s", val);
        else if (hash_field(line, "signal", val, sizeof val)) w->signal = atoi(val);
        else if (hash_field(line, "signal_max", val, sizeof val)) w->signal_max = atoi(val);
        else if (hash_field(line, "secured", val, sizeof val)) w->secured = !strcmp(val, "yes");
        else if (hash_field(line, "known", val, sizeof val)) w->known = !strcmp(val, "yes");
        else if (hash_field(line, "connected", val, sizeof val)) w->connected = !strcmp(val, "yes");
        /* NB: il campo "psk" di profileData NON viene mai letto né mostrato */
    }
    free(txt);
    return n + 1;
}

bool sys_wifi_connected(char *essid, int len)
{
    wifi_net_t cur[2];
    char *st = NULL;
    run_cmd("lipc-get-prop com.lab126.wifid cmState", &st);
    bool conn = st && strstr(st, "CONNECTED");
    free(st);
    if (essid && len) {
        essid[0] = 0;
        if (conn && read_hash("currentEssid", cur, 2) > 0) snprintf(essid, (size_t)len, "%s", cur[0].essid);
    }
    return conn;
}

int sys_wifi_scan(wifi_net_t *out, int max)
{
    run_cmd("lipc-set-prop com.lab126.wifid scan ''", NULL);
    for (int i = 0; i < 20; i++) {           /* fino a 10 s */
        usleep(500000);
        char *s = NULL;
        run_cmd("lipc-get-prop com.lab126.wifid scanState", &s);
        bool idle = s && strstr(s, "idle");
        free(s);
        if (idle && i >= 3) break;
    }
    int n = read_hash("scanList", out, max);
    /* ordina per segnale decrescente, poi rimuove i doppioni (stessa rete su più AP) */
    for (int i = 0; i < n; i++)
        for (int k = i + 1; k < n; k++)
            if (out[k].signal > out[i].signal) { wifi_net_t t = out[i]; out[i] = out[k]; out[k] = t; }
    int m = 0;
    for (int i = 0; i < n; i++) {
        bool dup = !out[i].essid[0];
        for (int k = 0; k < m && !dup; k++) if (!strcmp(out[k].essid, out[i].essid)) dup = true;
        if (!dup) out[m++] = out[i];
    }
    return m;
}

/* Escape per i valori stringa della hasharray di lipc. */
static void hash_quote(char *dst, size_t len, const char *s)
{
    size_t w = 0;
    for (; *s && w + 3 < len; s++) {
        if (*s == '"' || *s == '\\') dst[w++] = '\\';
        dst[w++] = *s;
    }
    dst[w] = 0;
}

bool sys_wifi_connect(const char *essid, const char *psk)
{
    if (psk && *psk) {
        char e[200], p[200], hash[600];
        hash_quote(e, sizeof e, essid);
        hash_quote(p, sizeof p, psk);
        snprintf(hash, sizeof hash, "{essid = \"%s\", secured = \"yes\", psk = \"%s\", store_nw_user_pref = (0)}", e, p);
        /* passato su stdin, così la password non compare nella lista dei processi */
        FILE *f = popen("lipc-hash-prop com.lab126.wifid createProfile >/dev/null 2>&1", "w");
        if (!f) return false;
        fputs(hash, f);
        pclose(f);
        memset(hash, 0, sizeof hash);
        memset(p, 0, sizeof p);
    }
    lipc_set("com.lab126.wifid", "cmConnect", essid);
    for (int i = 0; i < 30; i++) {            /* fino a 15 s */
        usleep(500000);
        char cur[96];
        if (sys_wifi_connected(cur, sizeof cur) && !strcmp(cur, essid)) return true;
    }
    return false;
}

bool sys_wifi_forget(const char *essid)
{
    lipc_set("com.lab126.wifid", "deleteProfile", essid);
    return true;
}

int  sys_light_get(void)      { return lipc_get_int("com.lab126.powerd", "flIntensity", 0); }

void sys_light_set(int level)
{
    char v[16];
    snprintf(v, sizeof v, "%d", level < 0 ? 0 : level > 24 ? 24 : level);
    lipc_set("com.lab126.powerd", "flIntensity", v);
}

/* prima di spegnere riprende i processi Amazon messi in pausa: lo spegnimento ne interroga alcuni
 * (es. blanket per la schermata finale) e resterebbe bloccato ad aspettarli */
#define RIPRENDI "killall -CONT awesome blanket cvm KPPMainApp webreader kfxreader kfxview mesquite JunoStatusBarDriver pillowd 2>/dev/null; "
void sys_reboot(void)   { sync(); run_cmd("(" RIPRENDI "sleep 1; reboot) >/dev/null 2>&1 &", NULL); }
void sys_poweroff(void) { sync(); run_cmd("(" RIPRENDI "sleep 1; poweroff) >/dev/null 2>&1 &", NULL); }

bool sys_boot_mode(void) { const char *m = getenv("PALMO_MODALITA"); return m && !strcmp(m, "avvio"); }

int sys_free_mb(void)
{
    struct statvfs s;
    if (statvfs("/mnt/us", &s) != 0) return -1;
    return (int)((unsigned long long)s.f_bavail * s.f_frsize / (1024 * 1024));
}

void sys_model(char *out, int len) { snprintf(out, (size_t)len, "Kindle Paperwhite 3 (7ª gen.)"); }

void sys_firmware(char *out, int len)
{
    char *s = file_read("/etc/prettyversion.txt", NULL);
    snprintf(out, (size_t)len, "%s", s ? str_trim(s) : "?");
    free(s);
}
