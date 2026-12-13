#include <xc.h>
#include "mode.h"
#include "buttons.h"
#include "color.h"
#include "colorcal.h"
#include "turncal.h"
#include "motor.h"
#include "nav.h"
#include "serial.h"

/***
 * Count RF2 + RF3 holds after the first one
 * Stops when no new hold comes within MODE_GAP_MS -> returns how many
***/
static unsigned char count_mode_holds(void)
{
    unsigned char holds = 1; // First hold already happened
    unsigned char event;

    while (1)
    {
        event = buttons_wait(MODE_GAP_MS);
        if (event == BTN_NONE) {return holds;} // Gap -> done
        if (event == BTN_BOTH_HOLD && holds < 255) {holds++;} // Other presses ignored while counting
    }
}

/***
 * Calibrate side -> 1 slow flash = right, 2 = left
***/
static void flash_side(unsigned char side)
{
    if (side == TURN_R45) {led_flash(1);}
    else {led_flash(2);}
}

/***
 * Handle one button event while in MODE_CALIBRATE
 * event = what buttons_wait() returned
 * side = pointer to mode_run()'s side
 * RF3 tap -> current side's 45 step longer (1 blip), saved to EEPROM
 * RF3 hold -> current side's 45 step shorter (2 blips), saved to EEPROM
 * RF2 tap -> run a 180 (4 x 45 steps) on the current side to test it
 * RF2 hold -> swap side (1 slow flash = right, 2 = left)
***/
static void calibrate_event(unsigned char event, unsigned char *side)
{
    if (event == BTN_RF3_TAP) // Turn too short
    {
        turncal_adjust(*side, 1); // 1 = Longer
        led_blip(1);
    }

    else if (event == BTN_RF3_HOLD) // Turn too far
    {
        turncal_adjust(*side, 0); // 0 = Shorter 
        led_blip(2); 
    }

    else if (event == BTN_RF2_TAP) // Test the current time
    {
        __delay_ms(500); 
        if (*side == TURN_L45) {motor_turn_left(180);} 
        else {motor_turn_right(180);} 
    }

    else if (event == BTN_RF2_HOLD) // Swap side
    {
        if (*side == TURN_R45) {*side = TURN_L45;} 
        else {*side = TURN_R45;} 
        flash_side(*side); // 1 slow flash = right, 2 = left
    }
}

/***
 * Send part x 100 / total, or 0 if total is 0
***/
static void send_percent(unsigned int part, unsigned int total)
{
    if (total == 0) {serial_send_char('0'); return;}
    serial_send_uint((unsigned int)(((unsigned long)part * 100) / total));
}

/***
 * MODE_COLOR_RAW -> colour readings to RealTerm
 * Line: C,R,G,B,reflect -> r g b -> LEDr LEDg LEDb (3 spaces between groups)
***/
static void color_raw(void)
{
    RGBC card; // Card signal, white LED
    unsigned int red_led_c, green_led_c, blue_led_c; // Card signal, red / green / blue LED only
    unsigned int reflection; // Reflection off whatever is in front

    serial_send_string("baseline in 3 s -> nothing in front\r\n");
    __delay_ms(3000);
    color_baseline();
    serial_send_string("baseline done\r\n");

    while (1)
    {
        color_read_signal(&card, &red_led_c, &green_led_c, &blue_led_c);
        reflection = color_reflect();

        serial_send_uint(card.C); serial_send_char(',');
        serial_send_uint(card.R); serial_send_char(',');
        serial_send_uint(card.G); serial_send_char(',');
        serial_send_uint(card.B); serial_send_char(',');
        serial_send_uint(reflection);

        serial_send_string("   "); // White LED ratios r g b
        send_percent(card.R, card.C); serial_send_char(' ');
        send_percent(card.G, card.C); serial_send_char(' ');
        send_percent(card.B, card.C);

        serial_send_string("   "); // Single LED ratios LEDr LEDg LEDb
        send_percent(red_led_c, card.C); serial_send_char(' ');
        send_percent(green_led_c, card.C); serial_send_char(' ');
        send_percent(blue_led_c, card.C);

        serial_send_string("\r\n"); // New line
    }
}

/***
 * Starts in DEFAULT_MODE, then each button event is handled for the current mode
 * RF2 + RF3 held 1 s, 1 / 2 / 3 / 4 times -> MODE_CALIBRATE / MODE_COLOR_RAW / MODE_NAV / MODE_COLOR_CAL resp
 * Mode number flashes slowly on RD7 when picked
 * Saved colour and turn calibrations loaded from EEPROM at power on
***/
void mode_run(void)
{
    unsigned char mode = DEFAULT_MODE;
    unsigned char side = TURN_R45; // Calibrate side -> always starts on right
    unsigned char event;
    unsigned char holds;

    colorcal_load(); // Saved colour calibration, or config.h defaults
    turncal_load(); // Saved turn times, or config.h defaults

    led_flash(mode);

    while (1)
    {
        if (mode == MODE_COLOR_RAW) {color_raw();}

        if (mode == MODE_COLOR_CAL) // Calibrate every colour, save, then straight to nav
        {
            colorcal_run();
            mode = MODE_NAV;
            led_flash(mode); // 3 flashes -> ready, RF2 tap to run
        }

        motor_set_battery(); // Stopped -> read battery, RH3 LED shows if low while waiting

        event = buttons_wait(0);

        if (event == BTN_BOTH_HOLD) // Pick a mode
        {
            holds = count_mode_holds();
            if (holds >= MODE_CALIBRATE && holds <= MODE_COLOR_CAL) {mode = holds;} // 5+ -> ignored, stay in this mode
            led_flash(mode);

            if (mode == MODE_CALIBRATE) // Always start on right
            {
                side = TURN_R45;
                turncal_print(); // Current times -> where you're starting from
                __delay_ms(LED_FLASH_MS);
                flash_side(side);
            }
        }

        else if (mode == MODE_CALIBRATE) {calibrate_event(event, &side);}

        else if (mode == MODE_NAV && event == BTN_RF2_TAP) // Run the maze, then wait again
        {
            __delay_ms(500);
            nav_run();
        }
    }
}