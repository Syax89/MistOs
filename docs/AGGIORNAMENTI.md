# Aggiornamenti

## Aggiornamento di MistOs (A/B con ripristino automatico)

1. MistOs controlla l'ultima release del repository [Syax89/MistOs](https://github.com/Syax89/MistOs)
   (si cambia in **Impostazioni › Aggiornamenti e Store › Repository di MistOs**, `config.json: repo_palmo`),
   all'avvio (dopo 20 s, se c'è Wi-Fi) e una volta al giorno.
   Canale `stabile` = solo release; `beta` = anche pre-release.
2. Se la versione è più recente compare l'icona ⟳ nella barra di stato e la schermata
   **Aggiornamenti** mostra note e pulsante *Scarica e installa*. Nulla si installa da solo.
3. Installazione:
   - scarica `palmo-<v>.tar.gz` e `palmo-<v>.tar.gz.sha256`;
   - **verifica lo SHA-256**: se non coincide si ferma;
   - estrae in `versioni/<v>/` senza toccare la versione in uso;
   - aggiorna gli script in `palmo/sistema/` e il catalogo;
   - `versioni/precedente` ← versione attuale, `versioni/attuale` ← `<v>`;
   - MistOs esce con codice 42 e lo script di avvio lo riapre con la nuova versione.
4. Se la nuova versione cade **3 volte di fila entro un minuto**, `avvio.sh` rimette la
   precedente; `versioni/scartata` ricorda quella non riuscita e l'updater **non la ripropone**.
5. Se l'avvio diretto è attivo e `sistema/palmo.conf` è cambiato, `avvio-diretto.sh aggiorna`
   sostituisce `/etc/upstart/palmo.conf` (copia accanto + rinomina: mai un file a metà). Se non
   riesce resta il precedente, che funziona comunque con i nuovi script.

Provato sul Kindle (29/11/2026) con un server di prova: 0.1.0 → 0.1.1 installata e avviata;
0.1.2 volutamente rotta → 3 crash in 3 secondi → ritorno automatico alla 0.1.1.

## Provare gli aggiornamenti senza GitHub (sviluppatori)

```sh
# sul Mac: una cartella con repos/<utente>/<nome>/releases/latest (JSON come quello di GitHub)
# e i file palmo-<v>.tar.gz(.sha256); poi
python3 -m http.server 8765 --bind 192.168.15.201
# sul Kindle
palmo --imposta repo_palmo utente/nome
palmo --imposta github_api http://192.168.15.201:8765
palmo --aggiorna          # controlla e installa senza interfaccia
palmo --imposta github_api ""   # torna a GitHub
```

## Aggiornamento delle app

La schermata Aggiornamenti confronta, per ogni app installata dallo Store, la versione registrata
con l'ultima release; un tocco reinstalla.

## Pubblicare una release (sviluppatori)

```sh
# 1. aggiorna palmo/VERSION (es. 0.2.0)
# 2. costruisci i pacchetti
strumenti/crea-pacchetto.sh
# -> build/dist/palmo-0.2.0.tar.gz, palmo-0.2.0.tar.gz.sha256, MistOs-0.2.0-installer.zip
# 3. crea la release GitHub con tag v0.2.0 e allega i TRE file
gh release create v0.2.0 build/dist/palmo-0.2.0.tar.gz build/dist/palmo-0.2.0.tar.gz.sha256 \
   build/dist/MistOs-0.2.0-installer.zip --title "MistOs 0.2.0" --notes "Novità…"
```

Contenuto di `palmo-<v>.tar.gz`: `bin/palmo`, `sistema/`, `catalogo.json`, `VERSION`.
