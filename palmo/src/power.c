/* Palmo — tasto di accensione, standby e inattività.
 *
 * Perché Palmo gestisce da sé lo standby: powerd (il demone Amazon) prima di andare in standby
 * interroga l'interfaccia Java (com.lab126.kaf); se questa è ferma ignora il tasto
 * ("Splash screen is on. Ignoring power button"). Quindi:
 *   - lo standby automatico di powerd viene disattivato (preventScreenSaver=1, vedi amazon-ui.sh);
 *   - Palmo legge il tasto (/dev/input/event0), mostra la schermata di riposo e sospende il
 *     sistema scrivendo "mem" in /sys/power/state; il tasto stesso lo risveglia;
 *   - dopo N minuti senza tocchi (config "standby_minuti", predefinito 10) fa lo stesso.
 * Con il cavo USB collegato il kernel può rifiutare la sospensione: resta la schermata di
 * riposo e il tasto riporta a Palmo.
 */
#include "power.h"
#include "lingua.h"
#include "config.h"
#include "hal.h"
#include "sys.h"
#include "ui.h"
#include "util.h"

#include <fcntl.h>
#include <signal.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static lv_obj_t *sleep_scr, *prev_scr;
static time_t last_activity, last_touch, sleep_since, wake_at;
static volatile bool suspending;
static volatile time_t suspend_returned;
static bool external_app;     /* un'app esterna ha lo schermo: non intervenire */
static void (*usb_back_cb)(void);

static void *suspend_thread(void *arg)
{
    sync();
    int fd = open("/sys/power/state", O_WRONLY);
    if (fd >= 0) {
        log_msg("sospensione");
        ssize_t r = write(fd, "mem", 3);   /* blocca finché il Kindle non si risveglia */
        close(fd);
        log_msg("ritorno dalla sospensione (%s)", r == 3 ? "ok" : "rifiutata");
    }
    suspend_returned = time(NULL);
    suspending = false;
    return NULL;
}

static void try_suspend(void)
{
    if (suspending) return;
    suspending = true;
    pthread_t th;
    if (pthread_create(&th, NULL, suspend_thread, NULL) == 0) pthread_detach(th);
    else suspending = false;
}

static void show_sleep(const char *why)
{
    if (sleep_scr) return;
    log_msg("standby (%s)", why);
    prev_scr = lv_screen_active();
    sleep_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(sleep_scr, lv_color_white(), 0);
    lv_obj_t *box = lv_obj_create(sleep_scr);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(box, 30, 0);
    lv_obj_center(box);
    lv_obj_t *logo = lv_label_create(box);
    lv_label_set_text(logo, "MistOs");
    lv_obj_set_style_text_font(logo, FONT_XL, 0);
    lv_obj_t *l = lv_label_create(box);
    lv_label_set_text(l, _("In standby"));
    lv_obj_set_style_text_font(l, FONT_L, 0);
    lv_obj_t *h = lv_label_create(box);
    lv_label_set_text_fmt(h, _("Premi il tasto di accensione per riattivare\nBatteria %d%%"), sys_battery_percent());
    lv_obj_set_style_text_font(h, FONT_S, 0);
    lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(h, lv_color_make(0x55, 0x55, 0x55), 0);
    hal_request_flash();
    lv_screen_load(sleep_scr);
    lv_refr_now(NULL);
    hal_eink_wait();         /* l'aggiornamento e-ink deve finire prima di sospendere */
    usleep(200000);
    sleep_since = time(NULL);
    hal_power_pressed();     /* scarta pressioni accumulate */
    try_suspend();
}

static void hide_sleep(void)
{
    if (!sleep_scr) return;
    log_msg("risveglio");
    lv_screen_load(prev_scr);
    lv_obj_delete(sleep_scr);
    sleep_scr = NULL;
    wake_at = last_activity = last_touch = time(NULL);
    hal_redraw_all();
}

/* ---- modalità chiavetta USB: la memoria utente è data al computer ---- */
static lv_obj_t *usb_scr, *usb_prev;

static void usb_mode_check(void)
{
    static time_t last;
    time_t now = time(NULL);
    if (now - last < 2) return;
    last = now;
    bool mounted = dir_exists("/mnt/us/palmo");
    if (!mounted && !usb_scr && !sleep_scr) {
        log_msg("memoria utente non disponibile: modalità chiavetta USB");
        usb_prev = lv_screen_active();
        usb_scr = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(usb_scr, lv_color_white(), 0);
        lv_obj_t *box = lv_obj_create(usb_scr);
        lv_obj_remove_style_all(box);
        lv_obj_set_size(box, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(box, 30, 0);
        lv_obj_center(box);
        lv_obj_t *ic = lv_label_create(box);
        lv_label_set_text(ic, LV_SYMBOL_USB);
        lv_obj_set_style_text_font(ic, &lv_font_montserrat_48, 0);
        lv_obj_set_style_transform_scale(ic, 512, 0);
        lv_obj_t *t = lv_label_create(box);
        lv_label_set_text(t, _("Collegato al computer"));
        lv_obj_set_style_text_font(t, FONT_XL, 0);
        lv_obj_t *h = lv_label_create(box);
        lv_label_set_text(h, _("Puoi copiare libri e app nella memoria del Kindle.\nEspelli il Kindle dal computer per tornare a MistOs."));
        lv_obj_set_style_text_font(h, FONT_M, 0);
        lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
        hal_request_flash();
        lv_screen_load(usb_scr);
    } else if (mounted && usb_scr) {
        log_msg("memoria utente di nuovo disponibile");
        lv_screen_load(usb_prev);
        lv_obj_delete(usb_scr);
        usb_scr = NULL;
        last_touch = now;
        if (usb_back_cb) usb_back_cb();
        hal_redraw_all();
    }
}

void power_on_usb_back(void (*cb)(void)) { usb_back_cb = cb; }

/* Sessione SSH via cavo in corso (palmo-rete): chi lavora in SSH non tocca lo schermo, e lo standby
 * spegnerebbe la rete USB sotto le mani. Conta solo una connessione STABILITA sulla porta 22
 * (/proc/net/tcp: porta locale 0016, stato 01), non il solo server acceso. Il tasto funziona comunque. */
static bool ssh_active(void)
{
    FILE *f = fopen("/proc/net/tcp", "r");
    if (!f) return false;
    char line[256];
    bool on = false;
    while (!on && fgets(line, sizeof line, f)) {
        unsigned lport = 0, st = 0;
        /* "  0: 0FA8C0F4:0016 C90FA8C0:D2A4 01 ..." */
        if (sscanf(line, " %*d: %*8x:%4x %*8x:%*4x %2x", &lport, &st) == 2 && lport == 22 && st == 1) on = true;
    }
    fclose(f);
    return on;
}

static void poll_cb(lv_timer_t *t)
{
    time_t now = time(NULL);
    usb_mode_check();
    if (usb_scr) { hal_power_pressed(); return; }   /* niente standby mentre il computer usa la memoria */
    bool pressed = hal_power_pressed();
    if (sleep_scr) {
        /* risveglio: tasto premuto, oppure la sospensione è appena terminata dopo un vero sonno */
        if (pressed && !suspending) { hide_sleep(); return; }
        if (!suspending && suspend_returned && suspend_returned - sleep_since > 3 && suspend_returned >= sleep_since) {
            suspend_returned = 0;
            hide_sleep();
            return;
        }
        /* sospensione rifiutata (es. cavo USB): riprova ogni minuto */
        if (!suspending && now - sleep_since > 60) { sleep_since = now; try_suspend(); }
        return;
    }
    if (external_app) return;
    if (pressed && now - wake_at >= 2) { show_sleep("tasto"); return; }
    int minutes = atoi(config_get("standby_minuti", "10"));
    if (minutes > 0 && last_touch && now - last_touch > minutes * 60) {
        if (ssh_active()) { last_touch = now; log_msg("standby rimandato: SSH via cavo attivo"); }
        else show_sleep("inattività");
    }
}

void power_activity(void)
{
    time_t now = time(NULL);
    last_touch = now;
    if (now - last_activity < 30) return;
    last_activity = now;
}

void power_external_app(bool running) { external_app = running; last_touch = time(NULL); }

void power_init(void)
{
    last_touch = wake_at = time(NULL);
    /* lo standby automatico di powerd non funziona senza l'interfaccia Amazon: lo gestiamo noi */
    run_cmd("lipc-set-prop com.lab126.powerd preventScreenSaver 1", NULL);
    lv_timer_create(poll_cb, 150, NULL);
}
