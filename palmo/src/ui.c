/* Palmo — elementi comuni dell'interfaccia. */
#include "ui.h"
#include "config.h"
#include "lingua.h"
#include "hal.h"
#include "util.h"

#include <pthread.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const lv_font_t *FONT_S, *FONT_M, *FONT_L, *FONT_XL, *FONT_TITLE;

#define FONT_DIR "/usr/java/lib/fonts/"
#define PAD      28
#define HDR_H    210

static lv_style_t st_screen, st_page, st_group, st_btn, st_btn_pr, st_row, st_row_pr, st_header, st_modal, st_card;

static const lv_font_t *load_font(const char *file, int size, const lv_font_t *fallback)
{
    char path[256];
    snprintf(path, sizeof path, "A:" FONT_DIR "%s", file);
    if (!file_exists(path + 2)) return fallback;
    lv_font_t *f = lv_tiny_ttf_create_file(path, size);
    if (!f) return fallback;
    f->fallback = fallback;   /* simboli (frecce, Wi-Fi, batteria) dal font incluso */
    return f;
}

void ui_init(void)
{
    /* dimensione del testo: config "testo" = piccolo / normale / grande */
    const char *ts = config_get("testo", "normale");
    int pct = !strcmp(ts, "grande") ? 118 : !strcmp(ts, "piccolo") ? 88 : 100;
#define SZ(x) ((x) * pct / 100)
    FONT_S     = load_font("Amazon-Ember-Regular.ttf", SZ(30), &lv_font_montserrat_24);
    FONT_M     = load_font("Amazon-Ember-Regular.ttf", SZ(38), &lv_font_montserrat_32);
    FONT_L     = load_font("Amazon-Ember-Medium.ttf", SZ(46), &lv_font_montserrat_32);
    FONT_XL    = load_font("Amazon-Ember-Bold.ttf", SZ(72), &lv_font_montserrat_48);
    FONT_TITLE = load_font("Amazon-Ember-Bold.ttf", SZ(48), &lv_font_montserrat_48);
#undef SZ

    lv_style_init(&st_screen);
    lv_style_set_bg_color(&st_screen, lv_color_white());
    lv_style_set_bg_opa(&st_screen, LV_OPA_COVER);
    lv_style_set_text_color(&st_screen, lv_color_black());
    lv_style_set_text_font(&st_screen, FONT_M);

    lv_style_init(&st_page);
    lv_style_set_bg_color(&st_page, lv_color_make(0xEE, 0xEE, 0xEE));

    lv_style_init(&st_group);
    lv_style_set_bg_color(&st_group, lv_color_white());
    lv_style_set_bg_opa(&st_group, LV_OPA_COVER);
    lv_style_set_radius(&st_group, 28);
    lv_style_set_border_width(&st_group, 0);
    lv_style_set_pad_hor(&st_group, 28);
    lv_style_set_pad_ver(&st_group, 4);
    lv_style_set_clip_corner(&st_group, true);

    lv_style_init(&st_btn);
    lv_style_set_bg_color(&st_btn, lv_color_white());
    lv_style_set_bg_opa(&st_btn, LV_OPA_COVER);
    lv_style_set_border_color(&st_btn, lv_color_black());
    lv_style_set_border_width(&st_btn, 4);
    lv_style_set_radius(&st_btn, 18);
    lv_style_set_shadow_width(&st_btn, 0);
    lv_style_set_text_color(&st_btn, lv_color_black());
    lv_style_set_pad_all(&st_btn, 20);

    lv_style_init(&st_btn_pr);
    lv_style_set_bg_color(&st_btn_pr, lv_color_black());
    lv_style_set_text_color(&st_btn_pr, lv_color_white());

    lv_style_init(&st_row);
    lv_style_set_bg_opa(&st_row, LV_OPA_TRANSP);
    lv_style_set_border_side(&st_row, LV_BORDER_SIDE_TOP);
    lv_style_set_border_color(&st_row, lv_color_make(0xCC, 0xCC, 0xCC));
    lv_style_set_border_width(&st_row, 2);
    lv_style_set_radius(&st_row, 0);
    lv_style_set_pad_ver(&st_row, 22);
    lv_style_set_pad_hor(&st_row, 8);

    lv_style_init(&st_row_pr);
    lv_style_set_bg_opa(&st_row_pr, LV_OPA_COVER);
    lv_style_set_bg_color(&st_row_pr, lv_color_make(0xDD, 0xDD, 0xDD));

    lv_style_init(&st_header);
    lv_style_set_bg_color(&st_header, lv_color_make(0xEE, 0xEE, 0xEE));
    lv_style_set_bg_opa(&st_header, LV_OPA_COVER);
    lv_style_set_border_side(&st_header, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_border_width(&st_header, 2);
    lv_style_set_border_color(&st_header, lv_color_make(0xBB, 0xBB, 0xBB));
    lv_style_set_radius(&st_header, 0);
    lv_style_set_pad_all(&st_header, 12);

    lv_style_init(&st_modal);
    lv_style_set_bg_color(&st_modal, lv_color_white());
    lv_style_set_bg_opa(&st_modal, LV_OPA_COVER);
    lv_style_set_border_width(&st_modal, 3);
    lv_style_set_border_color(&st_modal, lv_color_black());
    lv_style_set_radius(&st_modal, 36);
    lv_style_set_pad_all(&st_modal, 36);
    lv_style_set_shadow_width(&st_modal, 0);

    lv_style_init(&st_card);
    lv_style_set_bg_opa(&st_card, LV_OPA_TRANSP);
    lv_style_set_border_width(&st_card, 0);
    lv_style_set_pad_all(&st_card, 0);
    lv_style_set_radius(&st_card, 0);

    /* niente animazioni: sull'e-ink producono solo scie */
    lv_obj_add_style(lv_screen_active(), &st_screen, 0);
    lv_obj_set_style_text_font(lv_layer_top(), FONT_M, 0);
    lv_obj_set_style_text_color(lv_layer_top(), lv_color_black(), 0);
}

/* ------------------------------------------------------------------ pagine */
/* Doppio tocco: dopo un cambio di pagina il secondo tocco cadrebbe sulla pagina nuova (e magari ne
 * aprirebbe un'altra). Per 0,4 s i tocchi su righe e pulsanti vengono ignorati. */
static uint32_t screen_changed_ms;
bool ui_tap_blocked(void)
{
    /* conta sia il momento del cambio sia la fine del disegno sull'e-ink (che può durare di più) */
    /* e uno swipe che finisce sulla stessa riga non è un tocco */
    return hal_touch_dragged() || lv_tick_elaps(screen_changed_ms) < 400 || lv_tick_elaps(hal_screen_changed_ms) < 400;
}
static void tap_guard(lv_event_t *e)
{
    if (ui_tap_blocked()) lv_event_stop_processing(e);
}
static void add_click(lv_obj_t *o, lv_event_cb_t cb, void *user)
{
    lv_obj_add_event_cb(o, tap_guard, LV_EVENT_CLICKED, NULL);   /* prima del cb dell'utente */
    lv_obj_add_event_cb(o, cb, LV_EVENT_CLICKED, user);
}

#define MAX_PAGES 12
static lv_obj_t  *pages[MAX_PAGES];
static ui_page_cb page_show[MAX_PAGES];
static int        n_pages;    /* pages[0] = home (screen iniziale) */

static void back_cb(lv_event_t *e) { ui_page_pop(); }

lv_obj_t *ui_page_push(const char *title)
{
    log_msg("pagina: %s", title);   /* usato dal collaudo automatico */
    if (n_pages == 0) { pages[0] = lv_screen_active(); n_pages = 1; }
    if (n_pages >= MAX_PAGES) return NULL;
    screen_changed_ms = lv_tick_get();
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_add_style(scr, &st_screen, 0);
    lv_obj_add_style(scr, &st_page, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *hdr = lv_obj_create(scr);
    lv_obj_add_style(hdr, &st_header, 0);
    lv_obj_set_size(hdr, LV_PCT(100), HDR_H);
    lv_obj_remove_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *back = ui_button(hdr, trs(LV_SYMBOL_LEFT " ", "Indietro"), back_cb, NULL);
    lv_obj_set_style_text_font(back, FONT_M, 0);
    lv_obj_set_style_border_width(back, 0, 0);
    lv_obj_set_style_bg_opa(back, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_hor(back, 8, 0);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_t *t = lv_label_create(hdr);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_font(t, FONT_XL, 0);
    lv_obj_align(t, LV_ALIGN_BOTTOM_LEFT, 16, -4);

    lv_obj_t *content = lv_obj_create(scr);
    lv_obj_add_style(content, &st_card, 0);
    lv_obj_set_size(content, LV_PCT(100), HAL.height - HDR_H);
    lv_obj_set_y(content, HDR_H);
    lv_obj_set_style_pad_hor(content, PAD, 0);
    lv_obj_set_style_pad_ver(content, 16, 0);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(content, 10, 0);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_scroll_dir(content, LV_DIR_VER);
    /* e-ink: niente inerzia né rimbalzo, lo scroll si ferma dove si alza il dito */
    lv_obj_remove_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM | LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_user_data(scr, hdr);

    pages[n_pages] = scr;
    page_show[n_pages] = NULL;
    n_pages++;
    hal_request_screen_change();
    lv_screen_load(scr);
    return content;
}

lv_obj_t *ui_page_header(void) { return n_pages > 1 ? lv_obj_get_user_data(pages[n_pages - 1]) : NULL; }
void ui_page_on_show(ui_page_cb cb) { if (n_pages > 1) page_show[n_pages - 1] = cb; }

void ui_set_home(ui_page_cb on_show)
{
    if (n_pages == 0) { pages[0] = lv_screen_active(); n_pages = 1; }
    page_show[0] = on_show;
}

void ui_page_pop(void)
{
    if (n_pages <= 1) return;
    lv_obj_t *old = pages[--n_pages];
    screen_changed_ms = lv_tick_get();
    hal_request_screen_change();
    lv_screen_load(pages[n_pages - 1]);
    lv_obj_delete_async(old);
    if (page_show[n_pages - 1]) page_show[n_pages - 1]();
    screen_changed_ms = lv_tick_get();   /* page_show può essere lento (es. home: rilegge le app) */
}

void ui_page_drop(void)
{
    /* toglie la pagina in cima senza mostrare quella sotto (la sostituirà subito un ui_page_push) */
    if (n_pages <= 1) return;
    lv_obj_delete_async(pages[--n_pages]);
}

void ui_page_home(void)
{
    screen_changed_ms = lv_tick_get();
    while (n_pages > 1) {
        lv_obj_t *old = pages[--n_pages];
        lv_obj_delete_async(old);
    }
    if (n_pages) {
        hal_request_screen_change();
        lv_screen_load(pages[0]);
        if (page_show[0]) page_show[0]();
    }
}

/* -------------------------------------------------------------- elementi */
lv_obj_t *ui_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_add_style(b, &st_btn, 0);
    lv_obj_add_style(b, &st_btn_pr, LV_STATE_PRESSED);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    if (cb) add_click(b, cb, user);
    return b;
}

lv_obj_t *ui_label(lv_obj_t *parent, const char *text, const lv_font_t *font)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, LV_PCT(100));
    if (font) lv_obj_set_style_text_font(l, font, 0);
    return l;
}

lv_obj_t *ui_footer(lv_obj_t *parent, const char *text)
{
    lv_obj_t *l = ui_label(parent, text, FONT_S);
    lv_obj_set_style_text_color(l, lv_color_make(0x55, 0x55, 0x55), 0);
    lv_obj_set_style_pad_hor(l, 28, 0);
    return l;
}

lv_obj_t *ui_group(lv_obj_t *parent)
{
    lv_obj_t *g = lv_obj_create(parent);
    lv_obj_remove_style_all(g);
    lv_obj_add_style(g, &st_group, 0);
    lv_obj_set_size(g, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(g, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(g, LV_OBJ_FLAG_SCROLLABLE);
    return g;
}

lv_obj_t *ui_primary_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user)
{
    lv_obj_t *b = ui_button(parent, text, cb, user);
    lv_obj_set_style_bg_color(b, lv_color_black(), 0);
    lv_obj_set_style_text_color(b, lv_color_white(), 0);
    lv_obj_set_style_radius(b, 40, 0);
    lv_obj_set_style_bg_color(b, lv_color_make(0x55, 0x55, 0x55), LV_STATE_PRESSED);
    lv_obj_set_width(b, LV_PCT(100));
    return b;
}

lv_obj_t *ui_section(lv_obj_t *parent, const char *title)
{
    if (!title) {   /* solo spazio tra due gruppi, come in iOS */
        lv_obj_t *sp = lv_obj_create(parent);
        lv_obj_remove_style_all(sp);
        lv_obj_set_size(sp, LV_PCT(100), 18);
        return sp;
    }
    lv_obj_t *l = ui_label(parent, title, FONT_S);
    lv_obj_set_style_text_color(l, lv_color_make(0x55, 0x55, 0x55), 0);
    lv_obj_set_style_pad_top(l, 30, 0);
    lv_obj_set_style_pad_left(l, 28, 0);
    return l;
}

static lv_obj_t *row_base(lv_obj_t *parent, const char *title, const char *subtitle, lv_obj_t **text_col)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_add_style(r, &st_row, 0);
    lv_obj_add_style(r, &st_row_pr, LV_STATE_PRESSED);
    lv_obj_set_width(r, LV_PCT(100));
    lv_obj_set_height(r, LV_SIZE_CONTENT);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    if (lv_obj_get_index(r) == 0) lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_t *col = lv_obj_create(r);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, LV_PCT(78), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(col, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(col, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_t *t = lv_label_create(col);
    lv_label_set_text(t, title);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, LV_PCT(100));
    lv_obj_set_style_text_font(t, FONT_M, 0);
    if (subtitle && *subtitle) {
        lv_obj_t *s = lv_label_create(col);
        lv_label_set_text(s, subtitle);
        lv_label_set_long_mode(s, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(s, LV_PCT(100));
        lv_obj_set_style_text_font(s, FONT_S, 0);
        lv_obj_set_style_text_color(s, lv_color_make(0x44, 0x44, 0x44), 0);
    }
    if (text_col) *text_col = col;
    return r;
}

lv_obj_t *ui_row(lv_obj_t *parent, const char *title, const char *subtitle, lv_event_cb_t cb, void *user)
{
    lv_obj_t *r = row_base(parent, title, subtitle, NULL);
    if (cb) {
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        add_click(r, cb, user);
        lv_obj_t *arrow = lv_label_create(r);
        lv_label_set_text(arrow, LV_SYMBOL_RIGHT);
        lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, 0, 0);
    } else {
        lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
    }
    return r;
}

lv_obj_t *ui_action_row(lv_obj_t *parent, const char *title, lv_event_cb_t cb, void *user)
{
    lv_obj_t *r = row_base(parent, title, NULL, NULL);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    add_click(r, cb, user);
    lv_obj_t *col = lv_obj_get_child(r, 0);
    lv_obj_set_width(col, LV_PCT(100));
    lv_obj_t *t = lv_obj_get_child(col, 0);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(t, FONT_L, 0);
    return r;
}

/* doppio tocco o swipe su un interruttore: lo stato è già cambiato, si rimette com'era */
static void switch_guard(lv_event_t *e)
{
    if (!ui_tap_blocked()) return;
    lv_obj_t *sw = lv_event_get_target(e);
    lv_obj_set_state(sw, LV_STATE_CHECKED, !lv_obj_has_state(sw, LV_STATE_CHECKED));
    lv_event_stop_processing(e);
}

lv_obj_t *ui_switch_row(lv_obj_t *parent, const char *title, const char *subtitle, bool on, lv_event_cb_t cb, void *user)
{
    lv_obj_t *r = row_base(parent, title, subtitle, NULL);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_set_size(sw, 130, 66);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(sw, lv_color_make(0xCC, 0xCC, 0xCC), LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, lv_color_black(), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(sw, 3, LV_PART_MAIN);
    lv_obj_set_style_border_color(sw, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_border_width(sw, 3, LV_PART_KNOB);
    lv_obj_set_style_border_color(sw, lv_color_black(), LV_PART_KNOB);
    lv_obj_set_style_anim_duration(sw, 0, 0);
    if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, switch_guard, LV_EVENT_VALUE_CHANGED, NULL);   /* prima del cb dell'utente */
    if (cb) lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, user);
    return sw;
}

/* ------------------------------------------------- pagina di scelta (stile iOS) */
static ui_choice_cb choice_cb;
static void choice_click(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    ui_choice_cb cb = choice_cb;
    ui_page_pop();
    if (cb) cb(i);
}
void ui_choice(const char *title, const char *const *labels, int n, int current, ui_choice_cb cb)
{
    choice_cb = cb;
    lv_obj_t *c = ui_page_push(title);
    lv_obj_t *g = ui_group(c);
    for (int i = 0; i < n; i++) {
        lv_obj_t *r = row_base(g, labels[i], NULL, NULL);
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        add_click(r, choice_click, (void *)(intptr_t)i);
        if (i == current) {
            lv_obj_t *ok = lv_label_create(r);
            lv_label_set_text(ok, LV_SYMBOL_OK);
            lv_obj_align(ok, LV_ALIGN_RIGHT_MID, 0, 0);
        }
    }
}

/* ----------------------------------------------------------------- toast */
static lv_obj_t *toast;
static void toast_del(lv_timer_t *t) { if (toast) { lv_obj_delete(toast); toast = NULL; } lv_timer_delete(t); }

void ui_toast(const char *fmt, ...)
{
    char msg[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    if (toast) lv_obj_delete(toast);
    toast = lv_obj_create(lv_layer_top());
    lv_obj_add_style(toast, &st_modal, 0);
    lv_obj_set_style_bg_color(toast, lv_color_black(), 0);
    lv_obj_set_style_pad_all(toast, 24, 0);
    lv_obj_set_size(toast, LV_PCT(90), LV_SIZE_CONTENT);
    lv_obj_align(toast, LV_ALIGN_BOTTOM_MID, 0, -60);
    lv_obj_t *l = lv_label_create(toast);
    lv_label_set_text(l, msg);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, LV_PCT(100));
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_obj_set_style_text_font(l, FONT_M, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_timer_create(toast_del, 3000, NULL);
    log_msg("toast: %s", msg);
}

/* --------------------------------------------------------- finestre modali */
static lv_obj_t *modal_open(lv_obj_t **box)
{
    screen_changed_ms = lv_tick_get();   /* il secondo tocco di un doppio tocco non deve premere "Sì" */
    lv_obj_t *bg = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(bg);
    lv_obj_set_size(bg, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(bg, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(bg, LV_OPA_50, 0);
    lv_obj_add_flag(bg, LV_OBJ_FLAG_CLICKABLE);
    *box = lv_obj_create(bg);
    lv_obj_add_style(*box, &st_modal, 0);
    lv_obj_set_width(*box, LV_PCT(88));
    lv_obj_set_height(*box, LV_SIZE_CONTENT);
    lv_obj_center(*box);
    lv_obj_set_flex_flow(*box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(*box, 24, 0);
    lv_obj_remove_flag(*box, LV_OBJ_FLAG_SCROLLABLE);
    hal_request_screen_change();
    return bg;
}

typedef struct { lv_obj_t *bg; ui_confirm_cb cb; void *user; } confirm_t;

static void confirm_click(lv_event_t *e)
{
    confirm_t *c = lv_event_get_user_data(e);
    bool ok = lv_obj_get_user_data(lv_event_get_target(e)) != NULL;
    lv_obj_delete_async(c->bg);
    hal_request_full_refresh();
    if (c->cb) c->cb(ok, c->user);
    free(c);
}

void ui_confirm(const char *msg, const char *yes, const char *no, ui_confirm_cb cb, void *user)
{
    lv_obj_t *box;
    confirm_t *c = calloc(1, sizeof *c);
    c->bg = modal_open(&box);
    c->cb = cb;
    c->user = user;
    lv_obj_t *l = ui_label(box, msg, FONT_M);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *btns = lv_obj_create(box);
    lv_obj_add_style(btns, &st_card, 0);
    lv_obj_set_size(btns, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(btns, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(btns, 24, 0);
    if (no) {
        lv_obj_t *b = ui_button(btns, no, confirm_click, c);
        lv_obj_set_user_data(b, NULL);
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_style_radius(b, 40, 0);
    }
    lv_obj_t *b = ui_button(btns, yes, confirm_click, c);
    lv_obj_set_user_data(b, (void *)1);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_style_radius(b, 40, 0);
    lv_obj_set_style_bg_color(b, lv_color_black(), 0);
    lv_obj_set_style_text_color(b, lv_color_white(), 0);
}

typedef struct { lv_obj_t *bg, *ta; ui_input_cb cb; void *user; } input_t;

static void input_done(lv_event_t *e)
{
    input_t *in = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    char *txt = (code == LV_EVENT_READY) ? xstrdup(lv_textarea_get_text(in->ta)) : NULL;
    lv_obj_delete_async(in->bg);
    hal_request_full_refresh();
    if (in->cb) in->cb(txt, in->user);
    if (txt) { memset(txt, 0, strlen(txt)); free(txt); }
    free(in);
}

void ui_input(const char *title, const char *initial, bool password, ui_input_cb cb, void *user)
{
    screen_changed_ms = lv_tick_get();
    input_t *in = calloc(1, sizeof *in);
    in->cb = cb;
    in->user = user;
    in->bg = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(in->bg);
    lv_obj_add_style(in->bg, &st_screen, 0);
    lv_obj_set_size(in->bg, LV_PCT(100), LV_PCT(100));
    lv_obj_add_flag(in->bg, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *t = lv_label_create(in->bg);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_font(t, FONT_TITLE, 0);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 32, 40);
    in->ta = lv_textarea_create(in->bg);
    lv_textarea_set_one_line(in->ta, true);
    lv_textarea_set_password_mode(in->ta, password);
    lv_textarea_set_text(in->ta, initial ? initial : "");
    lv_obj_set_width(in->ta, HAL.width - 64);
    lv_obj_align(in->ta, LV_ALIGN_TOP_MID, 0, 140);
    lv_obj_set_style_text_font(in->ta, FONT_L, 0);
    lv_obj_set_style_border_width(in->ta, 4, 0);
    lv_obj_set_style_border_color(in->ta, lv_color_black(), 0);
    lv_obj_set_style_anim_duration(in->ta, 0, LV_PART_CURSOR);
    lv_obj_add_state(in->ta, LV_STATE_FOCUSED);
    lv_obj_t *kb = lv_keyboard_create(in->bg);
    lv_obj_set_size(kb, HAL.width, HAL.height / 2);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(kb, FONT_M, 0);
    lv_obj_set_style_bg_color(kb, lv_color_white(), 0);
    lv_obj_set_style_bg_color(kb, lv_color_white(), LV_PART_ITEMS);
    lv_obj_set_style_border_width(kb, 2, LV_PART_ITEMS);
    lv_obj_set_style_border_color(kb, lv_color_black(), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, lv_color_black(), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(kb, lv_color_white(), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(kb, lv_color_black(), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, lv_color_white(), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_keyboard_set_textarea(kb, in->ta);
    lv_obj_add_event_cb(kb, input_done, LV_EVENT_READY, in);
    lv_obj_add_event_cb(kb, input_done, LV_EVENT_CANCEL, in);
    hal_request_full_refresh();
}

static lv_obj_t *busy_bg;
void ui_busy(const char *msg)
{
    if (busy_bg) { lv_obj_delete(busy_bg); busy_bg = NULL; hal_request_full_refresh(); }
    if (!msg) return;
    lv_obj_t *box;
    busy_bg = modal_open(&box);
    lv_obj_t *l = ui_label(box, msg, FONT_L);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    ui_label(box, _("Attendere…"), FONT_S);
    lv_refr_now(NULL);
}

/* ------------------------------------------------------- lavori in thread */
typedef struct { job_fn work, done; void *arg; volatile bool finished; } job_t;

static void *job_thread(void *p)
{
    job_t *j = p;
    j->work(j->arg);
    j->finished = true;
    return NULL;
}

static void job_poll(lv_timer_t *t)
{
    job_t *j = lv_timer_get_user_data(t);
    if (!j->finished) return;
    lv_timer_delete(t);
    ui_busy(NULL);
    if (j->done) j->done(j->arg);
    free(j);
}

void job_run(const char *busy_msg, job_fn work, job_fn done, void *arg)
{
    job_t *j = calloc(1, sizeof *j);
    j->work = work;
    j->done = done;
    j->arg = arg;
    if (busy_msg) ui_busy(busy_msg);
    pthread_t th;
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 256 * 1024);
    if (pthread_create(&th, &at, job_thread, j) != 0) { work(arg); j->finished = true; }
    pthread_attr_destroy(&at);
    lv_timer_create(job_poll, 200, j);
}
