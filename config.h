/*
 * config.h
 *
 * Pametna postaja za nadzor i regulaciju mikroklime
 * Globalna konfiguracija pinova i parametara regulacije.
 * MCU: ATmega32U4, takt 16 MHz. Pinovi prema VUB ploci (ATM32u4).
 */

#ifndef CONFIG_H_
#define CONFIG_H_

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <stdint.h>

// ---------------------------------------------------------------------------
//  ADC kanali
// ---------------------------------------------------------------------------
#define ADC_CH_TEMP   5         // PF5 / ADC5 - senzor temperature LM35

// ---------------------------------------------------------------------------
//  GPIO izlazi (raw registar + bit pozicija)
// ---------------------------------------------------------------------------
#define RELAY_DDR     DDRD
#define RELAY_PORT    PORTD
#define RELAY_BIT     4         // PD4 - relej grijaca

// RGB LED (PB5=R, PB6=G, PB7=B) i zujalica (PF4) konfiguriraju se raw u main.cpp

// ---------------------------------------------------------------------------
//  Tipkala (ulazi) - pinovi rotacijskog enkodera, citaju se kao tipkala
// ---------------------------------------------------------------------------
#define ESTOP_DDR     DDRF
#define ESTOP_PORT    PORTF
#define ESTOP_PINR    PINF
#define ESTOP_BIT     6         // PF6 - tipkalo nuzne zaustave (STOP)

#define ENC_PINR      PIND
#define ENCA_BIT      0         // PD0 - tipkalo: povecaj odabrani prag (+)
#define ENCB_BIT      1         // PD1 - tipkalo: smanji odabrani prag (-)
#define ENCSW_DDR     DDRF
#define ENCSW_PORT    PORTF
#define ENCSW_PINR    PINF
#define ENCSW_BIT     7         // PF7 - tipkalo: prebaci G/D (dugi pritisak: min/max)

// ---------------------------------------------------------------------------
//  Zadane vrijednosti regulacije (spremaju se u EEPROM, mogu se mijenjati)
// ---------------------------------------------------------------------------
#define DEF_TEMP_HI   26.0f     // iznad ove temperature -> hladjenje
#define DEF_TEMP_LO   20.0f     // ispod ove temperature -> grijac
#define TEMP_HYST      1.0f     // histereza regulacije
#define ALARM_MARGIN   5.0f     // izvan [temp_lo-ova, temp_hi+ova] -> zvucni alarm
#define CFG_MAGIC     0xA5A7    // potpis valjane konfiguracije u EEPROM-u

struct Config {
    float    temp_hi;
    float    temp_lo;
    uint16_t magic;
};

#endif /* CONFIG_H_ */
