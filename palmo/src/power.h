/* Palmo — tasto di accensione, standby (schermata di riposo + sospensione) e inattività. */
#pragma once
#include <stdbool.h>
void power_init(void);
void power_activity(void);              /* chiamata a ogni tocco */
void power_external_app(bool running);  /* un'app esterna ha lo schermo: niente standby di Palmo */
void power_on_usb_back(void (*cb)(void));  /* richiamata quando la memoria utente torna disponibile */
