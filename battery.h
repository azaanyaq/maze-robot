#ifndef _battery_H
#define _battery_H

#include <xc.h>
#include "config.h"

/***
 * Readings are raw 12 bit ADC counts of BAT-VSENSE (RF6 = battery / 3)
 * BATTERY_COMP / BATTERY_REF / BATTERY_LOW are in config.h
***/
#define BATTERY_SAMPLES 16 // Readings averaged per battery_read() (max 16 -> sum fits unsigned int)

void battery_init(void);
unsigned int battery_read(void);
void battery_check(unsigned int reading);

#endif