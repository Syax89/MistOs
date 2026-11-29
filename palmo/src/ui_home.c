/* Palmo — home a griglia stile Palm OS: barra di stato, schede categoria, pagine di icone. */
#include "screens.h"
#include "lingua.h"
#include "apps.h"
#include "hal.h"
#include "launcher.h"
#include "store.h"
#include "sys.h"
#include "ui.h"
#include "updater.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define COLS      4
#define ROWS      4
#define STATUS_H  84
#define TABS_H    104
#define PAGER_H   120
#define ICON_SZ   156

static lv_obj_t *home, *status_time, *status_right, *tabs, *grid, *pager_lbl, *pager_bar;
static int page, n_pages_total;
static char category[48] = "Tutte";

static void build_grid(void);

/* ------------------------------------------------------------ barra di stato */
static void status_update(lv_timer_t *t)
{
    time_t now = time(NULL);
    char buf[64];
    strftime(buf, sizeof buf, "%H:%M", localtime(&now));
    lv_label_set_text(status_time, buf);
    char essid[96] = "";
    bool wifi = sys_wifi_enabled() && sys_wifi_connected(essid, sizeof essid);
    int bat = sys_battery_percent();
    snprintf(buf, sizeof buf, "%s%s   %s %d%%", wifi ? LV_SYMBOL_WIFI : "", updater_available() ? "   " LV_SYMBOL_REFRESH : "",
             sys_charging() ? LV_SYMBOL_CHARGE : (bat > 60 ? LV_SYMBOL_BATTERY_3 : bat > 25 ? LV_SYMBOL_BATTERY_2 : LV_SYMBOL_BATTERY_1), bat);
    lv_label_set_text(status_right, buf);
}

/* ------------------------------------------------------------------- schede */
static void tab_click(lv_event_t *e)
{
    const char *c = lv_event_get_user_data(e);
    snprintf(category, sizeof category, "%s", c);
    page = 0;
    hal_request_full_refresh();
    build_grid();
}

static void build_tabs(void)
{
    lv_obj_clean(tabs);
    static const char *cats[12];
    int n = apps_categories(cats, 12);
    bool found = false;
    for (int i = 0; i < n; i++) if (!strcmp(cats[i], category)) found = true;
    if (!found) snprintf(category, sizeof category, "Tutte");
    for (int i = 0; i < n; i++) {
        lv_obj_t *b = ui_button(tabs, apps_category_label(cats[i]), tab_click, (void *)cats[i]);
        lv_obj_set_style_text_font(b, FONT_S, 0);
        lv_obj_set_style_pad_hor(b, 26, 0);
        lv_obj_set_style_pad_ver(b, 12, 0);
        lv_obj_set_style_radius(b, 40, 0);
        if (!strcmp(cats[i], category)) {
            lv_obj_set_style_bg_color(b, lv_color_black(), 0);
            lv_obj_set_style_text_color(b, lv_color_white(), 0);
        }
    }
}

/* -------------------------------------------------------------------- icone */
static void initials(const char *name, char *out)
{
    /* prime lettere delle prime due parole (UTF-8 sicuro: prende un carattere intero) */
    int n = 0;
    const char *p = name;
    while (*p && n < 2) {
        while (*p == ' ' || *p == '-' || *p == '_') p++;
        if (!*p) break;
        int len = 1;
        unsigned char c = (unsigned char)*p;
        if (c >= 0xF0) len = 4; else if (c >= 0xE0) len = 3; else if (c >= 0xC0) len = 2;
        memcpy(out, p, (size_t)len);
        if (len == 1 && out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
        out += len;
        n++;
        while (*p && *p != ' ' && *p != '-' && *p != '_') p++;
    }
    *out = 0;
}

static lv_obj_t *make_icon(lv_obj_t *parent, app_t *a)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, ICON_SZ, ICON_SZ);
    lv_obj_set_style_radius(box, 34, 0);
    lv_obj_set_style_border_width(box, 4, 0);
    lv_obj_set_style_border_color(box, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(box, a->kind == APP_SYSTEM ? lv_color_black() : lv_color_white(), 0);
    lv_obj_set_style_clip_corner(box, true, 0);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(box, LV_OBJ_FLAG_EVENT_BUBBLE);

    if (a->icon && !strncmp(a->icon, "sym:", 4)) {
        lv_obj_t *l = lv_label_create(box);
        lv_label_set_text(l, a->icon + 4);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_48, 0);
        lv_obj_set_style_text_color(l, lv_color_white(), 0);
        lv_obj_set_style_transform_scale(l, 400, 0);
        lv_obj_center(l);
    } else if (a->icon) {
        char src[600];
        snprintf(src, sizeof src, "A:%s", a->icon);
        lv_obj_t *img = lv_image_create(box);
        lv_image_set_src(img, src);
        lv_image_set_inner_align(img, LV_IMAGE_ALIGN_CONTAIN);
        lv_obj_set_size(img, ICON_SZ - 16, ICON_SZ - 16);
        lv_obj_center(img);
    } else {
        char ini[16];
        initials(a->name, ini);
        lv_obj_t *l = lv_label_create(box);
        lv_label_set_text(l, ini);
        lv_obj_set_style_text_font(l, FONT_XL, 0);
        lv_obj_set_style_text_color(l, a->kind == APP_SYSTEM ? lv_color_white() : lv_color_black(), 0);
        lv_obj_center(l);
    }
    return box;
}

static void icon_click(lv_event_t *e)
{
    if (ui_tap_blocked()) return;   /* doppio tocco su "Indietro": non aprire l'app sotto il dito */
    app_t *a = apps_find(lv_event_get_user_data(e));
    if (!a) return;
    if (a->kind == APP_SYSTEM) { if (a->open_system) a->open_system(); return; }
    if (a->n_actions == 1) launcher_run(a, 0);
    else screen_app_actions(a);
}

static void icon_long(lv_event_t *e)
{
    app_t *a = apps_find(lv_event_get_user_data(e));
    if (a) screen_app_info(a);
}

static void swipe(lv_event_t *e)
{
    lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_active());
    if (d == LV_DIR_LEFT && page + 1 < n_pages_total) { page++; hal_request_full_refresh(); build_grid(); }
    else if (d == LV_DIR_RIGHT && page > 0) { page--; hal_request_full_refresh(); build_grid(); }
}

static void prev_click(lv_event_t *e) { if (page > 0) { page--; hal_request_full_refresh(); build_grid(); } }
static void next_click(lv_event_t *e) { if (page + 1 < n_pages_total) { page++; hal_request_full_refresh(); build_grid(); } }

static void build_grid(void)
{
    build_tabs();
    lv_obj_clean(grid);
    app_t *list[256];
    int n = 0;
    for (int i = 0; i < N_APPS && n < 256; i++)
        if (!strcmp(category, "Tutte") || !strcmp(category, APPS[i].category)) list[n++] = &APPS[i];
    int per_page = COLS * ROWS;
    n_pages_total = n ? (n + per_page - 1) / per_page : 1;
    if (page >= n_pages_total) page = n_pages_total - 1;

    int cw = HAL.width / COLS;
    int ch = (HAL.height - STATUS_H - TABS_H - PAGER_H) / ROWS;
    for (int i = page * per_page, k = 0; i < n && k < per_page; i++, k++) {
        app_t *a = list[i];
        lv_obj_t *cell = lv_obj_create(grid);
        lv_obj_remove_style_all(cell);
        lv_obj_set_size(cell, cw, ch);
        lv_obj_set_pos(cell, (k % COLS) * cw, (k / COLS) * ch);
        lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(cell, LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_set_style_bg_color(cell, lv_color_make(0xDD, 0xDD, 0xDD), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, LV_STATE_PRESSED);
        lv_obj_set_style_radius(cell, 24, 0);
        lv_obj_add_event_cb(cell, icon_click, LV_EVENT_SHORT_CLICKED, a->id);
        lv_obj_add_event_cb(cell, icon_long, LV_EVENT_LONG_PRESSED, a->id);
        lv_obj_t *ic = make_icon(cell, a);
        lv_obj_align(ic, LV_ALIGN_TOP_MID, 0, 18);
        lv_obj_t *l = lv_label_create(cell);
        lv_label_set_text(l, a->name);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_width(l, cw - 16);
        /* una riga sola per tutte le icone (come iOS): nomi lunghi con "…", griglia regolare */
        lv_obj_set_height(l, lv_font_get_line_height(FONT_S));
        lv_obj_set_style_text_font(l, FONT_S, 0);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(l, LV_ALIGN_TOP_MID, 0, ICON_SZ + 26);
    }
    if (n == 0) {
        lv_obj_t *l = ui_label(grid, _("Nessuna app in questa categoria.\nAprile dallo Store."), FONT_M);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
    }
    lv_label_set_text_fmt(pager_lbl, "%d / %d", page + 1, n_pages_total);
    /* con una sola pagina frecce e numero non servono: meno cose sullo schermo */
    if (n_pages_total <= 1) lv_obj_add_flag(pager_bar, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(pager_bar, LV_OBJ_FLAG_HIDDEN);
}

void home_on_show(void) { hal_request_full_refresh(); home_refresh(); }

void home_refresh(void)
{
    apps_scan();
    build_grid();
    status_update(NULL);
}


void home_create(void)
{
    home = lv_screen_active();
    lv_obj_remove_flag(home, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(home, swipe, LV_EVENT_GESTURE, NULL);

    lv_obj_t *bar = lv_obj_create(home);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, LV_PCT(100), STATUS_H);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(bar, 3, 0);
    lv_obj_set_style_pad_hor(bar, 28, 0);
    status_time = lv_label_create(bar);
    lv_obj_set_style_text_font(status_time, FONT_M, 0);
    lv_obj_align(status_time, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *brand = lv_label_create(bar);
    lv_label_set_text(brand, "MistOs");
    lv_obj_set_style_text_font(brand, FONT_L, 0);
    lv_obj_align(brand, LV_ALIGN_CENTER, 0, 0);
    status_right = lv_label_create(bar);
    lv_obj_set_style_text_font(status_right, FONT_M, 0);
    lv_obj_align(status_right, LV_ALIGN_RIGHT_MID, 0, 0);

    tabs = lv_obj_create(home);
    lv_obj_remove_style_all(tabs);
    lv_obj_set_size(tabs, LV_PCT(100), TABS_H);
    lv_obj_set_y(tabs, STATUS_H);
    lv_obj_set_flex_flow(tabs, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(tabs, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(tabs, 24, 0);
    lv_obj_set_style_pad_column(tabs, 16, 0);
    lv_obj_set_scroll_dir(tabs, LV_DIR_HOR);
    lv_obj_remove_flag(tabs, LV_OBJ_FLAG_SCROLL_MOMENTUM | LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scrollbar_mode(tabs, LV_SCROLLBAR_MODE_OFF);

    grid = lv_obj_create(home);
    lv_obj_remove_style_all(grid);
    lv_obj_set_size(grid, LV_PCT(100), HAL.height - STATUS_H - TABS_H - PAGER_H);
    lv_obj_set_y(grid, STATUS_H + TABS_H);
    lv_obj_remove_flag(grid, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(grid, LV_OBJ_FLAG_GESTURE_BUBBLE);

    lv_obj_t *pager = pager_bar = lv_obj_create(home);
    lv_obj_remove_style_all(pager);
    lv_obj_set_size(pager, LV_PCT(100), PAGER_H);
    lv_obj_align(pager, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_border_side(pager, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(pager, 3, 0);
    lv_obj_t *pb = ui_button(pager, LV_SYMBOL_LEFT, prev_click, NULL);
    lv_obj_set_width(pb, 200);
    lv_obj_align(pb, LV_ALIGN_LEFT_MID, 28, 0);
    lv_obj_t *nb = ui_button(pager, LV_SYMBOL_RIGHT, next_click, NULL);
    lv_obj_set_width(nb, 200);
    lv_obj_align(nb, LV_ALIGN_RIGHT_MID, -28, 0);
    pager_lbl = lv_label_create(pager);
    lv_obj_set_style_text_font(pager_lbl, FONT_M, 0);
    lv_obj_center(pager_lbl);

    ui_set_home(home_on_show);
    home_refresh();
    lv_timer_create(status_update, 60000, NULL);
}

