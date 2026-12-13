#include <xc.h>
#include "turncal.h"
#include "motor.h"
#include "serial.h"
#include "eeprom.h"

// Using EEPROM layout
// Noting Addresses for where everything sits in EEPROM Memroy
// 200 = EE_TURN_MAGIC (written last -> half-finished saves are ignored)
// 201, 202 = left 45 time (low, high)
// 203, 204 = right 45 time (low, high)
// 205 = checksum (the 4 bytes above added up)
#define TURN_MAGIC_ADDR 200
#define TURN_DATA_ADDR 201

// end the current 45 step times to RealTerm
void turncal_print(void)
{
    serial_send_string("L45 "); serial_send_uint(turn_left_45_ms);
    serial_send_string(" ms  R45 "); serial_send_uint(turn_right_45_ms);
    serial_send_string(" ms\r\n");
}

// Marker cleared first, written last so if there is a power cut mid-save leaves it invalid, not half-wrong
void turncal_save(void)
{
    unsigned char left_low = (unsigned char)(turn_left_45_ms & 0xFF);
    unsigned char left_high = (unsigned char)(turn_left_45_ms >> 8);
    unsigned char right_low = (unsigned char)(turn_right_45_ms & 0xFF);
    unsigned char right_high = (unsigned char)(turn_right_45_ms >> 8);
    unsigned char checksum = (unsigned char)(left_low + left_high + right_low + right_high); // Checksum

    ee_write(TURN_MAGIC_ADDR, 0xFF); // Not valid while saving
    ee_write(TURN_DATA_ADDR, left_low);
    ee_write(TURN_DATA_ADDR + 1, left_high);
    ee_write(TURN_DATA_ADDR + 2, right_low);
    ee_write(TURN_DATA_ADDR + 3, right_high);
    ee_write(TURN_DATA_ADDR + 4, checksum);
    ee_write(TURN_MAGIC_ADDR, EE_TURN_MAGIC); // Valid now
}

// Power on -> load the saved turn times
// Nothing saved, checksum wrong or a time of 0 -> keep the config.h values (already in turn_left_45_ms / turn_right_45_ms)
void turncal_load(void)
{
    unsigned char left_low, left_high, right_low, right_high, checksum;
    unsigned int left_ms, right_ms;

    if (ee_read(TURN_MAGIC_ADDR) != EE_TURN_MAGIC) // Never saved (or wiped by programming)
    {
        serial_send_string("turns: config.h  ");
        turncal_print();
        return;
    }

    left_low = ee_read(TURN_DATA_ADDR);
    left_high = ee_read(TURN_DATA_ADDR + 1);
    right_low = ee_read(TURN_DATA_ADDR + 2);
    right_high = ee_read(TURN_DATA_ADDR + 3);
    checksum = ee_read(TURN_DATA_ADDR + 4);

    left_ms = ((unsigned int)left_high << 8) | left_low;
    right_ms = ((unsigned int)right_high << 8) | right_low;

    if (checksum != (unsigned char)(left_low + left_high + right_low + right_high) || left_ms == 0 || right_ms == 0) // Damaged
    {
        serial_send_string("turns: saved data bad -> config.h  ");
        turncal_print();
        return;
    }

    turn_left_45_ms = left_ms;
    turn_right_45_ms = right_ms;

    serial_send_string("turns: saved  ");
    turncal_print();
}

/***
 * Change one side's 45 step time by CAL_STEP_MS
 * longer = 1 -> longer turn, 0 -> shorter turn (never below 0)
 * Saved to EEPROM straight away -> kept after reset / power off
***/
void turncal_adjust(unsigned char side, unsigned char longer)
{
    unsigned int *step_ms; // The time being changed

    if (side == TURN_L45) {step_ms = &turn_left_45_ms;}
    else {step_ms = &turn_right_45_ms;}

    if (longer) {*step_ms += CAL_STEP_MS;}
    else if (*step_ms >= CAL_STEP_MS) {*step_ms -= CAL_STEP_MS;}

    turncal_save(); // Kept from now on
    turncal_print(); // e.g. "L45 104 ms  R45 98 ms"
}