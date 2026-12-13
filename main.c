// CONFIG1L
#pragma config FEXTOSC = HS // External Oscillator mode Selection bits (HS (crystal oscillator) above 8 MHz; PFM set to high power)
#pragma config RSTOSC = EXTOSC_4PLL // Power-up default value for COSC bits (EXTOSC with 4x PLL, with EXTOSC operating per FEXTOSC bits)

// CONFIG3L
#pragma config WDTCPS = WDTCPS_31 // WDT Period Select bits (Divider ratio 1:65536; software control of WDTPS)
#pragma config WDTE = OFF // WDT operating mode (WDT enabled regardless of sleep)

#include <xc.h>
#include "color.h"
#include "motor.h"
#include "battery.h"
#include "buttons.h"
#include "serial.h"
#include "mode.h"
#include "timer.h"

void main(void)
{
    motor_init();
    buttons_init(); // RF2 + RF3 buttons, RD7 LED
    battery_init(); // RF6 BAT-VSENSE + RH3 low battery LED
    serial_init(); // Text output to the PC
    color_click_init(); // Colour sensor + its LED
    timer_init(); // Timer0 stopwatch for drive times

    mode_run();
}