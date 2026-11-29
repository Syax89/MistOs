# Architettura di MistOs

```
┌───────────────────────────────────────────────────────────────┐
│ App esterne: estensioni KUAL, app MistOs (app.json), KOReader  │  processi separati
├───────────────────────────────────────────────────────────────┤
│ palmo  (un solo eseguibile statico, ~2,7 MB)                  │
│  ui_home     griglia, schede, pagine, barra di stato          │
│  ui_store    Store          store.c   catalogo/GitHub/install │
│  ui_settings Impostazioni   sys.c     Wi-Fi, luce, batteria   │
│  ui_updates  Aggiornamenti  updater.c A/B + rollback          │
│  launcher    avvio app + gesto "torna a MistOs"                │
│  power       tasto accensione, standby, inattività            │
│  ui / hal    stile iOS, LVGL ↔ FBInk (e-ink) ↔ evdev (touch)  │
├───────────────────────────────────────────────────────────────┤
│ Servizi Amazon mantenuti: lipc, powerd, wifid/cmd, volumd,    │
│ udev, dbus, X (in pausa)  ·  spenti: telemetria, OTA, sync    │
├───────────────────────────────────────────────────────────────┤
│ Kernel e bootloader Amazon (non toccati)                      │
└───────────────────────────────────────────────────────────────┘
```

## Avvio

### Avvio leggero (predefinito con l'avvio diretto)

`avvio-diretto.sh attiva` installa `/etc/upstart/palmo.conf` e, **solo dopo** averlo verificato
(`cmp`), crea `/mnt/us/DONT_START_FRAMEWORK`: l'interruttore ufficiale di Amazon che in
`framework.conf` impedisce a Java di partire. Senza Java non partono nemmeno la home Amazon
(`kppmainapp`), il negozio, l'indicizzatore e gli altri servizi che aspettano `framework_ready`.

```
accensione → lab126_gui (X, fonts) ──started lab126_gui──► palmo.conf
  palmo.conf: contatore avvii · aspetta /mnt/us · STOCK? · copia script in RAM
  → /var/run/palmo/avvio.sh: binario in RAM · bridge (hotfix jailbreak, max 60 s) · ferma X
  → MistOs
```

| Rete di sicurezza | Dove | Effetto |
|---|---|---|
| Ogni uscita che non avvia MistOs chiama `amazon()` | `palmo.conf` | toglie DONT_START_FRAMEWORK e avvia Java |
| 4 avvii di fila senza che MistOs resti acceso 60 s | `/var/local/palmo/avvii-senza-successo` | interfaccia Amazon |
| 3 crash rapidi | `/var/local/palmo-crash` | versione precedente, poi Amazon |
| File `STOCK` | radice del disco Kindle | interfaccia Amazon |
| Sessione Amazon scelta | `/var/run/palmo-stock-sessione` (RAM) | MistOs non si rilancia fino al riavvio |
| `/mnt/us` non montata (cavo al computer) | `palmo.conf` | aspetta fino a 30 minuti |

Gli script girano da una **copia in RAM** (`/var/run/palmo/`) insieme al binario: se la memoria
utente passa al computer (cavo USB) l'avvio non si interrompe. Il servizio parte anche con
`framework_ready` (avvio completo, se DONT_START_FRAMEWORK manca): allora aspetta la home Amazon e
la ferma (`stop lab126_gui`, +165 MB di RAM). Ogni partenza è annotata in
`/var/local/palmo/upstart.log` (persistente), le fasi in `palmo/log/avvio.log`.

| Modalità | Come parte | Interfaccia Amazon |
|---|---|---|
| **Avvio diretto** | `palmo.conf` → `avvio.sh` | Java non avviato; X fermato |
| **Ospite** | KUAL → MistOs → Apri (`sistema/palmo-dev.sh`) | messa in pausa (`SIGSTOP`), riparte all'uscita |

Codici d'uscita di MistOs: 0 = l'utente sceglie l'interfaccia Kindle, 42 = riaprimi (aggiornamento,
cambio lingua o dimensione del testo), 43 = chiuso da un segnale, altri = crash.

## Lingue

I testi sono in italiano nel codice e passano da `_("...")`. Le traduzioni stanno in
`lingue/traduzioni.txt` (un blocco per testo); `strumenti/genera-lingue.py` controlla che ogni
testo sia tradotto e che i segnaposto (`%s`, `%d`) coincidano, poi scrive
`sistema/lingue/<codice>.txt`. MistOs scarta comunque al caricamento le righe con segnaposto
diversi, quindi un file sbagliato non può farlo chiudere. Lingue: it, en, de, fr, es.

## Temi

Il tema è una tabella di grigi applicata da `hal.c` mentre copia l'immagine nel framebuffer:
chiaro, scuro (invertito) e contrasto alto valgono per tutto, icone comprese, senza colori
duplicati nel codice dell'interfaccia. La dimensione del testo (piccolo/normale/grande) scala i
font all'avvio.

## Schermo e input

- LVGL disegna in un buffer L8 (scala di grigi 8 bit); `hal.c` copia nel framebuffer solo
  le zone cambiate e decide **come** aggiornare il pannello e-ink (ioctl `MXCFB_SEND_UPDATE`
  diretto, stessi valori che usa FBInk; strategia presa da KOReader e dall'interfaccia Kindle):

  | Cosa succede | Aggiornamento | Lampeggio nero |
  |---|---|---|
  | Dito che trascina (scroll, cursore della luce) | **DU** bianco/nero (~260 ms) della zona mossa, al massimo uno ogni 300 ms; i fotogrammi intermedi non vanno al pannello | no |
  | Dito alzato (dopo 180 ms fermo) | **REAGL** della zona mossa: toglie le scie | no |
  | Tocco, interruttore, tasto, notifica | **GC16_FAST** solo del rettangolo cambiato | no |
  | Cambio di pagina, finestra aperta/chiusa, pagina della home | **REAGL** a tutto schermo | no |
  | Ghosting accumulato (≈10 pagine o scroll; la metà col tema scuro) | **GC16** a tutto schermo | **sì** |
  | Schermata di sospensione, modalità chiavetta USB, ritorno da un'app esterna, risveglio | **GC16** a tutto schermo | **sì** |

  Ogni aggiornamento ha un marcatore: prima di uno a tutto schermo si aspetta la fine del
  precedente (il driver fonderebbe aggiornamenti diversi sovrapposti in un lampeggio). Lo scroll
  non ha inerzia né rimbalzo (sull'e-ink sarebbero solo fotogrammi persi) e durante il
  trascinamento LVGL ridisegna ogni 90 ms invece di 40. Niente animazioni.
- Touch: `/dev/input/event1` (multitouch protocollo B), coordinate 1:1 con lo schermo.
- Tasto di accensione: `/dev/input/event0`.
- Doppio tocco: per 0,4 s dopo un cambio di pagina o l'apertura di una finestra (misurati da quando
  l'e-ink ha finito di disegnare) i tocchi su righe, pulsanti e icone vengono ignorati, così il
  secondo tocco non apre un'altra pagina né preme "Sì". Schede e frecce della home non sono frenate.
- Font: Amazon Ember (già presente nel Kindle, `/usr/java/lib/fonts`) caricato a runtime con
  TinyTTF; i simboli (frecce, Wi-Fi…) vengono dal Montserrat incluso in LVGL.

## Standby

powerd senza l'interfaccia Java ignora il tasto ("Splash screen is on"). MistOs quindi disattiva
lo standby automatico di powerd (`preventScreenSaver=1`) e lo gestisce da sé (`src/power.c`):
tasto o 10 minuti di inattività → schermata di riposo → `echo mem > /sys/power/state`;
il tasto risveglia. Con il cavo USB collegato il kernel rifiuta la sospensione: resta solo la
schermata di riposo.

## App esterne

`launcher.c` avvia l'app in un nuovo gruppo di processi, smette di disegnare e di leggere il
touch, e aspetta: l'app termina da sola oppure l'utente tiene premuto **1,2 s nell'angolo in
alto a sinistra** (gesto "torna a MistOs") e il gruppo viene chiuso. Poi ridisegna tutto.

## File sul Kindle

```
/etc/upstart/palmo.conf              solo con avvio diretto
/var/local/palmo/                    stato del debloat + copie originali dei file di sistema
/mnt/us/palmo/
  versioni/<v>/{bin/palmo,sistema,catalogo.json,VERSION}
  versioni/attuale, precedente        versione in uso / di ripiego
  sistema/                            script (copia della versione in uso)
  apps/<id>/app.json                  app MistOs
  stato/                              installate.json, aggiornamento.json, catalogo in cache
  config.json                         impostazioni (repo, canale, token, standby…)
  log/                                palmo.log, avvio.log, app.log, installa.log, debloat.log
/mnt/us/extensions/palmo/             estensione KUAL
/mnt/us/STOCK                         (facoltativo) forza l'interfaccia Amazon
```
