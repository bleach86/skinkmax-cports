//
//  Abuse on Skink Max: errors on the terminal, in place of SDL's message
//  box. From src/sdlport/errorui.cpp:
//
//  Copyright (c) 2014 Daniel Potter
//   This program is free software; you can redistribute it and/or
//   modify it under the terms of the Do What The Fuck You Want To
//   Public License, Version 2, as published by Sam Hocevar. See
//   http://sam.zoy.org/projects/COPYING.WTFPL for more details.
//

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include <stdio.h>
#include <stdarg.h>

#include "errorui.h"

#include <libskinkmax.h>

void show_error_message(const char *title, const char* format, ... )
{
    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, 1024, format, args);
    va_end(args);
    // The console back in text first, for the message to be seen
    SM_ConsoleRestore();
    fprintf(stderr, "%s: %s\n", title, buffer);
}

void show_startup_error(const char* format, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, 1024, format, args);
    va_end(args);
    show_error_message("Error Starting Abuse", "An error occurred which has prevented Abuse from starting:\n\n%s", buffer);
}
