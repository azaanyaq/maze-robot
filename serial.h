#ifndef _serial_H
#define _serial_H

#include <xc.h>
#include "config.h"

void serial_init(void); // Set up USART4 at 19200 baud
void serial_send_char(char character); // Send one character
void serial_send_string(const char *text); // Send text
void serial_send_uint(unsigned int number); // Send a number as text

#endif