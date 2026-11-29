# Installare MistOs

## Requisiti

- Kindle **jailbreakkato** con **KUAL** e **hotfix** installati (es. WinterBreak).
- Provato su **Kindle Paperwhite 3**, firmware 5.16.2.1.1. Altri Kindle touch con firmware 5.x
  dovrebbero funzionare ma non sono stati verificati.
- Circa 5 MB liberi nella memoria del Kindle (più lo spazio per le app che installerai).

## Installazione

1. Collega il Kindle al computer con il cavo USB (appare come disco "Kindle").
2. Scompatta **`MistOs-<versione>-installer.zip` nella radice** del disco Kindle.
   Devono comparire le cartelle `palmo/` ed `extensions/palmo/`.
3. Espelli il Kindle e scollega il cavo.
4. Sul Kindle apri **KUAL → MistOs → Installa o ripara MistOs**.
   L'installer:
   - blocca **telemetria** e **aggiornamenti automatici** Amazon (che potrebbero togliere il jailbreak);
   - spegne la **sincronizzazione dell'account Amazon** (riattivabile dalle Impostazioni);
   - apre MistOs.
5. In MistOs: **Impostazioni → Avvio e standby → Avvio diretto in MistOs** per far accendere
   il Kindle direttamente in MistOs. È un **avvio leggero**: l'interfaccia Amazon (Java) non parte
   proprio, quindi il Kindle è pronto in circa 30 secondi e ha più memoria libera.
   Se all'accensione il cavo USB è collegato a un computer, il Kindle si presenta come disco:
   MistOs parte appena lo espelli.

Il registro dell'installazione è in `palmo/log/installa.log`.

## Usare MistOs senza avvio diretto

Senza l'avvio diretto il Kindle si accende come sempre e MistOs si apre da **KUAL → MistOs → Apri MistOs**.
L'interfaccia Amazon resta in pausa mentre MistOs è aperto e riparte quando lo chiudi
(Impostazioni → Torna all'interfaccia Kindle).

## Tornare all'interfaccia Kindle

- **Temporaneamente**: Impostazioni → Sistema → *Torna all'interfaccia Kindle*. Con l'avvio
  diretto attivo il Kindle si riavvia con l'interfaccia Amazon finché non cancelli il file
  `STOCK` dalla memoria del Kindle (via USB) o riattivi l'avvio diretto da KUAL.
- **Disattivare l'avvio diretto**: Impostazioni → Avvio diretto (spento), oppure KUAL → MistOs →
  *Avvio diretto: disattiva*.

## Disinstallare

KUAL → MistOs → **Disinstalla MistOs**. Toglie l'avvio diretto, riattiva tutti i servizi Amazon e
la sincronizzazione, ripristina `/etc/hosts` e cron, rinomina la cartella `palmo` in
`palmo-rimosso-<data>` (cancellabile via USB) e riavvia. Le app installate e i libri restano.

## Aggiornare

Gli aggiornamenti arrivano da **Aggiornamenti** (icona nella home) quando nelle Impostazioni è
impostato il repository di MistOs. In alternativa si può ripetere l'installazione con uno zip più
recente: l'installer non tocca configurazione e app.
