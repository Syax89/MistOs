# Stato del progetto (29/11/2026)

## Fatto e provato sul Kindle

| Parte | Prova |
|---|---|
| Avvio leggero (Java mai avviato) | 10 riavvii riusciti in totale (4 di fila senza interventi), MistOs pronto in ~30 s; contatore di sicurezza azzerato dopo 60 s |
| Cavo USB collegato all'accensione | MistOs aspetta il disco vero (`/mnt/base-us`) e parte; prima tornava ad Amazon |
| Spegnimento / riavvio | non si blocca più (blanket non va in pausa; i processi in pausa riprendono prima del riavvio) |
| Modalità chiavetta USB automatica | disco visibile sul Mac in 10 s, MistOs torna da solo dopo l'espulsione |
| Lingue it/en/de/fr/es, temi, dimensione testo | collaudo automatico + prova con tocchi veri (Tema, Lingua) |
| Store | installazione e rimozione di un'app del catalogo (collaudo) |
| Aggiornamento interno | 0.1.0 → 0.1.1 con server di prova; 0.1.2 rotta → ritorno automatico alla 0.1.1; versione scartata non riproposta |
| Debloat | profilo privacy + `rcm` (configurazione remota Amazon) spento; 39 job attivi, ~443 MB liberi |
| Pacchetti | `build/dist/Palmo-0.1.0-installer.zip` e `palmo-0.1.0.tar.gz` (+ .sha256) coerenti con il Kindle |
| Collaudo | `strumenti/collaudo.sh`: 19 passi superati, controlla la pagina davvero aperta |
| Modalità STOCK all'accensione | file `STOCK` → interfaccia Amazon completa (rcm spento, nessun errore); `STOCK` cancellato → di nuovo MistOs (primo avvio completo ~85 s, poi di nuovo leggero). 287 MB liberi con Amazon contro 443 MB con MistOs |
| Ritorno all'interfaccia Amazon con `rcm` spento | provato due volte nella stessa sessione: home completa in ~90 s, KUAL si apre, nessun errore legato a `rcm`; poi riavvio in MistOs riuscito |

Ogni modifica è stata verificata da un sub-agente dedicato prima di essere installata.

## Aggiunto nella notte e provato sul Kindle

- **Fuso orario** nelle Impostazioni: cambio di `tz` e `tzVar` insieme (New York 22:08 EST, Roma
  04:08 CET), proprietario e permessi di Amazon intatti; ripristino identico bit per bit
  all'originale (copia anche in `dati-kindle/backup/fuso-originale/`).
- **SSH via cavo**: guardia ogni 5 minuti, keepalive, blocco tra attiva/disattiva; niente standby
  per inattività con una sessione collegata.
- **Disinstallazione più sicura** (la rete USB si spegne solo alla fine) e `run_argv` senza
  descrittori ereditati: verificati dai sub-agenti; la disinstallazione resta da provare con te.
- Collaudo 19/19 e 10° riavvio riuscito con questa build.
- **Aggiornamento reale da GitHub** (29/11/2026): repository pubblico
  [Syax89/MistOs](https://github.com/Syax89/MistOs), release v0.1.1; il Kindle è passato da 0.1.0
  a 0.1.1 scaricando il pacchetto, verificando lo SHA-256 e riavviandosi da solo.
- **Refresh e-ink adattivo** (scroll con anteprima veloce, pulizia senza lampeggio, lampeggio nero
  ogni ~10 pagine), swipe non scambiati per tocchi, Impostazioni in sottopagine.

## Da provare con te (serve il Kindle in mano)

1. Il pulsante **Impostazioni → Torna all'interfaccia Kindle** toccato a mano (scrive `STOCK` e
   riavvia: il percorso dopo il riavvio è provato).
2. **Accensione senza cavo** e **standby a batteria** (sospensione profonda: col cavo il kernel la rifiuta).
3. **Disinstallazione** (KUAL → MistOs → Disinstalla) e reinstallazione con lo zip.

## Note

- Dopo il ritorno all'interfaccia Amazon la home impiega ~60-90 s a comparire (schermo bianco
  nel frattempo): è il tempo di avvio di Java. Richiamarla con appmgrd prima del tempo provoca
  "Impossibile avviare l'applicazione selezionata": per questo non lo facciamo.
- KOReader v2025.10 scrive un errore in `crash.log` all'uscita: è un problema di KOReader, non di MistOs.
- Il fuso orario si sceglie in Impostazioni › Lingua e ora.
