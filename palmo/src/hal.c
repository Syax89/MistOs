/* Palmo — strato hardware. Vedi hal.h. */
#include "hal.h"
#include "fbink.h"
#include "power.h"
#include "eink/mxcfb-kindle.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define TOUCH_DEV  "/dev/input/event1"
#define POWER_DEV  "/dev/input/event0"
#define HOME_ZONE  160         /* lato (px) dell'angolo per il gesto home */
#define HOME_HOLD  1200        /* ms di pressione per il gesto home */

hal_t HAL;

static int           fb_fd = -1;
static unsigned char *fb_mem;
static size_t        fb_len;
static int           fb_stride, fb_xoff, fb_yoff;
static FBInkConfig   cfg;
static uint8_t       *draw_buf;

static int  touch_fd = -1, power_fd = -1;
static int  t_x, t_y;
static bool t_down;
static bool paused;
static bool power_hit;
static bool theme_dark;


static uint32_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

/* registro LVGL: scarta "cache not allocated" di TinyTTF (glyph assente nel font Amazon Ember:
 * LVGL usa già il font di ripiego, ma lo scriverebbe per ogni carattere a ogni ridisegno) */
static void lv_log_cb(lv_log_level_t level, const char *buf)
{
    (void)level;
    if (strstr(buf, "cache not allocated")) return;
    fputs(buf, stderr);
}

/* ---------------------------------------------------------------- e-ink
 * Strategia (come KOReader e l'interfaccia Kindle, vedi docs/ARCHITETTURA.md):
 *  - dito che trascina (scroll, cursore): fotogrammi DU in bianco e nero (~260 ms), al massimo uno
 *    ogni MOTION_MS; i fotogrammi intermedi si disegnano in memoria ma non si mandano al pannello;
 *  - fine del trascinamento: una pulizia REAGL (toglie le scie senza lampeggio) dell'area mossa;
 *  - tocchi, interruttori, tastiera: GC16_FAST solo sul rettangolo cambiato;
 *  - cambio di pagina / finestra: REAGL a tutto schermo (pulito, senza lampeggio);
 *  - lampeggio nero (GC16 FULL) quando il "ghosting" accumulato supera la soglia, per schermate
 *    che restano a lungo (sospensione, chiavetta USB) e al ritorno da un'app esterna.
 * Ogni aggiornamento ha un marcatore: prima di un aggiornamento FULL si aspetta la fine del
 * precedente (il driver fonderebbe aggiornamenti diversi sovrapposti in un lampeggio). */
#define MOTION_MS    300      /* intervallo minimo fra due fotogrammi durante il trascinamento */
#define SETTLE_MS    180      /* quiete dopo il rilascio prima della pulizia */
#define DRAG_PX      40       /* spostamento del dito oltre cui un tocco diventa trascinamento */
#define GHOST_LIMIT  40       /* unità di ghosting prima di un lampeggio (pagina/pulizia = 4): ~10 pagine */
#define REFR_IDLE    40       /* ms fra due ridisegni di LVGL (normale) */
#define REFR_MOTION  90       /* ms fra due ridisegni durante il trascinamento: meno lavoro inutile */

enum { RQ_NONE, RQ_CLEAN, RQ_FLASH };
static int      full_rq = RQ_FLASH;          /* il primo disegno è un lampeggio */
static bool     screen_change;
static bool     eink_debug;
static bool     rq_rendered;               /* LVGL ha disegnato dopo la richiesta */
static int      ghost;
static uint32_t marker;
static bool     in_motion;
static uint32_t motion_last_ms, last_du_ms;
static int      t_x0, t_y0;                  /* dove è iniziato il tocco */
static bool     t_dragged;
uint32_t        hal_screen_changed_ms;

typedef struct { int x1, y1, x2, y2; } rect_t;
static rect_t pend = { 1 << 30, 1 << 30, -1, -1 };     /* disegnato in memoria, non ancora sul pannello */
static rect_t moved = { 1 << 30, 1 << 30, -1, -1 };    /* area aggiornata in DU durante il trascinamento */

static bool rect_empty(const rect_t *r) { return r->x2 < r->x1; }
static void rect_clear(rect_t *r) { r->x1 = r->y1 = 1 << 30; r->x2 = r->y2 = -1; }
static void rect_add(rect_t *r, const rect_t *a)
{
    if (rect_empty(a)) return;
    if (a->x1 < r->x1) r->x1 = a->x1;
    if (a->y1 < r->y1) r->y1 = a->y1;
    if (a->x2 > r->x2) r->x2 = a->x2;
    if (a->y2 > r->y2) r->y2 = a->y2;
}

static void eink_wait(void)
{
    if (!marker) return;
    struct mxcfb_update_marker_data m = { .update_marker = marker, .collision_test = 0 };
    ioctl(fb_fd, MXCFB_WAIT_FOR_UPDATE_COMPLETE, &m);    /* il driver ha un timeout di 5 s */
}

/* r == NULL: tutto lo schermo */
static void eink_send(const rect_t *r, uint32_t wfm, bool full, unsigned flags)
{
    struct mxcfb_rect reg;
    if (r) {
        reg.left = (uint32_t)(r->x1 + fb_xoff); reg.top = (uint32_t)(r->y1 + fb_yoff);
        reg.width = (uint32_t)(r->x2 - r->x1 + 1); reg.height = (uint32_t)(r->y2 - r->y1 + 1);
    } else {
        reg.left = 0; reg.top = 0;
        reg.width = (uint32_t)(HAL.width + fb_xoff); reg.height = (uint32_t)(HAL.height + fb_yoff);
    }
    if (full) eink_wait();
    if (++marker == 0) marker = 1;
    struct mxcfb_update_data u = {
        .update_region = reg,
        .waveform_mode = wfm,
        .update_mode = full ? UPDATE_MODE_FULL : UPDATE_MODE_PARTIAL,
        .update_marker = marker,
        .hist_bw_waveform_mode = wfm == WAVEFORM_MODE_REAGL ? WAVEFORM_MODE_REAGL : WAVEFORM_MODE_DU,
        .hist_gray_waveform_mode = wfm == WAVEFORM_MODE_REAGL ? WAVEFORM_MODE_REAGL : WAVEFORM_MODE_GC16_FAST,
        .temp = TEMP_USE_AUTO,             /* sensore di temperatura, come FBInk */
        .flags = flags,
    };
    if (eink_debug)       /* diagnostica: touch /var/run/palmo-eink-debug prima di avviare Palmo */
        fprintf(stderr, "eink %u ms wfm=%u %s %ux%u+%u+%u ghost=%d\n", now_ms() % 100000, wfm,
                full ? "FULL" : "part", reg.width, reg.height, reg.left, reg.top, ghost);
    if (ioctl(fb_fd, MXCFB_SEND_UPDATE, &u) < 0) {
        /* ripiego: FBInk (stesso ioctl, ma sa gestire eventuali varianti del driver) */
        cfg.wfm_mode = full && wfm == WAVEFORM_MODE_GC16 ? WFM_GC16 : WFM_GL16;
        cfg.is_flashing = full;
        fbink_refresh(fb_fd, reg.top, reg.left, reg.width, reg.height, &cfg);
        marker = 0;                        /* marcatore non inviato: niente attesa sul prossimo */
    }
}

static int ghost_limit(void) { return theme_dark ? GHOST_LIMIT / 2 : GHOST_LIMIT; }

/* aggiornamento a tutto schermo: pulito (REAGL) o lampeggio nero (GC16) se serve */
static void eink_full(bool flash)
{
    if (flash || ghost >= ghost_limit()) {
        eink_send(NULL, WAVEFORM_MODE_GC16, true, 0);
        ghost = 0;
    } else {
        eink_send(NULL, WAVEFORM_MODE_REAGL, true, 0);
        ghost += 4;
    }
    if (screen_change) { hal_screen_changed_ms = lv_tick_get(); screen_change = false; }
    rect_clear(&pend);
    rect_clear(&moved);
    full_rq = RQ_NONE;
    rq_rendered = false;
}

static void set_refr_period(uint32_t ms)
{
    lv_timer_t *t = lv_display_get_refr_timer(HAL.disp);
    if (t) lv_timer_set_period(t, ms);
}

static bool finger_moving(void)
{
    if (!t_down) return false;
    if (t_dragged) return true;
    lv_indev_t *i = HAL.touch;
    return i && lv_indev_get_scroll_obj(i) != NULL;
}

/* Decide cosa mandare al pannello. from_flush: appena finito un disegno di LVGL (solo allora una
 * richiesta di aggiornamento completo vede già il contenuto nuovo); altrimenti dal ciclo principale,
 * per i fotogrammi rimandati e la pulizia di fine trascinamento. */
static void eink_service(bool from_flush)
{
    if (paused) return;
    uint32_t now = now_ms();
    if (from_flush && full_rq != RQ_NONE) rq_rendered = true;
    /* lampeggio (sospensione, ritorno da un'app): subito, anche a metà di un trascinamento —
     * chi lo chiede (lv_refr_now) conta che sia già partito */
    if (from_flush && full_rq == RQ_FLASH) {
        if (in_motion) { in_motion = false; set_refr_period(REFR_IDLE); }
        eink_full(true);
        return;
    }
    bool moving = finger_moving();

    if (moving) {
        if (!in_motion) { in_motion = true; set_refr_period(REFR_MOTION); }
        motion_last_ms = now;
        if (!rect_empty(&pend) && now - last_du_ms >= MOTION_MS) {
            /* DU con FORCE_MONOCHROME: i grigi diventano bianco/nero, ma tutti i pixel vengono pilotati */
            eink_send(&pend, WAVEFORM_MODE_DU, false, EPDC_FLAG_FORCE_MONOCHROME);
            rect_add(&moved, &pend);
            rect_clear(&pend);
            last_du_ms = now;
        }
        return;                        /* anche un aggiornamento completo chiesto ora aspetta il rilascio */
    }

    if (in_motion) {
        /* dito alzato: pulizia appena tutto è fermo (LVGL può ancora ridisegnare, es. la barra) */
        if (from_flush) motion_last_ms = now;
        if (now - motion_last_ms < SETTLE_MS) return;
        in_motion = false;
        set_refr_period(REFR_IDLE);
        if (full_rq != RQ_NONE && rq_rendered) { eink_full(full_rq == RQ_FLASH); return; }
        if (full_rq != RQ_NONE) { rect_add(&moved, &pend); rect_clear(&pend); return; }   /* aspetta il disegno */
        rect_add(&moved, &pend);
        rect_clear(&pend);
        if (rect_empty(&moved)) return;
        if (ghost >= ghost_limit()) { eink_full(true); return; }
        eink_send(&moved, WAVEFORM_MODE_REAGL, true, 0);
        ghost += 4;
        rect_clear(&moved);
        return;
    }

    if (full_rq != RQ_NONE) {
        if (from_flush) eink_full(full_rq == RQ_FLASH);
        return;                        /* si aspetta che LVGL disegni il contenuto nuovo */
    }

    if (!rect_empty(&pend)) {
        eink_send(&pend, WAVEFORM_MODE_GC16_FAST, false, 0);
        ghost += 1;
        rect_clear(&pend);
    }
}

void hal_request_full_refresh(void) { if (full_rq < RQ_CLEAN) full_rq = RQ_CLEAN; rq_rendered = false; }
void hal_request_flash(void) { full_rq = RQ_FLASH; rq_rendered = false; }
void hal_eink_wait(void) { eink_wait(); }
void hal_request_screen_change(void) { if (full_rq < RQ_CLEAN) full_rq = RQ_CLEAN; screen_change = true; rq_rendered = false; }
void hal_tick(void) { eink_service(false); }
bool hal_touch_dragged(void) { return t_dragged; }
bool hal_eink_busy(void) { return in_motion || full_rq != RQ_NONE || !rect_empty(&pend); }

/* Tema: tabella di conversione dei grigi applicata alla copia nel framebuffer.
 * Così il tema vale per tutto (testi, icone delle app, immagini) senza toccare i colori dell'interfaccia. */
static unsigned char lut[256];
static bool lut_identity = true;

void hal_set_theme(int theme)
{
    for (int v = 0; v < 256; v++) {
        int o = v;
        if (theme == HAL_THEME_DARK) o = 255 - v;
        else if (theme == HAL_THEME_CONTRAST) {
            /* testo e linee più neri, sfondi quasi bianchi -> bianco; i grigi chiari dell'interfaccia
             * (separatori 0xCC, pagina 0xEE, tocco 0xDD) restano distinguibili ma più scuri */
            if (v >= 245) o = 255;
            else if (v >= 160) o = 120 + (v - 160) * 110 / 85;   /* 160..244 -> 120..228 */
            else o = v * v / 213;                                  /* 0..159 -> 0..118: neri più pieni */
        }
        lut[v] = (unsigned char)o;
    }
    lut_identity = theme == HAL_THEME_LIGHT;
    theme_dark = theme == HAL_THEME_DARK;
}

static void flush_cb(lv_display_t *disp, const lv_area_t *a, uint8_t *px)
{
    if (!paused) {
        int w = lv_area_get_width(a);
        int src_stride = lv_draw_buf_width_to_stride(w, LV_COLOR_FORMAT_L8);
        for (int row = a->y1; row <= a->y2; row++) {
            unsigned char *dst = fb_mem + (size_t)(row + fb_yoff) * fb_stride + a->x1 + fb_xoff;
            const uint8_t *src = px + (size_t)(row - a->y1) * src_stride;
            if (lut_identity) memcpy(dst, src, (size_t)w);
            else for (int x = 0; x < w; x++) dst[x] = lut[src[x]];
        }
        rect_t r = { a->x1, a->y1, a->x2, a->y2 };
        rect_add(&pend, &r);
        if (lv_display_flush_is_last(disp)) eink_service(true);
    }
    lv_display_flush_ready(disp);
}

static bool t_origin_pending;
static void touch_set_down(bool d)
{
    if (d && !t_down) { t_dragged = false; t_origin_pending = true; }   /* origine al SYN: la posizione arriva dopo */
    t_down = d;
}

/* Legge tutti gli eventi touch pendenti (multitouch protocollo B, usiamo il primo dito). */
static void touch_drain(void)
{
    struct input_event ev;
    static int slot = 0;
    while (read(touch_fd, &ev, sizeof ev) == (ssize_t)sizeof ev) {
        if (ev.type == EV_ABS) {
            if (ev.code == ABS_MT_SLOT) slot = ev.value;
            else if (slot == 0 && ev.code == ABS_MT_POSITION_X) t_x = ev.value;
            else if (slot == 0 && ev.code == ABS_MT_POSITION_Y) t_y = ev.value;
            else if (slot == 0 && ev.code == ABS_MT_TRACKING_ID) touch_set_down(ev.value >= 0);
        } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
            touch_set_down(ev.value != 0);
        } else if (ev.type == EV_SYN && ev.code == SYN_REPORT && t_origin_pending) {
            t_x0 = t_x; t_y0 = t_y; t_origin_pending = false;
        }
    }
    if (t_down && !t_origin_pending && !t_dragged && (abs(t_x - t_x0) > DRAG_PX || abs(t_y - t_y0) > DRAG_PX)) t_dragged = true;
}

static void power_drain(void)
{
    struct input_event ev;
    if (power_fd < 0) return;
    while (read(power_fd, &ev, sizeof ev) == (ssize_t)sizeof ev)
        if (ev.type == EV_KEY && ev.code == KEY_POWER && ev.value == 1) power_hit = true;
}

bool hal_power_pressed(void)
{
    power_drain();
    bool r = power_hit;
    power_hit = false;
    return r;
}

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    if (!paused) touch_drain();
    int x = t_x - fb_xoff, y = t_y - fb_yoff;
    data->point.x = x < 0 ? 0 : (x >= HAL.width ? HAL.width - 1 : x);
    data->point.y = y < 0 ? 0 : (y >= HAL.height ? HAL.height - 1 : y);
    data->state   = (t_down && !paused) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (data->state == LV_INDEV_STATE_PRESSED) power_activity();
    static int dbg_last = -1;
    if (eink_debug && (int)data->state != dbg_last) {
        dbg_last = (int)data->state;
        fprintf(stderr, "touch %u ms %s %d,%d drag=%d\n", now_ms() % 100000, dbg_last ? "giu" : "su",
                (int)data->point.x, (int)data->point.y, t_dragged);
    }
}

void hal_pause(bool p)
{
    paused = p;
    if (!p) { touch_drain(); t_down = false; }
}

bool hal_wait_home_gesture(int timeout_ms)
{
    uint32_t start = now_ms(), held_since = 0;
    struct pollfd pfd = { .fd = touch_fd, .events = POLLIN };
    while ((int)(now_ms() - start) < timeout_ms) {
        if (poll(&pfd, 1, 100) > 0) touch_drain();
        bool in_zone = t_down && t_x < HOME_ZONE && t_y < HOME_ZONE;
        if (in_zone) {
            if (!held_since) held_since = now_ms();
            else if (now_ms() - held_since >= HOME_HOLD) return true;
        } else {
            held_since = 0;
        }
    }
    return false;
}

static uint32_t tick_cb(void) { return now_ms(); }

int hal_init(void)
{
    memset(&cfg, 0, sizeof cfg);
    cfg.is_quiet = true;
    eink_debug = access("/var/run/palmo-eink-debug", F_OK) == 0;
    fb_fd = fbink_open();
    if (fb_fd < 0 || fbink_init(fb_fd, &cfg) < 0) {
        fprintf(stderr, "palmo: FBInk non inizializzato\n");
        return -1;
    }
    FBInkState st;
    fbink_get_state(&cfg, &st);
    fb_mem = fbink_get_fb_pointer(fb_fd, &fb_len);
    if (!fb_mem || st.bpp != 8) {
        fprintf(stderr, "palmo: framebuffer non supportato (bpp=%u)\n", st.bpp);
        return -1;
    }
    fb_stride = (int)st.scanline_stride;
    fb_xoff   = st.view_hori_origin;
    fb_yoff   = st.view_vert_origin;
    HAL.width  = (int)st.view_width;
    HAL.height = (int)st.view_height - fb_yoff;
    HAL.dpi    = st.screen_dpi ? st.screen_dpi : 300;
    /* righe nascoste sopra l'area utile: bianche, così non restano residui */
    memset(fb_mem, 0xFF, (size_t)fb_stride * (size_t)fb_yoff);

    touch_fd = open(TOUCH_DEV, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    power_fd = open(POWER_DEV, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (touch_fd < 0) { perror("palmo: touch"); return -1; }

    lv_init();
    lv_log_register_print_cb(lv_log_cb);   /* subito dopo lv_init, che azzera lo stato globale */
    lv_tick_set_cb(tick_cb);

    HAL.disp = lv_display_create(HAL.width, HAL.height);
    lv_display_set_color_format(HAL.disp, LV_COLOR_FORMAT_L8);
    lv_display_set_dpi(HAL.disp, HAL.dpi);
    uint32_t stride = lv_draw_buf_width_to_stride(HAL.width, LV_COLOR_FORMAT_L8);
    size_t   bsize  = (size_t)stride * HAL.height;
    draw_buf = aligned_alloc(64, (bsize + 63) & ~(size_t)63);
    if (!draw_buf) return -1;
    lv_display_set_buffers(HAL.disp, draw_buf, NULL, (uint32_t)bsize, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(HAL.disp, flush_cb);

    HAL.touch = lv_indev_create();
    lv_indev_set_type(HAL.touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(HAL.touch, touch_read_cb);
    return 0;
}

void hal_redraw_all(void)
{
    hal_request_flash();
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(HAL.disp);
}

void hal_deinit(void)
{
    if (touch_fd >= 0) close(touch_fd);
    if (power_fd >= 0) close(power_fd);
    if (fb_fd >= 0) fbink_close(fb_fd);
}
