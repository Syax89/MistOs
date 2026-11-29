#!/bin/sh
# Collaudo automatico e ripetibile di Palmo sul Kindle (via USBNetwork).
# Uso: strumenti/collaudo.sh [--senza-rete]
#   --senza-rete  salta installazione/rimozione dallo Store
# Esce con codice != 0 al primo errore. Screenshot in build/collaudo/.
set -u
D=$(cd "$(dirname "$0")" && pwd)
R="$D/.."
KS="$D/ks"; T="$D/tocca"
OUT="$R/build/collaudo"
RETE=1; [ "${1:-}" = "--senza-rete" ] && RETE=0
mkdir -p "$OUT"; rm -f "$OUT"/*.png
N=0
passo() { N=$((N+1)); printf "%2d. %-58s" "$N" "$1"; }
ok()    { echo "ok"; }
ko()    { echo "ERRORE"; echo "    $1"; "$D/schermata" "$OUT/errore.png" >/dev/null 2>&1; exit 1; }
shot()  { "$D/schermata" "$OUT/$1.png" >/dev/null 2>&1; }
log_ha(){ "$KS" "grep -q -- \"$1\" /mnt/us/palmo/log/palmo.log"; }
segna() { "$KS" "echo '--- collaudo $1' >> /mnt/us/palmo/log/palmo.log"; }
dopo()  { "$KS" "sed -n '/--- collaudo $1/,\$p' /mnt/us/palmo/log/palmo.log"; }
BIN='/mnt/us/palmo/versioni/$(cat /mnt/us/palmo/versioni/attuale)/bin/palmo'
imposta() { "$KS" "$BIN --imposta $1 $2"; }
riapri() {   # chiude Palmo e aspetta che riparta (avvio diretto: avvio.sh lo riapre)
    if [ "$MODO" = avvio ]; then "$KS" 'killall palmo palmo-ospite 2>/dev/null'
    else "$KS" 'killall palmo palmo-ospite 2>/dev/null; sleep 2; setsid /mnt/us/palmo/sistema/palmo-dev.sh </dev/null >/dev/null 2>&1 &'; fi
    sleep 7
}
pagina() { dopo "$1" | grep -q "pagina: $2"; }   # pagina aperta dopo il segno $1
# qualunque cosa succeda, il Kindle torna in italiano, tema chiaro, testo normale
pulisci() { imposta lingua it >/dev/null 2>&1; imposta tema chiaro >/dev/null 2>&1; imposta testo normale >/dev/null 2>&1; }
trap pulisci EXIT

passo "Kindle raggiungibile via SSH"
"$KS" true 2>/dev/null && ok || ko "SSH non disponibile (USBNetwork attivo? cavo collegato?)"

passo "compilazione e deploy"
( cd "$R/palmo" && make -j10 >/dev/null 2>&1 && make deploy >/dev/null 2>&1 ) && ok || ko "make o make deploy falliti"

passo "binario: versione"
V=$("$KS" "/mnt/us/palmo/versioni/\$(cat /mnt/us/palmo/versioni/attuale)/bin/palmo --versione")
[ "$V" = "$(cat "$R/palmo/VERSION")" ] && ok || ko "versione '$V'"

passo "riavvio di Palmo con la nuova build"
MODO=$("$KS" '[ -f /etc/upstart/palmo.conf ] && [ ! -f /mnt/us/STOCK ] && echo avvio || echo ospite')
"$KS" 'rm -f /mnt/us/palmo/stato/benvenuto-fatto'
imposta lingua it; imposta tema chiaro; imposta testo normale
segna inizio
riapri
P=$("$KS" 'pidof palmo palmo-ospite | wc -w')
[ "$P" = 1 ] && ok || ko "processi palmo: $P (atteso 1)"

passo "avvio pulito (app trovate, nessun crash)"
dopo inizio | grep -q "app trovate" && ok || ko "$(dopo inizio | tail -3)"

passo "primo avvio: pagina di benvenuto"
pagina inizio Benvenuto && ok || ko "benvenuto non mostrato"
shot 00-benvenuto

passo "benvenuto: Inizia porta alla home e non ricompare"
"$T" 536 968; sleep 3
"$KS" '[ -f /mnt/us/palmo/stato/benvenuto-fatto ]' && ok || ko "flag benvenuto-fatto non scritto"
shot 01-home

passo "home: tocco Impostazioni apre la pagina"
segna impostazioni; "$T" 669 290; sleep 3; shot 02-impostazioni
pagina impostazioni Impostazioni && ok || ko "aperta: $(dopo impostazioni | grep pagina: | tail -1)"

passo "Impostazioni › Wi-Fi: scansione reti"
segna wifi; "$T" 500 300; sleep 12; shot 03-wifi
pagina wifi Wi-Fi && "$KS" 'pidof palmo palmo-ospite >/dev/null' && ok || ko "Wi-Fi non aperta o Palmo caduto"
"$T" 100 60; sleep 2; "$T" 100 60; sleep 2

passo "home: tocco Store, poi In evidenza (catalogo)"
segna store; "$T" 401 290; sleep 2; "$T" 500 300; sleep 5; shot 04-catalogo
pagina store Store && pagina store "In evidenza" && ok || ko "aperte: $(dopo store | grep pagina: | tr '\n' ' ')"

if [ $RETE = 1 ]; then
    passo "Store: installa KindleCron (catalogo, rete)"
    segna installa
    "$T" 500 1160; sleep 3; "$T" 536 277; sleep 15
    dopo installa | grep -q "KindleCron .* installata" && "$KS" '[ -d /mnt/us/extensions/KindleCron ]' && ok || ko "$(dopo installa | tail -3)"
    shot 05-installata

    passo "Store: l'app compare nella home (categoria KUAL)"
    "$T" 100 60; sleep 2; "$T" 100 60; sleep 3
    "$KS" "grep -q KindleCron /mnt/us/palmo/stato/installate.json" && ok || ko "non registrata"

    passo "Store: rimozione"
    segna rimuovi
    "$T" 401 290; sleep 2; "$T" 500 785; sleep 3; "$T" 500 300; sleep 3; "$T" 500 1000; sleep 2; "$T" 875 762; sleep 6
    dopo rimuovi | grep -q "KindleCron rimossa" && ! "$KS" '[ -e /mnt/us/extensions/KindleCron ] || [ -e /mnt/us/kron ]' && ok || ko "$(dopo rimuovi | tail -3)"
    "$T" 100 60; sleep 2; "$T" 100 60; sleep 2
fi

passo "lingua inglese: testi caricati e interfaccia tradotta"
imposta lingua en; segna inglese; riapri
"$T" 669 290; sleep 3; shot 06-inglese
dopo inglese | grep -q "lingua en: [0-9]* testi" && pagina inglese Settings && ok || ko "$(dopo inglese | grep -E "lingua|pagina" | tail -3)"
"$T" 100 60; sleep 2

passo "tema scuro e testo grande"
imposta lingua it; imposta tema scuro; imposta testo grande; segna tema; riapri; shot 07-scuro-grande
"$KS" 'pidof palmo palmo-ospite >/dev/null' && ok || ko "Palmo non riparte con tema scuro"
imposta tema contrasto; imposta testo normale; riapri; shot 08-contrasto
"$KS" 'pidof palmo palmo-ospite >/dev/null' || ko "Palmo non riparte con tema contrasto"
imposta tema chiaro; riapri
"$KS" 'pidof palmo palmo-ospite >/dev/null' || ko "Palmo non riparte con tema chiaro"

passo "nessun errore grave nel registro"
dopo inizio | grep -E "\[Error\]|Segmentation|Aborted|assert" >/dev/null && ko "$(dopo inizio | grep -E "\[Error\]|Segmentation" | head -3)" || ok

passo "memoria: Palmo sotto 40 MB"
RSS=$("$KS" 'grep VmRSS /proc/$(pidof palmo palmo-ospite | cut -d" " -f1)/status | awk "{print \$2}"')
[ "${RSS:-0}" -lt 40000 ] && { ok; echo "    RSS ${RSS} kB"; } || ko "RSS ${RSS} kB"

passo "SIGTERM: Palmo si chiude pulito (niente blocchi)"
PID=$("$KS" 'pidof palmo palmo-ospite | cut -d" " -f1'); "$KS" "kill $PID"; sleep 3
"$KS" "[ ! -d /proc/$PID ]" && ok || ko "il processo $PID è ancora vivo"
if [ "$MODO" = avvio ]; then
    passo "avvio diretto: avvio.sh lo riapre (codice 43)"
    sleep 5; "$KS" 'pidof palmo palmo-ospite >/dev/null' && ok || ko "non riaperto: $("$KS" 'tail -2 /mnt/us/palmo/log/avvio.log')"
else
    passo "modalità ospite: interfaccia Amazon ripristinata"
    sleep 4; "$KS" '! killall -0 cvm 2>/dev/null || [ "$(cat /proc/$(pidof cvm)/stat | cut -d" " -f3)" != T ]' && ok || ko "cvm ancora in pausa"
fi

echo
echo "Collaudo superato: $N passi. Screenshot in build/collaudo/"
