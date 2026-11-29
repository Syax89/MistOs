# Privacy e debloat

Script: `palmo/sistema/debloat.sh applica|ripristina <profilo>` e `debloat.sh stato`.
Profili: `palmo/sistema/profili/*.lista`.

## Regole

- **Niente viene cancellato.** I servizi vengono rinominati (`x.conf` → `x.conf.palmo-off`),
  le righe di cron commentate (`#palmo-off# `), i domini aggiunti in un blocco marcato di
  `/etc/hosts`. Copie originali in `/var/local/palmo/backup/`.
- Prima di spegnere un servizio si verifica che **nessun altro** `.conf` lo usi in
  `start on`/`stop on` e che non emetta eventi attesi da altri.
  (Lezione imparata: `dynconfig` sembra telemetria ma `wi.conf` e `x_prelaunch.conf` lo aspettano
  per avviare la grafica: spegnerlo blocca il Kindle sul logo.)
- `demd`, `cmd`, `bridge` (hotfix), `perfd`, `dpmd` non si toccano.

## Profilo `privacy` (sempre attivo con MistOs)

| Servizio / voce | Cosa fa |
|---|---|
| `phd` | "phone home": metriche del dispositivo |
| `fastmetrics` | raccoglitore di metriche |
| `clickstream_logging` | evento "POWER_ON" a ogni accensione |
| `stackdumpd` | dump dei crash |
| `rcm` | configurazione remota Amazon (nessun job ne dipende; con l'interfaccia Amazon niente impostazioni remote) |
| `otaupd`, `otav3` | aggiornamenti automatici Amazon (+ cartella `update.bin.tmp.partial`) |
| cron `dem_heartbeat` | heartbeat giornaliero |
| domini | `det-g7g`, `det-ta-g7g`, `device-metrics-us`, `device-metrics-us-ud`, `dcape-na`, `pins` (.amazon.com) |

## Profilo `amazon-sync` (attivo = sincronizzazione spenta)

Spento alla prima installazione, riattivabile da Impostazioni → Privacy → *Account e
sincronizzazione Amazon*.

| Servizio | Cosa fa |
|---|---|
| `tmd`, `todo` | sincronizzazione account e consegna |
| `archive`, `dmld` | archivio cloud, download |
| `whisperstore`, `progressivedownloads` | Whispersync, download progressivi |
| domini | `todo-g7g`, `todo-ta-g7g`, `cde-g7g`, `cde-ta-g7g`, `firs-g7g`, `firs-ta-g7g`, proxy, `annotation-mapping-proxy-na` |

`ntp-g7g.amazon.com` (ora esatta, necessaria per HTTPS) resta raggiungibile.

## Risultato misurato (Paperwhite 3)

| | Prima | Dopo |
|---|---|---|
| Servizi di telemetria/sync/config remota attivi | 13 | 0 |
| RAM disponibile con avvio diretto | ~267 MB | ~443 MB (avvio leggero, 29/11/2026) |
| Java (interfaccia Amazon) all'accensione | sempre | mai (avvio leggero) |
| Da accensione a MistOs pronto | ~85 s (Amazon parte e viene fermata) | ~30 s |
| Porte in ascolto dall'esterno | bloccate dal firewall Amazon su Wi-Fi | invariato |
