# Sviluppo

## Requisiti sul Mac

- `zig` (compilatore C multipiattaforma): `brew install zig`
- sorgenti in `terze-parti/`: LVGL `release/v9.3` e FBInk (`git clone --recurse-submodules`)
- Kindle con **USBNetwork** (solo per lo sviluppo) e la chiave `~/.ssh/kindle_palmo`
- scheda di rete "RNDIS/Ethernet Gadget" del Mac a `192.168.15.201/24` (Kindle: `192.168.15.244`)

## Accesso SSH: palmo-rete (senza pacchetti esterni)

Impostazioni → Sviluppatore → **SSH via cavo USB** (oppure `sh /mnt/us/palmo/sistema/rete.sh attiva`).
- Copia prima la tua chiave pubblica in `palmo/rete/authorized_keys` (via USB, modalità chiavetta).
- La rete USB la commuta `volumd` di Amazon (`useUsbForNetwork`), lo stesso meccanismo di USBNetwork.
- SSH = dropbear compilato da MistOs (`strumenti/compila-dropbear.sh`, statico, 570 KB), in ascolto
  solo su `192.168.15.244:22`, **solo chiavi** (password disattivate in compilazione), chiavi host
  generate sul Kindle (`/var/local/palmo/rete/`).
- Ogni 5 minuti, se nessuno è collegato (o dropbear non gira più), torna da solo in modalità
  chiavetta USB; le sessioni morte (cavo staccato) le chiude il keepalive (`-K 30`).
- Mentre una sessione SSH è collegata MistOs **non va in standby per inattività** (il tasto sì):
  prima il Kindle si addormentava durante il lavoro in SSH e la rete USB spariva.
- Non parte da solo all'accensione: niente rischio di restare senza modalità chiavetta.
  Per i test di riavvio: `touch /mnt/us/palmo/rete/ssh-al-prossimo-avvio` lo attiva **una volta**
  al prossimo avvio (il file viene cancellato subito; dopo 5 minuti senza connessioni si spegne).
  Funziona anche se l'avvio finisce sull'interfaccia Amazon (STOCK, reti di sicurezza): lì
  l'SSH parte 2 minuti dopo l'accensione.

USBNetwork di NiLuJe resta utile solo durante lo sviluppo e si può disinstallare.

## Compilare

```sh
cd palmo
make            # -> build/palmo  (ARMv7, statico con musl, nessuna dipendenza dal firmware)
make deploy     # copia binario, script e catalogo sul Kindle via SSH
```

Target: `zig cc -target arm-linux-musleabihf -mcpu=cortex_a9`. Essendo statico, funziona sia
sui firmware softfp sia hard-float. LVGL è configurato in `src/lv_conf.h` (colore L8, TinyTTF,
lodepng, file system stdio con lettera `A:`).

## Provare sul Kindle

```sh
strumenti/ks 'comando'                 # esegue un comando sul Kindle via SSH
strumenti/ks '/mnt/us/palmo/sistema/palmo-dev.sh &'   # avvia MistOs in modalità ospite
strumenti/schermata [file.png]         # screenshot dello schermo e-ink
strumenti/tocca X Y                    # tocco simulato (coordinate schermo 1072×1448)
strumenti/tocca X Y lungo              # pressione lunga
strumenti/tocca X1 Y1 X2 Y2            # trascinamento
strumenti/collaudo.sh                  # collaudo automatico ripetibile (vedi sotto)
```

`palmo --schermata impostazioni|store|aggiornamenti|wifi|info` apre direttamente una
schermata; `--esci-dopo N` esce dopo N secondi; `--imposta chiave valore` scrive in
`config.json` ed esce; `--aggiorna` controlla e installa l'aggiornamento senza interfaccia.
Ogni pagina aperta scrive `pagina: <titolo>` in `palmo.log` (lo usa il collaudo).

`strumenti/riavvia-prova.sh "descrizione"` riavvia il Kindle senza intervento: chiede l'SSH per
il prossimo avvio, riavvia, espelle il disco dal Mac se compare (cavo all'avvio), si ricollega e
stampa registri, RAM e processi.

Il tasto di accensione non si può simulare (powerd non legge eventi iniettati): lo standby va
provato a mano.

## Collaudo automatico

`strumenti/collaudo.sh` (19 passi) installa la build corrente e riavvia MistOs, poi controlla
**quale pagina è davvero aperta** (dal registro) a ogni passo: benvenuto → Inizia → home →
Impostazioni → Wi-Fi → Store → catalogo → installazione e rimozione di un'app → lingua inglese →
tema scuro con testo grande → contrasto alto; infine niente errori nel registro, memoria, chiusura
pulita con SIGTERM e riapertura da parte di avvio.sh. Screenshot in `build/collaudo/`. Esce con
codice ≠ 0 al primo errore e rimette comunque italiano e tema chiaro.

## Testi e lingue

- Nel codice i testi visibili si scrivono in italiano dentro `_("...")` (o `trs(LV_SYMBOL_X "  ", "...")`
  se preceduti da un simbolo; `N_("...")` nelle tabelle statiche, tradotte poi con `_()`).
- Mai `_()` su percorsi, comandi, chiavi JSON o valori confrontati con `strcmp`.
- Dopo aver aggiunto o cambiato testi: aggiungi il blocco in `palmo/lingue/traduzioni.txt` e lancia
  `strumenti/genera-lingue.py` (esce con errore se manca qualcosa o i segnaposto non coincidono).
  `strumenti/estrai-testi.py en` elenca i testi mancanti in una lingua.

## Pacchetti

`strumenti/crea-pacchetto.sh` → `build/dist/` (vedi [AGGIORNAMENTI.md](AGGIORNAMENTI.md)).

## Convenzioni

- Interfaccia e testi in italiano; stile iOS: pagine grigio chiaro, gruppi bianchi arrotondati,
  titoli grandi, pulsante primario nero a pillola; niente animazioni.
- Le funzioni che usano la rete sono bloccanti e vanno eseguite con `job_run()` (thread +
  callback sul thread dell'interfaccia). Mai toccare LVGL dai thread.
- Dopo `fork()` solo `exec`. Uscita del processo con `_exit()` (vedi `main.c`).
- Script per il Kindle: `sh` di busybox, niente bash.
- Prima di spegnere un servizio Amazon: vedi [PRIVACY.md](PRIVACY.md), regola sulle dipendenze.
