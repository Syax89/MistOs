#!/bin/sh
# Prova di riavvio del Kindle senza intervento manuale (solo sviluppo).
# 1. chiede a Palmo l'SSH via cavo per il prossimo avvio (palmo/rete/ssh-al-prossimo-avvio)
# 2. riavvia (in primo piano: da SSH un reboot in background viene ucciso)
# 3. se il Kindle si presenta al Mac come disco (cavo all'avvio), lo espelle: così torna al Kindle
# 4. aspetta l'SSH di palmo-rete e stampa registri e misure
# Uso: strumenti/riavvia-prova.sh "descrizione"
D=$(cd "$(dirname "$0")" && pwd); KS="$D/ks"
DESC=$(printf "%s" "${1:-prova}" | tr -d "\"'\$\`")   # niente apici: la descrizione finisce in un comando remoto
"$KS" "touch /mnt/us/palmo/rete/ssh-al-prossimo-avvio; echo '--- $DESC $(date +%T)' >> /var/local/palmo/upstart.log; sync" || { echo "Kindle non raggiungibile"; exit 1; }
T0=$(date +%s)
( "$KS" 'sync; reboot; sleep 300' >/dev/null 2>&1 & )
# aspetta che sparisca
for i in $(seq 1 120); do ping -c1 -t1 192.168.15.244 >/dev/null 2>&1 || break; sleep 2; done
echo "spento dopo $(( $(date +%s) - T0 )) s"
# aspetta che torni: espelle il disco se compare, finché l'SSH risponde
for i in $(seq 1 150); do
    if [ -d /Volumes/Kindle ]; then diskutil eject /Volumes/Kindle >/dev/null 2>&1 && echo "disco Kindle espulso dopo $(( $(date +%s) - T0 )) s"; fi
    if ping -c1 -t1 192.168.15.244 >/dev/null 2>&1 && "$KS" true 2>/dev/null; then break; fi
    sleep 4
done
"$KS" true 2>/dev/null || { echo "SSH non tornato dopo $(( $(date +%s) - T0 )) s"; exit 2; }
echo "SSH di nuovo disponibile dopo $(( $(date +%s) - T0 )) s"
# tiene aperta una sessione: palmo-rete torna chiavetta dopo 5 minuti senza connessioni
( "$KS" 'sleep 7200' >/dev/null 2>&1 & )
"$KS" 'echo "uptime $(cut -d" " -f1 /proc/uptime) s"; sed -n "/--- '"$DESC"'/,\$p" /var/local/palmo/upstart.log; echo "-- avvio.log"; tail -6 /mnt/us/palmo/log/avvio.log; echo "-- stato"; initctl status framework; initctl status lab126_gui; echo "pidof palmo: $(pidof palmo)"; echo "RAM libera+cache: $(awk "/^(MemFree|Cached|Buffers):/{s+=\$2} END{print s}" /proc/meminfo) kB"; echo "processi: $(ps | tail -n +2 | wc -l)"; echo "job attivi: $(initctl list | grep -c start/running)"'
