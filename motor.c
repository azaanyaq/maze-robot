#include <xc.h>
#include "motor.h"
#include "battery.h"
#include "timer.h"

/***
 * Motor structure
 * Each motor knows its power, direction, brake mode, trim and which CCP duty registers drive it
***/
typedef struct {
    unsigned char power; // 0 to 100
    unsigned char direction; // 1 = forward, 0 = reverse
    unsigned char brake_mode; // 1 = brake (short decay), 0 = coast
    unsigned char pwm_period; // Timer2 period value
    unsigned char trim; // % of power this motor gets (100 = full) -> faster wheel slowed so the buggy drives straight
    volatile unsigned char *pos_duty_high; // Duty register for motor +ve side (top 8 bits)
    volatile unsigned char *pos_duty_low; // Duty register for motor +ve side (bottom 2 bits in bits 7:6)
    volatile unsigned char *neg_duty_high; // Duty register for motor -ve side (top 8 bits)
    volatile unsigned char *neg_duty_low; // Duty register for motor -ve side (bottom 2 bits in bits 7:6)
} DC_motor;

static DC_motor motor_left; 
static DC_motor motor_right;

static unsigned char battery_correction = 100; // % to scale motor power by for battery level (100 = no change)
static unsigned char current_ramp_ms = RAMP_DELAY_MS; // ms per 1% power step for the current move our gradual stop uses the same

// 45 step times used by motor_turn_left / motor_turn_right (loaded from EEPROM by the code in turncal)
unsigned int turn_left_45_ms = TURN_LEFT_45_MS;
unsigned int turn_right_45_ms = TURN_RIGHT_45_MS;

/***
 * Write a 10 bit duty to one CCP -> left aligned: top 8 bits in high byte, bottom 2 bits in bits 7:6 of low byte
***/
static void write_duty(volatile unsigned char *duty_high, volatile unsigned char *duty_low, unsigned int duty)
{
    *duty_high = (unsigned char)(duty >> 2);
    *duty_low = (unsigned char)((duty & 0x03) << 6);
}

/***
 * Write one motor's power / direction to its CCP duty registers
 * Duty is scaled by battery_correction -> same motor voltage at any battery level, then by the motor's trim (faster wheel slowed so the buggy drives straight)
***/
static void set_motor_pwm(DC_motor *motor)
{
    unsigned int full_duty = (unsigned int)motor->pwm_period * 4; // Full scale in 10 bit counts
    unsigned long duty; // 10 bit duty
    unsigned int pos_duty, neg_duty;

    duty = (((unsigned int)motor->power * motor->pwm_period) / 100) * 4UL; // Power % -> duty (same as before, x4 for 10 bit)
    duty = (duty * battery_correction) / 100; // Correct for battery level
    duty = (duty * motor->trim) / 100; // Trim -> slow this wheel a little if it's the faster one

    if (duty > full_duty) {duty = full_duty;} // Can't go above 100% -> battery too low to fully correct

    if (motor->brake_mode) // If braking
    {
        pos_duty = full_duty - (unsigned int)duty; // Inverted PWM duty
        neg_duty = full_duty; // Other side high all the time
    } 
    else 
    {
        pos_duty = 0; // Other side low all the time
        neg_duty = (unsigned int)duty; // Normal PWM duty
    }

    if (motor->direction) // If moving forward
    {
        write_duty(motor->pos_duty_high, motor->pos_duty_low, pos_duty);
        write_duty(motor->neg_duty_high, motor->neg_duty_low, neg_duty);
    } 
    else // If reversing
    {
        // Swap sides to reverse direction
        write_duty(motor->pos_duty_high, motor->pos_duty_low, neg_duty);
        write_duty(motor->neg_duty_high, motor->neg_duty_low, pos_duty);
    }
}

/***
 * Ramp both motors together (up or down) at 1% increments to the target power
 * current_ramp_ms per step -> set by start_motion() for each move
***/
static void ramp_motors(unsigned char target_power)
{
    while (motor_left.power != target_power || motor_right.power != target_power) 
    {
        if (motor_left.power < target_power) {motor_left.power++;}
        else if (motor_left.power > target_power) {motor_left.power--;}

        if (motor_right.power < target_power) {motor_right.power++;}
        else if (motor_right.power > target_power) {motor_right.power--;}

        set_motor_pwm(&motor_left);
        set_motor_pwm(&motor_right);

        timer_delay_ms(current_ramp_ms); // Delay between each 1% increment
    }
}

/***
 * Set the direction of each motor and ramp up to power
 * straight = 1 -> forward / reverse -> LEFT_DRIVE_TRIM / RIGHT_DRIVE_TRIM used
 * straight = 0 -> spin -> no trim (turns have their own calibration)
 * ramp_ms = ms per 1% power step for this move (the gradual stop after it uses the same)
***/
static void start_motion(unsigned char left_direction, unsigned char right_direction, unsigned char power, unsigned char straight, unsigned char ramp_ms)
{
    if (motor_left.direction != left_direction || motor_right.direction != right_direction) 
    {
        motor_gradual_stop(); // Never flip direction while spinning
    }

    if (straight) // Driving straight -> each wheel its own %
    {
        motor_left.trim = LEFT_DRIVE_TRIM;
        motor_right.trim = RIGHT_DRIVE_TRIM;
    }
    else // Spinning -> no trim
    {
        motor_left.trim = 100;
        motor_right.trim = 100;
    }

    current_ramp_ms = ramp_ms; // This move's ramp speed

    // Sets direction and ramps up to power
    motor_left.direction = left_direction;
    motor_right.direction = right_direction;
    ramp_motors(power);
}

/***
 * Setup Timer2 + CCP1-4 for 10kHz PWM and initialise both motors
***/
void motor_init(void)
{
    // PWM pins as outputs, start low
    TRISEbits.TRISE2 = 0;
    TRISEbits.TRISE4 = 0;
    TRISCbits.TRISC7 = 0;
    TRISGbits.TRISG6 = 0;
    LATEbits.LATE2 = 0;
    LATEbits.LATE4 = 0;
    LATCbits.LATC7 = 0;
    LATGbits.LATG6 = 0;

    // Map CCP modules to the motor pins
    RE2PPS = 0x05;  // CCP1 on RE2
    RE4PPS = 0x06;  // CCP2 on RE4
    RC7PPS = 0x07;  // CCP3 on RC7
    RG6PPS = 0x08;  // CCP4 on RG6

    // Timer2: Fosc/4, 1:16 prescaler, free running
    // Tpwm*(Fosc/4)/prescaler - 1 = 0.0001*16MHz/16 - 1 = 99 -> 10kHz
    T2CONbits.CKPS = 0b100;
    T2HLTbits.MODE = 0b00000;
    T2CLKCONbits.CS = 0b0001;
    T2PR = PWM_PERIOD;
    T2CONbits.ON = 1;

    // Start with 0 duty
    CCPR1H = 0; CCPR1L = 0;
    CCPR2H = 0; CCPR2L = 0;
    CCPR3H = 0; CCPR3L = 0;
    CCPR4H = 0; CCPR4L = 0;

    // All CCPs use Timer2
    CCPTMRS0bits.C1TSEL = 0;
    CCPTMRS0bits.C2TSEL = 0;
    CCPTMRS0bits.C3TSEL = 0;
    CCPTMRS0bits.C4TSEL = 0;

    // Left aligned (10 bit: high byte + bits 7:6 of low byte) / PWM mode / Enable
    CCP1CONbits.FMT = 1; CCP1CONbits.CCP1MODE = 0b1100; CCP1CONbits.EN = 1;
    CCP2CONbits.FMT = 1; CCP2CONbits.CCP2MODE = 0b1100; CCP2CONbits.EN = 1;
    CCP3CONbits.FMT = 1; CCP3CONbits.CCP3MODE = 0b1100; CCP3CONbits.EN = 1;
    CCP4CONbits.FMT = 1; CCP4CONbits.CCP4MODE = 0b1100; CCP4CONbits.EN = 1;

    // Motor structs - Stopped, Forward, Brake mode, no trim
    motor_left.power = 0;
    motor_left.direction = 1;
    motor_left.brake_mode = 1;
    motor_left.pwm_period = PWM_PERIOD;
    motor_left.trim = 100;
    motor_left.pos_duty_high = &CCPR2H;
    motor_left.pos_duty_low = &CCPR2L;
    motor_left.neg_duty_high = &CCPR1H;
    motor_left.neg_duty_low = &CCPR1L;

    motor_right.power = 0;
    motor_right.direction = 1;
    motor_right.brake_mode = 1;
    motor_right.pwm_period = PWM_PERIOD;
    motor_right.trim = 100;
    motor_right.pos_duty_high = &CCPR4H;
    motor_right.pos_duty_low = &CCPR4L;
    motor_right.neg_duty_high = &CCPR3H;
    motor_right.neg_duty_low = &CCPR3L;

    set_motor_pwm(&motor_left);
    set_motor_pwm(&motor_right);
}

/***
 * Start-motion functions
***/
void motor_reverse(void) {start_motion(0, 0, DRIVE_POWER, 1, RAMP_DELAY_MS);} // Straight, quick start -> back off
void motor_forward_smooth(void) {start_motion(1, 1, DRIVE_POWER, 1, DRIVE_RAMP_DELAY_MS);} // Straight, drive start -> long drives
static void motor_reverse_smooth(void) {start_motion(0, 0, DRIVE_POWER, 1, DRIVE_RAMP_DELAY_MS);} // Straight, drive start -> reverse 1 square
static void motor_spin_left(void) {start_motion(0, 1, TURN_POWER, 0, RAMP_DELAY_MS);} // Left back, right forward -> no trim
static void motor_spin_right(void) {start_motion(1, 0, TURN_POWER, 0, RAMP_DELAY_MS);} // Left forward, right back -> no trim

/***
 * Gradual stop -> same ramp speed as the start of this move
***/
void motor_gradual_stop(void)
{
    ramp_motors(0);
}

/***
 * Immediate stop -> power = 0
***/
void motor_immediate_stop(void)
{
    motor_left.power = 0;
    motor_right.power = 0;
    set_motor_pwm(&motor_left);
    set_motor_pwm(&motor_right);
}

/***
 * Read the battery and work out the correction for motor power
 * Weaker battery than BATTERY_REF -> correction above 100%
***/
void motor_set_battery(void)
{
    unsigned int battery_now = battery_read(); // Averaged battery reading
    unsigned long correction; // Temp long variable for calculations

    battery_check(battery_now); // RH3 LED on if low

    if (BATTERY_COMP == 0 || battery_now == 0) {battery_correction = 100; return;} // Off or bad reading -> no correction

    // Weaker battery RESULTS IN bigger % !
    correction = ((unsigned long)BATTERY_REF * 100) / battery_now;
    if (correction > 255) {correction = 255;} // Fit in unsigned char

    battery_correction = (unsigned char)correction;
}

/***
 * Timed motor moves
***/

// Turn made of 45 degree steps -> 90 = 2 steps, 135 = 3, 180 = 4
// Each step: ramp up / hold step_ms / ramp down / pause
static void turn_45_steps(unsigned char spin_left, unsigned int step_ms, unsigned int angle)
{
    unsigned char steps = (unsigned char)(angle / 45); // Number of 45 degree steps
    unsigned char i;

    if (angle == 0 || angle % 45 != 0) {return;} // Unknown angle -> do nothing

    for (i = 0; i < steps; i++)
    {
        if (spin_left) {motor_spin_left();}
        else {motor_spin_right();}

        timer_delay_ms(step_ms);
        motor_gradual_stop();
        __delay_ms(TURN_STEP_PAUSE_MS); // Buggy fully still before next step
    }

    __delay_ms(SETTLE_MS);
}

void motor_turn_left(unsigned int angle) {turn_45_steps(1, turn_left_45_ms, angle);} // 1 = Left
void motor_turn_right(unsigned int angle) {turn_45_steps(0, turn_right_45_ms, angle);} // 0 = Right

void motor_reverse_square(void) // Reverses by 1 maze square -> smooth start and stop
{
    motor_reverse_smooth();
    __delay_ms(REVERSE_SQUARE_MS);
    motor_gradual_stop();
    __delay_ms(SETTLE_MS);
}