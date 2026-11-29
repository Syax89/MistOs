# MistOs

**MistOs** è un launcher a griglia per Kindle jailbreakkati, in stile Palm OS / iOS. Il Kindle si accende
direttamente in MistOs: app con icone, Store per installare app da GitHub ed estensioni KUAL,
Impostazioni, aggiornamenti interni e un firmware alleggerito senza telemetria Amazon.
Interfaccia in 5 lingue (it, en, de, fr, es), temi chiaro/scuro/contrasto alto, SSH via cavo
attivabile dalle Impostazioni, modalità chiavetta USB automatica.

| | |
|---|---|
| Dispositivo provato | Kindle Paperwhite 3 (7ª gen.), firmware 5.16.2.1.1, jailbreak WinterBreak |
| Linguaggio | C (LVGL 9.3 per l'interfaccia, FBInk per l'e-ink), eseguibile ARM statico |
| Licenza | GPLv3 |

> Il progetto si chiamava **Palmo**: per compatibilità con le installazioni esistenti le cartelle
> (`palmo/`, `/mnt/us/palmo`, `extensions/palmo`), il binario `palmo` e il pacchetto degli
> aggiornamenti (`palmo-<versione>.tar.gz`) mantengono quel nome.

## Documentazione

| Documento | Contenuto |
|---|---|
| [docs/STATO.md](docs/STATO.md) | Cosa è fatto e provato, cosa resta da provare |
| [docs/INSTALLAZIONE.md](docs/INSTALLAZIONE.md) | Installare, attivare l'avvio diretto, disinstallare |
| [docs/USO.md](docs/USO.md) | Guida all'uso: home, app, Store, Impostazioni, standby |
| [docs/RECUPERO.md](docs/RECUPERO.md) | Cosa fare se qualcosa va storto (file STOCK, SSH, backup) |
| [docs/ARCHITETTURA.md](docs/ARCHITETTURA.md) | Come è fatto MistOs dentro |
| [docs/PRIVACY.md](docs/PRIVACY.md) | Debloat: servizi spenti, domini bloccati, come si annulla |
| [docs/STORE.md](docs/STORE.md) | Come lo Store trova e installa le app; formato `app.json` per sviluppatori |
| [docs/AGGIORNAMENTI.md](docs/AGGIORNAMENTI.md) | Aggiornamento interno A/B, come pubblicare una release |
| [docs/SVILUPPO.md](docs/SVILUPPO.md) | Compilare, provare sul Kindle, strumenti di collaudo |
| [ANALISI-KINDLE.md](ANALISI-KINDLE.md) | Analisi del firmware Amazon del dispositivo |
| [PIANO.md](PIANO.md) | Piano e decisioni del progetto |

## Struttura del repository

```
palmo/            sorgenti di MistOs
  src/            codice C (interfaccia, Store, updater, hardware)
  sistema/        script per il Kindle (avvio, debloat, installer)
  kual/palmo/     estensione KUAL (avvio da KUAL e installer)
  catalogo.json   catalogo verificato dello Store
  Makefile, VERSION
strumenti/        strumenti per il Mac: ssh, deploy, screenshot, tocchi simulati, pacchetti, collaudo
docs/             documentazione
terze-parti/      LVGL e FBInk (scaricati, non modificati)
dati-kindle/      diagnostica e backup del dispositivo (non pubblicare: contiene dati del Kindle)
build/            risultati della compilazione e pacchetti (build/dist)
```
