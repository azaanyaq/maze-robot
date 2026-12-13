#include <xc.h>
#include "eeprom.h"

//We are implementing EEPROM memory to store permanently data for colour and turning

// Read one byte from data EEPROM
unsigned char ee_read(unsigned int address)
{
    NVMADRL = (unsigned char)(address & 0xFF); // Address low byte
    NVMADRH = (unsigned char)(address >> 8); // Address high byte
    NVMCON1bits.NVMREG = 0b00; // 00 = data EEPROM (not program memory)
    NVMCON1bits.RD = 1; // Start the read -> data ready straight away
    return NVMDAT;
}

// Writing sequence to EEPROM Memory
// Write one byte to data EEPROM
// Unlock sequence 0x55 then 0xAA must happen with nothing in between -> interrupts off for those lines
// Each byte can be rewritten ~100,000 times -> skip the write if the value is already there
void ee_write(unsigned int address, unsigned char value)
{
    unsigned char interrupts_were_on = INTCONbits.GIE; // Remember so we can put it back

    if (ee_read(address) == value) {return;} // Already saved -> no wear

    NVMADRL = (unsigned char)(address & 0xFF);
    NVMADRH = (unsigned char)(address >> 8);
    NVMDAT = value; // Byte to write
    NVMCON1bits.NVMREG = 0b00; // Data EEPROM
    NVMCON1bits.WREN = 1; // Allow writes

    INTCONbits.GIE = 0; // Nothing may interrupt the unlock sequence
    NVMCON2 = 0x55; // Unlock step 1
    NVMCON2 = 0xAA; // Unlock step 2
    NVMCON1bits.WR = 1; // Start the write
    INTCONbits.GIE = interrupts_were_on;

    while (NVMCON1bits.WR) {} // Wait until finished (~4 ms)
    NVMCON1bits.WREN = 0; // Block writes again -> safety
}