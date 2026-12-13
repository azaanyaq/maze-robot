#include <xc.h>
#include "battery.h"

/***
 * Setup RF6 as an analogue input, the ADC and the RH3 low battery LED
***/
void battery_init(void)
{
    TRISFbits.TRISF6 = 1; // RF6 input
    ANSELFbits.ANSELF6 = 1; // RF6 analogue

    TRISHbits.TRISH3 = 0; // RH3 LED output
    LATHbits.LATH3 = 0; // LED off

    // ADC setup
    ADREFbits.ADNREF = 0; // Negative reference -> 0V
    ADREFbits.ADPREF = 0b00; // Positive reference -> Vdd (3.3V)
    ADCON0bits.ADFM = 1; // Right justified -> full 12 bit result
    ADCON0bits.ADCS = 1; // FRC clock
    ADCON0bits.ADON = 1; // ADC on
}

/***
 * Read the battery BATTERY_SAMPLES times and return the average
***/
unsigned int battery_read(void)
{
    unsigned int sum_of_readings = 0;
    unsigned char i;

    ADPCH = 0b101110; // Measure pin RF6

    for (i = 0; i < BATTERY_SAMPLES; i++) 
    {
        ADCON0bits.GO = 1; // Start conversion
        while (ADCON0bits.GO) {} // Wait until done (clears itself)
        sum_of_readings += ((unsigned int)ADRESH << 8) | ADRESL; // Result to total
    }

    return sum_of_readings / BATTERY_SAMPLES; // Return average 
}

/***
 * RH3 LED on if the battery is low, off if not
***/
void battery_check(unsigned int reading)
{
    LATHbits.LATH3 = (reading < BATTERY_LOW);
}
