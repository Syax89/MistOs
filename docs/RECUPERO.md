# Recupero: cosa fare se qualcosa va storto

MistOs non modifica bootloader né kernel e nella memoria di sistema installa un solo file
(`/etc/upstart/palmo.conf`, solo con l'avvio diretto). Tutto il resto sta in `/mnt/us/palmo`.

## Accensione con il cavo USB collegato

Con il cavo collegato a un computer, all'accensione la memoria utente (`/mnt/us`) può essere data
al computer e non essere disponibile per il Kindle: il servizio di MistOs **aspetta** (fino a 30
minuti) e parte appena torna disponibile, cioè quando stacchi il cavo o espelli il Kindle.
Ogni partenza è annotata in `/var/local/palmo/upstart.log`.

⚠️ Con **USBNetwork in modalità "auto"** (solo per sviluppatori) questo diventa un blocco: la
memoria non viene più rimontata perché gli script di USBNetwork stanno proprio in `/mnt/us`.
Per questo l'"auto" di USBNetwork va lasciato spento; per lo SSH usa palmo-rete
(Impostazioni → Sviluppatore), che si attiva solo dopo l'avvio.

## Avvio leggero: tornare all'interfaccia Amazon

Con l'avvio diretto, Java (l'interfaccia Amazon) non viene avviato: lo impedisce il file
**`DONT_START_FRAMEWORK`** nella radice del disco Kindle. Ogni rete di sicurezza di MistOs lo toglie
da sola prima di tornare ad Amazon. Se serve farlo a mano:
- Impostazioni → **Torna all'interfaccia Kindle**; oppure
- via USB: crea `STOCK` (MistOs lo vede e avvia Amazon) o cancella `DONT_START_FRAMEWORK` e riavvia;
- via SSH: `sh /mnt/us/palmo/sistema/avvio-diretto.sh disattiva`.

Dopo aver cancellato `STOCK` il primo avvio è più lento (~85 s): parte l'interfaccia Amazon e
MistOs la ferma; dall'avvio successivo torna l'avvio leggero (~30 s).

## Il Kindle si accende ma MistOs non compare

È previsto: dopo **4 avvii di fila** in cui MistOs non resta acceso un minuto, oppure **3 crash di fila**, MistOs torna alla versione precedente (se c'è) e altrimenti
lascia l'interfaccia Amazon. Guarda `palmo/log/avvio.log` e `palmo/log/palmo.log` via USB.

## Voglio forzare l'interfaccia Amazon

Crea un file vuoto chiamato **`STOCK`** nella radice del disco Kindle (via USB) e riavvia.
Per tornare a MistOs cancellalo.

## Il Kindle resta sul logo "Kindle" senza barra

Non è causato da MistOs (che parte solo *dopo* l'interfaccia Amazon), ma può succedere se un
servizio di sistema necessario viene spento a mano. È successo durante lo sviluppo spegnendo
`dynconfig`, da cui dipende l'avvio della grafica (`wi.conf`, `x_prelaunch.conf`).

Procedura usata con successo:
1. Con USBNetwork (KUAL) in modalità "auto", **avvia il Kindle con il cavo scollegato**
   (tieni premuto il tasto ~40 s per forzare il riavvio).
2. Dopo ~2 minuti **collega il cavo**: sul computer compare una scheda di rete;
   imposta l'indirizzo `192.168.15.201` e collegati a `192.168.15.244` (telnet porta 23 o SSH).
3. Ripristina il servizio: `mntroot rw; mv /etc/upstart/<job>.conf.palmo-off /etc/upstart/<job>.conf; start <job>`.

Il profilo privacy di MistOs **non** spegne `dynconfig` né altri servizi da cui dipendono altri
(verificato su tutti i file `.conf`: vedi [PRIVACY.md](PRIVACY.md)).

## Annullare il debloat a mano

```sh
sh /mnt/us/palmo/sistema/debloat.sh ripristina amazon-sync
sh /mnt/us/palmo/sistema/debloat.sh ripristina privacy
```
Copie originali dei file modificati: `/var/local/palmo/backup/`.

## Backup completo del dispositivo

Durante lo sviluppo è stato fatto un backup a blocchi di tutte le partizioni di sistema
(vedi `dati-kindle/backup/LEGGIMI.md`). Ripristinare partizioni intere è l'ultima risorsa:
ripristinare singoli file da `var-local-etc.tar` è molto più sicuro.
