/* Palmo — parser JSON minimale. */
#include "json.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const char *p; int depth; } pstate_t;

static json_t *parse_value(pstate_t *s);

static void skip_ws(pstate_t *s) { while (isspace((unsigned char)*s->p)) s->p++; }

static json_t *node(jtype_t t)
{
    json_t *j = calloc(1, sizeof *j);
    if (j) j->type = t;
    return j;
}

static void put_utf8(char **w, unsigned cp)
{
    char *o = *w;
    if (cp < 0x80) *o++ = (char)cp;
    else if (cp < 0x800) { *o++ = (char)(0xC0 | cp >> 6); *o++ = (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { *o++ = (char)(0xE0 | cp >> 12); *o++ = (char)(0x80 | ((cp >> 6) & 0x3F)); *o++ = (char)(0x80 | (cp & 0x3F)); }
    else { *o++ = (char)(0xF0 | cp >> 18); *o++ = (char)(0x80 | ((cp >> 12) & 0x3F)); *o++ = (char)(0x80 | ((cp >> 6) & 0x3F)); *o++ = (char)(0x80 | (cp & 0x3F)); }
    *w = o;
}

static char *parse_string(pstate_t *s)
{
    if (*s->p != '"') return NULL;
    const char *start = ++s->p;
    size_t maxlen = 0;
    for (const char *q = start; *q && *q != '"'; q++) { if (*q == '\\' && q[1]) q++; maxlen++; }
    char *out = malloc(maxlen * 4 + 1), *w = out;
    if (!out) return NULL;
    while (*s->p && *s->p != '"') {
        char c = *s->p++;
        if (c != '\\') { *w++ = c; continue; }
        c = *s->p++;
        switch (c) {
        case 'n': *w++ = '\n'; break;
        case 't': *w++ = '\t'; break;
        case 'r': *w++ = '\r'; break;
        case 'b': *w++ = '\b'; break;
        case 'f': *w++ = '\f'; break;
        case 'u': {
            unsigned cp = 0;
            if (sscanf(s->p, "%4x", &cp) != 1) { free(out); return NULL; }
            s->p += 4;
            if (cp >= 0xD800 && cp <= 0xDBFF && s->p[0] == '\\' && s->p[1] == 'u') {
                unsigned lo = 0;
                if (sscanf(s->p + 2, "%4x", &lo) == 1 && lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    s->p += 6;
                }
            }
            put_utf8(&w, cp);
            break;
        }
        case 0: free(out); return NULL;
        default: *w++ = c;
        }
    }
    if (*s->p != '"') { free(out); return NULL; }
    s->p++;
    *w = 0;
    return out;
}

static json_t *parse_container(pstate_t *s, bool obj)
{
    if (++s->depth > 64) return NULL;
    json_t *j = node(obj ? J_OBJ : J_ARR), *last = NULL;
    if (!j) return NULL;
    s->p++;
    skip_ws(s);
    if (*s->p == (obj ? '}' : ']')) { s->p++; s->depth--; return j; }
    for (;;) {
        char *key = NULL;
        skip_ws(s);
        if (obj) {
            key = parse_string(s);
            skip_ws(s);
            if (!key || *s->p != ':') { free(key); json_free(j); return NULL; }
            s->p++;
        }
        json_t *v = parse_value(s);
        if (!v) { free(key); json_free(j); return NULL; }
        v->key = key;
        if (last) last->next = v; else j->child = v;
        last = v;
        skip_ws(s);
        if (*s->p == ',') { s->p++; continue; }
        if (*s->p == (obj ? '}' : ']')) { s->p++; break; }
        json_free(j);
        return NULL;
    }
    s->depth--;
    return j;
}

static json_t *parse_value(pstate_t *s)
{
    skip_ws(s);
    const char *p = s->p;
    if (*p == '{') return parse_container(s, true);
    if (*p == '[') return parse_container(s, false);
    if (*p == '"') {
        char *str = parse_string(s);
        if (!str) return NULL;
        json_t *j = node(J_STR);
        if (!j) { free(str); return NULL; }
        j->str = str;
        return j;
    }
    if (!strncmp(p, "true", 4))  { s->p += 4; json_t *j = node(J_BOOL); if (j) j->num = 1; return j; }
    if (!strncmp(p, "false", 5)) { s->p += 5; return node(J_BOOL); }
    if (!strncmp(p, "null", 4))  { s->p += 4; return node(J_NULL); }
    if (*p == '-' || isdigit((unsigned char)*p)) {
        char *end;
        double d = strtod(p, &end);
        if (end == p) return NULL;
        s->p = end;
        json_t *j = node(J_NUM);
        if (j) j->num = d;
        return j;
    }
    return NULL;
}

json_t *json_parse(const char *text)
{
    if (!text) return NULL;
    pstate_t s = { text, 0 };
    if (!strncmp(s.p, "\xEF\xBB\xBF", 3)) s.p += 3;   /* BOM */
    json_t *j = parse_value(&s);
    return j;
}

json_t *json_parse_file(const char *path)
{
    char *t = file_read(path, NULL);
    json_t *j = json_parse(t);
    free(t);
    return j;
}

void json_free(json_t *j)
{
    while (j) {
        json_t *n = j->next;
        json_free(j->child);
        free(j->key);
        free(j->str);
        free(j);
        j = n;
    }
}

json_t *json_get(const json_t *o, const char *key)
{
    if (!o || o->type != J_OBJ) return NULL;
    for (json_t *c = o->child; c; c = c->next)
        if (c->key && !strcmp(c->key, key)) return c;
    return NULL;
}

const char *json_str(const json_t *o, const char *key, const char *def)
{
    json_t *v = json_get(o, key);
    return (v && v->type == J_STR) ? v->str : def;
}

double json_num(const json_t *o, const char *key, double def)
{
    json_t *v = json_get(o, key);
    return (v && (v->type == J_NUM || v->type == J_BOOL)) ? v->num : def;
}

bool json_bool(const json_t *o, const char *key, bool def)
{
    json_t *v = json_get(o, key);
    if (!v) return def;
    if (v->type == J_BOOL || v->type == J_NUM) return v->num != 0;
    if (v->type == J_STR) return !strcmp(v->str, "true") || !strcmp(v->str, "1");
    return def;
}

size_t json_len(const json_t *a)
{
    size_t n = 0;
    if (a) for (json_t *c = a->child; c; c = c->next) n++;
    return n;
}

void jb_raw(jbuf_t *b, const char *s)
{
    size_t n = strlen(s);
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap : 256;
        while (nc < b->len + n + 1) nc *= 2;
        char *nb = realloc(b->buf, nc);
        if (!nb) return;
        b->buf = nb;
        b->cap = nc;
    }
    memcpy(b->buf + b->len, s, n + 1);
    b->len += n;
}

void jb_str(jbuf_t *b, const char *s)
{
    jb_raw(b, "\"");
    char tmp[8];
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        if (*p == '"' || *p == '\\') { tmp[0] = '\\'; tmp[1] = (char)*p; tmp[2] = 0; }
        else if (*p == '\n') strcpy(tmp, "\\n");
        else if (*p < 0x20) snprintf(tmp, sizeof tmp, "\\u%04x", *p);
        else { tmp[0] = (char)*p; tmp[1] = 0; }
        jb_raw(b, tmp);
    }
    jb_raw(b, "\"");
}
