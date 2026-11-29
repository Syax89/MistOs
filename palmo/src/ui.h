/* Palmo — elementi comuni dell'interfaccia: font, stili, pagine, finestre di dialogo, lavori in background. */
#pragma once
#include "lvgl.h"
#include <stdbool.h>

/* Font (Amazon Ember dal sistema, oppure Montserrat incluso come ripiego) */
extern const lv_font_t *FONT_S, *FONT_M, *FONT_L, *FONT_XL, *FONT_TITLE;

void ui_init(void);

/* ---- Pagine con navigazione a pila ---- */
/* Crea una nuova pagina con intestazione (‹ Indietro + titolo) e la mostra.
 * Restituisce il contenitore del contenuto (colonna scorrevole). */
lv_obj_t *ui_page_push(const char *title);
void      ui_page_pop(void);            /* torna alla pagina precedente */
void      ui_page_home(void);
void      ui_page_drop(void);           /* toglie la pagina in cima senza mostrare la precedente (per ricostruirla) */           /* torna alla home chiudendo tutto */
lv_obj_t *ui_page_header(void);         /* intestazione della pagina corrente (per pulsanti extra) */
typedef void (*ui_page_cb)(void);
void      ui_page_on_show(ui_page_cb cb); /* richiamata quando la pagina corrente torna visibile */
void      ui_set_home(ui_page_cb on_show);  /* la schermata attiva diventa la home */

/* ---- Elementi ---- */
lv_obj_t *ui_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user);
lv_obj_t *ui_label(lv_obj_t *parent, const char *text, const lv_font_t *font);
/* nota di spiegazione sotto (o sopra) un gruppo: piccola, grigia, allineata ai titoli di sezione */
lv_obj_t *ui_footer(lv_obj_t *parent, const char *text);
lv_obj_t *ui_row(lv_obj_t *parent, const char *title, const char *subtitle, lv_event_cb_t cb, void *user);
lv_obj_t *ui_action_row(lv_obj_t *parent, const char *title, lv_event_cb_t cb, void *user); /* azione centrata (es. Rimuovi) */
lv_obj_t *ui_switch_row(lv_obj_t *parent, const char *title, const char *subtitle, bool on, lv_event_cb_t cb, void *user);
lv_obj_t *ui_section(lv_obj_t *parent, const char *title);   /* titoletto grigio sopra un gruppo */
lv_obj_t *ui_group(lv_obj_t *parent);                         /* scheda bianca arrotondata (stile iOS) */
lv_obj_t *ui_primary_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user);

/* Pagina con un elenco di opzioni (segno di spunta sulla corrente); scelta -> cb(indice) e torna indietro. */
typedef void (*ui_choice_cb)(int index);
void ui_choice(const char *title, const char *const *labels, int n, int current, ui_choice_cb cb);

/* Protezione dal doppio tocco: true per 0,4 s dopo un cambio di schermata o l'apertura di una
 * finestra. Righe e pulsanti di ui.c la applicano da soli; chi registra click propri la chiama. */
bool ui_tap_blocked(void);

/* ---- Finestre ---- */
void ui_toast(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
typedef void (*ui_confirm_cb)(bool ok, void *user);
void ui_confirm(const char *msg, const char *yes, const char *no, ui_confirm_cb cb, void *user);
typedef void (*ui_input_cb)(const char *text, void *user);   /* text NULL = annullato */
void ui_input(const char *title, const char *initial, bool password, ui_input_cb cb, void *user);
void ui_busy(const char *msg);   /* NULL per chiudere */

/* ---- Lavori in background (rete, installazioni) ----
 * work() gira in un thread separato e NON deve toccare LVGL;
 * done() viene chiamata poi sul thread dell'interfaccia. */
typedef void (*job_fn)(void *arg);
void job_run(const char *busy_msg, job_fn work, job_fn done, void *arg);
