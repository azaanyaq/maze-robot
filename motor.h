#ifndef _motor_H
#define _motor_H

#include <xc.h>
#include "config.h"

#define PWM_PERIOD 99 // Timer2 period reg -> 10kHz PWM

void motor_init(void);

void motor_reverse(void); // Quick start then back off
void motor_forward_smooth(void); // Drive start (DRIVE_RAMP_DELAY_MS) then long drives

void motor_gradual_stop(void); // Ramps down at the same speed it ramped up
void motor_immediate_stop(void);
void motor_set_battery(void);

void motor_turn_left(unsigned int angle);
void motor_turn_right(unsigned int angle);
void motor_reverse_square(void);

// 45 step times in ms, start at the TURN_..._45_MS values in config.h, changed by RF3 while running
extern unsigned int turn_left_45_ms;
extern unsigned int turn_right_45_ms;

#endif