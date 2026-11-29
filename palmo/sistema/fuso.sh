#!/bin/sh
# Palmo — fuso orario. Sul Kindle il fuso sta in due file, entrambi di Amazon (uid 9000, 664):
#   /var/local/system/tz     dati TZif, letti da /etc/localtime (programmi nativi, Palmo)
#   /var/local/system/tzVar  KINDLE_TZ=Europe/Rome, letto da /etc/upstart/env (Java, interfaccia Amazon)
# Palmo li cambia insieme, così Palmo e interfaccia Amazon mostrano la stessa ora.
# I dati vengono da sistema/fusi/ (database tz, pubblico dominio; nome file = zona con il primo
# "/" sostituito da "_", es. America_New_York; solo zone a due livelli).
#
# Regola semplice e sicura: la copia dei file di Amazon si fa UNA volta (al primo cambio) e non si
# sovrascrive né si cancella mai, tranne dopo un ripristino riuscito. Un'interruzione a metà può al
# massimo lasciare tz e tzVar in disaccordo: la scelta successiva o il ripristino li riallineano.
# "attuale" serve solo all'etichetta delle Impostazioni.
# Nota: "ripristina" (usato dalla disinstallazione) rimette il fuso che Amazon aveva prima del primo
# cambio fatto da Palmo, anche se nel frattempo è stato cambiato dall'interfaccia Amazon.
#
# Uso: fuso.sh attuale            nome del fuso di Palmo in uso (es. Europe_Rome) o "amazon"
#      fuso.sh imposta <nome>     imposta un fuso di sistema/fusi/
#      fuso.sh ripristina         rimette i file di Amazon (se Palmo li aveva cambiati)
DIR=/mnt/us/palmo/sistema/fusi
SYS=/var/local/system
BAKD=/var/local/palmo/backup          # di root: anche i file temporanei stanno qui, non in /tmp
BTZ=$BAKD/tz.amazon
BVAR=$BAKD/tzVar.amazon

zona() { echo "$1" | sed "s|_|/|"; }

attuale() {
    V=$(cat $SYS/tzVar 2>/dev/null)
    for f in $DIR/*; do
        [ -f "$f" ] || continue
        N=$(basename "$f")
        cmp -s "$f" $SYS/tz && { [ -z "$V" ] || [ "$V" = "KINDLE_TZ=$(zona "$N")" ]; } && { echo "$N"; return 0; }
    done
    echo amazon
}

# sostituisce $2 con il contenuto di $1: copia accanto, stessi proprietario e permessi dell'originale,
# sync (ext3 data=writeback: senza sync il rename può arrivare sul disco prima dei dati), rename
sostituisci() {
    OWN=$(stat -c %u:%g "$2" 2>/dev/null); MODE=$(stat -c %a "$2" 2>/dev/null)
    [ -n "$OWN" ] && [ -n "$MODE" ] || return 1
    cp "$1" "$2.nuovo" && cmp -s "$1" "$2.nuovo" && chown "$OWN" "$2.nuovo" && chmod "$MODE" "$2.nuovo" \
        || { rm -f "$2.nuovo"; return 1; }
    sync
    mv "$2.nuovo" "$2" || { rm -f "$2.nuovo"; return 1; }
}

# rimette $1 (copia di riserva) in $2: anche se $2 non esiste più
rimetti() {
    cmp -s "$1" "$2" && return 0
    if [ -f "$2" ]; then sostituisci "$1" "$2"; return $?; fi
    cp -p "$1" "$2.nuovo" && cmp -s "$1" "$2.nuovo" || { rm -f "$2.nuovo"; return 1; }
    sync
    mv "$2.nuovo" "$2" || { rm -f "$2.nuovo"; return 1; }
}

# copia di riserva verificata, scritta accanto e poi rinominata
riserva() {
    cp -p "$1" "$2.tmp" && cmp -s "$1" "$2.tmp" || { rm -f "$2.tmp"; return 1; }
    sync
    mv "$2.tmp" "$2"
}

# un solo cambio alla volta (la cartella del blocco si crea in modo atomico)
LOCK=/var/run/palmo-fuso.lock     # in RAM: un blocco rimasto da un'interruzione sparisce al riavvio
if [ "$1" = imposta ] || [ "$1" = ripristina ]; then
    mkdir -p $BAKD || { echo "errore: $BAKD non creabile"; exit 1; }
    if ! mkdir $LOCK 2>/dev/null; then
        q=$(cat $LOCK/pid 2>/dev/null)          # blocco lasciato da un processo morto: si toglie
        if [ -n "$q" ] && [ ! -d /proc/$q ]; then rm -rf $LOCK; fi
        mkdir $LOCK 2>/dev/null || { echo "errore: un altro cambio di fuso è in corso"; exit 1; }
    fi
    echo $$ > $LOCK/pid
    trap 'rm -rf $LOCK 2>/dev/null' EXIT
    trap 'exit 1' INT TERM HUP          # così anche un segnale passa dal trap EXIT
    rm -f $SYS/tz.nuovo $SYS/tzVar.nuovo $BAKD/*.tmp $BAKD/tzVar.palmo   # resti di un'interruzione
fi

case "$1" in
  attuale) attuale ;;
  imposta)
    N=$(basename "$2")                       # niente percorsi: solo un nome di sistema/fusi/
    [ -n "$N" ] && [ -f "$DIR/$N" ] || { echo "fuso sconosciuto: $2"; exit 1; }
    [ -f $SYS/tz ] || { echo "errore: $SYS/tz mancante"; exit 1; }
    # 1. copie dei file di Amazon, solo la prima volta (poi mai più toccate). tzVar per primo:
    #    tz.amazon è il segno che la copia è completa.
    if [ ! -f $BTZ ]; then
        if [ -f $SYS/tzVar ]; then riserva $SYS/tzVar $BVAR || { echo "errore: copia di riserva non riuscita"; exit 1; }
        else rm -f $BVAR; fi
        riserva $SYS/tz $BTZ || { echo "errore: copia di riserva non riuscita"; exit 1; }
    elif [ -f $SYS/tzVar ] && [ ! -f $BVAR ]; then
        # tzVar comparso dopo la prima copia (creato dall'interfaccia Amazon): copiarlo prima di cambiarlo
        riserva $SYS/tzVar $BVAR || { echo "errore: copia di riserva non riuscita"; exit 1; }
    fi
    # 2. tzVar (se esiste) e tz; se tzVar non si scrive, tz non si tocca
    if [ -f $SYS/tzVar ]; then
        T=$BAKD/tzVar.palmo
        echo "KINDLE_TZ=$(zona "$N")" > $T && [ -s $T ] && sostituisci $T $SYS/tzVar \
            || { rm -f $T; echo "errore: fuso non cambiato (tzVar)"; exit 1; }
        rm -f $T
    fi
    sostituisci "$DIR/$N" $SYS/tz || { echo "errore: fuso non cambiato (tz)"; exit 1; }
    sync
    echo "fuso orario: $N" ;;
  ripristina)
    [ -f $BTZ ] || { echo "fuso mai cambiato da Palmo: niente da ripristinare"; exit 0; }
    rimetti $BTZ $SYS/tz || { echo "errore: ripristino di tz non riuscito"; exit 1; }
    if [ -f $BVAR ]; then rimetti $BVAR $SYS/tzVar || { echo "errore: ripristino di tzVar non riuscito"; exit 1; }; fi
    sync
    rm -f $BTZ $BVAR                 # solo dopo un ripristino riuscito
    sync
    echo "fuso orario di Amazon ripristinato" ;;
  *) echo "uso: $0 attuale|imposta <nome>|ripristina"; exit 1 ;;
esac
exit 0
