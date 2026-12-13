#include <xc.h>
#include "colorcal.h"
#include "color.h"
#include "buttons.h"
#include "serial.h"
#include "eeprom.h"

/***
 * EEPROM layout
 * 0 = EE_MAGIC (only written once everything else is saved -> half-finished saves are ignored)
 * 1 onwards = for each colour: 6 fingerprint bytes + stop (2 bytes) then black_threshold (2 bytes), black_stop (2 bytes), then checksum (1 byte)
***/
#define EE_MAGIC_ADDR 0
#define EE_DATA_ADDR 1

// Colour references used by nav
unsigned char ref_fingerprint[NUM_COLOURS][NUM_FEATURES];
unsigned int ref_stop[NUM_COLOURS];
unsigned int black_threshold = BLACK_THRESHOLD;
unsigned int black_stop = BLACK_STOP;

// Defaults from config.h -> used until a calibration is saved
static const unsigned char default_r[NUM_COLOURS] = REF_R;
static const unsigned char default_g[NUM_COLOURS] = REF_G;
static const unsigned char default_b[NUM_COLOURS] = REF_B;
static const unsigned char default_red_led[NUM_COLOURS] = REF_LR;
static const unsigned char default_green_led[NUM_COLOURS] = REF_LG;
static const unsigned char default_blue_led[NUM_COLOURS] = REF_LB;
static const unsigned int default_stop[NUM_COLOURS] = REF_STOP;

//Copy the config.h values into the references
static void load_defaults(void)
{
    unsigned char colour;

    for (colour = 0; colour < NUM_COLOURS; colour++)
    {
        ref_fingerprint[colour][0] = default_r[colour];
        ref_fingerprint[colour][1] = default_g[colour];
        ref_fingerprint[colour][2] = default_b[colour];
        ref_fingerprint[colour][3] = default_red_led[colour];
        ref_fingerprint[colour][4] = default_green_led[colour];
        ref_fingerprint[colour][5] = default_blue_led[colour];
        ref_stop[colour] = default_stop[colour];
    }
    black_threshold = BLACK_THRESHOLD;
    black_stop = BLACK_STOP;
}

//write a 16 bit number as 2 bytes (low then high), add both to the checksum, move the address on
static void write_uint(unsigned int *address, unsigned int value, unsigned char *checksum)
{
    unsigned char low = (unsigned char)(value & 0xFF);
    unsigned char high = (unsigned char)(value >> 8);

    ee_write(*address, low);
    ee_write(*address + 1, high);
    *checksum = (unsigned char)(*checksum + low + high);
    *address += 2;
}

// Read a 16 bit number saved by write_uint()
static unsigned int read_uint(unsigned int *address, unsigned char *checksum)
{
    unsigned char low = ee_read(*address);
    unsigned char high = ee_read(*address + 1);

    *checksum = (unsigned char)(*checksum + low + high);
    *address += 2;
    return ((unsigned int)high << 8) | low;
}

/***
 * Save every reference to EEPROM
***/
static void save(void)
{
    unsigned int address = EE_DATA_ADDR;
    unsigned char checksum = 0; // Checksum so all data bytes added up
    unsigned char colour, i;

    ee_write(EE_MAGIC_ADDR, 0xFF); // Not valid while saving

    for (colour = 0; colour < NUM_COLOURS; colour++)
    {
        for (i = 0; i < NUM_FEATURES; i++)
        {
            ee_write(address, ref_fingerprint[colour][i]);
            checksum = (unsigned char)(checksum + ref_fingerprint[colour][i]);
            address++;
        }
        write_uint(&address, ref_stop[colour], &checksum);
    }
    write_uint(&address, black_threshold, &checksum);
    write_uint(&address, black_stop, &checksum);

    ee_write(address, checksum); // Checksum
    ee_write(EE_MAGIC_ADDR, EE_MAGIC); // Valid now
}

/***
 * Power on -> load the saved calibration
***/
void colorcal_load(void)
{
    unsigned int address = EE_DATA_ADDR;
    unsigned char checksum = 0;
    unsigned char colour, i;

    if (ee_read(EE_MAGIC_ADDR) != EE_MAGIC) // Never calibrated (or wiped by programming, or old layout)
    {
        load_defaults();
        serial_send_string("colour refs: config.h (not calibrated)\r\n");
        return;
    }

    for (colour = 0; colour < NUM_COLOURS; colour++)
    {
        for (i = 0; i < NUM_FEATURES; i++)
        {
            ref_fingerprint[colour][i] = ee_read(address);
            checksum = (unsigned char)(checksum + ref_fingerprint[colour][i]);
            address++;
        }
        ref_stop[colour] = read_uint(&address, &checksum);
    }
    black_threshold = read_uint(&address, &checksum);
    black_stop = read_uint(&address, &checksum);

    if (ee_read(address) != checksum) // Data damaged
    {
        load_defaults();
        serial_send_string("colour refs: saved data bad -> config.h\r\n");
        return;
    }

    serial_send_string("colour refs: saved calibration\r\n");
}

/***
 * Start / stop measuring
 * Started by an RF3 tap then keeps taking readings
 * Stops when RF3 is held at the end of a reading (hold until RD7 goes off), or after CAL_MAX_READS
 * Gives back the average of every reading taken
***/
static void measure(RGBC *card, unsigned int *red_led_c, unsigned int *green_led_c, unsigned int *blue_led_c, unsigned int *reflection)
{
    RGBC reading; // One reading
    unsigned int reading_red_led, reading_green_led, reading_blue_led;
    unsigned long sum_c = 0, sum_r = 0, sum_g = 0, sum_b = 0;
    unsigned long sum_red_led = 0, sum_green_led = 0, sum_blue_led = 0, sum_reflection = 0;
    unsigned char readings = 0; // Readings taken

    LATDbits.LATD7 = 1; // RD7 on -> measuring, keep the card still
    serial_send_string("measuring (RF3 to stop) ");

    while (1)
    {
        color_read_signal(&reading, &reading_red_led, &reading_green_led, &reading_blue_led); // Baseline removed
        sum_c += reading.C; sum_r += reading.R; sum_g += reading.G; sum_b += reading.B;
        sum_red_led += reading_red_led; sum_green_led += reading_green_led; sum_blue_led += reading_blue_led;
        sum_reflection += color_reflect();
        readings++;
        serial_send_char('.'); // One dot per reading

        if (RF3_DOWN) {break;} // RF3 pressed -> stop
        if (readings >= CAL_MAX_READS) {serial_send_string(" max"); break;} // Safety -> stop by itself
    }

    LATDbits.LATD7 = 0; // RD7 off -> stopped, can let go
    while (RF3_DOWN) {} // Wait for RF3 to be let go
    __delay_ms(50); // Debounce

    serial_send_string(" "); serial_send_uint(readings); serial_send_string(" reads\r\n");

    card->C = (unsigned int)(sum_c / readings);
    card->R = (unsigned int)(sum_r / readings);
    card->G = (unsigned int)(sum_g / readings);
    card->B = (unsigned int)(sum_b / readings);
    *red_led_c = (unsigned int)(sum_red_led / readings);
    *green_led_c = (unsigned int)(sum_green_led / readings);
    *blue_led_c = (unsigned int)(sum_blue_led / readings);
    *reflection = (unsigned int)(sum_reflection / readings);
}

/***
 * MODE_COLOR_CAL
 * 1. Open space -> RF3 tap -> baseline
 * 2. Each card at 5 cm in COL_ order (red to white), then black:
 * RF3 tap = start measuring, RF3 held until RD7 off = stop + save, then next colour
 * RF3 hold while waiting = go back and redo the last one
 * 3. black_threshold worked out from black and the darkest card, black_stop = black's reflection -> everything saved to EEPROM
***/
void colorcal_run(void)
{
    RGBC card; // Averaged card reading
    unsigned int red_led_c, green_led_c, blue_led_c;
    unsigned int reflection; // Averaged reflection -> stop value
    unsigned int card_c[NUM_COLOURS]; // C of each card -> for black_threshold
    unsigned int black_card_c = 0; // C of black
    unsigned int darkest_card_c = 65535; // Smallest card C
    unsigned char cal_index = 0; // 0 to NUM_COLOURS - 1 = cards, NUM_COLOURS = black
    unsigned char event;
    unsigned char i;

    serial_send_string("COLOUR CALIBRATE\r\n");
    serial_send_string("open space, nothing in front -> RF3 tap\r\n");

    do {event = buttons_wait(0);} while (event != BTN_RF3_TAP); // Wait for RF3 tap only

    color_baseline(); // LED leak with nothing in front
    serial_send_string("baseline done\r\n");
    led_blip(1);

    while (cal_index <= NUM_COLOURS) // 8 cards then black
    {
        serial_send_string("next: "); serial_send_string(color_name(cal_index));
        serial_send_string(" at 5 cm -> RF3 tap to start (RF3 hold = redo last)\r\n");

        event = buttons_wait(0);

        if (event == BTN_RF3_HOLD) // Go back one
        {
            if (cal_index > 0) {cal_index--;}
            serial_send_string("redo\r\n");
            led_blip(2);
            continue;
        }

        if (event != BTN_RF3_TAP) {continue;} // Any other press ignored

        measure(&card, &red_led_c, &green_led_c, &blue_led_c, &reflection); // Runs until RF3 again

        serial_send_string(color_name(cal_index)); serial_send_string(": C ");
        serial_send_uint(card.C);
        serial_send_string("  stop "); serial_send_uint(reflection);

        if (cal_index < NUM_COLOURS) // A card -> fingerprint + stop value
        {
            color_fingerprint(&card, red_led_c, green_led_c, blue_led_c, ref_fingerprint[cal_index]);
            ref_stop[cal_index] = reflection;
            card_c[cal_index] = card.C;

            serial_send_string("  fp ");
            for (i = 0; i < NUM_FEATURES; i++) {serial_send_uint(ref_fingerprint[cal_index][i]); serial_send_char(' ');}
        }
        else // Black -> its C (for black_threshold) and its reflection at 5 cm (creep target)
        {
            black_card_c = card.C;
            black_stop = reflection;
        }

        serial_send_string("\r\n");
        led_blip(1); // Saved -> next one
        cal_index++;
    }

    // Black threshold -> halfway between black and the darkest card
    for (i = 0; i < NUM_COLOURS; i++)
    {
        if (card_c[i] < darkest_card_c) {darkest_card_c = card_c[i];}
    }

    if (darkest_card_c > black_card_c) {black_threshold = black_card_c + (darkest_card_c - black_card_c) / 2;}
    else
    {
        black_threshold = BLACK_THRESHOLD; // Black not darker than every card -> can't trust it
        serial_send_string("warning: black not darker than every card -> BLACK_THRESHOLD from config.h\r\n");
    }

    serial_send_string("black threshold "); serial_send_uint(black_threshold);
    serial_send_string("  black stop "); serial_send_uint(black_stop); serial_send_string("\r\n");

    save();
    serial_send_string("saved to EEPROM\r\n");
}