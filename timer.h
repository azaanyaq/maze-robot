#ifndef _timer_H
#define _timer_H

#include <xc.h>
#include "config.h"

void timer_init(void); // Timer0 free running, 1 tick = 1.024 ms
void timer_reset(void); // Start counting from 0 again
unsigned int timer_ticks(void); // Ticks since the last timer_reset()
void timer_delay_ms(unsigned int ms); // Wait ms -> for times only known while running (__delay_ms needs a constant)

#endif