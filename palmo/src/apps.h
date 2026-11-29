/* Palmo — elenco delle app: app di sistema, app Palmo (app.json) ed estensioni KUAL. */
#pragma once
#include <stdbool.h>

typedef enum {
    APP_SYSTEM,   /* schermata interna di Palmo (Store, Impostazioni, ...) */
    APP_NATIVE,   /* cartella in /mnt/us/palmo/apps con app.json */
    APP_KUAL,     /* estensione KUAL in /mnt/us/extensions */
} app_kind_t;

typedef struct {
    char *name;
    char *cmd;            /* comando di shell completo */
} app_action_t;

typedef struct app {
    char         id[64];
    char        *name;
    char        *version;
    char        *category;
    char        *icon;     /* percorso PNG o NULL (icona generata) */
    char        *dir;      /* cartella dell'app */
    char        *source;   /* "github:utente/repo" se installata dallo Store */
    app_kind_t   kind;
    app_action_t *actions; /* almeno 1 per NATIVE/KUAL */
    int          n_actions;
    bool         needs_x;  /* l'app richiede l'interfaccia X di Amazon */
    void       (*open_system)(void);
} app_t;

extern app_t *APPS;
extern int    N_APPS;

/* Registra le app di sistema (chiamare prima di apps_scan). */
void apps_register_system(const char *id, const char *name, const char *icon, void (*open)(void));
/* (Ri)legge app Palmo ed estensioni KUAL dal disco. */
void apps_scan(void);
app_t *apps_find(const char *id);

/* Categorie presenti, per le schede della home ("Tutte" è sempre la prima). */
int  apps_categories(const char **out, int max);

/* Nome da mostrare per una categoria (es. "KUAL" -> "Estensioni"), tradotto. */
const char *apps_category_label(const char *key);
