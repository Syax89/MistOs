/* Palmo — informazioni e comandi di sistema del Kindle (batteria, Wi-Fi, luce, alimentazione). */
#pragma once
#include <stdbool.h>

typedef struct {
    char essid[96];
    char bssid[24];
    int  signal, signal_max;
    bool secured, known, connected;
} wifi_net_t;

int   sys_battery_percent(void);
bool  sys_charging(void);

bool  sys_wifi_enabled(void);
void  sys_wifi_set_enabled(bool on);
bool  sys_wifi_connected(char *essid, int len);     /* essid della rete attuale */
int   sys_wifi_scan(wifi_net_t *out, int max);      /* avvia scansione e legge i risultati (bloccante, ~5 s) */
bool  sys_wifi_connect(const char *essid, const char *psk); /* psk NULL = rete aperta o già nota */
bool  sys_wifi_forget(const char *essid);

int   sys_light_get(void);         /* 0..24 */
void  sys_light_set(int level);

void  sys_reboot(void);
void  sys_poweroff(void);

/* Modalità di esecuzione: "avvio" (Palmo al posto dell'UI Amazon) o "ospite" (lanciato da KUAL). */
bool  sys_boot_mode(void);

/* Spazio libero in MB su /mnt/us */
int   sys_free_mb(void);
void  sys_model(char *out, int len);
void  sys_firmware(char *out, int len);
