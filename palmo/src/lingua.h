/* Palmo — traduzioni dell'interfaccia.
 * I testi nel codice sono in italiano e passano da _("..."). Le altre lingue stanno in
 * sistema/lingue/<codice>.txt, una riga per testo:   testo italiano<TAB>traduzione
 * (\n e \t scritti così). Una traduzione con segnaposto (%d, %s…) diversi dall'originale viene
 * scartata: un errore nel file non può mai far chiudere Palmo. Testi mancanti restano in italiano. */
#pragma once

void        lingua_init(void);              /* legge la lingua da config.json ("lingua") */
const char *tr(const char *it);
#define _(s) tr(s)
const char *lingua_attuale(void);           /* codice, es. "it" */

typedef struct { const char *code, *name; } lingua_t;
const lingua_t *lingue_disponibili(int *n); /* italiano + i file presenti */

/* Segna un testo da tradurre senza tradurlo subito (tabelle statiche); tradurre poi con _(). */
#define N_(s) (s)

/* Simbolo + testo tradotto (es. trs(LV_SYMBOL_OK "  ", "Fatto")). Buffer a rotazione: valido
 * fino a 8 chiamate successive, va bene per passarlo subito a LVGL (che copia il testo). */
const char *trs(const char *prefix, const char *it);
