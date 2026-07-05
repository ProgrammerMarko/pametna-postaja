#!/usr/bin/env bash
# Prevodjenje (i opcionalno flashanje) projekta na Linuxu - bez Microchip Studija.
#
# Ovisnosti (Fedora):
#   sudo dnf install avr-gcc avr-gcc-c++ avr-libc avr-binutils avrdude
#
# Uporaba:
#   ./build.sh                      # samo prevede -> build/PametnaPostaja.hex
#   PROGRAMMER=usbasp ./build.sh flash    # prevede pa flasha preko zadanog programatora
#
set -euo pipefail
cd "$(dirname "$0")"

MCU=atmega32u4
F_CPU=16000000UL
OUT=build
NAME=PametnaPostaja

# svi prevodivi izvori (header-only VUB libovi ukljuceni su samo iz main.cpp)
SRCS=( main.cpp "AVR VUB/avrvub.cpp" "LCD/lcd.cpp" "ADC/adc.cpp" "Control/control.cpp" )

CXXFLAGS=( -mmcu=$MCU -DF_CPU=$F_CPU -Os -std=gnu++11 -Wall
           -ffunction-sections -fdata-sections -I. )
# float u printf-u (%f u lcd_print/uart_print)
LDFLAGS=( -mmcu=$MCU -Wl,--gc-sections -Wl,-u,vfprintf -lprintf_flt -lm )

mkdir -p "$OUT"
echo ">> prevodim..."
avr-g++ "${CXXFLAGS[@]}" "${SRCS[@]}" "${LDFLAGS[@]}" -o "$OUT/$NAME.elf"
avr-objcopy -O ihex -R .eeprom "$OUT/$NAME.elf" "$OUT/$NAME.hex"
avr-size "$OUT/$NAME.elf"
echo ">> gotovo: $OUT/$NAME.hex"

if [[ "${1:-}" == "flash" ]]; then
  PROG="${PROGRAMMER:-usbasp}"
  echo ">> flasham preko programatora: $PROG"
  # ISP programatori: usbasp | atmelice_isp | avrispmkII | avrisp2
  # (EEPROM se ne dira; postavke pragova ostaju sacuvane)
  avrdude -c "$PROG" -p m32u4 -U flash:w:"$OUT/$NAME.hex":i
fi
