# Piano — Launcher a griglia per Kindle (nome provvisorio: **Palmo**)

Obiettivo: il Kindle si accende direttamente in un'interfaccia "da telefono" stile Palm OS:
griglia di app con icone, uno **Store** per cercare e installare app da GitHub e
estensioni KUAL, che poi compaiono nella griglia come app vere.

---

## 1. Architettura

```
┌──────────────────────────────────────────────────────────┐
│  App (processi separati)                                 │
│  - native Palmo (C/LVGL)   - estensioni KUAL (script)    │
│  - KOReader                - app HTML (opzionale, dopo)  │
├──────────────────────────────────────────────────────────┤
│  palmo (launcher, sempre attivo)                         │
│  griglia · barra di stato · tastiera · Store · Impost.   │
│  gestore app (avvia / torna alla home / uccide)          │
├──────────────────────────────────────────────────────────┤
│  Servizi Amazon che TENIAMO: powerd, wifid, lipc, udev   │
│  Servizio Amazon che FERMIAMO: lab126_gui (UI stock)     │
├──────────────────────────────────────────────────────────┤
│  Kernel + bootloader Amazon (intoccati)                  │
└──────────────────────────────────────────────────────────┘
```

**Scelta tecnica: C + [LVGL](https://lvgl.io) + [FBInk](https://github.com/NiLuJe/FBInk).**
- LVGL dà gratis: griglie, liste, pagine scorrevoli, tastiera a schermo, PNG, font.
- FBInk fa da "driver" e-ink: LVGL ci passa le zone cambiate, FBInk le aggiorna
  con refresh parziale (veloce) e ogni tanto un refresh completo (toglie il ghosting).
- Touch letto direttamente da `/dev/input/eventN` (evdev).
- Un solo binario statico, niente dipendenze dal framework Amazon.

Toolchain: [koxtoolchain](https://github.com/koreader/koxtoolchain), target **`kindlepw2`**
(confermato: Paperwhite 3, firmware 5.16.2.1.1 softfp; vedi [ANALISI-KINDLE.md](ANALISI-KINDLE.md)).
Schermo 1072×1448 a 300 ppi → griglia 4×5 con icone ~180 px.

---

## 2. Formato delle app

Ogni app è una cartella in `/mnt/us/palmo/apps/<id>/`:

```
apps/meteo/
├── app.json
├── icon.png        (96×96, scala di grigi)
└── ...file dell'app
```

`app.json`:
```json
{
  "id": "meteo",
  "nome": "Meteo",
  "versione": "1.2.0",
  "tipo": "native",            // native | kual | koreader | script
  "avvia": "bin/meteo",        // relativo alla cartella
  "icona": "icon.png",
  "categoria": "Utilità",      // per le schede stile Palm (Tutte, Utilità, Giochi…)
  "sorgente": "github:utente/repo@v1.2.0"
}
```

**Estensioni KUAL senza `app.json`**: Palmo le legge comunque.
- Legge `config.xml` + `menu.json` dalla cartella `extensions/`.
- Una voce di menu → un'app che esegue direttamente l'azione.
- Più voci → l'app apre un "foglio" con la lista delle azioni (come il menu KUAL).
- Icona: `icon.png` se c'è, altrimenti icona generata (iniziali su tessera colorata in grigio).

---

## 3. Il launcher

- **Home**: griglia 4×5 (Paperwhite) con pagine scorrevoli con swipe; schede categoria in alto
  come Palm OS (Tutte / Sistema / Utilità / Giochi / KUAL).
- **Barra di stato**: ora, batteria (`/sys/class/power_supply`), Wi-Fi.
- **Pressione lunga su un'icona**: info, sposta, disinstalla.
- **Tornare alla home da qualsiasi app**: il Kindle non ha tasto Home, quindi
  gesto globale (es. pressione lunga nell'angolo in alto a sinistra). Un piccolo
  thread di Palmo ascolta il touch anche mentre l'app è in primo piano e, al gesto,
  chiude l'app e ridisegna la home.
- **Avvio app**: Palmo lascia lo schermo all'app, aspetta che termini (o il gesto),
  poi riprende lo schermo con un refresh completo.

App di sistema incluse:
| App | Cosa fa |
|---|---|
| Store | cerca, installa, aggiorna, rimuove |
| Impostazioni | Wi-Fi (via `lipc` → wifid), luminosità, rotazione, data/ora, sospensione, "torna a Kindle stock" |
| File | sfoglia `/mnt/us` |
| Libri | lettore predefinito = KOReader, incluso nell'installer (vedi sezione 7) |
| Aggiornamenti | aggiorna Palmo e le app installate (vedi sezione 8) |
| Terminale (dopo) | per debug |

**Sospensione**: senza l'UI Amazon, lo schermo di standby non lo disegna più nessuno.
Palmo ascolta gli eventi di `powerd` (`lipc-wait-event com.lab126.powerd`) e disegna
la propria schermata di riposo prima della sospensione.

---

## 4. Lo Store

Fonti, in ordine di importanza:
1. **Catalogo Palmo**: un nostro repo GitHub con un `index.json` curato
   (nome, descrizione, repo, icona, tipo, checksum). Ci mettiamo dentro anche le
   estensioni KUAL note (da kindlemodding.org, MobileRead, KindleModding su GitHub).
2. **Ricerca GitHub**: API di ricerca per topic (`kindle-app`, `kual-extension`, `palmo-app`).
3. **Aggiungi repo a mano**: l'utente scrive `utente/repo` (o l'URL) dalla tastiera.

Installazione:
1. Scarica l'ultima release (asset `.zip`/`.tar.gz`), oppure il tarball del branch.
2. Riconosce il tipo: `app.json` → app Palmo; `config.xml` → estensione KUAL;
   altrimenti → rifiuta con messaggio chiaro.
3. Estrae in una cartella temporanea, verifica il checksum se c'è nel catalogo,
   poi sposta in `apps/` (o `extensions/` per KUAL) in modo atomico.
4. Registra la versione per gli aggiornamenti.

Note pratiche:
- Rete: usiamo un `curl` statico con TLS moderno e certificati inclusi (il `curl`
  del Kindle può essere vecchio per GitHub).
- Limite API GitHub senza login: 60 richieste/ora → cache locale dei risultati e,
  facoltativo, token personale nelle Impostazioni.
- Sicurezza: le app girano come root. Lo Store mostra sempre repo, autore e
  stelle prima di installare, e segnala le app che non vengono dal catalogo.

---

## 5. Avvio diretto e reti di sicurezza

`/etc/upstart/palmo.conf`: parte al posto di `lab126_gui` e lancia
`/mnt/us/palmo/avvio.sh`.

`avvio.sh` controlla, nell'ordine:
1. Esiste `/mnt/us/STOCK`? → avvia l'interfaccia Amazon ed esci.
2. Il binario `palmo` manca? → interfaccia Amazon.
3. Più di 3 crash in 2 minuti (contatore in `/var/local`)? → interfaccia Amazon.
4. Altrimenti avvia `palmo` con un watchdog che lo riavvia se cade.

Il file sul rootfs è minimo e non cambia mai: tutta la logica sta in `/mnt/us`,
quindi la aggiorniamo via USB senza toccare il sistema.
Prima di installarlo: backup completo delle partizioni e USBNetwork attivo.

---

## 6. Debloat e privacy

Obiettivo: niente telemetria né aggiornamenti forzati da Amazon, meno RAM e batteria
consumate, senza rompere l'avvio.

### Regole
- **Non cancelliamo niente dal rootfs.** Disattiviamo i job upstart rinominandoli
  (`xxx.conf` → `xxx.conf.palmo-off`) con uno script `debloat.sh applica|ripristina`
  che tiene un elenco e un backup. Tutto è reversibile con un comando.
- **Un servizio alla volta**, riavvio e verifica dopo ogni modifica: un job sbagliato
  fa scattare i contatori di errore e manda il Kindle in recovery.
- **Due livelli di difesa** per la telemetria: servizi spenti *e* domini bloccati
  in `/etc/hosts`, così anche se un aggiornamento riaccende qualcosa non esce nulla.
- L'elenco definitivo lo scriviamo **dall'output della diagnostica** (`initctl list`,
  processi, connessioni di rete, cron): i nomi sotto sono quelli noti sui firmware 5.x
  e vanno confermati sul tuo modello.

### Cosa tenere, cosa spegnere

✅ **Elenco definitivo con i nomi reali** in [ANALISI-KINDLE.md](ANALISI-KINDLE.md#classificazione-dei-servizi-nomi-reali).
Da ricordare: `demd`, `cmd` e `bridge` (hotfix) **non si toccano**. Per non avviare Java c'è già
l'interruttore Amazon `/mnt/us/DONT_START_FRAMEWORK`. La tabella sotto era la bozza iniziale.

| Servizio (nome tipico) | Cosa fa | Decisione |
|---|---|---|
| `lipc-daemon`, `udev`, `volumd`, `powerd`, `wifid` | bus interno, dispositivi, monta `/mnt/us`, batteria/sospensione, Wi-Fi | **tenere** (indispensabili) |
| `usbnet` (jailbreak) | SSH via USB | **tenere** |
| `phd` ("phone home") | invia metriche del dispositivo ad Amazon | **spegnere** |
| log/crash uploader, `stackdumpd` | raccolta e invio log e crash | **spegnere** |
| `dynconfig` | scarica configurazioni remote da Amazon | **spegnere** |
| `otaupd` / `otav3` | aggiornamenti automatici (possono togliere il jailbreak!) | **spegnere** + blocco OTA (sotto) |
| `tmd` / `todo`, `syncagent` | sincronizzazione account, consegna libri, Whispersync | **spenti di default** ✅ deciso; riattivabili da Impostazioni → "Account Amazon" |
| `demd` | modalità demo da negozio | **spegnere** |
| `lab126_gui`, `cvm` (Java), `browserd`, `webreader`, `kfxreader`, `x` (Xorg) | l'interfaccia Amazon e i suoi pezzi | **spegnere** quando parte Palmo (fase 7b); restano usabili con il file `STOCK` |
| cron di sistema | job periodici (alcuni di telemetria) | **rivedere** voce per voce |

Nota su `x` (Xorg): alcune estensioni KUAL (es. kterm) hanno bisogno di X. Palmo non lo usa:
lo spegniamo e lo avviamo solo su richiesta per le app che lo dichiarano (`"richiede": ["x"]` in `app.json`).

### Blocco OTA e telemetria di rete
- Job OTA disattivati.
- Trucco noto della community: una cartella chiamata `update.bin.tmp.partial` in `/mnt/us`
  impedisce di scaricare gli aggiornamenti.
- In `/etc/hosts` i domini di metriche/telemetria Amazon (elenco da confermare
  osservando le connessioni reali con `netstat` durante la diagnostica).
- Impostazioni di Palmo: interruttore "Privacy" che mostra lo stato di tutto questo.

### Interruttore "Account Amazon" (Impostazioni)
- **Spento (default)**: sync, consegna libri e Whispersync disattivati, domini bloccati.
- **Acceso**: riattiva solo i servizi di sincronizzazione e toglie dal blocco i domini
  necessari al download dei libri; la telemetria (`phd`, log, `dynconfig`) e gli OTA
  restano **sempre** spenti.
- I libri Amazon con DRM si leggono comunque solo con il lettore Amazon: l'interruttore
  mostra un pulsante "Apri con l'UI Kindle" che riavvia in modalità stock (file `STOCK`)
  e un modo per tornare a Palmo.
- Implementazione: `debloat.sh` ha profili (`base`, `amazon-sync`); l'interruttore
  applica o toglie il profilo `amazon-sync`.

### Come misuriamo il risultato
Prima e dopo: RAM libera, numero di processi, consumo della batteria in standby per 24 ore,
connessioni di rete aperte. Lo script `debloat.sh stato` stampa questi numeri.

---

## 7. Lettura dei libri (KOReader)

Requisito: si devono poter leggere libri senza il lettore Amazon.

- **KOReader** è il lettore predefinito: legge EPUB, PDF, MOBI/AZW3 senza DRM, CBZ, FB2, DjVu.
- È **incluso nell'installer** di Palmo e aggiornabile dallo Store come qualsiasi app.
- Nella griglia compare l'app **Libri**: apre KOReader sul file manager di `/mnt/us/documents`.
- Integrazione:
  - KOReader viene lanciato in modalità "senza framework" (già supportata dal suo script per Kindle),
    così ha tutta la RAM.
  - All'uscita da KOReader si torna a Palmo (KOReader → menu → Esci), oltre al gesto globale.
  - Sospensione: quando un'app come KOReader è in primo piano, Palmo lascia che sia lei a
    gestire lo schermo di riposo (KOReader lo fa già, con la copertina del libro).
- **Dopo** (facoltativo): widget "Continua a leggere" in home con l'ultimo libro aperto,
  letto dalla cronologia di KOReader (`history.lua`), e apertura diretta del libro.
- Libri sul Kindle: via USB nella cartella `documents/`, oppure con i plugin di KOReader
  (OPDS, Calibre wireless, Wallabag).

---

## 8. Aggiornamenti automatici dall'interfaccia

Due cose da aggiornare: **Palmo stesso** e **le app installate**.

- Fonte: le release GitHub del repo di Palmo (canali `stabile` e `beta` nelle Impostazioni).
- Controllo automatico (all'avvio con Wi-Fi e una volta al giorno), mai installazione silenziosa:
  badge sull'icona Aggiornamenti e notifica nella barra di stato; l'utente tocca "Installa".
- Opzione "installa automaticamente gli aggiornamenti delle app" (spenta di default).
- **Installazione sicura di Palmo (A/B)**:
  1. scarica e verifica il pacchetto (checksum SHA-256 + firma, pubblicati con la release);
  2. estrae in `/mnt/us/palmo/versioni/<nuova>/` senza toccare quella in uso;
  3. sposta il puntatore `attuale` sulla nuova versione e riavvia Palmo;
  4. se la nuova versione crasha all'avvio (stesso contatore della sezione 5),
     `avvio.sh` torna automaticamente alla versione precedente.
- Il file sul rootfs (`palmo.conf`) non viene mai aggiornato da qui: cambia solo `/mnt/us`.
- Le app usano lo stesso meccanismo dello Store (sezione 4), con versione salvata in `app.json`.
- Changelog della release mostrato prima dell'installazione.

---

## 9. Installer facile (ultima fase)

Obiettivo: chi ha un Kindle jailbreakkato installa Palmo senza terminale.

- **Pacchetto unico** `Palmo-Installer.zip` da scompattare nella radice del Kindle via USB:
  contiene l'estensione KUAL "Installa Palmo", Palmo, KOReader, `curl`, FBInk, lo script di debloat.
- Dal Kindle: KUAL → **Installa Palmo** → schermata guidata (disegnata con FBInk):
  1. controlla modello e firmware, e se mancano jailbreak/hotfix lo dice chiaramente;
  2. **backup** automatico dei file di sistema che toccherà;
  3. sceglie: privacy (consigliato) sì/no, avvio diretto in Palmo sì/no;
  4. installa e riavvia.
- **Disinstallazione** dalla stessa estensione (e da Impostazioni → "Rimuovi Palmo"):
  ripristina il backup, riattiva i servizi, torna al Kindle stock.
- In seguito: anche come `update_palmo_install.bin` (Impostazioni Kindle → Aggiorna), per chi non usa KUAL.
- Una pagina di istruzioni (README con immagini) e i link nelle release GitHub.

---

## 9b. Rete USB e SSH nostri (`palmo-rete`)

Requisito: Palmo e il suo installer **non dipendono da pacchetti esterni** per la rete USB e l'SSH.
USBNetwork di NiLuJe resta solo uno **strumento di sviluppo temporaneo** (serve a noi
per lavorare in sicurezza finché `palmo-rete` non è pronto); non viene incluso né richiesto da Palmo.

Pezzi:
1. **Gadget USB**: il kernel ora carica `g_file_storage` (il Kindle come chiavetta). Per la rete
   si scarica quel modulo e si carica `g_ether` (rete USB CDC-ECM/RNDIS, che macOS, Linux e Windows 10+
   riconoscono senza driver). ⚠️ Da verificare che `g_ether.ko` esista per il kernel 3.0.35-lab126
   (controllo aggiunto alla diagnostica).
2. **Indirizzi**: Kindle `192.168.15.244/24` su `usb0`. Per non dover configurare il computer a mano,
   un piccolo server DHCP (`udhcpd` di busybox, già sul Kindle) assegna `192.168.15.201` al computer.
3. **SSH**: `dropbear` compilato da noi con la toolchain `kindlepw2` (licenza MIT, piccolo: ~300 KB statico).
   - **chiavi host generate sul dispositivo al primo avvio** (uniche per ogni Kindle, non condivise);
   - **solo chiavi pubbliche**, password disattivata; chiavi in `/mnt/us/palmo/rete/authorized_keys`;
   - in ascolto **solo su `usb0`** (mai sul Wi-Fi, salvo opzione esplicita nelle Impostazioni).
4. **Interruttore** in Impostazioni → Sviluppatore → "Rete USB", e voce KUAL nell'installer.
5. **Rete di sicurezza**: se attivata e nessuno si collega entro 5 minuti, oppure al riavvio,
   torna automaticamente in modalità chiavetta USB, così non si perde mai l'accesso ai file.
6. **Facoltativo dopo**: `sftp-server` per copiare file, e un piccolo script per Mac/Linux
   (`palmo-connetti`) che trova il Kindle e apre la sessione.

Nota: l'installer normale **non ha bisogno** della rete USB: per l'utente basta la modalità chiavetta
(copiare lo zip e lanciare da KUAL). `palmo-rete` è per sviluppo, debug e utenti avanzati.

---

## 10. Fasi

| # | Fase | Risultato verificabile |
|---|---|---|
| 0 | **Preparazione**: diagnostica, backup, USBNetwork (solo per sviluppo), toolchain sul Mac | `ssh` al Kindle funziona, toolchain compila |
| 1b | **`palmo-rete`**: gadget `g_ether`, DHCP, dropbear nostro, interruttore + rete di sicurezza | `ssh` funziona con il nostro pacchetto; USBNetwork di NiLuJe si può disinstallare |
| 0b | **Privacy subito**: blocco OTA, `phd`/log/`dynconfig` spenti, `/etc/hosts` | nessuna connessione verso Amazon in `netstat`, Kindle stock ancora funzionante |
| 1 | **Hello world**: binario C + FBInk + touch, avviato da KUAL | rettangolo che segue il dito |
| 2 | **LVGL sul Kindle**: driver display (FBInk) + input (evdev) | demo LVGL fluida con refresh parziali |
| 3 | **Launcher MVP**: griglia, pagine, avvio app, ritorno alla home | si avviano 2-3 app di prova e si torna indietro |
| 4 | **App KUAL**: lettura `extensions/`, fogli di azioni, icone generate | le estensioni KUAL già installate compaiono come app |
| 5 | **Sistema**: barra di stato, tastiera, Impostazioni, sospensione | Wi-Fi e luminosità da Palmo, standby corretto |
| 6 | **Store**: catalogo, ricerca GitHub, repo manuali, installa/aggiorna/rimuovi | si installa un'app da GitHub e compare nella griglia |
| 7 | **Avvio diretto**: `palmo.conf` + reti di sicurezza | il Kindle si accende in Palmo; `STOCK` riporta all'UI Amazon |
| 7b | **Debloat completo**: UI Amazon, Java, X e servizi superflui spenti all'avvio di Palmo; interruttore "Account Amazon" | RAM libera e standby misurati meglio di prima; sync riattivabile |
| 7c | **Libri**: KOReader integrato come app Libri, ritorno a Palmo, sospensione | si legge un EPUB e si torna alla home senza riavviare |
| 7d | **Aggiornamenti**: controllo release, installazione A/B con rollback | aggiornamento e rollback provati con una release finta che crasha |
| 8 | **Installer facile**: zip + estensione KUAL guidata, disinstallazione, poi `update.bin` | installazione e rimozione da zero su un Kindle pulito, senza terminale |

L'avvio diretto è volutamente la fase 7: fino ad allora Palmo si lancia da KUAL,
così un bug non può mai impedire al Kindle di accendersi.

---

## 11. Decisioni prese

- ✅ Si parte da zero (OpenReader solo come riferimento).
- ✅ UI a griglia stile Palm OS, con Store (GitHub + KUAL) e app con icone.
- ✅ Debloat e privacy: niente telemetria né OTA Amazon.
- ✅ Account/sync Amazon **spenti di default**, riattivabili dalle Impostazioni.
- ✅ Lettura libri con **KOReader** (incluso), non con il lettore Amazon.
- ✅ Aggiornamenti automatici di Palmo e app dall'interfaccia.
- ✅ Installer facile come ultima fase.
- ✅ Rete USB/SSH **nostri** (`palmo-rete`), nessun pacchetto esterno richiesto; USBNetwork solo come attrezzo di sviluppo.
- ✅ Dispositivo: Kindle Paperwhite 3, FW 5.16.2.1.1, toolchain `kindlepw2`.

## 12. Cose da decidere

- Nome definitivo del progetto.
- Licenza (consiglio GPLv3 o MIT; LVGL è MIT, FBInk è GPLv3 → se linkiamo FBInk il progetto diventa GPLv3).
- App HTML (via il browser/WebKit del Kindle): utile ma rimandabile.
