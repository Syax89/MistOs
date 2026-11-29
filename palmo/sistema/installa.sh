#!/bin/sh
# Palmo — installazione / riparazione (lanciato da KUAL › Palmo › Installa o ripara).
# Prerequisito: lo zip Palmo-*-installer.zip scompattato nella radice del Kindle via USB.
# Cosa fa (tutto reversibile con disinstalla.sh):
#   1. controlla il dispositivo   2. prepara cartelle e versione
#   3. privacy: telemetria e aggiornamenti Amazon spenti, sync Amazon spenta (riattivabile)
#   4. apre Palmo. L'avvio diretto si attiva poi da Impostazioni › Avvio diretto.
. /mnt/us/palmo/sistema/comune.sh
LOG=$PALMO/log/installa.log
mkdir -p $PALMO/log $PALMO/stato $PALMO/apps $PALMO/tmp
exec >> $LOG 2>&1
echo "=== $(date '+%F %T') installazione"

schermo 30 "MistOs: installazione in corso..."

# 1. dispositivo
FW=$(cat /etc/prettyversion.txt 2>/dev/null)
echo "firmware: $FW"
if [ ! -e /dev/input/event1 ] || [ ! -e /dev/fb0 ]; then
    schermo 32 "Errore: dispositivo non supportato"; exit 1
fi

# 2. versione: la cartella versioni/<v> arriva dallo zip; "attuale" punta a quella più recente
NUOVA=$(ls $PALMO/versioni 2>/dev/null | grep -E '^[0-9]' | sort -t. -k1,1n -k2,2n -k3,3n | tail -1)
if [ -n "$NUOVA" ] && [ -x "$PALMO/versioni/$NUOVA/bin/palmo" ]; then
    ATT=$(cat $PALMO/versioni/attuale 2>/dev/null | tr -d ' \n')
    [ -n "$ATT" ] && [ "$ATT" != "$NUOVA" ] && echo "$ATT" > $PALMO/versioni/precedente
    echo "$NUOVA" > $PALMO/versioni/attuale
    echo "versione: $NUOVA"
fi
[ -n "$(palmo_binario)" ] || { schermo 32 "Errore: binario di MistOs mancante"; exit 1; }
chmod +x $PALMO/sistema/*.sh $PALMO/versioni/*/bin/palmo 2>/dev/null

# 3. privacy (idempotente: riapplicarla non fa danni)
schermo 32 "Blocco telemetria e aggiornamenti Amazon..."
/bin/sh $PALMO/sistema/debloat.sh applica privacy
if [ ! -f $PALMO/stato/installato ]; then
    # solo alla prima installazione: la sync Amazon parte spenta (si riattiva dalle Impostazioni)
    /bin/sh $PALMO/sistema/debloat.sh applica amazon-sync
fi
date '+%F %T' > $PALMO/stato/installato

schermo 34 "Fatto. Apro MistOs..."
sleep 2
exec /bin/sh $PALMO/sistema/palmo-dev.sh
