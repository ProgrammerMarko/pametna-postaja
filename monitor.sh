#!/usr/bin/env bash
# Serijski monitor za CP2102 (telemetrija Pametne postaje).
#
# Zasto ova skripta: ako iz screena izadjes s "Ctrl+A d" (odspajanje umjesto gasenja),
# stara sesija ostane ziva i DRZI serijski port, pa novi screen odmah javi
# "[screen is terminating]" jer ne moze otvoriti zauzeti port. Ova skripta prvo
# pouzdano ugasi sve screen sesije (oslobodi port), pa tek onda otvori novu.
#
# Uporaba:
#   ./monitor.sh         otvori serijski monitor (9600 bit/s)
#   ./monitor.sh stop    samo zatvori sve screen sesije (oslobodi port)
#
# IZLAZ iz monitora:  Ctrl+A  pa  K  pa  y   (gasi sesiju)     -- ne "Ctrl+A d"!

BAUD=9600

# 1) ugasi sve screen sesije (i odspojene) - one drze serijski port
pkill -x -i screen 2>/dev/null     # egzaktno "screen"/"SCREEN" (ne gsd-screensaver)
screen -wipe >/dev/null 2>&1       # pocisti mrtve/zombi sesije
sleep 0.5

if [ "$1" = "stop" ]; then
    echo ">> Sve screen sesije zatvorene, port oslobodjen."
    exit 0
fi

# 2) nadji CP2102 port (obicno /dev/ttyUSB0)
PORT=$(ls /dev/ttyUSB* 2>/dev/null | head -1)
PORT=${PORT:-/dev/ttyUSB0}
if [ ! -e "$PORT" ]; then
    echo ">> Nema serijskog porta ($PORT). Ukljuci UART micro-USB kabel u plocu."
    exit 1
fi

echo ">> Serijski monitor: $PORT @ $BAUD    (izlaz: Ctrl+A  pa  K  pa  y)"
exec screen "$PORT" "$BAUD"
