#include <xc.h>
#include "buttons.h"

/***
 * RF2 + RF3 as digital inputs, RD7 LED as output
***/
void buttons_init(void)
{
    TRISFbits.TRISF2 = 1; // RF2 input
    ANSELFbits.ANSELF2 = 0; // RF2 digital
    TRISFbits.TRISF3 = 1; // RF3 input
    ANSELFbits.ANSELF3 = 0; // RF3 digital
    TRISDbits.TRISD7 = 0; // RD7 output
    LATDbits.LATD7 = 0; // LED off
}

/***
 * Classifies if press was hold or tap
***/
unsigned char buttons_wait(unsigned int timeout_ms)
{
    unsigned int waited_ms = 0; // ms waited for a press
    unsigned int held_ms = 0; // ms pressed
    unsigned char rf2_pressed = 0; // 1 = RF2 pressed at some point
    unsigned char rf3_pressed = 0; // 1 = RF3 pressed at some point

    while (!RF2_DOWN && !RF3_DOWN) // Wait for a press
    {
        if (timeout_ms != 0 && waited_ms >= timeout_ms) {return BTN_NONE;} // Nothing pressed in time
        __delay_ms(10);
        waited_ms += 10;
    }
    __delay_ms(20); // Debounce

    while (RF2_DOWN || RF3_DOWN) // Time the press until both are let go
    {
        if (RF2_DOWN) {rf2_pressed = 1;}
        if (RF3_DOWN) {rf3_pressed = 1;}
        if (held_ms >= BUTTON_HOLD_MS) {LATDbits.LATD7 = 1;} // Now a hold -> LED on

        __delay_ms(10);
        if (held_ms < BUTTON_HOLD_MS) {held_ms += 10;} // Stop counting once it's a hold
    }
    LATDbits.LATD7 = 0; // LED off
    __delay_ms(50); // Debounce

    if (rf2_pressed && rf3_pressed) // Both
    {
        if (held_ms >= BUTTON_HOLD_MS) {return BTN_BOTH_HOLD;}
        return BTN_NONE; // Let go too soon -> ignore
    }

    if (rf2_pressed) // RF2 only
    {
        if (held_ms >= BUTTON_HOLD_MS) {return BTN_RF2_HOLD;}
        return BTN_RF2_TAP;
    }

    if (held_ms >= BUTTON_HOLD_MS) {return BTN_RF3_HOLD;} // RF3 only
    return BTN_RF3_TAP;
}

/***
 * Slow RD7 flashes -> mode number / calibrate side
***/
void led_flash(unsigned char times)
{
    unsigned char i;
    for (i = 0; i < times; i++)
    {
        LATDbits.LATD7 = 1; // LED on
        __delay_ms(LED_FLASH_MS);
        LATDbits.LATD7 = 0; // LED off
        __delay_ms(LED_FLASH_MS);
    }
}

/***
 * Quick RD7 blips -> RF3 tap (1) / hold (2)
***/
void led_blip(unsigned char times)
{
    unsigned char i;
    for (i = 0; i < times; i++)
    {
        LATDbits.LATD7 = 1; // LED on
        __delay_ms(LED_BLIP_MS);
        LATDbits.LATD7 = 0; // LED off
        __delay_ms(LED_BLIP_MS);
    }
}