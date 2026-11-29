#!/bin/sh
# Palmo — debloat reversibile del firmware Amazon.
# Uso: debloat.sh applica <profilo> | ripristina <profilo> | stato
# Niente viene cancellato: i job vengono rinominati, le righe di cron commentate,
# i domini aggiunti in un blocco marcato di /etc/hosts. Backup in $PALMO/backup/.
PALMO=${PALMO:-/mnt/us/palmo}
DIR=$(dirname "$0")
PROFILI="$DIR/profili"
# stato e copie di sicurezza stanno sulla partizione di sistema: descrivono il sistema
# e sopravvivono a reinstallazioni/disinstallazioni di Palmo
STATO=/var/local/palmo
BK=/var/local/palmo/backup
UP=/etc/upstart
CRON=/etc/crontab/root
HOSTS=/etc/hosts
LOG="$PALMO/log/debloat.log"
mkdir -p "$STATO" "$BK/upstart" "$PALMO/log"

log() { echo "$(date '+%F %T') $*" | tee -a "$LOG"; }
rw()  { mntroot rw >/dev/null 2>&1 || mount -o remount,rw / ; }
ro()  { sync; mntroot ro >/dev/null 2>&1 || true; }

voci() { grep -v '^#' "$PROFILI/$1.lista" | grep -v '^[[:space:]]*$'; }

backup_una_volta() {  # $1 = file di sistema
  b="$BK$(echo "$1" | sed 's#^/etc##')"
  mkdir -p "$(dirname "$b")"
  [ -e "$b" ] || cp -a "$1" "$b"
}

hosts_rigenera() {  # ricostruisce il blocco palmo in /etc/hosts dai profili applicati
  backup_una_volta "$HOSTS"
  tmp=/tmp/palmo-hosts.$$
  sed '/# palmo-inizio/,/# palmo-fine/d' "$HOSTS" > "$tmp"
  doms=""
  for f in "$STATO"/profilo-*; do
    [ -e "$f" ] || continue
    pr=$(basename "$f" | sed 's/^profilo-//')
    doms="$doms $(voci "$pr" | sed -n 's/^host://p')"
  done
  if [ -n "$(echo $doms)" ]; then
    echo "# palmo-inizio (gestito da Palmo, non modificare a mano)" >> "$tmp"
    for d in $doms; do echo "0.0.0.0 $d" >> "$tmp"; done
    echo "# palmo-fine" >> "$tmp"
  fi
  cat "$tmp" > "$HOSTS"; rm -f "$tmp"
}

applica() {
  p=$1; [ -f "$PROFILI/$p.lista" ] || { log "profilo sconosciuto: $p"; exit 2; }
  rw
  voci "$p" | while IFS= read -r v; do
    case "$v" in
      job:*) j=${v#job:}
        if [ -f "$UP/$j.conf" ]; then
          backup_una_volta "$UP/$j.conf"
          stop "$j" >/dev/null 2>&1
          mv "$UP/$j.conf" "$UP/$j.conf.palmo-off" && log "spento job $j"
        fi ;;
      cron:*) t=${v#cron:}
        backup_una_volta "$CRON"
        if grep -v '^#' "$CRON" | grep -q -- "$t"; then
          sed -i "/$t/ s|^|#palmo-off# |" "$CRON" && log "commentato cron $t"
        fi ;;
    esac
  done
  touch "$STATO/profilo-$p"
  hosts_rigenera
  [ "$p" = privacy ] && { mkdir -p /mnt/us/update.bin.tmp.partial; log "blocco OTA attivo"; }
  ro; log "profilo $p applicato"
}

ripristina() {
  p=$1; [ -f "$PROFILI/$p.lista" ] || { log "profilo sconosciuto: $p"; exit 2; }
  rw
  voci "$p" | while IFS= read -r v; do
    case "$v" in
      job:*) j=${v#job:}
        if [ -f "$UP/$j.conf.palmo-off" ]; then
          mv "$UP/$j.conf.palmo-off" "$UP/$j.conf" && log "riattivato job $j"
          start "$j" >/dev/null 2>&1
        fi ;;
      cron:*) t=${v#cron:}
        sed -i "/$t/ s|^#palmo-off# ||" "$CRON" && log "ripristinato cron $t" ;;
    esac
  done
  rm -f "$STATO/profilo-$p"
  hosts_rigenera
  [ "$p" = privacy ] && rmdir /mnt/us/update.bin.tmp.partial 2>/dev/null
  ro; log "profilo $p ripristinato"
}

stato() {
  echo "Profili applicati: $(ls "$STATO" 2>/dev/null | sed -n 's/^profilo-//p' | tr '\n' ' ')"
  echo "Job spenti:        $(ls $UP/*.palmo-off 2>/dev/null | sed 's#.*/##;s#\.conf\.palmo-off##' | tr '\n' ' ')"
  echo "Domini bloccati:   $(sed -n '/# palmo-inizio/,/# palmo-fine/p' $HOSTS | grep -c '^0.0.0.0')"
  echo "Blocco OTA:        $([ -d /mnt/us/update.bin.tmp.partial ] && echo si || echo no)"
  echo "RAM libera (kB):   $(awk '/MemFree|^Cached/{s+=$2} END{print s}' /proc/meminfo)"
  echo "Processi:          $(ls -d /proc/[0-9]* | wc -l)"
  echo "Connessioni esterne:"
  netstat -tun 2>/dev/null | awk 'NR>2 && $5 !~ /^(127\.|0\.0\.0\.0|192\.168\.15\.)/ {print "  " $5 "  " $6}'
}

case "$1" in
  applica)    applica "$2" ;;
  ripristina) ripristina "$2" ;;
  stato)      stato ;;
  *) echo "uso: $0 applica|ripristina <privacy|amazon-sync> | stato"; exit 1 ;;
esac
