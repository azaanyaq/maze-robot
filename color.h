#ifndef _color_H
#define _color_H

#include <xc.h>
#include "config.h"

// Card colours used as the index into the reference tables
#define COL_RED 0
#define COL_GREEN 1
#define COL_BLUE 2
#define COL_YELLOW 3
#define COL_PINK 4
#define COL_ORANGE 5
#define COL_LIGHT_BLUE 6
#define COL_WHITE 7
#define NUM_COLOURS 8 // Colours with a reference fingerprint (red to white)
#define COL_BLACK 8 // Black wall -> too dark, no fingerprint -> treated like red (back off, right 90)
#define COL_UNKNOWN 255 // Reads didn't agree -> treated like black

#define NUM_FEATURES 6 // Fingerprint: r g b LEDr LEDg LEDb

/***
 *  Function to initialise the colour click module using I2C
***/
void color_click_init(void);

/***
 * One full colour reading
 * Why a struct: one reading = 4 numbers -> a function can only return 1 unsigned int
 * Filling all 4 in one go means they are from the same moment
 * Easy to keep an LED-on and an LED-off reading and subtract them
***/
typedef struct 
{
    unsigned int C; // Clear (total light)
    unsigned int R; // Red
    unsigned int G; // Green
    unsigned int B; // Blue
} RGBC;

void color_led(unsigned char on); // Colour click LED (white): 1 = on OR 0 = off

void color_baseline(void); // Nothing in front -> measure LED light leaking straight into the sensor
unsigned int color_reflect(void); // Quick LED reflection at GAIN_DRIVE, baseline removed -> rises near any card or wall
unsigned int color_ambient(void); // Room light (LED off) from the last color_reflect() -> drops when a wall blocks it
void color_read_signal(RGBC *card, unsigned int *red_led_c, unsigned int *green_led_c, unsigned int *blue_led_c); // Card only: white + red/green/blue LED, baseline removed
const char *color_name(unsigned char colour); // "red" to "black" for RealTerm, anything else -> "unknown"
void color_fingerprint(RGBC *card, unsigned int red_led_c, unsigned int green_led_c, unsigned int blue_led_c, unsigned char *fingerprint); // 6 distance-free numbers: r g b LEDr LEDg LEDb (each x 100 / C)


#endif