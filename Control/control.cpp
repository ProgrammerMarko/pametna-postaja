/*
 * control.cpp - regulacija mikroklime (histerezna), trajne postavke u EEPROM-u
 * i parser tekstualnih naredbi.
 */

#include "control.h"
#include <avr/eeprom.h>
#include <stdlib.h>
#include <string.h>

// rezervirano mjesto za postavke u EEPROM-u
static Config EEMEM ee_cfg;

void cfg_load(Config *c) {
    eeprom_read_block(c, &ee_cfg, sizeof(Config));
    if (c->magic != CFG_MAGIC) {          // prazan/neispravan EEPROM -> zadane vrijednosti
        c->temp_hi  = DEF_TEMP_HI;
        c->temp_lo  = DEF_TEMP_LO;
        c->magic    = CFG_MAGIC;
        cfg_save(c);
    }
}

void cfg_save(const Config *c) {
    eeprom_update_block(c, &ee_cfg, sizeof(Config));
}

void control_decide(const Config *c, const Sensors *s, Actuators *a, uint8_t estop) {
    if (estop) {                          // nuzna zaustava - sve ugasi
        a->heater = 0;
        a->fan_duty = 0;
        return;
    }

    if (!s->temp_ok) {                    // neispravno ocitanje temperature - ne reguliraj
        a->heater = 0;
        a->fan_duty = 0;
        return;
    }

    float t = s->temp;

    // hladjenje (intenzitet raste s temperaturom iznad gornjeg praga)
    if (t > c->temp_hi) {
        int duty = (int)((t - c->temp_hi) * 25.0f);   // 4 C iznad praga -> 100%
        if (duty > 100) duty = 100;
        if (duty < 30)  duty = 30;                     // minimalni intenzitet
        a->fan_duty = (uint8_t)duty;
    } else if (t < c->temp_hi - TEMP_HYST) {
        a->fan_duty = 0;
    }

    // grijanje (relej)
    if (t < c->temp_lo)                  a->heater = 1;
    else if (t > c->temp_lo + TEMP_HYST) a->heater = 0;
}

uint8_t cmd_parse(char *line, Config *c) {
    if (strncmp(line, "SET TEMP ", 9) == 0) {
        float v = (float)atof(line + 9);
        if (v < 0.0f)  v = 0.0f;
        if (v > 50.0f) v = 50.0f;
        c->temp_hi = v;
        cfg_save(c);
        return 1;
    }
    if (strncmp(line, "SET LO ", 7) == 0) {
        float v = (float)atof(line + 7);
        if (v < 0.0f)  v = 0.0f;
        if (v > 50.0f) v = 50.0f;
        c->temp_lo = v;
        cfg_save(c);
        return 1;
    }
    return 0;
}
