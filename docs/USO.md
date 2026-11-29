# Usare MistOs

## Home

- **Barra in alto**: ora, Wi-Fi, ⟳ se c'è un aggiornamento, batteria (⚡ in carica).
- **Schede**: Tutte, Sistema, Estensioni (le estensioni KUAL) e le categorie delle app installate.
- **Griglia**: 16 app per pagina; cambia pagina con le frecce in basso o scorrendo col dito
  (le frecce compaiono solo se le pagine sono più di una).
- **Tocco** su un'icona: apre l'app. Le estensioni KUAL con più voci mostrano un menu.
- **Pressione lunga**: scheda dell'app (informazioni, aggiorna, rimuovi).

## Tornare a MistOs da un'app

Chiudi l'app dal suo menu (KOReader: **Menu › Esci**). Le app che non bloccano il touch si chiudono
anche tenendo premuto **l'angolo in alto a sinistra** per circa un secondo; KOReader invece usa il
touch in esclusiva, quindi con KOReader vale solo il suo menu.

## App di sistema

| App | |
|---|---|
| **Libri** | apre KOReader; se manca, propone di installarlo |
| **Store** | In evidenza, Cerca su GitHub, Aggiungi un repository, Installate |
| **Impostazioni** | vedi sotto |
| **Aggiornamenti** | aggiornamenti di MistOs e delle app dello Store |

## Impostazioni

La pagina principale mostra sotto ogni voce lo stato attuale; i dettagli sono nelle sottopagine.

| Voce | Contenuto |
|---|---|
| **Wi-Fi** | interruttore e reti disponibili |
| **Luce frontale** | cursore direttamente nella pagina principale |
| **Aspetto** | Tema, Dimensione del testo |
| **Lingua e ora** | Lingua, Fuso orario |
| **Avvio e standby** | Avvio diretto in MistOs, Standby automatico |
| **Privacy** | stato di telemetria e aggiornamenti Amazon, Account e sincronizzazione Amazon |
| **Aggiornamenti e Store** | Aggiornamenti, Canale beta; *Avanzate*: repository di MistOs, catalogo dello Store, token GitHub |
| **Sviluppatore** | SSH via cavo USB |
| **Sistema** | Info, Registro di MistOs, Torna all'interfaccia Kindle, Riavvia, Spegni |

## Scorrere e toccare

Lo schermo e-ink è lento a cambiare, quindi MistOs lo aggiorna in modo diverso a seconda di cosa fai
(dettagli in ARCHITETTURA.md):
- mentre **scorri** col dito vedi un'anteprima veloce in bianco e nero (circa 3 immagini al secondo);
  quando alzi il dito la pagina viene ripulita, senza lampeggio. Lo scroll si ferma dove alzi il dito;
- **cambiando pagina** lo schermo viene ridisegnato pulito; ogni 10 pagine circa (5 col tema scuro)
  lampeggia una volta di nero per togliere le ombre delle immagini precedenti;
- uno **swipe** su una riga non la apre: conta solo un tocco fermo.

## Wi-Fi

Impostazioni → Wi-Fi: interruttore, elenco reti con segnale. Tocca una rete per collegarti
(la password si inserisce con la tastiera a schermo); tocca la rete connessa per dimenticarla.
Le password non vengono mai mostrate.

## Standby

Premi il tasto di accensione: compare la schermata di riposo e il Kindle si sospende.
Ripremi per riattivarlo. Dopo 10 minuti senza tocchi va in standby da solo
(Impostazioni → Avvio e standby → Standby automatico: 5, 10, 20, 30 minuti o mai).

## Leggere

I libri si copiano via USB nella cartella `documents/`. KOReader legge EPUB, PDF, MOBI/AZW3
senza DRM, CBZ, FB2, DjVu. I libri Amazon con DRM si leggono solo con l'interfaccia Kindle:
Impostazioni → Torna all'interfaccia Kindle (e riattiva la sincronizzazione Amazon se serve).

> Nota: KOReader v2025.10 all'uscita scrive un errore nel suo `crash.log`
> (`module 'ffi/input' not found`) sui Kindle con offerte speciali. È un problema di KOReader:
> il libro e le impostazioni sono già salvati, MistOs torna normalmente.

## Aspetto, lingua e ora

Impostazioni → **Aspetto** e **Lingua e ora**:
- **Tema**: Chiaro, Scuro (colori invertiti, comodo al buio) o Contrasto alto (testi più neri).
- **Dimensione del testo**: Piccolo, Normale, Grande (MistOs si riapre in 1-2 secondi).
- **Lingua**: Italiano, English, Deutsch, Français, Español.
- **Fuso orario**: 18 città principali + UTC. Cambia insieme l'ora di MistOs e quella dell'interfaccia
  Amazon. Il fuso scelto in origine da Amazon viene conservato e rimesso alla disinstallazione.
