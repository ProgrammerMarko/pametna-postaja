#!/usr/bin/env bash
# Jednokratno: (1) dozvoli citanje CP2102 porta (/dev/ttyUSB*) bez sudo, i
# (2) reci ModemManageru da IGNORIRA CP2102 - inace ga povremeno "grabi" pa
# port bude "Device or resource busy" (smeta i screen-u i citanju telemetrije).
# Pokreni:  sudo bash serial-access.sh
set -e

cat > /etc/udev/rules.d/99-cp2102.rules <<'EOF'
SUBSYSTEM=="tty", SUBSYSTEMS=="usb", ATTRS{idVendor}=="10c4", ATTRS{idProduct}=="ea60", MODE="0666", ENV{ID_MM_DEVICE_IGNORE}="1"
EOF

udevadm control --reload-rules
udevadm trigger --subsystem-match=tty

# oslobodi eventualni trenutni zahvat ModemManagera
systemctl restart ModemManager 2>/dev/null || true

echo ">> GOTOVO. CP2102 je slobodan i citljiv (0666); ModemManager ga vise ne dira."
echo ">> Ako i dalje bude 'busy', iskopcaj pa ponovno ukopcaj UART kabel."
