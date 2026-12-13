#ifndef _colorcal_H
#define _colorcal_H

#include <xc.h>
#include "config.h"
#include "color.h"

/***
 * Colour references used by nav -> filled from EEPROM (calibrated) or config.h (defaults)
***/
extern unsigned char ref_fingerprint[NUM_COLOURS][NUM_FEATURES]; // Fingerprint of each card
extern unsigned int ref_stop[NUM_COLOURS]; // Reflection each card gives at 5 cm -> creep until this
extern unsigned int black_threshold; // Card signal C below this -> black wall
extern unsigned int black_stop; // Reflection black gives at 5 cm -> creep until this when it looks black

void colorcal_load(void); // Power on -> load the saved calibration, or config.h defaults if there isn't one
void colorcal_run(void); // MODE_COLOR_CAL -> open space + every card at 5 cm with RF3, then save to EEPROM

#endif