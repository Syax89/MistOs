#!/bin/sh
# Palmo — avvio diretto (chiamato da /etc/upstart/palmo.conf a ogni accensione).
#
# Reti di sicurezza, in ordine:
#   1. file /mnt/us/STOCK            -> resta l'interfaccia Amazon (controllato anche in palmo.conf)
#   2. binario di Palmo mancante      -> interfaccia Amazon
#   3. 3 crash rapidi di fila         -> torna alla versione precedente (se c'è), altrimenti interfaccia Amazon
#   4. uscita normale (codice 0)      -> l'utente ha scelto "Torna all'interfaccia Kindle"
# Il codice 42 significa "riavviami" (dopo un aggiornamento), 43 "chiuso da un segnale".
PALMO=/mnt/us/palmo
LOG=$PALMO/log/avvio.log
CRASH=/var/local/palmo-crash
UI=/var/run/palmo/amazon-ui.sh; [ -f $UI ] || UI=$PALMO/sistema/amazon-ui.sh
mkdir -p $PALMO/log
[ -f $LOG ] && [ $(wc -c < $LOG) -gt 200000 ] && mv $LOG $LOG.1
log() { echo "$(date '+%F %T') $*" >> $LOG 2>/dev/null || echo "$(date '+%F %T') $*" >> /var/run/palmo/avvio.log; }

. /var/run/palmo/comune.sh 2>/dev/null || . /mnt/us/palmo/sistema/comune.sh
RUN=/var/run/palmo
mkdir -p $RUN
# copia in RAM il binario della versione in uso: la memoria utente può sparire (cavo USB)
binario() {
    B=$(palmo_binario)
    [ -n "$B" ] || { [ -x $RUN/palmo ] && echo $RUN/palmo; return; }
    if ! cmp -s "$B" $RUN/palmo 2>/dev/null; then cp "$B" $RUN/palmo.new && chmod +x $RUN/palmo.new && mv $RUN/palmo.new $RUN/palmo; fi
    [ -x $RUN/palmo ] && echo $RUN/palmo
}
# aspetta la memoria utente (al massimo 30 minuti)
aspetta_us() { i=0; until grep -q " /mnt/base-us " /proc/mounts && [ -d $PALMO/sistema ]; do i=$((i+1)); [ $i -gt 600 ] && return 1; sleep 3; done; return 0; }

torna_amazon() {
    log "torno all'interfaccia Amazon: $1"
    touch /var/run/palmo-stock-sessione
    rm -f /mnt/us/DONT_START_FRAMEWORK 2>/dev/null
    /bin/sh $UI avvia || start lab126_gui
    # se lab126_gui era già acceso (avvio leggero, prima di "ferma") "start lab126_gui" non fa nulla
    # e Java non riparte da solo: avvialo esplicitamente
    initctl status framework 2>/dev/null | grep -q running || start framework >/dev/null 2>&1
    exit 0
}
uptime_s() { cut -d. -f1 /proc/uptime; }   # non salta come l'orologio

# il disco può sparire per qualche secondo (volumd, cavo USB): riprova prima di arrendersi
BIN=""; k=0
while [ -z "$BIN" ] && [ $k -lt 6 ]; do
    aspetta_us || break; BIN=$(binario); [ -n "$BIN" ] && break
    k=$((k+1)); [ $k -lt 6 ] && sleep 5
done
[ -n "$BIN" ] || torna_amazon "binario di Palmo non trovato"

log "avvio diretto, binario $BIN"
if [ -f /mnt/us/DONT_START_FRAMEWORK ] && ! initctl status framework 2>/dev/null | grep -q running; then
    # avvio leggero: Java non è partito. Basta che lab126_gui abbia finito di partire.
    i=0
    until initctl status lab126_gui 2>/dev/null | grep -q "start/running"; do
        i=$((i+1)); [ $i -gt 60 ] && { log "lab126_gui non partito dopo 2 minuti: procedo"; break; }
        sleep 2
    done
    sleep 2
    log "avvio leggero (Java non avviato), base pronta dopo $((i*2+2))s"
    # l'hotfix del jailbreak normalmente parte con framework_ready, che qui non arriva
    # in background con tempo massimo: un emergency.sh bloccato non deve fermare Palmo
    if [ -f /etc/upstart/bridge.conf ]; then
        ( start bridge >/dev/null 2>&1 & BP=$!; sleep 60; kill $BP 2>/dev/null ) </dev/null >/dev/null 2>&1 &
        log "hotfix bridge avviato"
    fi
else
    # avvio completo: aspetta che la home Amazon sia caricata (al massimo 3 minuti), così lo stop
    # avviene a riposo e non fa scattare i contatori di errore di lab126_gui
    i=0
    until initctl status kppmainapp 2>/dev/null | grep -q "start/running"; do
        i=$((i+1)); [ $i -gt 90 ] && { log "home Amazon non pronta dopo 3 minuti: procedo comunque"; break; }
        sleep 2
    done
    sleep 3
    log "interfaccia Amazon pronta dopo $((i*2+3))s"
fi
log "fermo l'interfaccia Amazon"
/bin/sh $UI ferma

# sviluppo: SSH via cavo per un solo avvio se esiste palmo/rete/ssh-al-prossimo-avvio (il file viene
# cancellato subito; rete.sh torna da solo in modalità chiavetta dopo 5 minuti senza connessioni)
if [ -f $PALMO/rete/ssh-al-prossimo-avvio ]; then
    rm -f $PALMO/rete/ssh-al-prossimo-avvio
    log "SSH via cavo richiesto per questo avvio"
    ( sleep 15; /bin/sh $PALMO/sistema/rete.sh attiva ) </dev/null >>$PALMO/log/rete.log 2>&1 &
fi

RIAVVII=0
while :; do
    aspetta_us
    BIN=$(binario)
    [ -n "$BIN" ] || torna_amazon "binario di Palmo non trovato"
    T0=$(uptime_s)
    [ -f /etc/upstart/palmo.conf ] && [ -d $PALMO ] && [ ! -f /mnt/us/DONT_START_FRAMEWORK ] && touch /mnt/us/DONT_START_FRAMEWORK
    LOGF=$PALMO/log/palmo.log; [ -d $PALMO/log ] || LOGF=$RUN/palmo.log
    # avvio riuscito = Palmo acceso da 60 s: azzera il contatore mentre gira (di solito Palmo non
    # esce mai prima dello spegnimento, quindi non si può aspettare la sua uscita)
    ( sleep 60; echo 0 > /var/local/palmo/avvii-senza-successo ) </dev/null >/dev/null 2>&1 &
    AZZ=$!
    PALMO_MODALITA=avvio "$BIN" >> $LOGF 2>&1
    RC=$?
    kill $AZZ 2>/dev/null
    DUR=$(( $(uptime_s) - T0 ))
    log "palmo uscito: codice $RC dopo ${DUR}s"
    case $RC in
        0)  rm -f $CRASH; torna_amazon "scelta dell'utente" ;;
        42|43)
            # riavvio voluto (aggiornamento / segnale): conta solo se si ripete troppo in fretta
            RIAVVII=$((RIAVVII+1)); [ $DUR -ge 60 ] && RIAVVII=0
            if [ $RIAVVII -le 10 ]; then sleep 1; continue; fi
            log "troppi riavvii rapidi (codice $RC): li tratto come crash" ;;
    esac
    # crash: se è durato più di un minuto non è un problema d'avvio
    N=$(cat $CRASH 2>/dev/null); case "$N" in ''|*[!0-9]*) N=0 ;; esac
    if [ $DUR -gt 60 ]; then N=1; else N=$((N+1)); fi
    echo $N > $CRASH
    if [ $N -ge 3 ]; then
        PREC=$(cat $PALMO/versioni/precedente 2>/dev/null | tr -d ' \n')
        ATT=$(cat $PALMO/versioni/attuale 2>/dev/null | tr -d ' \n')
        if [ -n "$PREC" ] && [ "$PREC" != "$ATT" ]; then
            log "3 crash con la versione $ATT: torno alla $PREC"
            echo "$PREC" > $PALMO/versioni/attuale
            echo "$ATT" > $PALMO/versioni/scartata
            rm -f $PALMO/versioni/precedente $CRASH
            continue
        fi
        rm -f $CRASH
        torna_amazon "3 crash di fila"
    fi
    sleep 1
done
