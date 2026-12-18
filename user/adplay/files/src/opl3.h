/*
 * AdPlay/UNIX - OPL2 audio player
 * Copyright (C) 2001 - 2003 Simon Peter <dn.tlp@gmx.net>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 *
 * opl3.h - A real OPL3, through AdPlug's real hardware OPL (CRealopl),
 * on Linux /dev/opl3 (Skink Max's). The song is updated at its own
 * refresh rate, each update a refresh's time after the one before, as a
 * timer interrupt would update it; no emulator and no sound output.
 */

#ifndef H_OPL3
#define H_OPL3

#include <time.h>
#include <adplug/realopl.h>

#include "output.h"

class OPL3Player: public Player
{
public:
  OPL3Player()
    { reset(); }

  virtual ~OPL3Player()
    { opl.init(); }	// every key off

  virtual void frame() {
    struct timespec now;
    float refresh;

    playing = p->update();

    refresh = p->getrefresh();
    if(refresh <= 0) refresh = 70;
    next_ns += (long long)(1000000000.0 / refresh);

    // Fallen far behind (stopped, say): from now on
    clock_gettime(CLOCK_MONOTONIC, &now);
    if(ns(now) - next_ns > 50000000LL) next_ns = ns(now);

    now.tv_sec = (time_t)(next_ns / 1000000000LL);
    now.tv_nsec = (long)(next_ns % 1000000000LL);
    while(clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &now, NULL) != 0) ;
  }

  virtual Copl *get_opl()
    { return &opl; }

  virtual void reset() {
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    next_ns = ns(now);
  }

private:
  CRealopl opl;
  long long next_ns;

  static long long ns(const struct timespec &t)
    { return (long long)t.tv_sec * 1000000000LL + t.tv_nsec; }
};

#endif
