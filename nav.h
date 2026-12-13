#ifndef _nav_H
#define _nav_H

#include <xc.h>
#include "config.h"

/***
 * Move types -> what each entry in the move log is
***/
#define MOVE_FORWARD 0 // amount = timer ticks driven forward
#define MOVE_REVERSE_SQUARE 1 // amount not used
#define MOVE_LEFT 2 // amount = angle
#define MOVE_RIGHT 3 // amount = angle

void nav_run(void); // Drive card to card until white, then return home

#endif