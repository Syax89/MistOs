/* Palmo — aggiornamento interno (A/B con ripristino automatico) e aggiornamento delle app.
 * Formato della release: vedi docs/AGGIORNAMENTI.md. Le funzioni "blocking" vanno usate in job_run(). */
#pragma once
#include <stdbool.h>

#define PALMO_RESTART_CODE 42     /* codice di uscita: "riavviami" (gestito dagli script di avvio) */

typedef struct {
    bool available;
    char version[32];
    char notes[1024];
} update_info_t;

bool updater_available(void);                       /* dal risultato dell'ultimo controllo (non blocca) */
bool updater_check(update_info_t *out, char *err, int errlen);          /* blocking */
bool updater_install(char *msg, int msglen);                            /* blocking */
const char *updater_current(void);                  /* versione in esecuzione */

typedef struct { char repo[128]; char name[96]; char installed[64]; char latest[64]; } app_update_t;
int  updater_check_apps(app_update_t *out, int max);                    /* blocking */
