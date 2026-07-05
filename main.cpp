/*
 * Naslov:  Pametna postaja za nadzor i regulaciju mikroklime
 * Kolegij: Mikroupravljaci, Veleuciliste u Bjelovaru
 * MCU:     ATmega32U4 (16 MHz), Microchip Studio, C/C++ (bez Arduino biblioteka)
 *
 * Glavni program: inicijalizacija perifernih sklopova, prekidne rutine
 * (Timer3 scheduler, Timer1 zvucni alarm) te glavna petlja s citanjem senzora
 * (LM35), regulacijom, alarmom i prikazom. Pinovi prema VUB ploci (ATM32u4).
 *
 * Build: u Linker postavkama ukljuciti float verziju printf-a
 * (-Wl,-u,vfprintf -lprintf_flt) jer se koristi %f u lcd_print/uart_print.
 */

#include "config.h"
#include "AVR VUB/avrvub.h"
#include <util/delay.h>

// --- biblioteke s definicijama u headeru: ukljucuju se samo iz ove datoteke ---
#include "LCD/lcd.h"
#include "ADC/adc.h"
#include "Timer/timer.h"
#include "UART/uart.h"
#include "Interrupt/interrupt.h"
#include "SSD i SBR/ssd_sbr.h"

// --- upravljacki modul: regulacija, EEPROM, parser naredbi ---
#include "Control/control.h"

// ---------------------------------------------------------------------------
//  Globalne (volatile) varijable koje dijele prekidne rutine i glavna petlja
// ---------------------------------------------------------------------------
volatile uint8_t g_tick  = 0;   // postavi Timer3 svake sekunde
volatile uint8_t g_estop = 0;   // nuzna zaustava (tipkalo PF6)

// ---------------------------------------------------------------------------
//  Prekidne rutine
// ---------------------------------------------------------------------------

// Timer3, normalni nacin rada: prekoracenje svake ~1 s (TCNT3 se ponovno puni)
ISR(TIMER3_OVF_vect) {
    TCNT3 = 49911;                  // 65536 - 15625 = 1.0 s pri prescaleru 1024
    g_tick = 1;
}

// Zvucni alarm: zujalica na PF4, ton ~2 kHz preko Timer1 CTC prekida.
ISR(TIMER1_COMPA_vect) {
    BUZZER_PORT ^= (1 << BUZZER_PIN);   // toggle pina -> pravokutni ton
}

static void buzzer_on(void)  { TIMSK1 |=  (1 << OCIE1A); }
static void buzzer_off(void) { TIMSK1 &= ~(1 << OCIE1A); BUZZER_PORT &= ~(1 << BUZZER_PIN); }

// ---------------------------------------------------------------------------
//  Aktuatori i RGB signalizacija
// ---------------------------------------------------------------------------
static void relay_set(uint8_t on) {
    if (on) RELAY_PORT |=  (1 << RELAY_BIT);
    else    RELAY_PORT &= ~(1 << RELAY_BIT);
}

// RGB LED (PB5=R, PB6=G, PB7=B, aktivno visoko) prikazuje stanje bojom:
// OK=zelena, HLAD=plava, GRIJ=crvena, STOP=ljubicasta (R+B), KVAR=trepcuce crveno.
static void rgb_status(uint8_t estop, uint8_t fault, const Actuators *a, uint8_t blink) {
    uint8_t r = 0, g = 0, b = 0;
    if      (estop)       { r = 1; b = 1; }   // STOP - ljubicasta
    else if (fault)       { r = blink; }      // KVAR - trepce crveno (jasno drugacije od zelene)
    else if (a->fan_duty) { b = 1; }          // HLAD - plava
    else if (a->heater)   { r = 1; }          // GRIJ - crvena
    else                  { g = 1; }          // OK   - zelena
    if (r) PORTB |=  (1 << PB5); else PORTB &= ~(1 << PB5);
    if (g) PORTB |=  (1 << PB6); else PORTB &= ~(1 << PB6);
    if (b) PORTB |=  (1 << PB7); else PORTB &= ~(1 << PB7);
}

// ---------------------------------------------------------------------------
//  Senzor, prikaz i pomocne funkcije
// ---------------------------------------------------------------------------
static float lm35_read(void) {
    adc_read(ADC_CH_TEMP);                       // dummy ocitanje (smiri multiplekser)
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 32; i++) sum += adc_read(ADC_CH_TEMP);
    float a = sum / 32.0f;                        // prosjek 32 uzorka - manje suma
    return a * (5.0f / 1023.0f) * 100.0f;         // LM35: 10 mV/C, referenca AVCC = 5 V
}

// ispravno ocitanje = razuman radni raspon; izvan njega -> senzor odspojen/neispravan
static uint8_t temp_valid(float t) {
    return (t >= 5.0f && t <= 70.0f);
}

// 7-seg (74HC595) dijeli sabirnicu s LCD-om (PC7/PF1/PF0), pa se koristi samo
// za kratki prikaz pri paljenju; u radu je glavni displej LCD.
static void seg_show_temp(float t) {
    int v = (int)(t * 10.0f + (t < 0 ? -0.5f : 0.5f));
    if (v < 0)    v = 0;
    if (v > 9999) v = 9999;
    uint8_t d2 = (v / 100) % 10;
    uint8_t d3 = (v / 10) % 10;
    uint8_t d4 = v % 10;
    uint8_t b1 = (v >= 1000) ? digits[(v / 1000) % 10] : EMPTY_SPACE;
    shift_bit_send_4byte(b1, digits[d2], digits[d3] | DOT, digits[d4]);
}

static void seg_lamp_test(void) {
    shift_bit_send_4byte(digits[8] | DOT, digits[8] | DOT, digits[8] | DOT, digits[8] | DOT);
}

static void seg_blank(void) {
    shift_bit_send_4byte(EMPTY_SPACE, EMPTY_SPACE, EMPTY_SPACE, EMPTY_SPACE);
}

// LCD: red 1 = temperatura + status; red 2 = oba praga (G/D) s markerom '>'
// na pragu koji se trenutno mijenja tipkalima PD0/PD1.
static void show_lcd(const Config *c, float temp, uint8_t temp_ok,
                     uint8_t estop, const Actuators *a, uint8_t edit_lo) {
    uint8_t fault = !temp_ok;
    const char *st = estop ? "STOP"
                    : (fault ? "KVAR"
                    : (a->fan_duty ? "HLAD"
                    : (a->heater ? "GRIJ" : "OK")));
    lcd_clrscr();
    lcd_home();
    if (fault) lcd_print((char *)"T--.-  %s", st);
    else       lcd_print((char *)"T%.1f%cC %s", temp, 223, st);
    lcd_gotoxy(1, 0);
    lcd_print((char *)"%cG%.1f %cD%.1f",
              edit_lo ? ' ' : '>', c->temp_hi,
              edit_lo ? '>' : ' ', c->temp_lo);
}

// promijeni odabrani prag za delta uz granice i uvjet da je G barem 1 C iznad D
static void adjust_threshold(Config *c, uint8_t edit_lo, float delta) {
    if (edit_lo) {
        c->temp_lo += delta;
        if (c->temp_lo < 0.0f)              c->temp_lo = 0.0f;
        if (c->temp_lo > 35.0f)             c->temp_lo = 35.0f;
        if (c->temp_lo > c->temp_hi - 1.0f) c->temp_lo = c->temp_hi - 1.0f;
    } else {
        c->temp_hi += delta;
        if (c->temp_hi < 5.0f)              c->temp_hi = 5.0f;
        if (c->temp_hi > 40.0f)             c->temp_hi = 40.0f;
        if (c->temp_hi < c->temp_lo + 1.0f) c->temp_hi = c->temp_lo + 1.0f;
    }
    cfg_save(c);
}

// ---------------------------------------------------------------------------
//  Inicijalizacija
// ---------------------------------------------------------------------------
static void inicijalizacija(void) {
    // iskljuci JTAG kako bi pinovi PF4-PF7 bili obican GPIO / ADC ulaz
    MCUCR = (1 << JTD);
    MCUCR = (1 << JTD);

    adc_init();                      // AD pretvorba (LM35 na ADC5)
    uart_init(9600);                 // serijska veza (USART1, prekid Rx u uart.h)
    shift_bit_init();                // 7-seg preko posmacnog registra 74HC595
    // lcd_init() se poziva tek nakon 7-seg testa (dijeljena sabirnica PC7/PF0/PF1)

    // Zvucni alarm: zujalica PF4, Timer1 CTC (~2 kHz); prekid tek na buzzer_on()
    BUZZER_DDR |= (1 << BUZZER_PIN);
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS11);                   // CTC (TOP=OCR1A), prescaler 8
    OCR1A  = 499;                                          // 2 MHz/500 = 4 kHz toggle -> 2 kHz

    // RGB LED (PB5=R, PB6=G, PB7=B) - status u boji; pocetno ugasena
    DDRB  |= (1 << PB5) | (1 << PB6) | (1 << PB7);
    PORTB &= ~((1 << PB5) | (1 << PB6) | (1 << PB7));

    // Relej grijaca (PD4)
    RELAY_DDR |= (1 << RELAY_BIT);

    // Tipkalo nuzne zaustave (PF6) - ulaz s pull-upom
    ESTOP_DDR  &= ~(1 << ESTOP_BIT);
    ESTOP_PORT |=  (1 << ESTOP_BIT);

    // Tipkala PD0/PD1 (+/- prag) i PF7 (prebaci G/D) - ulazi s pull-upom
    DDRD  &= ~((1 << ENCA_BIT) | (1 << ENCB_BIT));
    PORTD |=  ((1 << ENCA_BIT) | (1 << ENCB_BIT));
    ENCSW_DDR  &= ~(1 << ENCSW_BIT);
    ENCSW_PORT |=  (1 << ENCSW_BIT);

    // Timer3: scheduler, normalni nacin, prekoracenje svake 1 s
    timer3_set_normal_mode();
    timer3_set_prescaler(TIMER3_PRESCALER_1024);
    timer3_interrupt_OVF_enable();
    TCNT3 = 49911;

    interrupt_enable();                 // sei() - od sada rade prekidi
}

// ---------------------------------------------------------------------------
//  Glavni program
// ---------------------------------------------------------------------------
int main(void) {

    Config    cfg;
    Sensors   sens = {};
    Actuators act  = {};

    inicijalizacija();
    cfg_load(&cfg);

    // min/max i vrijeme rada - samo u sesiji (RAM); resetiraju se na paljenju
    float    tmin = 125.0f, tmax = -50.0f;   // sentinele; prvi ocitak ih postavi
    uint32_t uptime_s = 0;
    uint8_t  blink = 0;                       // trepcuci indikator za KVAR

    // test 7-seg displeja pri paljenju (dijeli sabirnicu s LCD, dalje se ne koristi)
    seg_lamp_test();
    _delay_ms(700);
    sens.temp    = lm35_read();
    sens.temp_ok = temp_valid(sens.temp);
    if (sens.temp_ok) { tmin = tmax = sens.temp; }   // min/max samo iz valjanog ocitanja
    seg_show_temp(sens.temp);
    _delay_ms(1000);
    seg_blank();

    // LCD se inicijalizira TEK SADA - nakon svih upisa na 7-seg (dijeljena sabirnica)
    lcd_init();

    uint8_t edit_lo = 0;    // 0 = uredjuje se gornji prag (G), 1 = donji (D)
    uint8_t prev_sw = 1, prev_es = 1, prev_up = 1, prev_dn = 1;

    // odmah prikazi radni ekran (bez uvodnog teksta)
    show_lcd(&cfg, sens.temp, sens.temp_ok, g_estop, &act, edit_lo);

    while (1) {

        // --- 1. serijske naredbe (zavrsavaju s CR) ---
        if (uart_read_all()) {
            char *b = uart_buffer;
            if (b[0] == 'T' && b[1] == '\0') {
                uart_print((char *)"T=%.1f\r\n", sens.temp);
            } else if (b[0] == '?') {
                uart_print((char *)"Naredbe: T, SET TEMP x, SET LO x\r\n");
            } else if (cmd_parse(b, &cfg)) {
                uart_print((char *)"OK (temp_hi=%.1f)\r\n", cfg.temp_hi);
            } else {
                uart_print((char *)"Nepoznata naredba\r\n");
            }
        }

        // --- 2. tipkalo PF7: kratki pritisak = prebaci G/D, dugi = prikaz min/max ---
        uint8_t sw = (ENCSW_PINR >> ENCSW_BIT) & 1;
        if (prev_sw && !sw) {                             // pritisak
            _delay_ms(400);                               // razlikuj kratki od dugog pritiska
            if (!((ENCSW_PINR >> ENCSW_BIT) & 1)) {       // jos drzan -> DUGI: prikazi min/max
                lcd_clrscr(); lcd_home();
                lcd_print((char *)"Tmin %.1f%cC", tmin, 223);
                lcd_gotoxy(1, 0);
                lcd_print((char *)"Tmax %.1f%cC", tmax, 223);
                while (!((ENCSW_PINR >> ENCSW_BIT) & 1)) ;   // cekaj otpustanje PF7
                show_lcd(&cfg, sens.temp, sens.temp_ok, g_estop, &act, edit_lo);
            } else {                                      // KRATKI: prebaci gornji <-> donji prag
                edit_lo = !edit_lo;
                show_lcd(&cfg, sens.temp, sens.temp_ok, g_estop, &act, edit_lo);
            }
        }
        prev_sw = sw;

        // --- tipkalo PF6: toggle nuzne zaustave (STOP) ---
        uint8_t es = (ESTOP_PINR >> ESTOP_BIT) & 1;
        if (prev_es && !es) {
            g_estop = !g_estop;
            if (g_estop) {                                // odmah zaustavi aktuatore + kratki beep
                act.heater = 0; act.fan_duty = 0;
                relay_set(0);
                buzzer_on(); _delay_ms(80); buzzer_off();
            }
            rgb_status(g_estop, !sens.temp_ok, &act, blink);
            show_lcd(&cfg, sens.temp, sens.temp_ok, g_estop, &act, edit_lo);
            _delay_ms(150);
        }
        prev_es = es;

        // --- 3. tipkala PD0 (+) i PD1 (-) mijenjaju ODABRANI prag ---
        uint8_t up = (ENC_PINR >> ENCA_BIT) & 1;          // PD0
        if (prev_up && !up) {
            adjust_threshold(&cfg, edit_lo, +0.5f);
            show_lcd(&cfg, sens.temp, sens.temp_ok, g_estop, &act, edit_lo);
            _delay_ms(150);
        }
        prev_up = up;

        uint8_t dn = (ENC_PINR >> ENCB_BIT) & 1;          // PD1
        if (prev_dn && !dn) {
            adjust_threshold(&cfg, edit_lo, -0.5f);
            show_lcd(&cfg, sens.temp, sens.temp_ok, g_estop, &act, edit_lo);
            _delay_ms(150);
        }
        prev_dn = dn;

        // --- 4. periodicki posao svake sekunde (okida Timer3) ---
        uint8_t tick;
        cli();
        tick = g_tick;
        g_tick = 0;
        sei();
        if (tick) {
            uptime_s++;
            blink ^= 1;                        // za trepcuci KVAR indikator

            // citanje senzora (prosjek uzoraka u lm35_read)
            sens.temp    = lm35_read();
            sens.temp_ok = temp_valid(sens.temp);
            uint8_t fault = !sens.temp_ok;

            // min/max - samo valjano ocitanje; prve ~3 s (zagrijavanje) preskoci jer prvo
            // ocitanje pri paljenju zna biti povisen tranzijent (AVCC se jos smiruje)
            if (!fault) {
                if (uptime_s <= 3) {
                    tmin = tmax = sens.temp;             // zagrijavanje: (re)inicijaliziraj
                } else {
                    if (sens.temp < tmin) tmin = sens.temp;
                    if (sens.temp > tmax) tmax = sens.temp;
                }
            }

            // regulacija
            control_decide(&cfg, &sens, &act, g_estop);
            relay_set(act.heater);
            rgb_status(g_estop, fault, &act, blink);

            // zvucni alarm: kvar, kriticno vruce ILI kriticno hladno (ne u STOP-u)
            uint8_t alarm = (!g_estop) && (fault
                          || sens.temp >= cfg.temp_hi + ALARM_MARGIN
                          || sens.temp <= cfg.temp_lo - ALARM_MARGIN);
            if (alarm) buzzer_on(); else buzzer_off();

            // prikaz + telemetrija (CRLF = svaki zapis u novi red)
            show_lcd(&cfg, sens.temp, sens.temp_ok, g_estop, &act, edit_lo);
            const char *st = g_estop ? "STOP"
                            : (fault ? "KVAR"
                            : (act.fan_duty ? "HLAD"
                            : (act.heater ? "GRIJ" : "OK")));
            uart_print((char *)"T=%.1f G=%.1f D=%.1f %s\r\n",
                       sens.temp, cfg.temp_hi, cfg.temp_lo, st);
            uart_print((char *)"min=%.1f max=%.1f up=%02lu:%02lu:%02lu\r\n",
                       tmin, tmax,
                       (unsigned long)(uptime_s / 3600UL),
                       (unsigned long)((uptime_s / 60UL) % 60UL),
                       (unsigned long)(uptime_s % 60UL));
        }
    }
    return 0;
}
