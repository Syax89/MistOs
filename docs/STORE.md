# Lo Store

## Fonti

1. **In evidenza**: catalogo verificato (`catalogo.json`). Se in Impostazioni è impostato
   `catalogo_url`, viene scaricato da lì (con copia in cache); altrimenti si usa quello incluso.
2. **Cerca su GitHub**: ricerca limitata a progetti Kindle
   (`<parole>+kindle in:name,description,topics`, ordinati per stelle, archiviati esclusi).
3. **Aggiungi un repository**: `utente/nome` o un URL `github.com/...`.

Le app fuori dal catalogo mostrano un avviso prima dell'installazione: girano come root.
Limite API GitHub senza token: 60 richieste/ora (Impostazioni → Token GitHub per alzarlo).

## Come sceglie il file da installare

Dall'ultima release (o dalle ultime 5 con il canale beta):
- solo `.zip`, `.tar.gz`, `.tgz`, `.tar.xz`;
- scartati file per altre piattaforme (kobo, android, pocketbook, x86, legacy…);
- firmware softfp (come il PW3 con FW < 5.16.3): scarta `kindlehf`/`armhf`, preferisce `kindlepw2`;
  firmware hard-float: il contrario;
- bonus per nomi con `palmo`, `kindle`, `kual`.
Senza release: si usa l'ultimo stato del ramo principale (versione `ramo@data`).

## Come riconosce il contenuto

| Trovato nell'archivio | Tipo | Dove va |
|---|---|---|
| `app.json` (fino a 4 livelli) | app MistOs | `/mnt/us/palmo/apps/<id>/` |
| cartella `extensions/` (eventualmente dentro una cartella) | pacchetto "da radice" (es. KOReader, KindleCron) | ogni voce di `extensions/` in `/mnt/us/extensions/`, le altre cartelle in `/mnt/us/` (mai `documents`, `system`, `palmo`) |
| `config.xml` | estensione KUAL | `/mnt/us/extensions/<nome>/` |

Ogni installazione è registrata in `stato/installate.json` con i percorsi creati: la rimozione
cancella solo quelli. Aggiornare = reinstallare l'ultima release.

## Formato `app.json` (per chi sviluppa app per MistOs)

```json
{
  "id": "meteo",
  "nome": "Meteo",
  "versione": "1.2.0",
  "avvia": "bin/meteo.sh",
  "icona": "icon.png",
  "categoria": "Utilità",
  "richiede": ["x"]
}
```

- `avvia`: comando relativo alla cartella dell'app (o assoluto), eseguito con `sh -c`.
- `icona`: PNG, idealmente 140×140 in scala di grigi; senza icona MistOs usa le iniziali.
- `richiede: ["x"]`: l'app usa X11/GTK (MistOs riattiva il gestore finestre).
- L'app ha tutto lo schermo; per disegnare si può usare FBInk o `eips`. Quando termina, MistOs
  ridisegna. L'utente può sempre tornare a MistOs tenendo premuto l'angolo in alto a sinistra.
- Pubblicazione: release GitHub con uno zip che contiene la cartella con `app.json`.
  Aggiungi il topic `palmo-app` o `kindle` per farla trovare dalla ricerca.

Le estensioni KUAL funzionano senza modifiche: MistOs legge `config.xml` + `menu.json`
(voci annidate, condizioni `if` con `-f`, `-d`, `-ext`, `-m`). Un'icona `icon.png` nella cartella
dell'estensione viene usata nella griglia.

## Catalogo

```json
{ "versione": 1, "app": [ { "repo": "utente/nome", "nome": "…", "categoria": "…", "descrizione": "…",
                            "rileva": "/mnt/us/…" } ] }
```

`rileva` (facoltativo): un file o una cartella che esiste se l'app è già sul Kindle anche senza
essere stata installata dallo Store (es. KOReader copiato a mano: `/mnt/us/koreader/koreader.sh`).
Così l'elenco mostra ✓ e la scheda dice «Già sul Kindle (installata a mano)» con il pulsante
**Reinstalla** al posto di Installa. Sono accettati solo percorsi sotto `/mnt/us/` senza `..`.
