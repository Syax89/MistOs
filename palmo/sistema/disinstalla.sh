#!/bin/sh
# Palmo — disinstallazione completa: avvio diretto tolto, servizi Amazon e file di sistema
# ripristinati. Le app installate dallo Store e i libri restano. La cartella /mnt/us/palmo viene
# rinominata in palmo-rimosso-<data> (si può cancellare via USB).
#
# Gira da una copia in RAM e in una sessione propria: deve sopravvivere allo stop del servizio
# palmo (che chiude i suoi processi) e alla rinomina della cartella da cui è partita.
if [ -z "$PALMO_DISINSTALLA" ]; then
    cp "$0" /var/run/palmo-disinstalla.sh || exit 1
    export PALMO_DISINSTALLA=1
    if command -v setsid >/dev/null 2>&1; then setsid /bin/sh /var/run/palmo-disinstalla.sh </dev/null >/dev/null 2>&1 &
    else /bin/sh /var/run/palmo-disinstalla.sh </dev/null >/dev/null 2>&1 & fi
    exit 0
fi
PALMO=/mnt/us/palmo
. $PALMO/sistema/comune.sh
LOG=/mnt/us/palmo-disinstalla.log
exec >> $LOG 2>&1
echo "=== $(date '+%F %T') disinstallazione"
# prima il servizio (così avvio.sh non rilancia Palmo né ricrea DONT_START_FRAMEWORK), poi il binario
stop palmo >/dev/null 2>&1
killall palmo palmo-ospite 2>/dev/null
sleep 1
# subito: senza Palmo questo file lascerebbe il Kindle senza interfaccia (ripetuto prima del riavvio)
rm -f /mnt/us/DONT_START_FRAMEWORK; sync
schermo 30 "MistOs: disinstallazione..."
# la rete USB (SSH via cavo) si spegne solo alla FINE: spegnerla ora potrebbe dare la memoria al
# computer (cavo collegato) e far fallire tutti i passi che seguono, che leggono /mnt/us
RETE=$(/bin/sh $PALMO/sistema/rete.sh stato 2>/dev/null)
# la guardia della rete potrebbe spegnerla nel frattempo (dando la memoria al computer): si ferma ora
g=$(cat /var/run/palmo-rete-guardia.pid 2>/dev/null)
[ -n "$g" ] && grep -q rete.sh /proc/$g/cmdline 2>/dev/null && kill $g 2>/dev/null
rm -f /var/run/palmo-rete-guardia.pid
/bin/sh $PALMO/sistema/avvio-diretto.sh disattiva
mntroot rw >/dev/null 2>&1 || mount -o remount,rw /
rm -rf /etc/palmo-ssh /etc/upstart/palmo.conf
sync; mntroot ro >/dev/null 2>&1
/bin/sh $PALMO/sistema/fuso.sh ripristina
/bin/sh $PALMO/sistema/debloat.sh ripristina amazon-sync
/bin/sh $PALMO/sistema/debloat.sh ripristina privacy
rm -f /mnt/us/STOCK /var/local/palmo/avvii-senza-successo /var/local/palmo-crash
rm -rf /mnt/us/extensions/palmo
mv $PALMO /mnt/us/palmo-rimosso-$(date +%Y%m%d-%H%M%S)
schermo 32 "MistOs rimosso. Riavvio fra 5 secondi..."
sleep 5
# di nuovo, subito prima del riavvio: senza Palmo questo file lascerebbe il Kindle senza interfaccia
rm -f /mnt/us/DONT_START_FRAMEWORK
sync
# ora la rete USB: Palmo non c'è più (niente rete.sh), si spegne direttamente
if [ "${RETE%% *}" = attiva ]; then
    d=$(cat /var/run/palmo-dropbear.pid 2>/dev/null)
    [ -n "$d" ] && grep -q dropbear /proc/$d/cmdline 2>/dev/null && kill $d 2>/dev/null
    lipc-set-prop -i -- com.lab126.volumd useUsbForNetwork 0 2>/dev/null
fi
reboot
