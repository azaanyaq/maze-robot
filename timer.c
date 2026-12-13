#include <xc.h>
#include "timer.h"

/***
 * Timer0 as a stopwatch for drive times
 * 64MHz / 4 = 16MHz, 1:16384 prescaler -> 976.6 Hz -> 1 tick = 1.024 ms
 * 16 bit -> overflows after 65535 ticks = ~67 s
***/
void timer_init(void)
{
    T0CON1bits.T0CS = 0b010; // Fosc/4
    T0CON1bits.T0ASYNC = 1; // Needed with Fosc/4 (datasheet errata)
    T0CON1bits.T0CKPS = 0b1110; // 1:16384 prescaler
    T0CON0bits.T016BIT = 1; // 16 bit mode
    timer_reset();
    T0CON0bits.T0EN = 1; // Start
}

/***
 * Back to 0
***/
void timer_reset(void)
{
    TMR0H = 0;
    TMR0L = 0;
}

/***
 * Ticks since the last timer_reset()
***/
unsigned int timer_ticks(void)
{
    unsigned char low_byte = TMR0L;
    return ((unsigned int)TMR0H << 8) | low_byte;
}

/***
 * Delay for a variable number of ms (__delay_ms only accepts constants)
***/
void timer_delay_ms(unsigned int ms)
{
    while (ms > 0)
    {
        __delay_ms(1);
        ms--;
    }
}