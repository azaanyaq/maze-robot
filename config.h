#ifndef _config_H
#define _config_H

// All tuning parameters in one place
// Only values changed while tuning go here - This is to make life easier
// NOTE Powers are out of 100, times are in ms

// CLOCK
#define _XTAL_FREQ 64000000 // Note intrinsic _delay function is 62.5ns at 64,000,000Hz

/***
 * Modes -> picked with the buttons, no re-programming
 * Hold RF2 + RF3 together 1 s, let go -> do it 1 / 2 / 3 / 4 times -> that mode
***/
#define MODE_CALIBRATE 1 // RF3 tap / hold -> turn longer / shorter, RF2 tap -> test 180, RF2 hold -> swap side
#define MODE_COLOR_RAW 2 // Prints colour readings to the PC
#define MODE_NAV 3 // RF2 tap -> drives the maze card to card, home at white
#define MODE_COLOR_CAL 4 // Open space + every card at 5 cm with RF3 -> saved to EEPROM, then nav
#define DEFAULT_MODE MODE_NAV // Mode at power on

// Buttons (RF2, RF3) and RD7 LED
#define BUTTON_HOLD_MS 1000 // Pressed this long or more -> hold, shorter -> tap
#define MODE_GAP_MS 2000 // No new RF2 + RF3 hold for this long -> mode picked
#define LED_FLASH_MS 400 // Slow flash on / off time -> mode number, calibrate side
#define LED_BLIP_MS 100 // Quick blip on / off time -> RF3 tap / hold

// Motor Power + Timing
#define DRIVE_POWER 20 // Power for driving forward / reverse -> low so it stops before the wall
#define TURN_POWER 30 // Power for spinning on the spot -> lower = slower, easier to control
#define RAMP_DELAY_MS 2 // Delay per 1% power step -> short ramps so the turn time controls most of the turn
#define DRIVE_RAMP_DELAY_MS 1 // Delay per 1% power step on long straight drives -> slow start / stop, less wheel slip (20 power = 80 ms)
#define SETTLE_MS 300 // Pause after each timed move so the buggy settles

// Drive straight -> % of DRIVE_POWER each wheel gets (100 = full), only for forward / reverse, not spins
#define LEFT_DRIVE_TRIM 94 // Veers RIGHT -> lower this (left wheel faster)
#define RIGHT_DRIVE_TRIM 95 // Veers LEFT -> lower this (right wheel faster), keep the other one at 100

/***
 * Turn times
 * Every turn is made of 45 degree steps -> 90 = 2, 135 = 3, 180 = 4
 * Left and right have their own 45 time -> motors aren't matched
 * Tuned with MODE_CALIBRATE and saved in EEPROM -> these are only used before the first calibration
***/
#define TURN_LEFT_45_MS 100 // Default time for one left 45 degree step
#define TURN_RIGHT_45_MS 100 // Default time for one right 45 degree step
#define TURN_STEP_PAUSE_MS 100 // Pause between 45 degree steps , it ensures the buggy fully still before the next one
#define REVERSE_SQUARE_MS 2200 // Time held at DRIVE_POWER to reverse one maze square so measure: new = 500 x 40 / cm it actually went

/***
 * Battery
 * Single cell LiPo: 4.2V full / 3.7V nominal
 * Readings are raw 12 bit ADC counts -> counts = battery volts x 413.6
***/
#define BATTERY_COMP 1 // 1 = Correct motor power for battery level, 0 = off (normal duty)
#define BATTERY_REF 1737 // 4.2V -> motor powers tuned for a fully charged cell
#define BATTERY_LOW 1324 // 3.2V -> RH3 on, battery low so charge now

// Calibration (RF3 button)
#define CAL_STEP_MS 1 // Change to each 45 step per RF3 press (ms) -> 180 changes by 4x this

/***
 * Colour calibration (MODE_COLOR_CAL)
 * RF3 tap = start measuring, RF3 held until RD7 goes off = stop -> average of every reading taken
***/
#define CAL_MAX_READS 30 // Safety -> stops by itself after this many readings (~30 s) if RF3 is never pressed
#define EE_MAGIC 0xC6 // Marks saved calibration as valid -> change this number if the saved layout ever changes

// Colour reference DEFAULTS so only used when there is no saved calibration in EEPROM (never calibrated, or wiped by re-programming)
// NOT IN USE AFTER CALLIBRATION
#define REF_R {74, 23, 25, 58, 52, 74, 42, 46} // r = R x 100 / C (white LED)
#define REF_G {10, 50, 39, 31, 30, 19, 38, 35} // g = G x 100 / C
#define REF_B {15, 27, 41, 20, 24, 17, 28, 26} // b = B x 100 / C
#define REF_LR {87, 19, 24, 55, 50, 74, 38, 44} // LEDr = C (red LED only) x 100 / C
#define REF_LG {15, 71, 49, 40, 40, 23, 49, 46} // LEDg = C (green LED only) x 100 / C
#define REF_LB {2, 8, 25, 3, 8, 2, 11, 10} // LEDb = C (blue LED only) x 100 / C

// Respectively red green blue yellow pink orange lightblue white
#define REF_STOP {3000, 3000, 3000, 3000,  3000, 3000,  3000, 3000} // Reflection at 5 cm -> creep until this

/***
 * Colour sensor
 * Baseline = LED light leaking straight into the sensor (measured with nothing in front) -> subtracted from everything
***/
#define GAIN_DRIVE 0x02 // 16x for the quick reflection reading (LED on - off)
#define GAIN_READ 0x02 // 16x when reading the colour -> small card signal becomes big numbers (max 21504)
#define LED_SETTLE_MS 120 // Wait after switching the colour click LED (over 2 readings of ~50 ms)

/***
 * Maze
 * Buggy spins about its wheels -> wheels should be half a square (20 cm) from the wall when turning
***/
#define SQUARE_CM 40 // One maze square
#define BACKOFF_CM 6 // Reverse this far after reading a card -> 20 - stop gap - sensor to wheel distance (min 1)
#define BACKOFF_MS ((unsigned int)((unsigned long)REVERSE_SQUARE_MS * BACKOFF_CM / SQUARE_CM)) // Worked out from REVERSE_SQUARE_MS

// Card detection (nav)
#define WALL_SIGNAL 80 // Approach: stop when reflection passes this -> low so darker cards (red) are noticed early, creep does the rest (open space = 0)
#define AMBIENT_DROP 60 // Approach: also stop when room light (LED off) falls below 60% of the drive start -> wall shadow, catches black
#define AMBIENT_MIN 50 // Room light at the drive start below this -> too dark to trust, shadow check off
#define GUESS_MIN 20 // First guess: card signal C below this -> nothing coming back -> black
#define BLACK_THRESHOLD 1500 // DEFAULT black threshold -> calibration works out its own (halfway between black and the darkest card)
#define BLACK_STOP 300 // DEFAULT reflection off black at 5 cm -> calibration measures the real one
#define MAX_DRIVE_TICKS 60000 // ~61 s of driving -> logged as one piece, timer restarts (16 bit timer overflows at ~67 s)
#define READS_NEEDED 3 // Same colour this many times in a row -> card colour decided
#define MAX_READS 8 // Still no agreement after this many reads -> unknown -> treated like black

/***
 * Creep (after the approach stop)
 * Guess the colour first, then creep until the reflection reaches that colour's stop value
***/
#define CREEP_MS 50 // Time at full DRIVE_POWER per creep step (plus smooth ramp up / down) -> bigger = bigger steps
#define CREEP_TOO_CLOSE 600 // Safety: one step raises reflection to 170% or more -> about 4 cm away, stop whatever the colour
#define CREEP_NO_RISE 2 // This many steps in a row with no rise -> blocked (touching), stop creeping
#define CREEP_MAX 20 // Most creep steps allowed -> safety
#define SHADOW_CHECK_STEPS 6 // Shadow stop -> test steps to see if a wall is really there (no reflection + no darker = false shadow, drive on)
#define SHADOW_DEEPER 85 // Real wall if room light drops below 85% of the shadow-stop value during the test steps

/***
 * Black by distance (sheen makes black look pink)
 * Rise = reflection after a creep step as % of before -> big rise = close, whatever the colour
 * Close but dimmer than halfway between black_stop and the darkest card's stop -> black
***/
#define RISE_MIN 10 // Reflection below this -> too small to trust the rise (noise)
#define CLOSE_RISE 130 // One step raises the reflection to this % or more -> close (tune from the "rise" numbers at ~5 cm)
#define CLOSE_STEPS 2 // This many fast-rising steps in a row -> close (1 alone could be noise)

// return home
#define MAX_MOVES 60 // Moves remembered on the way in -> each card uses up to 3

#endif