#!/bin/sh
# Palmo — avvio "ospite" (da KUAL): l'interfaccia Amazon resta installata ma viene messa in
# pausa finché Palmo è aperto (stesso metodo di KOReader). Codice 42 = riavvia Palmo (aggiornamento).
. /mnt/us/palmo/sistema/comune.sh
LOG=$PALMO/log/palmo.log
mkdir -p $PALMO/log
[ -f $LOG ] && [ $(wc -c < $LOG) -gt 1000000 ] && mv $LOG $LOG.1

trap '/bin/sh $PALMO/sistema/amazon-ui.sh riprendi' EXIT INT TERM
/bin/sh $PALMO/sistema/amazon-ui.sh pausa
sleep 1
while :; do
    B=$(palmo_binario)
    [ -n "$B" ] || { echo "$(date '+%F %T') binario non trovato" >> $LOG; break; }
    # copia in RAM: se la memoria utente va al computer (cavo USB) Palmo non si rompe
    mkdir -p /var/run/palmo && cp "$B" /var/run/palmo/palmo-ospite && chmod +x /var/run/palmo/palmo-ospite
    PALMO_MODALITA=ospite /var/run/palmo/palmo-ospite "$@" >>"$LOG" 2>&1
    RC=$?
    echo "$(date '+%F %T') palmo uscito con codice $RC" >> "$LOG"
    [ $RC -eq 42 ] || break   # 43 (segnale) in modalità ospite = chiudi
done
