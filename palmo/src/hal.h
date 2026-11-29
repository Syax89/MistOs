/* Palmo — strato hardware: schermo e-ink (FBInk) e touch (evdev) per LVGL. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

typedef struct {
    int width, height;     /* area utile per LVGL (px) */
    int dpi;
    lv_display_t *disp;
    lv_indev_t *touch;
} hal_t;

extern hal_t HAL;

int  hal_init(void);
void hal_deinit(void);

/* Il prossimo aggiornamento dello schermo sarà a tutto schermo e pulito (REAGL, senza lampeggio;
 * diventa un lampeggio nero se il ghosting accumulato è alto). */
void hal_request_full_refresh(void);

/* Il prossimo aggiornamento sarà un lampeggio nero (GC16): per schermate che restano a lungo
 * (sospensione, chiavetta USB) o quando il pannello può essere in uno stato sconosciuto. */
void hal_request_flash(void);
/* Aspetta che il pannello abbia finito l'ultimo aggiornamento (max 5 s). */
void hal_eink_wait(void);

/* Dal ciclo principale: manda i fotogrammi rimandati e la pulizia di fine trascinamento. */
void hal_tick(void);
/* true se c'è un aggiornamento e-ink in sospeso (il ciclo principale dorme meno). */
bool hal_eink_busy(void);

/* Il tocco in corso (o appena finito) si è spostato di più di qualche millimetro: è uno swipe o
 * uno scroll, non un tocco. */
bool hal_touch_dragged(void);

/* Ridisegna e aggiorna tutto lo schermo subito (dopo che un'app esterna l'ha usato). */
void hal_redraw_all(void);

/* Come hal_request_full_refresh, ma per un vero cambio di schermata (pagina, finestra): quando è
 * disegnato ne segna il momento in hal_screen_changed_ms (protezione dal doppio tocco). */
void hal_request_screen_change(void);
extern uint32_t hal_screen_changed_ms;

/* Tema dello schermo: chiaro (normale), scuro (colori invertiti), contrasto alto. */
enum { HAL_THEME_LIGHT, HAL_THEME_DARK, HAL_THEME_CONTRAST };
void hal_set_theme(int theme);

/* Mentre un'app esterna è in primo piano Palmo non legge il touch né disegna. */
void hal_pause(bool paused);

/* Attende il gesto "torna a Palmo" (pressione lunga nell'angolo in alto a sinistra)
 * per al massimo timeout_ms. Ritorna true se il gesto è stato fatto. */
bool hal_wait_home_gesture(int timeout_ms);

/* Tasto di accensione premuto dall'ultima chiamata? */
bool hal_power_pressed(void);
