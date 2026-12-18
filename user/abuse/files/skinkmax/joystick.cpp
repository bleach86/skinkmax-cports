/*
 *  Abuse on Skink Max: the joystick interface, unused. The pads come in
 *  as events (event.cpp), as upstream's SDL game controllers do; the
 *  game's own joystick status (the calibration window, Lisp's joy_stat)
 *  is reported as nothing held.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

#if defined HAVE_CONFIG_H
#   include "config.h"
#endif

#include "joy.h"

int joy_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return 0;
}

void joy_status(int &b1, int &b2, int &b3, int &xv, int &yv)
{
    b1 = b2 = b3 = xv = yv = 0;
}

void joy_calibrate()
{
}
