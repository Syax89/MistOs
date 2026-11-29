/* Palmo — schermate di una singola app: menu azioni (KUAL) e scheda informazioni. */
#include "screens.h"
#include "lingua.h"
#include "launcher.h"
#include "store.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Le app vengono riscandite quando si torna alla home, quindi qui si usa una copia dell'id. */
static char cur_id[64];
static int  cur_action[64];

static app_t *current(void) { return apps_find(cur_id); }

static void action_click(lv_event_t *e)
{
    int *idx = lv_event_get_user_data(e);
    app_t *a = current();
    if (a) launcher_run(a, *idx);
}

void screen_app_actions(app_t *a)
{
    snprintf(cur_id, sizeof cur_id, "%s", a->id);
    lv_obj_t *c = ui_page_push(a->name);
    ui_section(c, _("AZIONI"));
    lv_obj_t *g = ui_group(c);
    for (int i = 0; i < a->n_actions && i < 64; i++) {
        cur_action[i] = i;
        ui_row(g, a->actions[i].name, NULL, action_click, &cur_action[i]);
    }
    ui_footer(c, _("Per tornare a MistOs chiudi l'app dal suo menu (KOReader: Menu › Esci). Le app che non bloccano il touch si chiudono anche tenendo premuto l'angolo in alto a sinistra."));
}

/* ------------------------------------------------------------- scheda info */
static char cur_repo[128];

static void uninstall_work(void *arg)
{
    char *msg = arg;
    store_uninstall(cur_repo, msg, 256);
}

static void uninstall_done(void *arg)
{
    ui_toast("%s", (char *)arg);
    free(arg);
    ui_page_home();
}

static void uninstall_confirmed(bool ok, void *u)
{
    if (ok) job_run(_("Rimozione in corso"), uninstall_work, uninstall_done, calloc(1, 256));
}

static void uninstall_click(lv_event_t *e)
{
    app_t *a = current();
    char msg[300];
    snprintf(msg, sizeof msg, _("Rimuovere «%s»? I file dell'app verranno cancellati."), a ? a->name : cur_repo);
    ui_confirm(msg, _("Rimuovi"), _("Annulla"), uninstall_confirmed, NULL);
}

static void update_work(void *arg) { store_install(cur_repo, arg, 256); }
static void update_done(void *arg) { ui_toast("%s", (char *)arg); free(arg); ui_page_home(); }
static void update_click(lv_event_t *e) { job_run(_("Aggiornamento in corso"), update_work, update_done, calloc(1, 256)); }

static void open_click(lv_event_t *e)
{
    app_t *a = current();
    if (!a) return;
    if (a->kind == APP_SYSTEM) a->open_system();
    else if (a->n_actions == 1) launcher_run(a, 0);
    else screen_app_actions(a);
}

void screen_app_info(app_t *a)
{
    snprintf(cur_id, sizeof cur_id, "%s", a->id);
    cur_repo[0] = 0;
    lv_obj_t *c = ui_page_push(a->name);
    ui_primary_button(c, _("Apri"), open_click, NULL);

    ui_section(c, _("INFORMAZIONI"));
    lv_obj_t *g = ui_group(c);
    const char *kind = a->kind == APP_SYSTEM ? _("App di sistema") : a->kind == APP_NATIVE ? _("App MistOs") : _("Estensione KUAL");
    ui_row(g, _("Tipo"), kind, NULL, NULL);
    ui_row(g, _("Categoria"), apps_category_label(a->category), NULL, NULL);
    if (a->version && *a->version) ui_row(g, _("Versione"), a->version, NULL, NULL);
    if (a->dir) ui_row(g, _("Cartella"), a->dir, NULL, NULL);


    /* è stata installata dallo Store? cerca il repo che possiede questa cartella */
    store_installed_t inst[64];
    int n = store_installed(inst, 64);
    for (int i = 0; i < n && !cur_repo[0] && a->dir; i++)
        for (int k = 0; k < inst[i].n_paths; k++)
            if (!strcmp(inst[i].paths[k], a->dir)) snprintf(cur_repo, sizeof cur_repo, "%s", inst[i].repo);

    if (cur_repo[0]) {
        store_installed_t s;
        store_is_installed(cur_repo, &s);
        ui_section(c, _("STORE"));
        lv_obj_t *g2 = ui_group(c);
        ui_row(g2, _("Repository"), cur_repo, NULL, NULL);
        ui_row(g2, _("Versione installata"), s.tag, NULL, NULL);
        ui_row(g2, _("Aggiorna all'ultima versione"), NULL, update_click, NULL);
        lv_obj_t *g3 = ui_group(c);
        lv_obj_set_style_margin_top(g3, 30, 0);
        ui_action_row(g3, _("Rimuovi app"), uninstall_click, NULL);
    } else if (a->kind != APP_SYSTEM) {
        ui_footer(c, _("Questa app non è stata installata dallo Store: per rimuoverla cancella la sua cartella via USB."));
    }
}
