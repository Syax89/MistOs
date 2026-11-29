#!/bin/sh
# Palmo — funzioni comuni agli script (da includere con ". comune.sh").
PALMO=/mnt/us/palmo

# Percorso del binario della versione in uso (versioni/attuale), o di quello di sviluppo.
palmo_binario() {
    V=$(cat $PALMO/versioni/attuale 2>/dev/null | tr -d ' \n')
    if [ -n "$V" ] && [ -x "$PALMO/versioni/$V/bin/palmo" ]; then echo "$PALMO/versioni/$V/bin/palmo"
    elif [ -x "$PALMO/bin/palmo" ]; then echo "$PALMO/bin/palmo"; fi
}

# Messaggio a schermo con eips (presente su tutti i Kindle), riga $1
schermo() {
    eips 0 $1 "                                                  " >/dev/null 2>&1
    eips 1 $1 "$2" >/dev/null 2>&1
}
