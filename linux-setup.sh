#!/usr/bin/env bash
# Jednokratno privilegirano postavljanje za build + flash na Linuxu.
# Pokreni:  sudo bash linux-setup.sh
set -e

echo ">> instaliram AVR toolchain (avr-gcc, avr-libc, avrdude)..."
dnf install -y avr-gcc avr-gcc-c++ avr-libc avr-binutils avrdude

echo ">> udev pravilo za USBasp (16c0:05dc) - pristup programatoru bez sudo..."
cat > /etc/udev/rules.d/99-usbasp.rules <<'EOF'
SUBSYSTEM=="usb", ATTR{idVendor}=="16c0", ATTR{idProduct}=="05dc", MODE="0666"
EOF
udevadm control --reload-rules
udevadm trigger

echo ">> dodajem korisnika u grupu dialout (serijski CP2102)..."
usermod -aG dialout "${SUDO_USER:-marko}" || true

echo ">> GOTOVO. Iskopcaj i ponovno ukopcaj USBasp da udev pravilo proradi."
