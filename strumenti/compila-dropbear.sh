#!/bin/sh
# Compila dropbear (server SSH di palmo-rete) statico per Kindle -> build/dropbearmulti
# Sorgente: terze-parti/dropbear (tag DROPBEAR_2025.88, licenza MIT).
# Configurazione: solo chiavi pubbliche, niente password/PAM/X11/agent.
set -e
R=$(cd "$(dirname "$0")/.." && pwd)
B=$(mktemp -d /tmp/palmo-dropbear.XXXXXX)   # percorso senza spazi (configure non li gestisce)
cp -R "$R/terze-parti/dropbear/." "$B/"
cd "$B"
cat > localoptions.h <<'H'
#define DROPBEAR_SVR_PASSWORD_AUTH 0
#define DROPBEAR_SVR_PAM_AUTH 0
#define DROPBEAR_X11FWD 0
#define DROPBEAR_SVR_AGENTFWD 0
#define DEFAULT_PATH "/usr/bin:/bin:/usr/sbin:/sbin"
#define DEFAULT_ROOT_PATH "/usr/sbin:/usr/bin:/sbin:/bin"
#define DROPBEAR_PIDFILE "/var/run/palmo-dropbear.pid"
H
CC="zig cc -target arm-linux-musleabihf -mcpu=cortex_a9" AR="zig ar" RANLIB="zig ranlib" \
  ./configure --host=arm-linux-musleabihf --enable-static --disable-zlib --disable-wtmp --disable-lastlog \
  --disable-utmp --disable-utmpx --disable-wtmpx --disable-pututline --disable-pututxline --disable-harden >/dev/null
make -j10 PROGRAMS="dropbear dropbearkey scp" MULTI=1 STATIC=1 LDFLAGS="-s" >/dev/null
cp dropbearmulti "$R/build/dropbearmulti"
rm -rf "$B"
ls -la "$R/build/dropbearmulti"
