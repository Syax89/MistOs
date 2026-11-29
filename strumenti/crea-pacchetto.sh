#!/bin/sh
# Costruisce i pacchetti di Palmo in build/dist/:
#   palmo-<ver>.tar.gz (+ .sha256)   release per l'aggiornamento interno (da allegare alla release GitHub)
#   MistOs-<ver>-installer.zip        da scompattare nella radice del Kindle via USB
# Uso: strumenti/crea-pacchetto.sh   (la versione è in palmo/VERSION)
set -e
R=$(cd "$(dirname "$0")/.." && pwd)
cd "$R/palmo"
VER=$(cat VERSION)
make -j10 >/dev/null
DIST="$R/build/dist"
ST="$R/build/stage"
rm -rf "$ST"; mkdir -p "$DIST" "$ST/rel/bin"

# --- contenuto di una versione (uguale per release e installer)
cp "$R/build/palmo" "$ST/rel/bin/palmo"
cp -R sistema "$ST/rel/sistema"
cp catalogo.json VERSION "$ST/rel/"
mkdir -p "$ST/rel/rete/bin"
[ -f "$R/build/dropbearmulti" ] || "$R/strumenti/compila-dropbear.sh"
cp "$R/build/dropbearmulti" "$ST/rel/rete/bin/"
find "$ST" -name '._*' -delete; find "$ST" -name '.DS_Store' -delete
chmod 755 "$ST/rel/bin/palmo" "$ST/rel/sistema/"*.sh

# --- release per l'updater
( cd "$ST/rel" && COPYFILE_DISABLE=1 tar --no-mac-metadata --no-xattrs -czf "$DIST/palmo-$VER.tar.gz" . )
( cd "$DIST" && shasum -a 256 "palmo-$VER.tar.gz" > "palmo-$VER.tar.gz.sha256" )

# --- installer: struttura della memoria del Kindle
I="$ST/inst"
mkdir -p "$I/palmo/versioni/$VER" "$I/extensions"
cp -R "$ST/rel/." "$I/palmo/versioni/$VER/"
cp -R sistema "$I/palmo/sistema"
mkdir -p "$I/palmo/rete/bin" && cp "$R/build/dropbearmulti" "$I/palmo/rete/bin/"
cp catalogo.json "$I/palmo/"
cp -R kual/palmo "$I/extensions/palmo"
cp "$R/docs/INSTALLAZIONE.md" "$I/LEGGIMI-MistOs.txt" 2>/dev/null || true
find "$I" -name '._*' -delete; find "$I" -name '.DS_Store' -delete
rm -f "$DIST/MistOs-$VER-installer.zip"
( cd "$I" && zip -qr -X "$DIST/MistOs-$VER-installer.zip" . )

ls -la "$DIST" | grep -- "$VER"
cat "$DIST/palmo-$VER.tar.gz.sha256"
