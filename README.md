# Pametna postaja za nadzor i regulaciju mikroklime

Ugradbeni sustav na mikroupravljacu **ATmega32U4** (VUB ploca ATM32u4) koji samostalno
nadzire i regulira mikroklimu u manjem zatvorenom prostoru (staklenik ili ormaric). Mjeri
temperaturu, po zadanim pragovima upravlja grijacem, a stanje prikazuje na LCD-u, RGB LED-icom
u boji i zvucnim alarmom. Telemetrija se salje preko serijske (UART) veze.

Projektni zadatak iz kolegija Mikroupravljaci (Veleuciliste u Bjelovaru). Pisano u C/C++
u Microchip Studiju, bez Arduino biblioteka, uz konfiguraciju na razini registara. Svi
elektronicki dijelovi i biblioteke koriste se iz gradiva kolegija; sve periferije su na
VUB ploci, ne treba vanjska oprema.

## Znacajke

- **Senzor:** LM35 (temperatura, analogno preko ADC5); prosjek 32 uzorka za mirno ocitanje.
- **Regulacija:** histerezna - grijac (relej PD4) ispod donjeg praga, hladjenje iznad gornjeg;
  pragovi se cuvaju u EEPROM-u i prezivljavaju reset.
- **RGB LED status u boji** (PB5=R, PB6=G, PB7=B): zelena=OK, plava=HLAD, crvena=GRIJ,
  ljubicasta=STOP, **trepcuce crveno=KVAR** (neispravan/odspojen senzor).
- **Zvucni alarm** (zujalica PF4, Timer1 CTC ton ~2 kHz): kod KVAR-a te kod kriticno visoke
  (prag+5) ili niske (prag-5) temperature; kratki beep pri ulasku u STOP.
- **Prikaz:** LCD 16x2 (HD44780, 4-bitni) kao glavni displej. 4-znamenkasti 7-seg (74HC595)
  dijeli sabirnicu s LCD-om pa se koristi samo za kratki test pri paljenju.
- **Min/max temperatura** (u sesiji, reset na paljenju): prikaz dugim pritiskom PF7 i u
  telemetriji; **vrijeme rada** (uptime) u telemetriji.
- **Sucelje (tipkala):** PD0 povecava, PD1 smanjuje odabrani prag (korak 0.5 C); PF7 kratko
  prebacuje gornji/donji prag a dugo prikazuje min/max; PF6 ukljucuje/iskljucuje STOP.
  (Rotacijski enkoder na ovoj ploci je elektricki neispravan pa se koriste tipkala.)
- **Komunikacija:** USART1 telemetrija svake sekunde preko CP2102 USB-serijske veze.

## Raspored pinova (VUB ploca ATM32u4)

| Funkcija | Pin(ovi) |
| --- | --- |
| LM35 (temperatura) | PF5 (ADC5) |
| LCD 16x2 | D4=PC7, D5=PC6, D6=PD7, D7=PD6, RS=PF0, E=PF1 |
| 7-seg + 74HC595 | SI=PC7, SCK=PF1, RCK=PF0 (dijeli sabirnicu s LCD) |
| Relej grijaca | PD4 |
| RGB LED (R/G/B) | PB5 / PB6 / PB7 |
| Tipkala prag +/- | PD0 (+) / PD1 (-) |
| Prebaci G/D | PF7 |
| Nuzna zaustava (STOP) | PF6 |
| Zujalica (zvucni alarm) | PF4 |
| UART (CP2102) | PD2 / PD3 |

## Softverska arhitektura

- **VUB biblioteke** (autor Z. Vrhovski): `AVR VUB/`, `LCD/`, `ADC/`, `Timer/`, `UART/`,
  `Interrupt/`, `SSD i SBR/`. Koriste se s originalnim (board) pinovima. Header-only
  biblioteke (`Timer`, `UART`, `Interrupt`, `SSD i SBR`) ukljucuju se samo iz `main.cpp`.
- **Vlastiti modul:** `Control/` (regulacija, postavke u EEPROM-u, parser naredbi).
- **Tajmeri:** Timer3 scheduler (sekundni posao), Timer1 CTC (ton zujalice na PF4).
- **Prekidne rutine:** `TIMER3_OVF_vect` (sekundni posao), `USART1_RX_vect` (prijem znakova),
  `TIMER1_COMPA_vect` (ton zujalice). Tipkala (PD0, PD1, PF6, PF7) ocitavaju se u glavnoj petlji
  (rub-detekcija + debounce).

## Upravljanje i serijska veza

Pragovi se mijenjaju **tipkalima**: PD0 povecava, PD1 smanjuje odabrani prag; PF7 kratkim
pritiskom prebacuje uredjivanje gornji (G) / donji (D) prag (marker `>` na LCD-u), a dugim
pritiskom (~1 s) prikazuje min/max temperaturu; PF6 ukljucuje/iskljucuje nuznu zaustavu (STOP).

Uredjaj svake sekunde salje telemetriju preko CP2102 (9600 bit/s, CRLF) u dva reda:

```
T=22.6 G=26.0 D=20.0 OK
min=21.8 max=24.3 up=00:12:34
```

Stanje je STOP / KVAR / HLAD / GRIJ / OK; `min`/`max` su ekstremi u sesiji, `up` je vrijeme rada.

Firmware podrzava i tekstualne naredbe (`T`, `?`, `SET TEMP x`, `SET LO x`, zavrsetak CR), no
na ovoj ploci onboard CP2102 vodi samo TX (telemetriju), pa prijem naredbi nije ozicen; zato je
upravljanje tipkalima. Puna dvosmjerna veza moguca je preko `GND/5V/TX/RX` headera i vanjskog
USB-TTL adaptera (ukrizeno TX/RX).

## Parametri regulacije (`config.h`)

- `DEF_TEMP_HI` (zadano 26.0 C): iznad ove temperature ukljucuje se hladjenje.
- `DEF_TEMP_LO` (20.0 C): ispod ove temperature ukljucuje se grijac.
- `TEMP_HYST` (1.0 C): histereza regulacije.
- `ALARM_MARGIN` (5.0 C): izvan [donji prag - 5, gornji prag + 5] oglasava se zvucni alarm.

## Prevodjenje (Microchip Studio)

1. GCC C++ Executable Project, uredjaj **ATmega32U4**, `F_CPU = 16000000UL`.
2. Float ispis (`%f` u `lcd_print`/`uart_print`): u postavkama linkera ukljuciti
   *Use vprintf library (-Wl,-u,vfprintf)* te u *Miscellaneous* dodati `-lprintf_flt -lm`.

## Fuse bitovi

- `CKDIV8` iskljucen (takt 16 MHz).
- JTAG se iskljucuje programski (`MCUCR |= (1 << JTD)` dvaput) kako bi pinovi PF4-PF7 bili
  obican GPIO / ADC ulaz (PF4 = zujalica, PF5 = LM35, PF6 = STOP, PF7 = tipkalo G/D).

## Napomene

- **Dijeljena sabirnica LCD/7-seg (PC7/PF0/PF1):** LCD i 7-seg ne mogu istovremeno prikazivati
  razlicit sadrzaj. Glavni displej je LCD; 7-seg samo kratko zasvijetli pri paljenju. Ako
  ploca ima jumper za odabir displeja, postaviti ga na LCD.
- **Jedan analogni kanal (ADC5):** ploca izlaze jedan onboard analogni ulaz (jumperom biran
  LM35/NTC/potenciometar), pa se mjeri samo temperatura (vlaga nije zasebno mjerena).
- Stanje regulacije (grijanje/hladjenje/kvar/stop) prikazuje se RGB LED-icom u boji i zvucnim
  alarmom; servo/ventilator kao fizicki dijelovi nisu potrebni.

## Raspored datoteka

```
PametnaPostaja/
  main.cpp        glavni program, inicijalizacija, ISR-ovi, glavna petlja
  config.h        pinovi, pragovi regulacije, struktura postavki
  AVR VUB/ LCD/ ADC/ Timer/ UART/ Interrupt/ SSD i SBR/    VUB biblioteke
  Control/        vlastiti modul: regulacija, EEPROM, parser naredbi
```
