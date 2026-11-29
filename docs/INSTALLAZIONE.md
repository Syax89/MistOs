# Installare Palmo

## Requisiti

- Kindle **jailbreakkato** con **KUAL** e **hotfix** installati (es. WinterBreak).
- Provato su **Kindle Paperwhite 3**, firmware 5.16.2.1.1. Altri Kindle touch con firmware 5.x
  dovrebbero funzionare ma non sono stati verificati.
- Circa 5 MB liberi nella memoria del Kindle (più lo spazio per le app che installerai).

## Installazione

1. Collega il Kindle al computer con il cavo USB (appare come disco "Kindle").
2. Scompatta **`Palmo-<versione>-installer.zip` nella radice** del disco Kindle.
   Devono comparire le cartelle `palmo/` ed `extensions/palmo/`.
3. Espelli il Kindle e scollega il cavo.
4. Sul Kindle apri **KUAL → Palmo → Installa o ripara Palmo**.
   L'installer:
   - blocca **telemetria** e **aggiornamenti automatici** Amazon (che potrebbero togliere il jailbreak);
   - spegne la **sincronizzazione dell'account Amazon** (riattivabile dalle Impostazioni);
   - apre Palmo.
5. In Palmo: **Impostazioni → Avvio e standby → Avvio diretto in Palmo** per far accendere
   il Kindle direttamente in Palmo. È un **avvio leggero**: l'interfaccia Amazon (Java) non parte
   proprio, quindi il Kindle è pronto in circa 30 secondi e ha più memoria libera.
   Se all'accensione il cavo USB è collegato a un computer, il Kindle si presenta come disco:
   Palmo parte appena lo espelli.

Il registro dell'installazione è in `palmo/log/installa.log`.

## Usare Palmo senza avvio diretto

Senza l'avvio diretto il Kindle si accende come sempre e Palmo si apre da **KUAL → Palmo → Apri Palmo**.
L'interfaccia Amazon resta in pausa mentre Palmo è aperto e riparte quando lo chiudi
(Impostazioni → Torna all'interfaccia Kindle).

## Tornare all'interfaccia Kindle

- **Temporaneamente**: Impostazioni → Sistema → *Torna all'interfaccia Kindle*. Con l'avvio
  diretto attivo il Kindle si riavvia con l'interfaccia Amazon finché non cancelli il file
  `STOCK` dalla memoria del Kindle (via USB) o riattivi l'avvio diretto da KUAL.
- **Disattivare l'avvio diretto**: Impostazioni → Avvio diretto (spento), oppure KUAL → Palmo →
  *Avvio diretto: disattiva*.

## Disinstallare

KUAL → Palmo → **Disinstalla Palmo**. Toglie l'avvio diretto, riattiva tutti i servizi Amazon e
la sincronizzazione, ripristina `/etc/hosts` e cron, rinomina la cartella `palmo` in
`palmo-rimosso-<data>` (cancellabile via USB) e riavvia. Le app installate e i libri restano.

## Aggiornare

Gli aggiornamenti arrivano da **Aggiornamenti** (icona nella home) quando nelle Impostazioni è
impostato il repository di Palmo. In alternativa si può ripetere l'installazione con uno zip più
recente: l'installer non tocca configurazione e app.
