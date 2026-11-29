/* Palmo — Store: In evidenza (catalogo), Cerca su GitHub, Aggiungi repository, Installate. */
#include "screens.h"
#include "lingua.h"
#include "store.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXI 40

static store_item_t items[MAXI];
static int n_items;
static char err[256], query[128], msg[300];
static lv_obj_t *list;              /* contenitore dei risultati della pagina corrente */
static store_item_t detail;         /* app aperta nella scheda dettaglio */

static void list_deleted(lv_event_t *e) { list = NULL; }

static void detail_open(const store_item_t *it);

static void item_click(lv_event_t *e) { detail_open(lv_event_get_user_data(e)); }

static void fill_list(const char *empty_msg)
{
    if (!list) return;
    lv_obj_clean(list);
    store_installed_t *all = malloc(sizeof(store_installed_t) * 64);   /* letto una volta sola */
    int n_inst = all ? store_installed(all, 64) : 0;
    for (int i = 0; i < n_items; i++) {
        store_item_t *it = &items[i];
        char sub[600], title[160];
        bool inst = store_present_in(it, all, n_inst);
        snprintf(title, sizeof title, "%s%s", it->name, inst ? "  " LV_SYMBOL_OK : "");
        if (it->stars) snprintf(sub, sizeof sub, "%s\n★ %d · %s", it->desc[0] ? it->desc : _("Nessuna descrizione"), it->stars, it->repo);
        else snprintf(sub, sizeof sub, "%s\n%s", it->desc[0] ? it->desc : _("Nessuna descrizione"), it->repo);
        ui_row(list, title, sub, item_click, it);
    }
    free(all);
    if (!n_items) ui_row(list, empty_msg && *empty_msg ? empty_msg : _("Nessun risultato"), NULL, NULL, NULL);
}

/* ------------------------------------------------------------- In evidenza */
static void catalog_work(void *a) { err[0] = 0; n_items = store_catalog(items, MAXI, err, sizeof err); }
static void catalog_done(void *a) { fill_list(err); }

static void open_catalog(lv_event_t *e)
{
    lv_obj_t *c = ui_page_push(_("In evidenza"));
    ui_footer(c, _("App per Kindle selezionate e verificate."));
    list = ui_group(c);
    lv_obj_add_event_cb(list, list_deleted, LV_EVENT_DELETE, NULL);
    n_items = 0;
    job_run(_("Carico il catalogo"), catalog_work, catalog_done, NULL);
}

/* -------------------------------------------------------------------- Cerca */
static void search_work(void *a) { err[0] = 0; n_items = store_search(query, items, MAXI, err, sizeof err); }
static void search_done(void *a) { fill_list(err); }

static void query_entered(const char *t, void *u)
{
    if (!t || !*t) return;
    snprintf(query, sizeof query, "%s", t);
    char title[160];
    snprintf(title, sizeof title, "«%s»", query);
    lv_obj_t *c = ui_page_push(title);
    ui_footer(c, _("Risultati da GitHub (solo progetti per Kindle). Verifica sempre l'autore prima di installare."));
    list = ui_group(c);
    lv_obj_add_event_cb(list, list_deleted, LV_EVENT_DELETE, NULL);
    n_items = 0;
    job_run(_("Cerco su GitHub"), search_work, search_done, NULL);
}

static void open_search(lv_event_t *e) { ui_input(_("Cerca app per Kindle"), query, false, query_entered, NULL); }

/* ---------------------------------------------------------- Aggiungi repo */
static bool lookup_ok;
static void lookup_work(void *a) { err[0] = 0; lookup_ok = store_lookup(query, &detail, err, sizeof err); }
static void lookup_done(void *a) { if (lookup_ok) detail_open(&detail); else ui_toast("%s", err); }

static void repo_entered(const char *t, void *u)
{
    if (!t || !*t) return;
    snprintf(query, sizeof query, "%s", t);
    job_run(_("Cerco il repository"), lookup_work, lookup_done, NULL);
}

static void open_add(lv_event_t *e) { ui_input(_("Repository (utente/nome)"), "", false, repo_entered, NULL); }

/* --------------------------------------------------------------- Installate */
static store_installed_t inst[64];
static int n_inst;

static void inst_click(lv_event_t *e)
{
    store_installed_t *s = lv_event_get_user_data(e);
    memset(&detail, 0, sizeof detail);
    snprintf(detail.repo, sizeof detail.repo, "%s", s->repo);
    snprintf(detail.name, sizeof detail.name, "%s", s->name);
    /* se è nel catalogo, ne riprende nome e descrizione */
    char e2[64];
    int n = store_catalog_local(items, MAXI, e2, sizeof e2);
    for (int i = 0; i < n; i++)
        if (!strcasecmp(items[i].repo, s->repo)) { detail = items[i]; break; }
    detail_open(&detail);
}

static void open_installed(lv_event_t *e)
{
    lv_obj_t *c = ui_page_push(_("Installate"));
    lv_obj_t *g = ui_group(c);
    n_inst = store_installed(inst, 64);
    for (int i = 0; i < n_inst; i++) {
        char sub[200];
        snprintf(sub, sizeof sub, "%s · %s", inst[i].tag, inst[i].repo);
        ui_row(g, inst[i].name, sub, inst_click, &inst[i]);
    }
    if (!n_inst) ui_row(g, _("Nessuna app installata dallo Store"), NULL, NULL, NULL);
}

/* ---------------------------------------------------------------- dettaglio */
static bool op_ok;
static void install_work(void *a) { op_ok = store_install(detail.repo, msg, sizeof msg); }
static void uninstall_work(void *a) { op_ok = store_uninstall(detail.repo, msg, sizeof msg); }
static void op_done(void *a)
{
    ui_toast("%s", msg);
    if (op_ok) { ui_page_pop(); }
}

static void install_confirm(bool ok, void *u)
{
    if (ok) job_run(_("Download e installazione"), install_work, op_done, NULL);
}

static void install_click(lv_event_t *e)
{
    if (!store_is_installed(detail.repo, NULL) && store_present(&detail)) {
        /* installata a mano (es. una versione di prova di KOReader): non sovrascriverla senza chiedere */
        char m[300];
        snprintf(m, sizeof m, _("«%s» è già sul Kindle, installata a mano. Sostituirla con l'ultima versione?"), detail.name);
        ui_confirm(m, _("Reinstalla"), _("Annulla"), install_confirm, NULL);
        return;
    }
    if (detail.from_catalog) { install_confirm(true, NULL); return; }
    char m[400];
    snprintf(m, sizeof m, _("«%s» non fa parte del catalogo verificato. Le app hanno accesso completo al Kindle: installa solo se ti fidi di %s."), detail.name, detail.repo);
    ui_confirm(m, _("Installa"), _("Annulla"), install_confirm, NULL);
}

static void uninstall_confirm(bool ok, void *u) { if (ok) job_run(_("Rimozione"), uninstall_work, op_done, NULL); }
static void uninstall_click(lv_event_t *e)
{
    char m[300];
    snprintf(m, sizeof m, _("Rimuovere «%s» dal Kindle?"), detail.name);
    ui_confirm(m, _("Rimuovi"), _("Annulla"), uninstall_confirm, NULL);
}

static void detail_open(const store_item_t *it)
{
    if (it != &detail) detail = *it;
    lv_obj_t *c = ui_page_push(detail.name);
    store_installed_t s;
    bool inst_now = store_is_installed(detail.repo, &s);
    bool a_mano = !inst_now && store_present(&detail);   /* già sul Kindle, installata senza lo Store */
    ui_primary_button(c, inst_now ? trs(LV_SYMBOL_REFRESH "  ", "Aggiorna")
                       : a_mano ? trs(LV_SYMBOL_REFRESH "  ", "Reinstalla")
                       : trs(LV_SYMBOL_DOWNLOAD "  ", "Installa"), install_click, NULL);
    lv_obj_t *g = ui_group(c);
    ui_row(g, _("Descrizione"), detail.desc[0] ? detail.desc : "—", NULL, NULL);
    ui_row(g, _("Repository"), detail.repo, NULL, NULL);
    if (detail.stars) { char st[32]; snprintf(st, sizeof st, "★ %d", detail.stars); ui_row(g, _("Stelle"), st, NULL, NULL); }
    ui_row(g, _("Origine"), detail.from_catalog ? _("Catalogo verificato di MistOs") : _("GitHub (non verificata)"), NULL, NULL);
    if (a_mano) ui_row(g, _("Stato"), _("Già sul Kindle (installata a mano)"), NULL, NULL);
    if (inst_now) {
        ui_row(g, _("Versione installata"), s.tag, NULL, NULL);
        ui_section(c, NULL);
        lv_obj_t *g2 = ui_group(c);
        ui_action_row(g2, _("Rimuovi app"), uninstall_click, NULL);
    }
}

/* -------------------------------------------------------------------- home */
void screen_store(void)
{
    lv_obj_t *c = ui_page_push(_("Store"));
    lv_obj_t *g = ui_group(c);
    ui_row(g, _("In evidenza"), _("App per Kindle selezionate"), open_catalog, NULL);
    ui_row(g, _("Cerca su GitHub"), _("Estensioni KUAL e app per Kindle"), open_search, NULL);
    ui_row(g, _("Aggiungi un repository"), _("Scrivi utente/nome di un progetto GitHub"), open_add, NULL);
    ui_section(c, _("SUL TUO KINDLE"));
    lv_obj_t *g2 = ui_group(c);
    ui_row(g2, _("Installate"), _("Aggiorna o rimuovi le app dello Store"), open_installed, NULL);
}
