#!/bin/sh
# Palmo — controllo dell'interfaccia Amazon in modalità "ospite" (Palmo lanciato da KUAL).
#   pausa     mette in pausa i processi dell'UI Amazon (non disegnano più sopra Palmo)
#   riprendi  li riattiva e torna alla home Amazon
#   x-on/off  lascia girare / ferma il gestore finestre X per le app che ne hanno bisogno
#   ferma     (avvio diretto) ferma in modo pulito l'interfaccia Amazon e libera la memoria
#   avvia     (avvio diretto) la fa ripartire
PROCS="cvm KPPMainApp webreader kfxreader kfxview mesquite JunoStatusBarDriver pillowd awesome"
case "$1" in
  pausa)
    lipc-set-prop com.lab126.powerd preventScreenSaver 1 2>/dev/null
    lipc-set-prop com.lab126.pillow disableEnablePillow disable 2>/dev/null
    for p in $PROCS; do killall -STOP $p 2>/dev/null; done ;;
  riprendi)
    for p in $PROCS; do killall -CONT $p 2>/dev/null; done
    lipc-set-prop com.lab126.pillow disableEnablePillow enable 2>/dev/null
    lipc-set-prop com.lab126.powerd preventScreenSaver 0 2>/dev/null
    lipc-set-prop com.lab126.appmgrd start app://com.lab126.booklet.home 2>/dev/null ;;
  ferma)
    # senza l'interfaccia Amazon powerd ignora il tasto: standby gestito da Palmo (src/power.c)
    lipc-set-prop com.lab126.powerd preventScreenSaver 1 2>/dev/null
    stop lab126_gui >/dev/null 2>&1        # ferma anche pillow, kb, statusbar, webreader, splash, framework
    stop bootactions >/dev/null 2>&1       # barra di avanzamento KPP (resta accesa finché c'è X)
    # X resta acceso (serve ad alcune app KUAL); il gestore finestre è in pausa.
    # NON mettere in pausa blanket: lo spegnimento/riavvio (shutdown_showimage) lo aspetta per la
    # schermata finale e resterebbe bloccato per sempre. Il salvaschermo è già spento (preventScreenSaver).
    killall -STOP awesome 2>/dev/null
    killall -CONT blanket 2>/dev/null
    for p in webreader kfxreader kfxview; do killall -STOP $p 2>/dev/null; done ;;
  avvia)
    rm -f /mnt/us/DONT_START_FRAMEWORK     # senza questo Java (e quindi la home Amazon) non parte
    for p in awesome blanket webreader kfxreader kfxview; do killall -CONT $p 2>/dev/null; done
    lipc-set-prop com.lab126.powerd preventScreenSaver 0 2>/dev/null
    # NB: la home Amazon compare da sola quando Java è pronto (~50 s). Non richiamarla con appmgrd:
    # se è già attiva compare "Impossibile avviare l'applicazione selezionata" (provato 29/11/2026).
    start lab126_gui >/dev/null 2>&1 ;;
  x-on)  killall -CONT awesome 2>/dev/null ;;
  x-off) killall -STOP awesome 2>/dev/null ;;
  *) echo "uso: $0 pausa|riprendi|x-on|x-off"; exit 1 ;;
esac
exit 0
