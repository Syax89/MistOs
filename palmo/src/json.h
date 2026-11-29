/* Palmo — parser JSON minimale (DOM). Basta per app.json, menu KUAL, catalogo e API GitHub. */
#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ } jtype_t;

typedef struct json {
    jtype_t type;
    char   *key;            /* nome del campo se figlio di un oggetto */
    char   *str;            /* J_STR */
    double  num;            /* J_NUM, J_BOOL */
    struct json *child;     /* J_ARR, J_OBJ: primo figlio */
    struct json *next;      /* fratello successivo */
} json_t;

json_t     *json_parse(const char *text);          /* NULL se non valido */
json_t     *json_parse_file(const char *path);
void        json_free(json_t *j);

json_t     *json_get(const json_t *obj, const char *key);
const char *json_str(const json_t *obj, const char *key, const char *def);
double      json_num(const json_t *obj, const char *key, double def);
bool        json_bool(const json_t *obj, const char *key, bool def);
size_t      json_len(const json_t *arr);
#define json_each(it, arr) for (json_t *it = (arr) ? (arr)->child : NULL; it; it = it->next)

/* Scrittura: piccolo builder di stringhe JSON */
typedef struct { char *buf; size_t len, cap; } jbuf_t;
void jb_raw(jbuf_t *b, const char *s);
void jb_str(jbuf_t *b, const char *s);   /* stringa quotata ed escapata */
