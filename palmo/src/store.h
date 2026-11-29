/* Palmo — motore dello Store: catalogo, ricerca GitHub, installazione, aggiornamento, rimozione.
 * Tutte le funzioni che usano la rete sono BLOCCANTI: chiamarle da job_run(). */
#pragma once
#include <stdbool.h>

typedef struct {
    char repo[128];          /* "utente/nome" */
    char name[96];
    char desc[512];
    char category[48];
    int  stars;
    bool from_catalog;       /* presente nel catalogo curato di Palmo */
    char detect[160];        /* catalogo "rileva": percorso che indica l'app già presente (installata a mano) */
} store_item_t;

typedef struct {
    char repo[128];
    char name[96];
    char tag[64];            /* versione installata */
    char kind[16];           /* "palmo" | "kual" | "radice" */
    char paths[8][256];      /* cosa è stato installato (per la rimozione) */
    int  n_paths;
} store_installed_t;

/* L'app è sul Kindle: installata dallo Store oppure presente nel percorso "rileva" del catalogo. */
bool store_present(const store_item_t *it);
/* come store_present, con l'elenco delle installate già letto (per gli elenchi lunghi) */
bool store_present_in(const store_item_t *it, const store_installed_t *inst, int n);

/* Catalogo curato (rete, con copia locale di ripiego). */
int  store_catalog(store_item_t *out, int max, char *err, int errlen);
/* Solo la copia locale (cache o catalogo incluso), senza rete. */
int  store_catalog_local(store_item_t *out, int max, char *err, int errlen);
/* Ricerca su GitHub (nome, descrizione, argomenti). */
int  store_search(const char *query, store_item_t *out, int max, char *err, int errlen);
/* Dettagli di un repo inserito a mano ("utente/nome" o URL github.com). */
bool store_lookup(const char *repo_or_url, store_item_t *out, char *err, int errlen);

/* Installa (o aggiorna) l'ultima release adatta a questo Kindle. */
bool store_install(const char *repo, char *msg, int msglen);
bool store_uninstall(const char *repo, char *msg, int msglen);

int  store_installed(store_installed_t *out, int max);
bool store_is_installed(const char *repo, store_installed_t *out);
/* Ultimo tag pubblicato (per gli aggiornamenti); false se non raggiungibile. */
bool store_latest_tag(const char *repo, char *tag, int len);

/* Scarica un URL in un file (curl). Usato anche dall'updater. */
bool net_download(const char *url, const char *dest, char *err, int errlen);
/* GET su api.github.com; restituisce il corpo (malloc) o NULL. */
char *github_api(const char *path, char *err, int errlen);
