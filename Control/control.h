/*
 * control.h - upravljacka logika mikroklime, postavke u EEPROM-u i
 * obrada naredbi primljenih preko serijske (UART) veze.
 */

#ifndef CONTROL_H_
#define CONTROL_H_

#include "../config.h"

struct Sensors {
    float    temp;         // LM35 [C]
    uint8_t  temp_ok;      // 1 ako je ocitanje u smislenom rasponu
};

struct Actuators {
    uint8_t heater;        // 0/1 (relej grijaca)
    uint8_t fan_duty;      // 0..100 [%] (intenzitet hladjenja)
};

void cfg_load(Config *c);
void cfg_save(const Config *c);

void    control_decide(const Config *c, const Sensors *s, Actuators *a, uint8_t estop);
uint8_t cmd_parse(char *line, Config *c);   // 1 = prepoznata SET naredba

#endif /* CONTROL_H_ */
