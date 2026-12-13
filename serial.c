#include <xc.h>
#include "serial.h"

// USART4 -> pins RC0 (TX) and RC1 (RX) go to the USB chip, 19200 baud SAME AS OUR LAB 5 CALCS
void serial_init(void)
{
    TRISCbits.TRISC0 = 0; // TX pin is an output
    TRISCbits.TRISC1 = 1; // RX pin is an input (port C has no ANSEL on this chip -> already digital)
    RC0PPS = 0x12; // EUSART4 TX to pin RC0
    RX4PPS = 0x11; // EUSART4 RX from pin RC1

    BAUD4CONbits.BRG16 = 0; // 8 bit baud rate generator
    TX4STAbits.BRGH = 0; // Low speed mode
    SP4BRGL = 51; // 64MHz / (64 x (51 + 1)) = 19231 -> 19200 baud
    SP4BRGH = 0;

    RC4STAbits.CREN = 1; // Turn on receiving
    TX4STAbits.TXEN = 1; // Turn on sending
    RC4STAbits.SPEN = 1; // Turn on the serial port
}

// Wait until the last character has gone, then send this one
void serial_send_char(char character)
{
    while (!PIR4bits.TX4IF) {}
    TX4REG = character;
}

// Send each character until the end of the text
void serial_send_string(const char *text)
{
    while (*text != 0)
    {
        serial_send_char(*text);
        text++;
    }
}

// Turn a number into text digits and send them (e.g. 305 -> '3' '0' '5')
void serial_send_uint(unsigned int number)
{
    char digits[5]; // Biggest number 65535 has 5 digits
    unsigned char digit_count = 0;

    if (number == 0) {serial_send_char('0'); return;}

    while (number > 0) // Peel off digits from the right: 305 -> 5, 0, 3
    {
        digits[digit_count] = (char)('0' + number % 10);
        number = number / 10;
        digit_count++;
    }
    while (digit_count > 0) // Send them back in the right order: 3, 0, 5
    {
        digit_count--;
        serial_send_char(digits[digit_count]);
    }
}