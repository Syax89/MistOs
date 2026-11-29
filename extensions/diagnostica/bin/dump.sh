#!/bin/sh
# Raccoglie informazioni di sistema in /mnt/us/diagnostica/ (sola lettura sul sistema).
OUT=/mnt/us/diagnostica
mkdir -p "$OUT/upstart"
F="$OUT/info.txt"

sec() { echo; echo "===== $1 ====="; }

{
  sec "data";            date
  sec "prettyversion";   cat /etc/prettyversion.txt 2>&1
  sec "version";         cat /etc/version.txt 2>&1
  sec "uname";           uname -a
  sec "cpuinfo";         cat /proc/cpuinfo
  sec "meminfo";         head -5 /proc/meminfo
  sec "init (pid 1)";    cat /proc/1/cmdline | tr '\0' ' '; echo
  sec "ls /etc/upstart"; ls -la /etc/upstart 2>&1
  sec "initctl list";    initctl list 2>&1
  sec "ps";              ps -ef 2>/dev/null || ps
  sec "mounts";          cat /proc/mounts
  sec "df";              df -h 2>&1
  sec "input devices";   cat /proc/bus/input/devices 2>&1
  sec "ls /dev/input";   ls -la /dev/input 2>&1
  sec "framebuffer";     for f in name modes virtual_size bits_per_pixel stride rotate; do echo "$f: $(cat /sys/class/graphics/fb0/$f 2>&1)"; done
  sec "fbink presente?"; which fbink 2>&1; ls /mnt/us/libkh/bin /mnt/us/usbnet/bin 2>&1
  sec "usbnet";          ls -la /mnt/us/usbnet 2>&1
  sec "connessioni di rete (chi parla con chi)"; netstat -tunap 2>&1 || netstat -tuna 2>&1
  sec "/etc/hosts";      cat /etc/hosts 2>&1
  sec "resolv.conf";     cat /etc/resolv.conf 2>&1
  sec "cron";            ls -la /etc/crontab* /var/spool/cron* 2>&1; cat /etc/crontab/root 2>&1
  sec "processi per memoria"; for p in /proc/[0-9]*; do n=$(cat $p/comm 2>/dev/null); r=$(grep VmRSS $p/status 2>/dev/null | awk '{print $2}'); [ -n "$r" ] && echo "$r kB $n"; done | sort -rn | head -40
  sec "uso spazio /usr/bin /opt"; du -s /usr/bin /usr/sbin /usr/lib /opt /app 2>&1
  sec "dmesg (coda)";    dmesg 2>&1 | tail -80
} > "$F" 2>&1

# Copia le definizioni dei job di avvio per studiarle
cp /etc/upstart/*.conf "$OUT/upstart/" 2>/dev/null
cp /etc/upstart/*.sh   "$OUT/upstart/" 2>/dev/null

sync
eips 2 38 "Diagnostica completata: /diagnostica" >/dev/null 2>&1
