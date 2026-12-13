#ifndef _buttons_H
#define _buttons_H

#include <xc.h>
#include "config.h"

/***
 * Buttons read 0 when pressed
***/
#define RF2_DOWN (PORTFbits.RF2 == 0)
#define RF3_DOWN (PORTFbits.RF3 == 0)

/***
 * Button events -> what buttons_wait() returns
***/
#define BTN_NONE 0 // Nothing pressed before the timeout, or RF2 + RF3 let go too soon
#define BTN_RF2_TAP 1
#define BTN_RF2_HOLD 2
#define BTN_RF3_TAP 3
#define BTN_RF3_HOLD 4
#define BTN_BOTH_HOLD 5 // RF2 + RF3 held together

void buttons_init(void); // RF2 + RF3 as digital inputs, RD7 LED as output
unsigned char buttons_wait(unsigned int timeout_ms); // Wait for one press + release -> event, timeout 0 = wait forever

void led_flash(unsigned char times); // Slow RD7 flashes -> mode / side
void led_blip(unsigned char times); // Quick RD7 blips -> RF3 tap / hold

#endif