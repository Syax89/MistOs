/* Palmo — avvio delle app esterne (app Palmo, estensioni KUAL, KOReader). */
#pragma once
#include "apps.h"

/* Avvia l'azione n dell'app e attende che termini (o che l'utente faccia il gesto home).
 * Durante l'esecuzione Palmo non disegna e non legge il touch. */
void launcher_run(app_t *a, int action);
/* Avvia un comando di shell arbitrario come app a schermo intero. */
void launcher_run_cmd(const char *title, const char *cmd, bool needs_x);
