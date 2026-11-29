/* Palmo — funzioni di utilità (file, comandi, stringhe). */
#pragma once
#include <stdbool.h>
#include <stddef.h>

#define PALMO_DIR      "/mnt/us/palmo"
#define PALMO_APPS     PALMO_DIR "/apps"
#define PALMO_STATO    PALMO_DIR "/stato"
#define PALMO_TMP      PALMO_DIR "/tmp"
#define PALMO_CONFIG   PALMO_DIR "/config.json"
/* repository GitHub delle release di Palmo (Impostazioni › Aggiornamenti e Store per cambiarlo) */
#define PALMO_REPO     "Syax89/MistOs"
#define KUAL_EXT_DIR   "/mnt/us/extensions"

char  *file_read(const char *path, size_t *len);          /* malloc, terminata da \0 */
bool   file_write(const char *path, const char *data);     /* scrittura atomica (tmp + rename) */
bool   file_exists(const char *path);
bool   dir_exists(const char *path);
bool   mkdir_p(const char *path);
bool   rm_rf(const char *path);

/* Esegue un comando di shell; restituisce il codice di uscita e (se out != NULL) l'output (malloc). */
int    run_cmd(const char *cmd, char **out);
/* Come run_cmd ma con argomenti senza passare dalla shell (sicuro con nomi arbitrari). */
int    run_argv(char *const argv[], char **out);

/* Quota una stringa per la shell: 'abc' -> "'abc'" (malloc). */
char  *sh_quote(const char *s);

char  *str_trim(char *s);
char  *xstrdup(const char *s);
bool   str_ends_with(const char *s, const char *suffix);
bool   str_icontains(const char *hay, const char *needle);
/* Confronto di versioni tipo "v1.2.10" vs "1.3" -> <0, 0, >0 */
int    version_cmp(const char *a, const char *b);

void   log_msg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
