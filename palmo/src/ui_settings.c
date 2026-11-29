/* Palmo — Impostazioni, Wi-Fi, Info. */
#include "screens.h"
#include "lingua.h"
#include "config.h"
#include "hal.h"
#include "sys.h"
#include "ui.h"
#include "updater.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern bool palmo_quit;
extern int  palmo_exit_code;

#define DEBLOAT PALMO_DIR "/sistema/debloat.sh"

/* ================================================================ Wi-Fi */
static wifi_net_t nets[32];
static int n_nets;
static lv_obj_t *wifi_list;
static char sel_essid[96];
static char sel_psk[128];
static bool conn_ok;

static void wifi_fill(void);

static void scan_work(void *a) { n_nets = sys_wifi_scan(nets, 32); }
static void scan_done(void *a) { wifi_fill(); }

static void connect_work(void *a) { conn_ok = sys_wifi_connect(sel_essid, sel_psk[0] ? sel_psk : NULL); memset(sel_psk, 0, sizeof sel_psk); }
static void connect_done(void *a)
{
    ui_toast(conn_ok ? _("Connesso a %s") : _("Connessione a %s non riuscita"), sel_essid);
    job_run(NULL, scan_work, scan_done, NULL);
}

static void psk_entered(const char *txt, void *u)
{
    if (!txt) return;
    snprintf(sel_psk, sizeof sel_psk, "%s", txt);
    job_run(_("Connessione in corso"), connect_work, connect_done, NULL);
}

static void forget_confirm(bool ok, void *u)
{
    if (!ok) return;
    sys_wifi_forget(sel_essid);
    ui_toast(_("Rete %s dimenticata"), sel_essid);
    job_run(_("Ricerca reti"), scan_work, scan_done, NULL);
}

static void net_click(lv_event_t *e)
{
    wifi_net_t *w = lv_event_get_user_data(e);
    snprintf(sel_essid, sizeof sel_essid, "%s", w->essid);
    sel_psk[0] = 0;
    if (w->connected) {
        char msg[200];
        snprintf(msg, sizeof msg, _("Dimenticare la rete «%s»? Servirà di nuovo la password."), w->essid);
        ui_confirm(msg, _("Dimentica"), _("Annulla"), forget_confirm, NULL);
    } else if (w->known || !w->secured) {
        job_run(_("Connessione in corso"), connect_work, connect_done, NULL);
    } else {
        char t[140];
        snprintf(t, sizeof t, _("Password di %s"), w->essid);
        ui_input(t, "", true, psk_entered, NULL);
    }
}

static void wifi_fill(void)
{
    if (!wifi_list) return;
    lv_obj_clean(wifi_list);
    char cur[96] = "";
    sys_wifi_connected(cur, sizeof cur);
    for (int i = 0; i < n_nets; i++) {
        wifi_net_t *w = &nets[i];
        w->connected = cur[0] && !strcmp(cur, w->essid);
        char sub[96], bars[16] = "";
        int lvl = w->signal_max ? w->signal * 5 / w->signal_max : w->signal;
        for (int k = 0; k < 5; k++) strcat(bars, k < lvl ? "●" : "○");
        snprintf(sub, sizeof sub, "%s  %s%s", bars, w->secured ? _("protetta") : _("aperta"),
                 w->connected ? _(" · connessa") : w->known ? _(" · salvata") : "");
        char title[128];
        snprintf(title, sizeof title, "%s%s", w->connected ? LV_SYMBOL_OK "  " : "", w->essid);
        ui_row(wifi_list, title, sub, net_click, w);
    }
    if (!n_nets) ui_row(wifi_list, _("Nessuna rete trovata"), _("Tocca Aggiorna per cercare di nuovo"), NULL, NULL);
}

static void wifi_toggle(lv_event_t *e)
{
    bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
    sys_wifi_set_enabled(on);
    n_nets = 0;
    if (on) job_run(_("Ricerca reti"), scan_work, scan_done, NULL);
    else wifi_fill();
}

static void rescan(lv_event_t *e) { job_run(_("Ricerca reti"), scan_work, scan_done, NULL); }
static void list_deleted(lv_event_t *e) { wifi_list = NULL; }

void screen_wifi(void)
{
    lv_obj_t *c = ui_page_push("Wi-Fi");
    lv_obj_t *g = ui_group(c);
    ui_switch_row(g, "Wi-Fi", NULL, sys_wifi_enabled(), wifi_toggle, NULL);
    ui_section(c, _("RETI DISPONIBILI"));
    wifi_list = ui_group(c);
    lv_obj_add_event_cb(wifi_list, list_deleted, LV_EVENT_DELETE, NULL);
    ui_button(c, trs(LV_SYMBOL_REFRESH "  ", "Aggiorna"), rescan, NULL);
    n_nets = 0;
    wifi_fill();
    if (sys_wifi_enabled()) job_run(_("Ricerca reti"), scan_work, scan_done, NULL);
}

/* ========================================================= Impostazioni */

static bool sync_target;
static char job_msg[256];

static void light_changed(lv_event_t *e)
{
    sys_light_set(lv_slider_get_value(lv_event_get_target(e)));
}

static void sync_work(void *a)
{
    char cmd[200];
    snprintf(cmd, sizeof cmd, "/bin/sh " DEBLOAT " %s amazon-sync", sync_target ? "ripristina" : "applica");
    int rc = run_cmd(cmd, NULL);
    snprintf(job_msg, sizeof job_msg, "%s", rc == 0 ? (sync_target ? _("Sincronizzazione Amazon attivata") : _("Sincronizzazione Amazon disattivata"))
                                             : _("Operazione non riuscita (vedi log)"));
}
/* sottotitoli della pagina principale: anche dopo un lavoro in background finito con la pagina già aperta */
static void update_subs(void);
static void sync_done(void *a) { ui_toast("%s", job_msg); update_subs(); }

static void sync_toggle(lv_event_t *e)
{
    sync_target = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
    job_run(sync_target ? _("Attivo la sincronizzazione") : _("Disattivo la sincronizzazione"), sync_work, sync_done, NULL);
}

static bool amazon_sync_on(void) { return !file_exists("/var/local/palmo/profilo-amazon-sync"); }
static bool privacy_on(void)     { return file_exists("/var/local/palmo/profilo-privacy"); }

static void settings_refresh(void);
static void token_entered(const char *t, void *u) { if (t) { config_set("github_token", t); ui_toast("%s", *t ? _("Token salvato") : _("Token rimosso")); settings_refresh(); } }
static void token_click(lv_event_t *e) { ui_input(_("Token GitHub (facoltativo)"), "", true, token_entered, NULL); }
static void catalog_entered(const char *t, void *u) { if (t) { config_set("catalogo_url", t); ui_toast("%s", _("Catalogo salvato")); settings_refresh(); } }
static void catalog_click(lv_event_t *e) { ui_input(_("URL del catalogo"), config_get("catalogo_url", ""), false, catalog_entered, NULL); }
static void repo_entered(const char *t, void *u) { if (t) { config_set("repo_palmo", t); ui_toast("%s", _("Repository salvato")); settings_refresh(); } }
static void repo_click(lv_event_t *e) { ui_input(_("Repository di MistOs"), config_get("repo_palmo", PALMO_REPO), false, repo_entered, NULL); }
static void beta_toggle(lv_event_t *e) { config_set("canale", lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED) ? "beta" : "stabile"); }

static void stock_confirm(bool ok, void *u)
{
    if (!ok) return;
    if (sys_boot_mode()) {
        /* il file STOCK fa partire l'interfaccia Amazon al prossimo avvio (vedi sistema/avvio.sh) */
        file_write("/mnt/us/STOCK", "creato da MistOs\n");
        sys_reboot();
    } else {
        lv_obj_t *scr = lv_screen_active();
        (void)scr;
        extern bool palmo_quit;
        palmo_quit = true;
    }
}

static void stock_click(lv_event_t *e)
{
    ui_confirm(sys_boot_mode() ? _("Riavviare con l'interfaccia Kindle originale? Per tornare a MistOs cancella il file STOCK dalla memoria del Kindle o usa KUAL.")
                               : _("Chiudere MistOs e tornare all'interfaccia Kindle?"),
               _("Continua"), _("Annulla"), stock_confirm, NULL);
}

/* ---- avvio diretto ---- */
static bool boot_target;
static void boot_work(void *a)
{
    char cmd[200], *out = NULL;
    snprintf(cmd, sizeof cmd, "/bin/sh " PALMO_DIR "/sistema/avvio-diretto.sh %s", boot_target ? "attiva" : "disattiva");
    int rc = run_cmd(cmd, &out);
    snprintf(job_msg, sizeof job_msg, "%s", rc == 0 ? (boot_target ? _("Avvio diretto attivo: al prossimo riavvio il Kindle si accenderà in MistOs")
                                                            : _("Avvio diretto disattivato")) : _("Operazione non riuscita"));
    free(out);
}
static void boot_done(void *a) { ui_toast("%s", job_msg); update_subs(); }
static void boot_confirm(bool ok, void *u)
{
    lv_obj_t *sw = u;
    if (!ok) { lv_obj_set_state(sw, LV_STATE_CHECKED, !boot_target); return; }
    job_run(NULL, boot_work, boot_done, NULL);
}
static void boot_toggle(lv_event_t *e)
{
    lv_obj_t *sw = lv_event_get_target(e);
    boot_target = lv_obj_has_state(sw, LV_STATE_CHECKED);
    if (boot_target)
        ui_confirm(_("All'accensione il Kindle aprirà MistOs invece dell'interfaccia Amazon.\n\n"
                   "Per tornare indietro: Impostazioni › Torna all'interfaccia Kindle, oppure crea un file STOCK nella memoria del Kindle via USB."),
                   _("Attiva"), _("Annulla"), boot_confirm, sw);
    else boot_confirm(true, sw);
}
static bool boot_on(void) { return file_exists("/etc/upstart/palmo.conf"); }

/* ridisegna la pagina di impostazioni in cima (principale o sottopagina) con i valori nuovi */
static void (*cur_page)(void);
static void settings_refresh(void) { ui_page_drop(); if (cur_page) cur_page(); }

/* ---- standby ---- */
static const char *standby_opts[] = { "5", "10", "20", "30", "0" };
static void standby_label(char *out, size_t n)
{
    int m = atoi(config_get("standby_minuti", "10"));
    if (m > 0) snprintf(out, n, _("Dopo %d minuti"), m); else snprintf(out, n, "%s", _("Mai (solo con il tasto)"));
}
static void standby_chosen(int i) { config_set("standby_minuti", standby_opts[i]); settings_refresh(); }
static void standby_click(lv_event_t *e)
{
    const char *cur = config_get("standby_minuti", "10");
    int k = 1;
    for (int i = 0; i < 5; i++) if (!strcmp(standby_opts[i], cur)) k = i;
    static char lab[5][64];
    static const char *labels[5];
    for (int i = 0; i < 5; i++) {
        int m = atoi(standby_opts[i]);
        if (m) snprintf(lab[i], sizeof lab[i], _("Dopo %d minuti"), m); else snprintf(lab[i], sizeof lab[i], "%s", _("Mai"));
        labels[i] = lab[i];
    }
    ui_choice(_("Standby automatico"), labels, 5, k, standby_chosen);
}

/* ---- aspetto e lingua ---- */
static const char *tema_keys[]  = { "chiaro", "scuro", "contrasto" };
static const char *tema_names[] = { N_("Chiaro"), N_("Scuro"), N_("Contrasto alto") };
static const char *testo_keys[]  = { "piccolo", "normale", "grande" };
static const char *testo_names[] = { N_("Piccolo"), N_("Normale"), N_("Grande") };
static int key_index(const char *const *keys, int n, const char *cur, int def)
{
    for (int i = 0; i < n; i++) if (!strcmp(keys[i], cur)) return i;
    return def;
}
static void tema_chosen(int i)
{
    config_set("tema", tema_keys[i]);
    hal_set_theme(i);
    settings_refresh();
}
static void tema_click(lv_event_t *e)
{
    static const char *l[3];
    for (int i = 0; i < 3; i++) l[i] = _(tema_names[i]);
    ui_choice(_("Tema"), l, 3, key_index(tema_keys, 3, config_get("tema", "chiaro"), 0), tema_chosen);
}
/* lingua e dimensione del testo cambiano font e testi già creati: Palmo si riapre (1-2 s) */
static void restart_palmo(void) { ui_busy(_("Riapro MistOs…")); palmo_exit_code = 42; palmo_quit = true; }
static void testo_chosen(int i)
{
    if (!strcmp(config_get("testo", "normale"), testo_keys[i])) return;
    config_set("testo", testo_keys[i]);
    restart_palmo();
}
static void testo_click(lv_event_t *e)
{
    static const char *l[3];
    for (int i = 0; i < 3; i++) l[i] = _(testo_names[i]);
    ui_choice(_("Dimensione del testo"), l, 3, key_index(testo_keys, 3, config_get("testo", "normale"), 1), testo_chosen);
}
static const lingua_t *langs;
static int n_langs;
static void lingua_chosen(int i)
{
    if (!strcmp(lingua_attuale(), langs[i].code)) return;
    config_set("lingua", langs[i].code);
    restart_palmo();
}
static void lingua_click(lv_event_t *e)
{
    langs = lingue_disponibili(&n_langs);
    static const char *l[16];
    int cur = 0;
    for (int i = 0; i < n_langs && i < 16; i++) { l[i] = langs[i].name; if (!strcmp(langs[i].code, lingua_attuale())) cur = i; }
    ui_choice(_("Lingua"), l, n_langs < 16 ? n_langs : 16, cur, lingua_chosen);
}
/* ---- fuso orario (sistema/fuso.sh) ---- */
static const char *fuso_keys[] = {
    "Europe_Rome", "Europe_London", "Europe_Lisbon", "Europe_Paris", "Europe_Berlin", "Europe_Madrid",
    "Europe_Athens", "Europe_Moscow", "America_New_York", "America_Chicago", "America_Denver",
    "America_Los_Angeles", "America_Sao_Paulo", "Asia_Kolkata", "Asia_Shanghai", "Asia_Tokyo",
    "Australia_Sydney", "UTC" };
static const char *fuso_names[] = {
    N_("Roma"), N_("Londra"), N_("Lisbona"), N_("Parigi"), N_("Berlino"), N_("Madrid"),
    N_("Atene"), N_("Mosca"), N_("New York"), N_("Chicago"), N_("Denver"),
    N_("Los Angeles"), N_("San Paolo"), N_("Nuova Delhi"), N_("Pechino"), N_("Tokyo"),
    N_("Sydney"), N_("UTC (ora universale)") };
#define N_FUSI ((int)(sizeof fuso_keys / sizeof *fuso_keys))
/* letto una volta per costruzione della pagina (lancia una shell): il valore resta in cache */
static int fuso_cache = -2;
static int fuso_attuale(void)
{
    if (fuso_cache != -2) return fuso_cache;
    char *out = NULL;
    run_cmd("/bin/sh " PALMO_DIR "/sistema/fuso.sh attuale", &out);
    int k = -1;
    if (out) for (int i = 0; i < N_FUSI; i++) if (!strcmp(str_trim(out), fuso_keys[i])) k = i;
    free(out);
    fuso_cache = k;
    return k;   /* -1 = quello impostato da Amazon */
}
static void fuso_chosen(int i)
{
    if (i == fuso_attuale()) return;
    char cmd[200], *out = NULL;
    snprintf(cmd, sizeof cmd, "/bin/sh " PALMO_DIR "/sistema/fuso.sh imposta %s", fuso_keys[i]);
    int rc = run_cmd(cmd, &out);
    log_msg("%s", out ? str_trim(out) : "fuso.sh: nessuna risposta");
    free(out);
    fuso_cache = -2;
    if (rc != 0) { ui_toast("%s", _("Operazione non riuscita")); return; }
    restart_palmo();   /* l'ora locale si rilegge all'avvio */
}
static void fuso_click(lv_event_t *e)
{
    static const char *l[N_FUSI];
    for (int i = 0; i < N_FUSI; i++) l[i] = _(fuso_names[i]);
    int k = fuso_attuale();
    ui_choice(_("Fuso orario"), l, N_FUSI, k, fuso_chosen);
}

static const char *lingua_nome(void)
{
    int n; const lingua_t *L = lingue_disponibili(&n);
    for (int i = 0; i < n; i++) if (!strcmp(L[i].code, lingua_attuale())) return L[i].name;
    return "Italiano";
}

/* ---- palmo-rete (SSH via cavo) ---- */
static bool net_target;
static void net_work(void *a)
{
    char cmd[200], *out = NULL;
    snprintf(cmd, sizeof cmd, "/bin/sh " PALMO_DIR "/sistema/rete.sh %s", net_target ? "attiva" : "disattiva");
    int rc = run_cmd(cmd, &out);
    snprintf(job_msg, sizeof job_msg, "%s", rc == 0 ? (net_target ? _("SSH via cavo attivo: root@192.168.15.244 (si spegne da solo dopo 5 minuti senza connessioni)")
                                                                   : _("Modalità chiavetta USB"))
                                                    : (out && *out ? str_trim(out) : _("Operazione non riuscita")));
    free(out);
}
static void net_done(void *a) { ui_toast("%s", job_msg); update_subs(); }
static void net_toggle(lv_event_t *e)
{
    net_target = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
    job_run(net_target ? _("Attivo la rete USB") : _("Torno in modalità chiavetta"), net_work, net_done, NULL);
}
static bool net_on(void)
{
    char *out = NULL;
    run_cmd("/bin/sh " PALMO_DIR "/sistema/rete.sh stato", &out);
    bool on = out && !strncmp(out, "attiva", 6);
    free(out);
    return on;
}

static void reboot_confirm(bool ok, void *u) { if (ok) { ui_busy(_("Riavvio…")); sys_reboot(); } }
static void off_confirm(bool ok, void *u)    { if (ok) { ui_busy(_("Spegnimento…")); sys_poweroff(); } }
static void reboot_click(lv_event_t *e) { ui_confirm(_("Riavviare il Kindle?"), _("Riavvia"), _("Annulla"), reboot_confirm, NULL); }
static void off_click(lv_event_t *e)    { ui_confirm(_("Spegnere il Kindle?"), _("Spegni"), _("Annulla"), off_confirm, NULL); }

static void open_wifi(lv_event_t *e)    { screen_wifi(); }
static void open_updates(lv_event_t *e) { screen_updates(); }
static void open_about(lv_event_t *e)   { screen_about(); }

static void log_click(lv_event_t *e)
{
    lv_obj_t *c = ui_page_push(_("Registro di MistOs"));
    char *out = NULL;
    run_cmd("tail -n 60 " PALMO_DIR "/log/palmo.log", &out);
    lv_obj_t *l = ui_label(c, out ? out : _("(vuoto)"), FONT_S);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_24, 0);
    free(out);
}

/* ---------------------------------------------------------------- pagine
 * Stile iOS: una pagina principale breve (una riga per argomento, con icona e valore attuale)
 * e una sottopagina per ogni argomento. */
static lv_obj_t *sub_wifi, *sub_aspetto, *sub_lingua, *sub_avvio, *sub_privacy, *sub_agg, *sub_svil;
static void page_principale(void);
static void page_aggiornamenti(void);
static void sub_deleted(lv_event_t *e)
{
    lv_obj_t **p = lv_event_get_user_data(e);
    if (*p == lv_event_get_target(e)) *p = NULL;
}
/* riga della pagina principale con il sottotitolo aggiornabile in *sub */
static void top_row(lv_obj_t *g, const char *sym, const char *title, lv_event_cb_t cb, lv_obj_t **sub)
{
    lv_obj_t *r = ui_row(g, trs(sym, title), " ", cb, NULL);
    *sub = lv_obj_get_child(lv_obj_get_child(r, 0), 1);
    lv_obj_add_event_cb(*sub, sub_deleted, LV_EVENT_DELETE, sub);
}
static void set_sub(lv_obj_t *l, const char *t) { if (l) lv_label_set_text(l, t); }

static const char *standby_breve(void)
{
    static char b[64];
    int m = atoi(config_get("standby_minuti", "10"));
    if (m > 0) snprintf(b, sizeof b, _("standby dopo %d min"), m); else snprintf(b, sizeof b, "%s", _("standby solo con il tasto"));
    return b;
}

static void update_subs(void)
{
    char b[160], essid[96] = "";
    if (sub_wifi) {
        bool on = sys_wifi_enabled();
        bool conn = on && sys_wifi_connected(essid, sizeof essid);
        set_sub(sub_wifi, !on ? _("Disattivato") : conn ? essid : _("Non connesso"));
    }
    snprintf(b, sizeof b, "%s · %s", _(tema_names[key_index(tema_keys, 3, config_get("tema", "chiaro"), 0)]),
             _(testo_names[key_index(testo_keys, 3, config_get("testo", "normale"), 1)]));
    set_sub(sub_aspetto, b);
    int fk = fuso_attuale();             /* in cache: cambia solo con un riavvio di Palmo */
    snprintf(b, sizeof b, "%s · %s", lingua_nome(), fk < 0 ? _("Fuso di Amazon") : _(fuso_names[fk]));
    set_sub(sub_lingua, b);
    snprintf(b, sizeof b, "%s · %s", boot_on() ? _("Avvio diretto") : _("Avvio normale"), standby_breve());
    set_sub(sub_avvio, b);
    set_sub(sub_privacy, privacy_on() ? _("Telemetria e aggiornamenti Amazon bloccati") : _("Telemetria Amazon non bloccata"));
    snprintf(b, sizeof b, _("Versione %s%s"), updater_current(), updater_available() ? _(" · disponibile un aggiornamento") : "");
    set_sub(sub_agg, b);
    set_sub(sub_svil, net_on() ? _("SSH via cavo USB attivo") : _("SSH via cavo USB spento"));
}

static void settings_show(void)
{
    cur_page = page_principale;          /* di nuovo in cima: i refresh ridisegnano questa */
    update_subs();
}

/* Aggiornamenti e Store: la riga della versione si aggiorna tornando dalla schermata Aggiornamenti */
static lv_obj_t *agg_ver;
static void agg_ver_text(char *b, size_t n)
{
    snprintf(b, n, _("Versione %s%s"), updater_current(), updater_available() ? _(" · disponibile un aggiornamento") : "");
}
static void agg_show(void)
{
    cur_page = page_aggiornamenti;
    char b[96];
    agg_ver_text(b, sizeof b);
    set_sub(agg_ver, b);
}

/* ---- sottopagine ---- */
static void page_aspetto(void)
{
    cur_page = page_aspetto;
    lv_obj_t *c = ui_page_push(_("Aspetto"));
    lv_obj_t *g = ui_group(c);
    ui_row(g, _("Tema"), _(tema_names[key_index(tema_keys, 3, config_get("tema", "chiaro"), 0)]), tema_click, NULL);
    ui_row(g, _("Dimensione del testo"), _(testo_names[key_index(testo_keys, 3, config_get("testo", "normale"), 1)]), testo_click, NULL);
    ui_footer(c, _("Scuro inverte i colori (comodo al buio); Contrasto alto rende i testi più neri. La dimensione del testo riapre MistOs."));
}
static void page_lingua(void)
{
    cur_page = page_lingua;
    lv_obj_t *c = ui_page_push(_("Lingua e ora"));
    lv_obj_t *g = ui_group(c);
    ui_row(g, _("Lingua"), lingua_nome(), lingua_click, NULL);
    fuso_cache = -2;
    int fk = fuso_attuale();
    ui_row(g, _("Fuso orario"), fk < 0 ? _("Fuso di Amazon") : _(fuso_names[fk]), fuso_click, NULL);
}
static void page_avvio(void)
{
    cur_page = page_avvio;
    lv_obj_t *c = ui_page_push(_("Avvio e standby"));
    lv_obj_t *g = ui_group(c);
    ui_switch_row(g, _("Avvio diretto in MistOs"), _("Il Kindle si accende direttamente in MistOs"), boot_on(), boot_toggle, NULL);
    char sb[64];
    standby_label(sb, sizeof sb);
    ui_row(g, _("Standby automatico"), sb, standby_click, NULL);
    ui_footer(c, _("Il tasto di accensione mette sempre in standby e risveglia."));
}
static void page_privacy(void)
{
    cur_page = page_privacy;
    lv_obj_t *c = ui_page_push(_("Privacy"));
    lv_obj_t *g = ui_group(c);
    ui_row(g, _("Telemetria Amazon"), privacy_on() ? _("Bloccata (servizi spenti, domini bloccati)") : _("Non bloccata"), NULL, NULL);
    ui_row(g, _("Aggiornamenti Amazon"), file_exists("/mnt/us/update.bin.tmp.partial") || privacy_on() ? _("Bloccati") : _("Attivi"), NULL, NULL);
    ui_switch_row(g, _("Account e sincronizzazione Amazon"), _("Consegna e sincronizzazione dei libri Amazon"), amazon_sync_on(), sync_toggle, NULL);
    ui_footer(c, _("Gli aggiornamenti automatici di Amazon restano bloccati perché potrebbero togliere il jailbreak."));
}
static void page_aggiornamenti(void)
{
    cur_page = page_aggiornamenti;
    lv_obj_t *c = ui_page_push(_("Aggiornamenti e Store"));
    ui_page_on_show(agg_show);
    lv_obj_t *g = ui_group(c);
    char sub[96];
    agg_ver_text(sub, sizeof sub);
    lv_obj_t *r = ui_row(g, _("Aggiornamenti"), sub, open_updates, NULL);
    agg_ver = lv_obj_get_child(lv_obj_get_child(r, 0), 1);
    lv_obj_add_event_cb(agg_ver, sub_deleted, LV_EVENT_DELETE, &agg_ver);
    ui_switch_row(g, _("Canale beta"), _("Ricevi anche le versioni di prova"), !strcmp(config_get("canale", "stabile"), "beta"), beta_toggle, NULL);
    ui_section(c, _("AVANZATE"));
    lv_obj_t *ga = ui_group(c);
    ui_row(ga, _("Repository di MistOs"), config_get("repo_palmo", PALMO_REPO), repo_click, NULL);
    ui_row(ga, _("Catalogo dello Store"), config_get("catalogo_url", _("Catalogo incluso")), catalog_click, NULL);
    ui_row(ga, _("Token GitHub"), config_get("github_token", NULL) ? _("Impostato") : _("Non impostato (60 richieste/ora)"), token_click, NULL);
}
static void page_sviluppatore(void)
{
    cur_page = page_sviluppatore;
    lv_obj_t *c = ui_page_push(_("Sviluppatore"));
    lv_obj_t *g = ui_group(c);
    ui_switch_row(g, _("SSH via cavo USB"), "root@192.168.15.244", net_on(), net_toggle, NULL);
    ui_footer(c, _("Copia la tua chiave pubblica in palmo/rete/authorized_keys (via USB). Se nessuno è collegato, dopo 5 minuti torna la modalità chiavetta USB."));
}
static void open_aspetto(lv_event_t *e)      { page_aspetto(); }
static void open_lingua(lv_event_t *e)       { page_lingua(); }
static void open_avvio(lv_event_t *e)        { page_avvio(); }
static void open_privacy(lv_event_t *e)      { page_privacy(); }
static void open_aggiornamenti(lv_event_t *e){ page_aggiornamenti(); }
static void open_sviluppatore(lv_event_t *e) { page_sviluppatore(); }

static void page_principale(void)
{
    cur_page = page_principale;
    lv_obj_t *c = ui_page_push(_("Impostazioni"));
    ui_page_on_show(settings_show);

    lv_obj_t *g = ui_group(c);
    top_row(g, LV_SYMBOL_WIFI "   ", "Wi-Fi", open_wifi, &sub_wifi);

    ui_section(c, _("LUCE FRONTALE"));
    lv_obj_t *gl = ui_group(c);
    lv_obj_set_style_pad_ver(gl, 36, 0);
    lv_obj_t *sl = lv_slider_create(gl);
    lv_slider_set_range(sl, 0, 24);
    lv_slider_set_value(sl, sys_light_get(), LV_ANIM_OFF);
    lv_obj_set_width(sl, LV_PCT(100));
    lv_obj_set_height(sl, 24);
    lv_obj_set_style_bg_color(sl, lv_color_make(0xCC, 0xCC, 0xCC), LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, lv_color_black(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_border_width(sl, 4, LV_PART_KNOB);
    lv_obj_set_style_border_color(sl, lv_color_black(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 18, LV_PART_KNOB);
    lv_obj_set_style_anim_duration(sl, 0, 0);
    lv_obj_add_event_cb(sl, light_changed, LV_EVENT_RELEASED, NULL);

    ui_section(c, NULL);
    lv_obj_t *g2 = ui_group(c);
    top_row(g2, LV_SYMBOL_IMAGE "   ", N_("Aspetto"), open_aspetto, &sub_aspetto);
    top_row(g2, LV_SYMBOL_KEYBOARD "   ", N_("Lingua e ora"), open_lingua, &sub_lingua);
    top_row(g2, LV_SYMBOL_POWER "   ", N_("Avvio e standby"), open_avvio, &sub_avvio);

    ui_section(c, NULL);
    lv_obj_t *g3 = ui_group(c);
    top_row(g3, LV_SYMBOL_EYE_CLOSE "   ", N_("Privacy"), open_privacy, &sub_privacy);
    top_row(g3, LV_SYMBOL_REFRESH "   ", N_("Aggiornamenti e Store"), open_aggiornamenti, &sub_agg);
    top_row(g3, LV_SYMBOL_USB "   ", N_("Sviluppatore"), open_sviluppatore, &sub_svil);

    ui_section(c, _("SISTEMA"));
    lv_obj_t *gs = ui_group(c);
    ui_row(gs, _("Info"), NULL, open_about, NULL);
    ui_row(gs, _("Registro di MistOs"), NULL, log_click, NULL);
    ui_row(gs, _("Torna all'interfaccia Kindle"), NULL, stock_click, NULL);
    ui_row(gs, _("Riavvia"), NULL, reboot_click, NULL);
    ui_row(gs, _("Spegni"), NULL, off_click, NULL);

    settings_show();
}

void screen_settings(void) { page_principale(); }

/* ================================================================== Info */
void screen_about(void)
{
    lv_obj_t *c = ui_page_push(_("Info"));
    lv_obj_t *g = ui_group(c);
    char buf[160];
    ui_row(g, "MistOs", updater_current(), NULL, NULL);
    sys_model(buf, sizeof buf);
    ui_row(g, _("Dispositivo"), buf, NULL, NULL);
    sys_firmware(buf, sizeof buf);
    ui_row(g, _("Firmware Amazon"), buf, NULL, NULL);
    snprintf(buf, sizeof buf, "%d%%%s", sys_battery_percent(), sys_charging() ? _(" · in carica") : "");
    ui_row(g, _("Batteria"), buf, NULL, NULL);
    snprintf(buf, sizeof buf, _("%d MB liberi"), sys_free_mb());
    ui_row(g, _("Memoria"), buf, NULL, NULL);
    ui_row(g, _("Modalità"), sys_boot_mode() ? _("Avvio diretto") : _("Ospite (avviato da KUAL)"), NULL, NULL);
    ui_section(c, _("LICENZE"));
    ui_footer(c, _("MistOs è software libero (GPLv3). Usa LVGL (MIT), FBInk (GPLv3), "
                "stb_truetype (pubblico dominio) e lodepng (zlib). I font Amazon Ember sono "
                "quelli già presenti nel Kindle."));
}
