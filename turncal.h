#ifndef _turncal_H
#define _turncal_H

#include <xc.h>
#include "config.h"

// Which turn time the RF3 button adjusts
#define TURN_L45 0
#define TURN_R45 1

/***
 * Turn calibration saved in EEPROM -> kept after reset / power off
 * Own area (address 200 on) + own marker -> separate from the colour calibration (addresses 0 - ~80)
***/
#define EE_TURN_MAGIC 0x5A // Marks saved turns as valid -> change this number to throw them away and go back to config.h

void turncal_load(void); // Power on -> saved turn times, or config.h defaults if none saved
void turncal_save(void); // Save the current left / right 45 step times
void turncal_print(void); // Send the current 45 step times to RealTerm
void turncal_adjust(unsigned char side, unsigned char longer); // side = TURN_L45 / TURN_R45, longer 1 = +CAL_STEP_MS, 0 = -CAL_STEP_MS

#endif