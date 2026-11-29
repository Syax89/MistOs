/* Palmo — launcher a griglia per Kindle. Punto di ingresso.
 *
 * Opzioni:
 *   palmo                 interfaccia normale
 *   palmo --schermata X   apre direttamente una schermata (impostazioni, store, aggiornamenti, wifi) — per test
 *   palmo --esci-dopo N   esce dopo N secondi (test automatici)
 *   palmo --versione      stampa la versione
 *   palmo --aggiorna      controlla e installa l'aggiornamento di Palmo (senza interfaccia)
 *   palmo --imposta K V   scrive un'impostazione in config.json ed esce (script, collaudo)
 * Codici di uscita: 0 = l'utente torna all'interfaccia Kindle, 42 = riavviami (aggiornamento),
 *                   43 = chiuso da un segnale (va riaperto), 1 = errore.
 */
#include "apps.h"
#include "config.h"
#include "lingua.h"
#include "hal.h"
#include "power.h"
#include "screens.h"
#include "sys.h"
#include "ui.h"
#include "updater.h"
#include "util.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

bool palmo_quit;
int  palmo_exit_code;

/* SIGTERM/SIGINT: chiusura dall'esterno (non è una scelta dell'utente) -> codice 43 */
static void on_signal(int s) { if (!palmo_exit_code) palmo_exit_code = 43; palmo_quit = true; }

static void open_store(void)    { screen_store(); }
static void open_settings(void) { screen_settings(); }
static void open_updates(void)  { screen_updates(); }
static void open_books(void)    { screen_books(); }

/* controllo aggiornamenti silenzioso una volta al giorno (solo con Wi-Fi) */
static void bg_check_work(void *a) { update_info_t i; char e[128]; updater_check(&i, e, sizeof e); }
static void bg_check_done(void *a) { home_refresh(); }
static void daily_check(lv_timer_t *t)
{
    char essid[96];
    if (sys_wifi_enabled() && sys_wifi_connected(essid, sizeof essid)) job_run(NULL, bg_check_work, bg_check_done, NULL);
}

int main(int argc, char **argv)
{
    const char *start_screen = NULL;
    int quit_after = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--versione")) { puts(PALMO_VERSION); return 0; }
        else if (!strcmp(argv[i], "--schermata") && i + 1 < argc) start_screen = argv[++i];
        else if (!strcmp(argv[i], "--esci-dopo") && i + 1 < argc) quit_after = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--imposta") && i + 2 < argc) { config_set(argv[i + 1], argv[i + 2]); return 0; }
        else if (!strcmp(argv[i], "--aggiorna")) {
            /* controlla e installa l'aggiornamento senza interfaccia (script, collaudo) */
            update_info_t info; char err[256], msg[256];
            if (!updater_check(&info, err, sizeof err)) { printf("errore: %s\n", err); return 1; }
            if (!info.available) { printf("nessun aggiornamento (in uso %s)\n", PALMO_VERSION); return 0; }
            printf("disponibile %s\n", info.version);
            bool ok = updater_install(msg, sizeof msg);
            printf("%s\n", msg);
            return ok ? 0 : 1;
        }
    }
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGPIPE, SIG_IGN);
    tzset();

    log_msg("Palmo %s avviato (modalità %s)", PALMO_VERSION, sys_boot_mode() ? "avvio" : "ospite");
    mkdir_p(PALMO_APPS);
    mkdir_p(PALMO_STATO);
    mkdir_p(PALMO_TMP);
    lingua_init();
    if (hal_init() < 0) return 1;
    {
        const char *t = config_get("tema", "chiaro");
        hal_set_theme(!strcmp(t, "scuro") ? HAL_THEME_DARK : !strcmp(t, "contrasto") ? HAL_THEME_CONTRAST : HAL_THEME_LIGHT);
    }
    ui_init();

    apps_register_system("sys.libri", _("Libri"), "sym:" LV_SYMBOL_FILE, open_books);
    apps_register_system("sys.store", _("Store"), "sym:" LV_SYMBOL_DOWNLOAD, open_store);
    apps_register_system("sys.impostazioni", _("Impostazioni"), "sym:" LV_SYMBOL_SETTINGS, open_settings);
    apps_register_system("sys.aggiornamenti", _("Aggiornamenti"), "sym:" LV_SYMBOL_REFRESH, open_updates);

    home_create();
    power_init();
    power_on_usb_back(home_refresh);
    if (!start_screen && welcome_needed()) screen_welcome();
    if (start_screen) {
        if (!strcmp(start_screen, "impostazioni")) screen_settings();
        else if (!strcmp(start_screen, "store")) screen_store();
        else if (!strcmp(start_screen, "aggiornamenti")) screen_updates();
        else if (!strcmp(start_screen, "wifi")) screen_wifi();
        else if (!strcmp(start_screen, "info")) screen_about();
        else if (!strcmp(start_screen, "benvenuto")) screen_welcome();
    }
    lv_timer_create(daily_check, 24 * 3600 * 1000, NULL);
    lv_timer_t *first = lv_timer_create(daily_check, 20000, NULL);
    lv_timer_set_repeat_count(first, 1);

    time_t t0 = time(NULL);
    while (!palmo_quit) {
        uint32_t d = lv_timer_handler();
        hal_tick();
        if (d > 50) d = 50;
        if (d > 20 && hal_eink_busy()) d = 20;
        usleep(d * 1000);
        if (quit_after && time(NULL) - t0 >= quit_after) break;
    }
    log_msg("Palmo termina (codice %d)", palmo_exit_code);
    hal_deinit();
    fflush(NULL);
    /* _exit: i thread in background (rete, sospensione) possono essere bloccati in I/O;
     * exit() proverebbe a chiudere i loro stream e resterebbe bloccato. */
    _exit(palmo_exit_code);
}
