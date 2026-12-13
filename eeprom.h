#ifndef _eeprom_H
#define _eeprom_H

#include <xc.h>
#include "config.h"

// Data EEPROM means 1024 bytes inside the PIC that keep their value with the power off
// NOte Addresses 0 to 1023, one byte (0 - 255) per address
// Called ee_ not eeprom_ -> XC8 already has old eeprom_read / eeprom_write macros that clash
unsigned char ee_read(unsigned int address); // Read one byte
void ee_write(unsigned int address, unsigned char value); // Write one byte (~4 ms), skips it if already the same

#endif