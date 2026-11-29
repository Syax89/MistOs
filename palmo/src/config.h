/* Palmo — impostazioni persistenti in /mnt/us/palmo/config.json.
 * Chiavi usate:
 *   repo_palmo       repo GitHub da cui arrivano gli aggiornamenti di Palmo (es. "utente/palmo")
 *   canale           "stabile" (solo release) o "beta" (anche pre-release)
 *   catalogo_url     URL del catalogo dello Store (JSON)
 *   github_token     token personale facoltativo (alza il limite di 60 richieste/ora)
 *   app_auto         "1" = aggiorna automaticamente le app installate
 */
#pragma once
#include <stdbool.h>

const char *config_get(const char *key, const char *def);
void        config_set(const char *key, const char *value);
bool        config_bool(const char *key, bool def);
