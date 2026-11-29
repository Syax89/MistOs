/* Palmo — traduzioni (vedi lingua.h). */
#include "lingua.h"
#include "config.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINGUE_DIR PALMO_DIR "/sistema/lingue"

typedef struct { char *k, *v; } voce_t;
static voce_t *voci;
static int     n_voci;
static char    code[8] = "it";

static const lingua_t tutte[] = {
    { "it", "Italiano" }, { "en", "English" }, { "de", "Deutsch" },
    { "fr", "Français" }, { "es", "Español" }, { "pt", "Português" },
};

static int cmp_voce(const void *a, const void *b) { return strcmp(((const voce_t *)a)->k, ((const voce_t *)b)->k); }

static void unescape(char *s)
{
    char *o = s;
    for (; *s; s++) {
        if (*s == '\\' && s[1] == 'n') { *o++ = '\n'; s++; }
        else if (*s == '\\' && s[1] == 't') { *o++ = '\t'; s++; }
        else if (*s == '\\' && s[1] == '\\') { *o++ = '\\'; s++; }
        else *o++ = *s;
    }
    *o = 0;
}

/* sequenza delle conversioni printf ("%d", "%s"… ; "%%" ignorato) */
static void conv(const char *s, char *out, size_t n)
{
    size_t k = 0;
    for (; *s && k + 1 < n; s++) {
        if (*s != '%') continue;
        s++;
        if (*s == '%') continue;
        while (*s && strchr("0123456789.-+ #lhzj*", *s)) s++;
        if (!*s) break;
        out[k++] = *s;
    }
    out[k] = 0;
}

static bool exists(const char *c)
{
    char p[160];
    snprintf(p, sizeof p, LINGUE_DIR "/%s.txt", c);
    return file_exists(p);
}

void lingua_init(void)
{
    const char *c = config_get("lingua", "it");
    snprintf(code, sizeof code, "%s", c);
    if (!strcmp(code, "it") || !exists(code)) { snprintf(code, sizeof code, "it"); return; }
    char p[160];
    snprintf(p, sizeof p, LINGUE_DIR "/%s.txt", code);
    FILE *f = fopen(p, "r");
    if (!f) { snprintf(code, sizeof code, "it"); return; }
    char line[2048];
    int cap = 0, scartate = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#') continue;
        char *tab = strchr(line, '\t');
        if (!tab || !tab[1]) continue;
        *tab = 0;
        char *k = strdup(line), *v = strdup(tab + 1);
        if (!k || !v) { free(k); free(v); break; }
        unescape(k); unescape(v);
        char ck[32], cv[32];
        conv(k, ck, sizeof ck); conv(v, cv, sizeof cv);
        if (strcmp(ck, cv)) { scartate++; free(k); free(v); continue; }
        if (n_voci == cap) {
            cap = cap ? cap * 2 : 256;
            voce_t *nv = realloc(voci, (size_t)cap * sizeof *voci);
            if (!nv) { free(k); free(v); break; }
            voci = nv;
        }
        voci[n_voci].k = k; voci[n_voci].v = v; n_voci++;
    }
    fclose(f);
    qsort(voci, (size_t)n_voci, sizeof *voci, cmp_voce);
    log_msg("lingua %s: %d testi%s", code, n_voci, scartate ? " (alcuni scartati: segnaposto diversi)" : "");
    if (scartate) log_msg("lingua %s: %d traduzioni scartate", code, scartate);
}

const char *tr(const char *it)
{
    if (!n_voci || !it) return it;
    voce_t key = { (char *)it, NULL };
    voce_t *r = bsearch(&key, voci, (size_t)n_voci, sizeof *voci, cmp_voce);
    return r ? r->v : it;
}

const char *lingua_attuale(void) { return code; }

const lingua_t *lingue_disponibili(int *n)
{
    static lingua_t out[sizeof tutte / sizeof *tutte];
    int k = 0;
    for (size_t i = 0; i < sizeof tutte / sizeof *tutte; i++)
        if (i == 0 || exists(tutte[i].code)) out[k++] = tutte[i];
    *n = k;
    return out;
}

const char *trs(const char *prefix, const char *it)
{
    static char buf[8][320];
    static int k;
    char *b = buf[k++ & 7];
    snprintf(b, sizeof buf[0], "%s%s", prefix, tr(it));
    return b;
}

/* categorie: nei dati restano in italiano (sono chiavi), si traducono solo quando vengono mostrate */
static const char *const categorie[] __attribute__((unused)) = { N_("Tutte"), N_("Sistema"), N_("App"), N_("Lettura"), N_("Strumenti"), N_("Giochi"), N_("Rete") };
