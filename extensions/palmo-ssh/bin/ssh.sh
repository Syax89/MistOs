#!/bin/sh
# SSH via USB con il dropbear/usbnetd già presenti nel firmware Amazon.
# Log in /mnt/us/diagnostica/ssh.log
LOG=/mnt/us/diagnostica/ssh.log
KEYSRC=/mnt/us/extensions/palmo-ssh/authorized_keys
DROPBEAR=/usr/local/sbin/dropbear
HOSTKEY=/usr/local/etc/dropbear/dropbear_rsa_host_key
mkdir -p /mnt/us/diagnostica

msg() { eips 2 38 "                                                  " >/dev/null 2>&1; eips 2 38 "$1" >/dev/null 2>&1; echo ">> $1"; }
sec() { echo; echo "===== $1 ====="; }

stato() {
  sec "data"; date
  sec "dropbear"; ls -la $DROPBEAR /usr/local/sbin/ /usr/local/bin/dropbearkey /usr/local/etc/dropbear/ 2>&1
  $DROPBEAR -V 2>&1 | head -2
  sec "home di root"; grep '^root:' /etc/passwd; ROOTHOME=$(grep '^root:' /etc/passwd | cut -d: -f6); ls -la "$ROOTHOME" "$ROOTHOME/.ssh" 2>&1
  sec "job"; initctl status sshd 2>&1; initctl status usbnetd 2>&1; initctl status usbnet-autostart 2>&1
  sec "processi"; ps -ef | grep -E 'dropbear|usbnet' | grep -v grep
  sec "/tmp/sshd.err"; cat /tmp/sshd.err 2>&1 | tail -30
  sec "/tmp/usbnetd.err"; cat /tmp/usbnetd.err 2>&1 | tail -30
  sec "usbnetd lipc"; lipc-probe -v com.lab126.usbnetd 2>&1 | head -40
  sec "interfacce"; ifconfig -a 2>&1
  sec "moduli usb"; lsmod 2>&1 | grep -i -E 'g_|ether|file_storage|usb'
  sec "moduli gadget disponibili"; find /lib/modules -name '*.ko' 2>/dev/null | grep -i -E 'gadget|g_|ether|rndis|ecm|usb'
  sec "busybox applet utili"; for a in udhcpd udhcpc ifconfig ip modprobe insmod rmmod; do printf "%s: " $a; which $a 2>&1; done
  sec "usb sysfs"; ls /sys/class/udc /sys/kernel/config 2>&1
}

attiva() {
  stato
  sec "ATTIVAZIONE"
  ROOTHOME=$(grep '^root:' /etc/passwd | cut -d: -f6); [ -n "$ROOTHOME" ] || ROOTHOME=/root
  if [ -s "$KEYSRC" ]; then
    mkdir -p "$ROOTHOME/.ssh" && cp "$KEYSRC" "$ROOTHOME/.ssh/authorized_keys" && chmod 700 "$ROOTHOME/.ssh" && chmod 600 "$ROOTHOME/.ssh/authorized_keys" && echo "chiave installata in $ROOTHOME/.ssh/authorized_keys"
  else
    echo "nessuna chiave in $KEYSRC (salto)"
  fi
  if [ ! -s "$HOSTKEY" ] && [ -x /usr/local/bin/dropbearkey ]; then
    echo "genero chiave host"; /usr/local/bin/dropbearkey -t rsa -f "$HOSTKEY" 2>&1
  fi
  initctl start usbnetd 2>&1; sleep 2
  lipc-set-prop com.lab126.usbnetd cmConnect default 2>&1; echo "cmConnect rc=$?"
  sleep 3
  initctl restart sshd 2>&1 || initctl start sshd 2>&1
  sleep 2
  sec "dopo"; ps -ef | grep -E 'dropbear|usbnet' | grep -v grep; ifconfig usb0 2>&1; tail -10 /tmp/sshd.err 2>&1
}

disattiva() {
  lipc-set-prop com.lab126.usbnetd cmDisconnect "" 2>&1; echo "cmDisconnect rc=$?"
}

case "$1" in
  stato)     msg "SSH: raccolgo stato..."; stato > $LOG 2>&1; msg "Stato salvato in diagnostica/ssh.log" ;;
  attiva)    msg "SSH: attivo rete USB..."; attiva > $LOG 2>&1; sync; msg "Fatto: vedi diagnostica/ssh.log" ;;
  disattiva) disattiva >> $LOG 2>&1; msg "Rete USB spenta" ;;
esac
sync
