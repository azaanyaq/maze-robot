#include <xc.h>
#include "color.h"
#include "i2c.h"

// Colour click LED pins 
#define LED_R_TRIS TRISGbits.TRISG1
#define LED_R LATGbits.LATG1
#define LED_G_TRIS TRISAbits.TRISA4
#define LED_G LATAbits.LATA4
#define LED_B_TRIS TRISFbits.TRISF7
#define LED_B LATFbits.LATF7

// Baseline IS readings with nothing in front, LED light that leaks straight into the sensor
static RGBC baseline_white; // White LED at GAIN_READ
static unsigned int baseline_red_led, baseline_green_led, baseline_blue_led; // Red / green / blue LED only at GAIN_READ
static unsigned int baseline_reflect; // White LED at GAIN_DRIVE

static const char *colour_names[COL_BLACK + 1] = {"red", "green", "blue", "yellow", "pink", "orange", "light blue", "white", "black"}; // Index = COL_...
static unsigned int last_ambient; // Room light (LED off) from the last reflect_raw() -> drops near a wall

// Value - amount, never below 0
static unsigned int minus(unsigned int value, unsigned int amount)
{
    if (value > amount) {return value - amount;}
    return 0;
}

// part x 100 / total, capped at 255 so it fits in one byte
static unsigned char percent_of(unsigned int part, unsigned int total)
{
    unsigned long percent;

    if (total == 0) {return 0;}
    percent = ((unsigned long)part * 100) / total; // Long -> part x 100 can be too big for 16 bits
    if (percent > 255) {percent = 255;}
    return (unsigned char)percent;
}

static void color_writetoaddr(char address, char value)
{
    I2C_2_Master_Start(); // Start condition
    I2C_2_Master_Write(0x52 | 0x00); // 7 bit device address + Write mode
    I2C_2_Master_Write(0x80 | address); // Command + register address
    I2C_2_Master_Write(value);
    I2C_2_Master_Stop(); // Stop condition
}

// Gain register 0x0F: 0x00 = 1x, 0x01 = 4x, 0x02 = 16x, 0x03 = 60x
static void color_gain(unsigned char gain)
{
    color_writetoaddr(0x0F, (char)gain);
}

void color_click_init(void)
{
    //setup colour sensor via i2c interface
    I2C_2_Master_Init();      //Initialise i2c Master

     //set device PON
	 color_writetoaddr(0x00, 0x01);
    __delay_ms(3); //need to wait 3ms for everthing to start up
    
    //turn on device ADC
	color_writetoaddr(0x00, 0x03);

    //set integration time
    // ATIME: (256-235) x 2.4ms = ~50ms per reading, max count 21504 -> faster updates while driving
	color_writetoaddr(0x01, 0xEB);

    // Start at driving gain
    color_gain(GAIN_DRIVE);

    // LED pins as outputs also LED is off
    LED_R_TRIS = 0;
    LED_G_TRIS = 0;
    LED_B_TRIS = 0;
    color_led(0);
}

// Read all 4 channels: start at CLEAR low byte (0x14), auto-increment through to BLUE high byte (0x1B)
static void color_read_all(RGBC *reading)
{
    I2C_2_Master_Start(); // Start condition
    I2C_2_Master_Write(0x52 | 0x00); // 7 bit address + Write mode
    I2C_2_Master_Write(0xA0 | 0x14); // Auto-increment + start at CLEAR low register
    I2C_2_Master_RepStart(); // Repeated start
    I2C_2_Master_Write(0x52 | 0x01); // 7 bit address + Read mode

    reading->C = I2C_2_Master_Read(1); // Clear low byte
    reading->C = reading->C | ((unsigned int)I2C_2_Master_Read(1) << 8); // Clear high byte
    reading->R = I2C_2_Master_Read(1); // Red low byte
    reading->R = reading->R | ((unsigned int)I2C_2_Master_Read(1) << 8); // Red high byte
    reading->G = I2C_2_Master_Read(1); // Green low byte
    reading->G = reading->G | ((unsigned int)I2C_2_Master_Read(1) << 8); // Green high byte
    reading->B = I2C_2_Master_Read(1); // Blue low byte
    reading->B = reading->B | ((unsigned int)I2C_2_Master_Read(0) << 8); // Blue high byte, last one -> don't acknowledge

    I2C_2_Master_Stop(); // Stop condition
}

// All 3 LED colours together = white light
void color_led(unsigned char on)
{
    LED_R = on;
    LED_G = on;
    LED_B = on;
}

// Each LED separately -> e.g. (0, 1, 0) = green only
static void color_led_rgb(unsigned char red_on, unsigned char green_on, unsigned char blue_on)
{
    LED_R = red_on;
    LED_G = green_on;
    LED_B = blue_on;
}

// Reading with LED on minus reading with LED off -> only our own light is left
// Read at GAIN_READ, then back to driving gain
static void color_read_corrected(RGBC *reading)
{
    RGBC led_off; // Room light only

    color_gain(GAIN_READ);

    color_led(0);
    __delay_ms(LED_SETTLE_MS);
    color_read_all(&led_off);

    color_led(1);
    __delay_ms(LED_SETTLE_MS);
    color_read_all(reading);

    color_gain(GAIN_DRIVE); // Back to driving gain

    // Subtract room light, never go below 0
    reading->C = minus(reading->C, led_off.C);
    reading->R = minus(reading->R, led_off.R);
    reading->G = minus(reading->G, led_off.G);
    reading->B = minus(reading->B, led_off.B);
}

// Clear reading lit by only the chosen LEDs, room light removed -> leaves white LED on afterwards
// an example is here (0, 1, 0) so we can see how much green light comes back
static unsigned int color_read_led_c(unsigned char red_on, unsigned char green_on, unsigned char blue_on)
{
    RGBC led_off; // Room light only
    RGBC led_on; // Room light + chosen LEDs

    color_gain(GAIN_READ);

    color_led(0);
    __delay_ms(LED_SETTLE_MS);
    color_read_all(&led_off);

    color_led_rgb(red_on, green_on, blue_on);
    __delay_ms(LED_SETTLE_MS);
    color_read_all(&led_on);

    color_gain(GAIN_DRIVE); // Back to driving gain
    color_led(1); // White back on

    return minus(led_on.C, led_off.C);
}

// LED on minus LED off at GAIN_DRIVE, Clear only -> room light and its shadow cancel out
// Also keeps the LED off reading -> color_ambient()
static unsigned int reflect_raw(void)
{
    RGBC led_off; // Room light only
    RGBC led_on; // Room light + LED

    color_led(0);
    __delay_ms(LED_SETTLE_MS);
    color_read_all(&led_off);
    last_ambient = led_off.C; // Room light reaching the sensor right now

    color_led(1);
    __delay_ms(LED_SETTLE_MS);
    color_read_all(&led_on);

    return minus(led_on.C, led_off.C);
}

// Nothing in front -> remember how much LED light leaks straight into the sensor
void color_baseline(void)
{
    color_read_corrected(&baseline_white);
    baseline_red_led = color_read_led_c(1, 0, 0);
    baseline_green_led = color_read_led_c(0, 1, 0);
    baseline_blue_led = color_read_led_c(0, 0, 1);
    baseline_reflect = reflect_raw();
}

// Light bounced back off whatever is in front (baseline removed) -> 0 in open space, rises near cards and walls
unsigned int color_reflect(void)
{
    return minus(reflect_raw(), baseline_reflect);
}

// Room light from the last color_reflect() -> a wall in front blocks it, black blocks it most
unsigned int color_ambient(void)
{
    return last_ambient;
}

// Card only so white reading + red / green / blue LED only, all with baseline removed
void color_read_signal(RGBC *card, unsigned int *red_led_c, unsigned int *green_led_c, unsigned int *blue_led_c)
{
    color_read_corrected(card);
    *red_led_c = minus(color_read_led_c(1, 0, 0), baseline_red_led);
    *green_led_c = minus(color_read_led_c(0, 1, 0), baseline_green_led);
    *blue_led_c = minus(color_read_led_c(0, 0, 1), baseline_blue_led);

    card->C = minus(card->C, baseline_white.C);
    card->R = minus(card->R, baseline_white.R);
    card->G = minus(card->G, baseline_white.G);
    card->B = minus(card->B, baseline_white.B);
}

// Fingerprint -> each number x 100 / C, so it stays the same at any distance
// fingerprint must have room for 6: r g b LEDr LEDg LEDb
void color_fingerprint(RGBC *card, unsigned int red_led_c, unsigned int green_led_c, unsigned int blue_led_c, unsigned char *fingerprint)
{
    fingerprint[0] = percent_of(card->R, card->C); // r
    fingerprint[1] = percent_of(card->G, card->C); // g
    fingerprint[2] = percent_of(card->B, card->C); // b
    fingerprint[3] = percent_of(red_led_c, card->C); // LEDr
    fingerprint[4] = percent_of(green_led_c, card->C); // LEDg
    fingerprint[5] = percent_of(blue_led_c, card->C); // LEDb
}

/***
 * Name of a colour for RealTerm -> COL_RED to COL_BLACK, anything else is "unknown"
***/
const char *color_name(unsigned char colour)
{
    if (colour > COL_BLACK) {return "unknown";}
    return colour_names[colour];
}