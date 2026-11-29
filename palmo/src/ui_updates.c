/* Palmo — schermata Aggiornamenti (Palmo + app dello Store) e app Libri (KOReader). */
#include "screens.h"
#include "lingua.h"
#include "launcher.h"
#include "store.h"
#include "ui.h"
#include "updater.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bool palmo_quit;
extern int  palmo_exit_code;

static update_info_t info;
static app_update_t  apps_up[32];
static int  n_apps_up;
static bool check_ok;
static char err[256], msg[300];
static lv_obj_t *box;

static void box_deleted(lv_event_t *e) { box = NULL; }

static void install_work(void *a) { check_ok = updater_install(msg, sizeof msg); }
static void install_done(void *a)
{
    ui_toast("%s", msg);
    if (check_ok) { palmo_exit_code = PALMO_RESTART_CODE; palmo_quit = true; }
}
static void install_confirm(bool ok, void *u) { if (ok) job_run(_("Aggiornamento di MistOs"), install_work, install_done, NULL); }
static void install_click(lv_event_t *e)
{
    char m[200];
    snprintf(m, sizeof m, _("Installare MistOs %s? MistOs si riavvierà; se la nuova versione non parte torna da sola alla precedente."), info.version);
    ui_confirm(m, _("Aggiorna"), _("Annulla"), install_confirm, NULL);
}

static char upd_repo[128];
static void app_work(void *a) { check_ok = store_install(upd_repo, msg, sizeof msg); }
static void app_done(void *a) { ui_toast("%s", msg); ui_page_pop(); screen_updates(); }
static void app_click(lv_event_t *e)
{
    app_update_t *u = lv_event_get_user_data(e);
    snprintf(upd_repo, sizeof upd_repo, "%s", u->repo);
    job_run(_("Aggiornamento app"), app_work, app_done, NULL);
}

static void check_work(void *a)
{
    err[0] = 0;
    check_ok = updater_check(&info, err, sizeof err);
    n_apps_up = updater_check_apps(apps_up, 32);
}

static void check_done(void *a)
{
    if (!box) return;
    lv_obj_clean(box);
    lv_obj_t *g = ui_group(box);
    char sub[200];
    if (!check_ok) ui_row(g, "MistOs", err, NULL, NULL);
    else if (info.available) {
        snprintf(sub, sizeof sub, _("Versione %s disponibile (installata %s)"), info.version, updater_current());
        ui_row(g, _("Aggiornamento di MistOs"), sub, NULL, NULL);
        if (info.notes[0]) ui_label(box, info.notes, FONT_S);
        ui_primary_button(box, trs(LV_SYMBOL_DOWNLOAD "  ", "Scarica e installa"), install_click, NULL);
    } else {
        snprintf(sub, sizeof sub, _("MistOs %s è aggiornato"), updater_current());
        ui_row(g, trs(LV_SYMBOL_OK "  ", "Nessun aggiornamento"), sub, NULL, NULL);
    }
    ui_section(box, _("APP DELLO STORE"));
    lv_obj_t *g2 = ui_group(box);
    for (int i = 0; i < n_apps_up; i++) {
        snprintf(sub, sizeof sub, _("%s → %s · tocca per aggiornare"), apps_up[i].installed, apps_up[i].latest);
        ui_row(g2, apps_up[i].name, sub, app_click, &apps_up[i]);
    }
    if (!n_apps_up) ui_row(g2, _("Tutte le app sono aggiornate"), NULL, NULL, NULL);
}

void screen_updates(void)
{
    lv_obj_t *c = ui_page_push(_("Aggiornamenti"));
    box = lv_obj_create(c);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(box, 10, 0);
    lv_obj_add_event_cb(box, box_deleted, LV_EVENT_DELETE, NULL);
    job_run(_("Controllo aggiornamenti"), check_work, check_done, NULL);
}

/* ================================================================= Libri */
#define KOREADER "/mnt/us/koreader/koreader.sh"

static void ko_work(void *a) { check_ok = store_install("koreader/koreader", msg, sizeof msg); }
static void ko_done(void *a) { ui_toast("%s", msg); if (check_ok) ui_page_home(); }
static void ko_install(lv_event_t *e) { job_run(_("Scarico KOReader (circa 60 MB)"), ko_work, ko_done, NULL); }

void screen_books(void)
{
    if (file_exists(KOREADER)) {
        /* --framework_stop: KOReader gestisce da sé lo schermo a pieno */
        launcher_run_cmd(_("Libri"), "cd /mnt/us/koreader && ./koreader.sh --asap", false);
        return;
    }
    lv_obj_t *c = ui_page_push(_("Libri"));
    ui_label(c, _("Per leggere i libri MistOs usa KOReader: legge EPUB, PDF, MOBI/AZW3 senza DRM, CBZ, FB2 e DjVu."), FONT_M);
    ui_primary_button(c, trs(LV_SYMBOL_DOWNLOAD "  ", "Installa KOReader"), ko_install, NULL);
    ui_footer(c, _("I libri vanno copiati via USB nella cartella documents del Kindle."));
}
