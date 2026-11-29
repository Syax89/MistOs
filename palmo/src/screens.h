/* Palmo — schermate dell'interfaccia. */
#pragma once
#include "apps.h"

void home_create(void);
void home_refresh(void);
void home_on_show(void);

void screen_app_actions(app_t *a);   /* menu con più azioni (estensioni KUAL) */
void screen_app_info(app_t *a);      /* info, aggiornamento, disinstallazione */
void screen_settings(void);
void screen_wifi(void);
void screen_store(void);
void screen_updates(void);
void screen_about(void);
void screen_books(void);
void screen_welcome(void);           /* benvenuto al primo avvio */
bool welcome_needed(void);             /* apre KOReader o propone di installarlo */
