# Analisi del Kindle (diagnostica del 2026-11-28)

Dati grezzi: [dati-kindle/info.txt](dati-kindle/info.txt) e [dati-kindle/upstart/](dati-kindle/upstart/).

## Il dispositivo

| | |
|---|---|
| Modello | **Kindle Paperwhite 3 (7ª gen.)**: piattaforma "Wario", board `muscat`, SoC **i.MX 6SoloLite** (ARMv7, 1 GHz, NEON) |
| Firmware | **5.16.2.1.1** (agosto 2023) → **softfp** → toolchain **`kindlepw2`** (non `kindlehf`, che serve da 5.16.3) |
| Kernel | Linux 3.0.35-lab126 |
| RAM | 512 MB (liberi ~84 MB con l'UI Amazon accesa) |
| Schermo | `mxc_epdc_fb`, 1072×1448, 8 bit grigio, rotazione 3 |
| Touch | `cyttsp4_mt` → `/dev/input/event1` (multitouch) |
| Tasto accensione | `max77696-onkey` → `/dev/input/event0` |
| Wi-Fi | ath6kl, `wpa_supplicant`, gestito da `wifid` + `cmd` |
| Spazio | rootfs 437 MB, **solo 31 MB liberi** (92%) · `/mnt/us` 3 GB, 2,7 GB liberi |
| Jailbreak | WinterBreak 1.7.0 + hotfix (`bridge.conf`), FBInk già presente in `/mnt/us/libkh/bin` |

Conseguenza: **non installiamo niente sul rootfs** (non c'è spazio). Tutto Palmo vive in `/mnt/us`.

## Cosa consuma memoria (UI Amazon accesa)

| Processo | RAM | Cos'è |
|---|---|---|
| `cvm` | **117 MB** | Java: l'interfaccia Amazon (framework) |
| `KPPMainApp` | **58 MB** | home/store Amazon |
| `webreader`, `mesquite`, `kfxreader`, `kfxview` | ~58 MB | browser, store HTML, lettori Amazon |
| `JunoStatusBarDriver`, `pillowd`, `awesome`, `Xorg`, `kb`, `blanket` | ~47 MB | barra, overlay, grafica X, tastiera |
| `tmd`, `todo`, `fastmetrics`, `AdmDaemon`, `otav3`, `phd`… | ~45 MB | sync, telemetria, OTA |

Spegnendo UI, sync e telemetria si liberano **circa 300 MB su 512**.

## Chi parla con Amazon (osservato in `netstat`)

- `tmd` → 4 connessioni HTTPS aperte (sincronizzazione/consegna).
- `cvm` → 3 connessioni HTTPS (framework: store, pubblicità, metriche).
- `phd` → porta UDP aperta (metriche "phone home").
- `fastmetrics` raccoglie le metriche in locale (porta 7668) e `cvm` gliele manda di continuo.

Porte in ascolto su tutte le interfacce: `KPPMainApp` :12608, `cvm` :12606, `kfxreader` :20460,
`kfxview` :20470. **Correzione (verificato via SSH):** il firewall Amazon (`iptables`, `INPUT DROP`)
blocca le connessioni in entrata da `wlan0`, quindi dal Wi-Fi non sono raggiungibili. Anche SSH (:22) e
telnet (:23) di USBNetwork risultano chiusi dal Wi-Fi, mentre da `usb0` è tutto aperto.
Palmo dovrà mantenere queste regole del firewall.

## Scoperte utili

1. **`/mnt/us/DONT_START_FRAMEWORK`**: `framework.conf` ha già un interruttore ufficiale.
   Se il file esiste, Java (`cvm`) non parte. Basta un file nella memoria utente, senza toccare il sistema.
2. **`/mnt/us/emergency.sh`**: lo script di emergenza dell'hotfix (`bridge.conf`). È una via di recupero in più.
   ⚠️ `bridge` parte con `framework_ready`. Se l'UI Amazon non parte, l'hotfix non gira:
   Palmo dovrà lanciare lui stesso la stessa logica, così il jailbreak resta protetto.
3. **Contatori di riavvio** in `lab126_gui.conf`: dopo 2 riavvii falliti il Kindle mostra la
   schermata "contatta l'assistenza". Non dobbiamo mai far *fallire* `lab126_gui`: va
   fermato o non avviato in modo pulito.
4. **`demd` non si può togliere**: `lab126.conf` parte con `started demd`, e da `lab126`
   dipendono `wifid`, `powerd`, `cmd` e quasi tutto il resto. Si può però togliere il suo job cron.
5. **`cmd` non si può togliere**: è il gestore di connessione (Wi-Fi). `phd` e `tmd` si agganciano
   a lui, quindi vanno disattivati singolarmente.
6. I job `sshd`/`usbnetd` di Amazon esistono, ma **i binari no**: `/usr/local/sbin/dropbear` e
   `usbnetd` sono stati tolti dal firmware di produzione (verificato con `ssh.sh stato`). Il job `sshd`
   risulta "avviato" ma fallisce subito. Serve quindi l'estensione **USBNetwork di NiLuJe**, che porta il proprio
   SSH, da installare con MRInstaller (già presente). La chiave del Mac va in `/mnt/us/usbnet/etc/authorized_keys`.

## Classificazione dei servizi (nomi reali)

### 🟢 Tenere sempre
`system`, `filesystems*`, `lab126`, `demd` (dipendenza), `dbus`, `lipcd`, `cmd`, `wifid`, `wifim`, `wifis`,
`powerd`, `deviced`, `volumd`, `battery`, `fuelgauge`, `display`, `touch`, `modules`, `devcap`, `syslog`,
`cron` (con le righe ripulite), `sshd`, `usbnetd`, `usbnet-autostart`, **`bridge` (hotfix: mai toccare)**.

### 🔴 Telemetria: spegnere subito (fase 0b)
| Job | Cosa fa |
|---|---|
| `phd` | "phone home": metriche del dispositivo |
| `fastmetrics` | raccoglitore di metriche |
| `clickstream_logging` | a ogni avvio invia l'evento "POWER_ON" |
| `dynconfig` | configurazioni remote da Amazon |
| `stackdumpd` | dump dei crash (invio log) |
| `perfd`, `dpmd` | metriche di prestazioni e consumo (da verificare uno per uno) |
| cron `dem_heartbeat` | heartbeat giornaliero di `demd` |
| `AdmDaemon` | Amazon Device Messaging (push da Amazon), lanciato da `poll_daemons`/`pmond`: da capire |

### 🔴 Aggiornamenti Amazon: spegnere subito (fase 0b)
`otaupd`, `otav3`, `ota-update`, più la cartella-blocco `update.bin.tmp.partial`.

### 🟡 Account/sync Amazon: spenti di default, interruttore nelle Impostazioni
`tmd`, `todo`, `archive`, `dmld`, `rcm`, `whisperstore`, `progressivedownloads`, `stored` (mesquite).

### ⚪ Interfaccia Amazon: spenta quando parte Palmo (fase 7b), torna con `STOCK`
`lab126_gui`, `framework` (cvm), `x` + `x_*`, `pillow`, `kb`, `statusbar`, `contentpackd`, `kppmainapp`,
`webreader`, `kfxreader`, `kfxview`, `scanner`, `langpicker`, `splash`, `poll_daemons`, `appmgrd`.

## Come disattivare senza rischi

- Job `.conf` rinominati in `.conf.palmo-off`: upstart li ignora e il ripristino è immediato. Questi job
  si agganciano a eventi come `started lab126` o `started cmd`, e nessun altro job dipende da loro
  (verificato per quelli in rosso, tranne `demd` che teniamo).
- Le righe di cron vanno commentate, non cancellate.
- Una modifica alla volta, con riavvio e controllo di `initctl list` e `netstat`.
- Il rootfs è già montato in lettura/scrittura. Basta salvare una copia di ogni file prima di modificarlo
  (in `/mnt/us/palmo/backup/`).

## Prossimi passi

1. Installare USBNetwork (MRInstaller) per avere SSH via cavo dal Mac.
2. Backup delle partizioni (`/dev/mmcblk0p1` rootfs, `p3` var/local) in `/mnt/us`, poi copiati sul Mac.
3. Fase 0b: `debloat.sh` profilo `privacy` (telemetria + OTA), un servizio alla volta.
4. Toolchain `kindlepw2` sul Mac (koxtoolchain in Docker) e primo "hello world" con FBInk.
