#!/bin/sh
# Palmo — attiva/disattiva l'avvio diretto (installa o toglie /etc/upstart/palmo.conf).
# Uso: avvio-diretto.sh attiva | disattiva | aggiorna | stato
#   aggiorna: dopo un aggiornamento di Palmo sostituisce la copia di sistema SOLO se l'avvio diretto
#             è già attivo e il file è cambiato (non tocca STOCK né DONT_START_FRAMEWORK)
SRC=/mnt/us/palmo/sistema/palmo.conf
DST=/etc/upstart/palmo.conf
rw() { mntroot rw >/dev/null 2>&1 || mount -o remount,rw /; }
ro() { sync; mntroot ro >/dev/null 2>&1 || true; }
case "$1" in
  attiva)
    [ -f $SRC ] || { echo "manca $SRC"; exit 1; }
    rw; cp $SRC $DST && chmod 644 $DST && cmp -s $SRC $DST; R=$?; ro
    if [ $R -ne 0 ]; then rw; rm -f $DST; ro; rm -f /mnt/us/DONT_START_FRAMEWORK; echo "errore: servizio non installato"; exit 1; fi
    rm -f /mnt/us/STOCK
    mkdir -p /var/local/palmo; echo 0 > /var/local/palmo/avvii-senza-successo
    # avvio leggero: interruttore ufficiale di Amazon (framework.conf) che non fa partire Java.
    # Solo DOPO che il servizio è installato: senza servizio il Kindle resterebbe senza interfaccia.
    touch /mnt/us/DONT_START_FRAMEWORK
    echo "avvio diretto attivo" ;;
  disattiva)
    rw; rm -f $DST; ro
    rm -f /mnt/us/DONT_START_FRAMEWORK
    echo "avvio diretto disattivato" ;;
  aggiorna)
    [ -f $DST ] || { echo "avvio diretto non attivo: niente da aggiornare"; exit 0; }
    [ -f $SRC ] || { echo "manca $SRC"; exit 1; }
    cmp -s $SRC $DST && { echo "già aggiornato"; exit 0; }
    # copia accanto e rinomina: il file di sistema non resta mai a metà
    rw; cp $SRC $DST.nuovo && chmod 644 $DST.nuovo && cmp -s $SRC $DST.nuovo && mv $DST.nuovo $DST; R=$?
    rm -f $DST.nuovo; ro
    [ $R -eq 0 ] && echo "servizio di avvio aggiornato" || { echo "errore: servizio di avvio non aggiornato (resta il precedente)"; exit 1; } ;;
  stato)
    if [ -f $DST ]; then
        [ -f /mnt/us/STOCK ] && echo "installato ma sospeso (file STOCK presente)" || echo "attivo"
    else echo "non attivo"; fi ;;
  *) echo "uso: $0 attiva|disattiva|aggiorna|stato"; exit 1 ;;
esac
