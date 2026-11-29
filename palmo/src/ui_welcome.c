/* Palmo — benvenuto al primo avvio: Wi-Fi, lettore di libri, avvio diretto. */
#include "screens.h"
#include "lingua.h"
#include "sys.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>
#include <string.h>

#define WELCOME_FLAG PALMO_STATO "/benvenuto-fatto"

static void done_click(lv_event_t *e)
{
    file_write(WELCOME_FLAG, "1\n");
    ui_page_home();
}

static void wifi_click(lv_event_t *e)     { screen_wifi(); }
static void books_click(lv_event_t *e)    { screen_books(); }
static void settings_click(lv_event_t *e) { screen_settings(); }

bool welcome_needed(void) { return !file_exists(WELCOME_FLAG); }

void screen_welcome(void)
{
    lv_obj_t *c = ui_page_push(_("Benvenuto"));
    ui_label(c, _("MistOs è pronto. Tre passi per iniziare:"), FONT_M);

    char essid[96] = "";
    bool wifi = sys_wifi_enabled() && sys_wifi_connected(essid, sizeof essid);
    bool ko = file_exists("/mnt/us/koreader/koreader.sh");
    bool boot = file_exists("/etc/upstart/palmo.conf");

    lv_obj_t *g = ui_group(c);
    char sub[128];
    snprintf(sub, sizeof sub, wifi ? _("Connesso a %s") : _("Serve per lo Store e gli aggiornamenti"), essid);
    ui_row(g, wifi ? trs(LV_SYMBOL_OK "  ", "1. Wi-Fi") : _("1. Collegati al Wi-Fi"), sub, wifi_click, NULL);
    ui_row(g, ko ? trs(LV_SYMBOL_OK "  ", "2. Lettore di libri") : _("2. Installa KOReader"),
           ko ? _("KOReader è installato") : _("Per leggere EPUB, PDF, MOBI e fumetti"), books_click, NULL);
    ui_row(g, boot ? trs(LV_SYMBOL_OK "  ", "3. Avvio diretto") : _("3. Avvio diretto"),
           boot ? _("Il Kindle si accende in MistOs") : _("Impostazioni › Avvio e standby"), settings_click, NULL);

    ui_section(c, _("DA SAPERE"));
    lv_obj_t *tips = ui_label(c, _("• Per tornare a MistOs chiudi l'app dal suo menu (KOReader: Menu › Esci) o tieni premuto l'angolo in alto a sinistra.\n"
                "• Tieni premuta un'icona per informazioni o per rimuovere l'app.\n"
                "• Telemetria e aggiornamenti automatici di Amazon sono bloccati."), FONT_S);
    lv_obj_set_style_pad_hor(tips, 28, 0);   /* allineato al titolo «Da sapere»; nero: va letto */
    lv_obj_t *b = ui_primary_button(c, _("Inizia"), done_click, NULL);
    lv_obj_set_style_margin_top(b, 30, 0);
}
