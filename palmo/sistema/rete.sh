#!/bin/sh
# palmo-rete — accesso SSH via cavo USB, senza pacchetti esterni.
# Uso: rete.sh attiva | disattiva | stato
#  - la rete USB la gestisce volumd di Amazon (useUsbForNetwork), lo stesso meccanismo di USBNetwork;
#  - SSH: dropbear compilato da Palmo, in ascolto SOLO sull'indirizzo del cavo, SOLO con chiavi;
#  - chiavi host generate sul dispositivo al primo uso (uniche per ogni Kindle);
#  - chiavi autorizzate: /mnt/us/palmo/rete/authorized_keys (copiate dal computer via USB);
#  - rete di sicurezza: ogni 5 minuti, se nessuno è collegato (o dropbear non gira più) torna da sola
#    in modalità chiavetta USB; le sessioni morte (cavo staccato) le chiude il keepalive di dropbear.
. /mnt/us/palmo/sistema/comune.sh
DIR=$PALMO/rete
BIN=$PALMO/rete/bin/dropbearmulti
IP=192.168.15.244
PID=/var/run/palmo-dropbear.pid
KEYS=/var/local/palmo/rete            # chiave host (generata sul dispositivo)
AUTH=/etc/palmo-ssh                   # chiavi autorizzate (vedi sotto perché in /etc)
LOG=$PALMO/log/rete.log
mkdir -p $PALMO/log $KEYS
log() { echo "$(date '+%F %T') $*" >> $LOG; }
G=/var/run/palmo-rete-guardia.pid     # pid della guardia in corso (una sola)

# ferma la guardia registrata, solo se quel pid è davvero una guardia di rete.sh
ferma_guardia() {
    g=$(cat $G 2>/dev/null)
    if [ -n "$g" ] && [ "$g" != "${1:-}" ] && grep -q "rete.sh" /proc/$g/cmdline 2>/dev/null; then kill $g 2>/dev/null; fi
    rm -f $G
}
# ferma dropbear e ASPETTA che sia uscito (porta libera, pid file non cancellato in ritardo)
ferma_dropbear() {
    p=$(cat $PID 2>/dev/null)
    # solo se quel pid è davvero dropbear (un pid file vecchio può indicare un altro processo)
    if [ -n "$p" ] && grep -q dropbear /proc/$p/cmdline 2>/dev/null && kill $p 2>/dev/null; then
        i=0; while kill -0 $p 2>/dev/null && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done
        kill -0 $p 2>/dev/null && kill -9 $p 2>/dev/null
    fi
    rm -f $PID
}
# un'operazione alla volta (attiva/disattiva); il blocco sta in RAM e sparisce al riavvio
LOCK=/var/run/palmo-rete.lock
blocca() {
    i=0
    vuoto=0
    until mkdir $LOCK 2>/dev/null; do
        # blocco lasciato da un processo morto, o senza pid da più di 5 s (ucciso subito dopo mkdir):
        # si toglie, ma solo se nel frattempo non l'ha già ripreso qualcun altro (pid ancora uguale)
        q=$(cat $LOCK/pid 2>/dev/null)
        if [ -z "$q" ]; then vuoto=$((vuoto+1)); else vuoto=0; fi
        if { [ -n "$q" ] && [ ! -d /proc/$q ]; } || [ $vuoto -gt 5 ]; then
            # (resta una corsa minima tra controllo e mv con più processi in attesa: accettata, l'uso è a tocchi)
            vuoto=0
            if [ "$(cat $LOCK/pid 2>/dev/null)" = "$q" ] && mv $LOCK $LOCK.vecchio.$$ 2>/dev/null; then
                rm -rf $LOCK.vecchio.$$; continue
            fi
        fi
        i=$((i+1)); [ $i -gt 60 ] && { echo "rete occupata"; exit 1; }
        sleep 1
    done
    # i trap solo DOPO aver preso il blocco: chi è ucciso mentre aspetta non toglie quello di un altro
    trap 'rm -rf $LOCK 2>/dev/null' EXIT
    trap 'exit 1' INT TERM HUP PIPE
    echo $$ > $LOCK/pid
}
# c'è una sessione SSH stabilita sulla porta 22? (stesso controllo di Palmo, src/power.c)
sessione() { grep -q "^ *[0-9]*: [0-9A-F]*:0016 [0-9A-F]*:[0-9A-F]* 01 " /proc/net/tcp 2>/dev/null; }

usb_rete() {  # 1 = rete, 0 = chiavetta
    i=0
    until lipc-set-prop -i -- com.lab126.volumd useUsbForNetwork $1 >/dev/null 2>&1; do
        i=$((i+1)); [ $i -gt 10 ] && return 1; sleep 1
    done
    lipc-send-event -r 3 -d 2 com.lab126.hal usbUnconfigured 2>/dev/null
    lipc-send-event -r 3 -d 2 com.lab126.hal usbPlugOut 2>/dev/null
    return 0
}

attiva() {
    [ -x $BIN ] || chmod +x $BIN 2>/dev/null
    [ -x $BIN ] || { log "dropbear mancante"; echo "dropbear mancante"; exit 1; }
    [ -s $DIR/authorized_keys ] || { echo "Nessuna chiave in $DIR/authorized_keys"; exit 1; }
    [ -f $KEYS/ed25519 ] || $BIN dropbearkey -t ed25519 -f $KEYS/ed25519 >> $LOG 2>&1
    # dropbear accetta authorized_keys solo se TUTTE le cartelle sopra sono di root e non scrivibili
    # dal gruppo: /var/local e /tmp/root non vanno bene (verificato), /etc sì. File piccolo, copiato
    # nella memoria di sistema solo se è cambiato.
    if ! cmp -s $DIR/authorized_keys $AUTH/authorized_keys 2>/dev/null; then
        mntroot rw >/dev/null 2>&1
        mkdir -p $AUTH && chmod 755 $AUTH && cp $DIR/authorized_keys $AUTH/authorized_keys
        chmod 600 $AUTH/authorized_keys; chown -R root:root $AUTH; sync
        mntroot ro >/dev/null 2>&1
    fi
    usb_rete 1 || { log "volumd non risponde"; echo "volumd non risponde"; exit 1; }
    i=0; until ifconfig usb0 >/dev/null 2>&1; do i=$((i+1)); [ $i -gt 15 ] && break; sleep 1; done
    ifconfig usb0 $IP netmask 255.255.255.0 up
    iptables -C INPUT -i usb0 -j ACCEPT 2>/dev/null || iptables -I INPUT -i usb0 -j ACCEPT
    ferma_guardia                      # una guardia vecchia non deve spegnere questa attivazione
    ferma_dropbear
    # -K 30: keepalive, una sessione morta (cavo staccato, computer in stop) si chiude da sola
    $BIN dropbear -r $KEYS/ed25519 -D $AUTH -p $IP:22 -P $PID -K 30 >> $LOG 2>&1
    i=0; while [ ! -s $PID ] && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done   # Kindle lento: fino a 10 s
    if ! { [ -f $PID ] && kill -0 $(cat $PID) 2>/dev/null; }; then
        log "dropbear non partito: torno in modalità chiavetta"
        rm -f $PID; usb_rete 0
        echo "SSH non partito (vedi palmo/log/rete.log)"; exit 1
    fi
    log "attiva (ip $IP)"
    echo "attiva: ssh root@$IP"
    # rete di sicurezza: ogni 5 minuti, se nessuno è collegato o dropbear non gira più, torna in
    # modalità chiavetta. La guardia si ritira da sola se nel frattempo ne è partita un'altra.
    ( trap - EXIT INT TERM HUP PIPE           # il blocco resta a chi l'ha preso, non alla guardia
      read MY _ < /proc/self/stat
      while sleep 300; do
          [ "$(cat $G 2>/dev/null)" = "$MY" ] || exit 0          # sostituita o spenta dalle Impostazioni
          if ! { [ -f $PID ] && kill -0 $(cat $PID) 2>/dev/null && sessione; }; then
              log "nessuna sessione SSH (o dropbear fermo): torno in modalità chiavetta"
              /bin/sh $PALMO/sistema/rete.sh disattiva-guardia $MY
              exit 0
          fi
      done ) </dev/null >/dev/null 2>&1 &
    echo $! > $G                       # scritto qui, ancora sotto il blocco
}

disattiva() {
    ferma_guardia "$PPID"              # se a chiamarci è la guardia stessa, non la si uccide
    ferma_dropbear
    usb_rete 0
    log "disattivata"
    echo "disattivata"
}

stato() {
    if [ -f $PID ] && kill -0 $(cat $PID) 2>/dev/null; then echo "attiva ($IP)"; else echo "spenta"; fi
}

case "$1" in
    attiva)    blocca; attiva ;;
    disattiva) blocca; disattiva ;;
    disattiva-guardia)
        # chiesto dalla guardia $2: vale solo se nel frattempo non è partita un'altra attivazione
        blocca
        [ -n "$2" ] && [ "$(cat $G 2>/dev/null)" = "$2" ] || { log "spegnimento della guardia $2 annullato (SSH riattivato o già spento)"; exit 0; }
        disattiva ;;
    stato) stato ;;
    *) echo "uso: $0 attiva|disattiva|stato  (disattiva-guardia <pid>: uso interno)"; exit 1 ;;
esac
