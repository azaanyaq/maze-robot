#include <xc.h>
#include "nav.h"
#include "color.h"
#include "colorcal.h"
#include "motor.h"
#include "serial.h"
#include "timer.h"

/***
 * Colour references (ref_fingerprint, ref_stop, black_threshold, black_stop) are in colorcal.c
***/

/***
 * One move the buggy made
***/
typedef struct
{
    unsigned char type; // MOVE_...
    unsigned int amount; // Ticks or angle
} Move;

/***
 * Move log -> every move on the way in (oldest first)
***/
static Move move_log[MAX_MOVES];
static unsigned char move_count = 0;

/***
 * 1 = last approach found something close, but dimmer than any card -> black
***/
static unsigned char dim_black = 0;

/***
 * Gap between two numbers, always positive
***/
static unsigned int gap(unsigned int first, unsigned int second)
{
    if (first > second) {return first - second;}
    return second - first;
}

/***
 * Add one move to the end of the log
***/
static void log_move(unsigned char type, unsigned int amount)
{
    if (move_count >= MAX_MOVES) {return;}

    move_log[move_count].type = type;
    move_log[move_count].amount = amount;
    move_count++;
}

/***
 * Take ticks off the last forward move
***/
static void shorten_last_forward(unsigned int ticks)
{
    Move *last_move;

    if (move_count == 0) {return;}

    last_move = &move_log[move_count - 1];
    if (last_move->type != MOVE_FORWARD) {return;}

    if (last_move->amount > ticks) {last_move->amount -= ticks;}
    else {last_move->amount = 0;} // Reversed further than it drove -> 0
}

/***
 * Do one move
***/
static void do_move(unsigned char type, unsigned int amount)
{
    if (type == MOVE_FORWARD)
    {
        timer_reset();
        motor_forward_smooth();
        while (timer_ticks() < amount) {} // Drive as long as on teh way in
        motor_gradual_stop(); // Smooth stop -> less wheel slip
        __delay_ms(SETTLE_MS);
    }

    else if (type == MOVE_REVERSE_SQUARE) {motor_reverse_square();}
    else if (type == MOVE_LEFT) {motor_turn_left(amount);}
    else if (type == MOVE_RIGHT) {motor_turn_right(amount);}
}

/***
 * Do one move and add it to the log
***/
static void do_and_log(unsigned char type, unsigned int amount)
{
    do_move(type, amount);
    log_move(type, amount);
}

/***
 * Closest reference colour from the 6 distance-free numbers
 * Prints the fingerprint for RealTerm: r g b LEDr LEDg LEDb
***/
static unsigned char nearest_colour(RGBC *card, unsigned int red_led_c, unsigned int green_led_c, unsigned int blue_led_c)
{
    unsigned char fingerprint[NUM_FEATURES]; // r g b LEDr LEDg LEDb
    unsigned int total_gap; // Total gap to one reference
    unsigned int best_gap = 65535; // Smallest gap so far -> starts at biggest possible
    unsigned char best_colour = COL_UNKNOWN; // Closest colour so far
    unsigned char i; // Fingerprint number
    unsigned char colour; // Reference colour being checked

    color_fingerprint(card, red_led_c, green_led_c, blue_led_c, fingerprint);

    for (i = 0; i < NUM_FEATURES; i++) {serial_send_uint(fingerprint[i]); serial_send_char(' ');} // Debug line for RealTerm
    serial_send_string("\r\n");

    for (colour = 0; colour < NUM_COLOURS; colour++) // Closest reference = smallest total gap over all 6
    {
        total_gap = 0;
        for (i = 0; i < NUM_FEATURES; i++) {total_gap += gap(fingerprint[i], ref_fingerprint[colour][i]);}

        if (total_gap < best_gap) {best_gap = total_gap; best_colour = colour;} // Closer -> keep it
    }

    return best_colour;
}

/***
 * Turn one close-up card reading into a colour
 * Too dark -> black wall -> COL_BLACK
***/
static unsigned char classify(RGBC *card, unsigned int red_led_c, unsigned int green_led_c, unsigned int blue_led_c)
{
    serial_send_uint(card->C); serial_send_string("  "); // Card signal size -> check against black_threshold

    if (card->C < black_threshold) {serial_send_string("too dark\r\n"); return COL_BLACK;} // Black wall, not a card

    return nearest_colour(card, red_led_c, green_led_c, blue_led_c);
}

/***
 * Quick guess from where the buggy is now (maybe still far away)
***/
static unsigned char guess_colour(void)
{
    RGBC card; // White LED reading
    unsigned int red_led_c, green_led_c, blue_led_c;
    unsigned char guess;

    color_read_signal(&card, &red_led_c, &green_led_c, &blue_led_c);

    serial_send_string("guess "); serial_send_uint(card.C); serial_send_string("  ");

    if (card.C < GUESS_MIN) {serial_send_string("black\r\n"); return COL_BLACK;} // Nothing comes back -> black wall

    guess = nearest_colour(&card, red_led_c, green_led_c, blue_led_c);
    serial_send_string("guess: "); serial_send_string(color_name(guess)); serial_send_string("\r\n");
    return guess;
}

/***
 * Read the card until the same colour comes up READS_NEEDED times in a row
***/
static unsigned char read_card(void)
{
    RGBC card; // White LED reading
    unsigned int red_led_c, green_led_c, blue_led_c;
    unsigned char read_colour; 
    unsigned char last_colour = COL_UNKNOWN; // Last read's colour
    unsigned char same_in_a_row = 0;
    unsigned char reads; // Reads done so far

    for (reads = 0; reads < MAX_READS; reads++)
    {
        color_read_signal(&card, &red_led_c, &green_led_c, &blue_led_c); // White + red / green / blue LED, baseline removed
        read_colour = classify(&card, red_led_c, green_led_c, blue_led_c);

        if (read_colour == last_colour) {same_in_a_row++;} // Same again
        else {same_in_a_row = 1; last_colour = read_colour;} // Different -> start counting again

        if (same_in_a_row >= READS_NEEDED) {return read_colour;}
    }
    return COL_UNKNOWN;
}

/***
 * One small step forward, then stop and let it settle
***/
static unsigned int creep(void)
{
    unsigned int creep_ticks; // Time moving

    timer_reset();
    motor_forward_smooth(); // Gentle start -> no jerk
    __delay_ms(CREEP_MS); // Short time at full DRIVE_POWER
    creep_ticks = timer_ticks();
    motor_gradual_stop(); // Gentle stop -> no twist from braking

    __delay_ms(100);
    return creep_ticks;
}

/***
 * Smallest stop value of all 8 cards -> the furthest away any card wants the buggy to stop
***/
static unsigned int lowest_stop(void)
{
    unsigned int lowest_card_stop = 65535;
    unsigned char colour;

    for (colour = 0; colour < NUM_COLOURS; colour++)
    {
        if (ref_stop[colour] < lowest_card_stop) {lowest_card_stop = ref_stop[colour];}
    }
    return lowest_card_stop;
}

/***
 * Creep forward until the reflection reaches target
 * Rise = this step's reflection as % of the last one -> tells distance
 * Safety stops (only once reflection is above WALL_SIGNAL)
 * Adds the time moved to *forward_ticks
 * Returns 1 = black found, 0 = normal
***/
static unsigned char creep_to(unsigned int target, unsigned int *forward_ticks, unsigned char check_dim)
{
    unsigned int reflection; // Reflection now
    unsigned int reflection_after_step; // Reflection after one creep step
    unsigned int rise; // This step's reflection as % of the last one
    unsigned int lowest_card_stop = lowest_stop(); // Darkest card's stop value
    unsigned int dim_limit = 0; // Below this when close -> black (0 = check off)
    unsigned char close_steps = 0; // Steps in a row rising fast
    unsigned char creep_steps; // Creep steps done so far
    unsigned char no_rise_steps = 0; // Steps in a row that didn't raise the reflection

    if (check_dim && black_stop < lowest_card_stop) {dim_limit = black_stop + (lowest_card_stop - black_stop) / 2;} // Halfway between black and the darkest card at 5 cm

    reflection = color_reflect(); // Measure while still

    for (creep_steps = 0; creep_steps < CREEP_MAX; creep_steps++)
    {
        if (reflection >= target) {break;} // As bright as this colour is at 5 cm -> close enough

        *forward_ticks += creep();
        reflection_after_step = color_reflect();
        serial_send_string("creep "); serial_send_uint(reflection_after_step);

        if (reflection >= RISE_MIN) // Big enough to trust the rise
        {
            rise = (unsigned int)(((unsigned long)reflection_after_step * 100) / reflection);
            serial_send_string("  rise "); serial_send_uint(rise);

            if (rise >= CLOSE_RISE) {close_steps++;} // Rising fast -> close
            else {close_steps = 0;}

            if (dim_limit > 0 && close_steps >= CLOSE_STEPS && reflection_after_step < dim_limit) // Close but too dim for any card
            {
                serial_send_string("\r\nclose but dim -> black\r\n");
                return 1;
            }
        }
        serial_send_string("\r\n");

        if (reflection > WALL_SIGNAL) // Real signal -> safety checks can be trusted
        {
            if ((unsigned long)reflection_after_step * 100 >= (unsigned long)reflection * CREEP_TOO_CLOSE)
            {
                serial_send_string("too close\r\n");
                break; // Huge jump from one step -> very close, whatever the colour
            }

            if (reflection_after_step <= reflection) {no_rise_steps++;} // Didn't get any brighter
            else {no_rise_steps = 0;}
            if (no_rise_steps >= CREEP_NO_RISE) {serial_send_string("blocked\r\n"); break;} // Not getting closer -> touching
        }

        reflection = reflection_after_step; // Compare the next step with this one
    }
    return 0;
}

/***
 * Shadow stop -> is theer really a wall, or did the buggy just drive into a darker part of the room
 * Takes up to SHADOW_CHECK_STEPS creep steps
 * Adds the time moved to *forward_ticks
***/
static unsigned char shadow_is_real(unsigned int *forward_ticks)
{
    unsigned int ambient_at_stop; // Room light where the shadow stop happened
    unsigned int reflection; // Reflection after one test step
    unsigned char steps; // Test steps done so far

    color_reflect(); // Fresh reading while still
    ambient_at_stop = color_ambient();

    for (steps = 0; steps < SHADOW_CHECK_STEPS; steps++)
    {
        *forward_ticks += creep();
        reflection = color_reflect();

        serial_send_string("check "); serial_send_uint(reflection); serial_send_char(' ');
        serial_send_uint(color_ambient()); serial_send_string("\r\n");

        if (reflection > WALL_SIGNAL) {return 1;} // Light bouncing back -> something there

        if ((unsigned long)color_ambient() * 100 < (unsigned long)ambient_at_stop * SHADOW_DEEPER)
        {
            return 1; // Getting darker the closer it gets -> real wall
        }
    }

    return 0; // No reflection, no darker -> no wall
}

/***
 * Stage 1: Drive until anything is in front -> keeps going as long as it takes
 * Stage 2: creep in two steps so every card is read from about the calibration distance
 * Forward time is logged as MOVE_FORWARD -> long drives are logged in bits and pieces so the timer never overflows
***/
static void drive_to_card(void)
{
    unsigned int reflection; // Reflection off whatever is in front
    unsigned int ambient_start = 0; // Room light in open space -> shadow is measured against this
    unsigned char first_check = 1; // 1 until the first reflection check is done
    unsigned char stopped_by_shadow; // 1 = stage 1 stopped because of a shadow
    unsigned char guess; // Guess at the card colour
    unsigned int forward_ticks = 0; // Time moving forward on this drive

    // Stage 1: approach (repeats if the stop turns out to be false)
    while (1)
    {
        stopped_by_shadow = 0;
        timer_reset();
        motor_forward_smooth();

        while (1)
        {
            if (timer_ticks() >= MAX_DRIVE_TICKS) // Timer nearly full -> log this piece, keep driving
            {
                log_move(MOVE_FORWARD, timer_ticks());
                timer_reset();
            }

            reflection = color_reflect(); // ~0.25 s
            if (first_check) {ambient_start = color_ambient(); first_check = 0;} // First check -> room light in open space

            serial_send_uint(reflection); serial_send_char(' '); // Watch it rise
            serial_send_uint(color_ambient()); serial_send_string("\r\n"); // Watch room light drop near a wall

            if (reflection > WALL_SIGNAL) {break;} // LED light bouncing back -> something ahead

            if (ambient_start > AMBIENT_MIN && (unsigned long)color_ambient() * 100 < (unsigned long)ambient_start * AMBIENT_DROP)
            {
                serial_send_string("shadow\r\n");
                stopped_by_shadow = 1;
                break; // Room light blocked -> maybe a wall ahead (catches black)
            }
        }

        forward_ticks += timer_ticks(); // Time up to the stop command -> replay stops the same way
        motor_gradual_stop(); // Smooth stop -> less wheel slip
        __delay_ms(SETTLE_MS);

        if (stopped_by_shadow) // Shadow stop -> test steps
        {
            if (shadow_is_real(&forward_ticks)) {break;} // Real wall -> go on to stage 2
            serial_send_string("false shadow -> keep driving\r\n");
            ambient_start = color_ambient(); // This darker light is the new "open space"
        }
        else // Reflection stop -> look again standing still
        {
            reflection = color_reflect();
            serial_send_string("confirm "); serial_send_uint(reflection); serial_send_string("\r\n");
            if (reflection > WALL_SIGNAL) {break;} // Still there -> real card
            serial_send_string("false reflection -> keep driving\r\n");
        }

        // Nothing really there -> log the drive so far, then drive on at normal speed
        log_move(MOVE_FORWARD, forward_ticks);
        forward_ticks = 0;
    }

    serial_send_string("found\r\n");

    // Stage 2: first guess from wherever it stopped
    dim_black = 0;
    guess = guess_colour();

    if (guess == COL_BLACK) // Looks black -> creep to black's 5 cm reflection (black check on), then check again closer up
    {
        dim_black = creep_to(black_stop, &forward_ticks, 1);
        if (!dim_black) {guess = guess_colour();}
    }

    if (!dim_black && guess != COL_BLACK) // A colour -> safe creep first, then guess again closer up
    {
        dim_black = creep_to(lowest_stop(), &forward_ticks, guess == COL_PINK); // Black check only if it looks pink
        if (!dim_black)
        {
            guess = guess_colour(); // Closer -> much more reliable guess
            if (guess != COL_BLACK) {dim_black = creep_to(ref_stop[guess], &forward_ticks, guess == COL_PINK);} // Rest of the way
        }
    }

    log_move(MOVE_FORWARD, forward_ticks); // Approach + creep as one drive

    serial_send_string("stop\r\n");
    __delay_ms(SETTLE_MS);
}

/***
 * Reverse BACKOFF_CM so the wheels are about half a square from the wall before turning
***/
static void back_off(void)
{
    timer_reset();
    motor_reverse();
    timer_delay_ms(BACKOFF_MS);
    motor_gradual_stop();
    shorten_last_forward(timer_ticks()); // Reversing undid this much of the drive

    __delay_ms(SETTLE_MS);
}

/***
 * Do the respective move for each colour and log it
 * Black wall / can't tell -> same as red (right 90)
***/
static void do_instruction(unsigned char card_colour)
{
    if (card_colour == COL_RED) {do_and_log(MOVE_RIGHT, 90);} // Right 90

    else if (card_colour == COL_GREEN) {do_and_log(MOVE_LEFT, 90);} // Left 90
    
    else if (card_colour == COL_BLUE) {do_and_log(MOVE_RIGHT, 180);} // Turn 180

    else if (card_colour == COL_YELLOW) // Back 1 square, right 90
    {
        do_and_log(MOVE_REVERSE_SQUARE, 0);
        do_and_log(MOVE_RIGHT, 90);
    }

    else if (card_colour == COL_PINK) // Back 1 square, left 90
    {
        do_and_log(MOVE_REVERSE_SQUARE, 0);
        do_and_log(MOVE_LEFT, 90);
    }

    else if (card_colour == COL_ORANGE) {do_and_log(MOVE_RIGHT, 135);} // Right 135
    
    else if (card_colour == COL_LIGHT_BLUE) {do_and_log(MOVE_LEFT, 135);} // Left 135

    else {do_and_log(MOVE_RIGHT, 90);} // Black wall / can't tell -> same as red, keep exploring
}

/***
 * Go back to the start by undoing the move log
 * Turn 180 first -> then every move from newest to oldest with left and right swapped
***/
static void return_home(void)
{
    unsigned char move_number = move_count; // Works back from the newest move
    unsigned char type; // Move type to do

    serial_send_string("home\r\n");
    motor_turn_right(180); // Face back the way it came

    while (move_number > 0)
    {
        move_number--;
        type = move_log[move_number].type;

        if (type == MOVE_LEFT) {type = MOVE_RIGHT;} // Mirror the turn
        else if (type == MOVE_RIGHT) {type = MOVE_LEFT;}

        do_move(type, move_log[move_number].amount);
    }

    move_count = 0; // Log empty -> ready for the next run
}

/***
 * Drive card to card until white, then return home
***/
void nav_run(void)
{
    unsigned char card_colour; // Colour of the card in front

    move_count = 0; // Fresh log for this run

    serial_send_string("baseline\r\n");
    color_baseline(); // LED leak with nothing in front

    while (1)
    {
        motor_set_battery(); // Stopped -> read battery, correct motor power for the next moves

        if (move_count > MAX_MOVES - 3) {serial_send_string("log full\r\n"); break;} // No room for another card's 3 moves -> go home

        drive_to_card(); // Drives until it finds something, creeps to the right distance

        if (dim_black) {card_colour = COL_BLACK;} // Already known from the creep -> no need to read (sheen would say pink)
        else {card_colour = read_card();}

        back_off(); // Wheels to the middle of the square -> room for any turn, the 180 home too

        serial_send_string("card: "); serial_send_string(color_name(card_colour)); serial_send_string("\r\n");

        if (card_colour == COL_WHITE) {break;} // End of maze -> go home

        do_instruction(card_colour); // Black / unknown -> right 90 like red
    }

    motor_set_battery();
    return_home();

    motor_immediate_stop();
    color_led(0); // LED off = finished
}