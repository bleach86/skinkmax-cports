/*
 * Cosmo-Engine on Skink Max: the keyboard and the pad, as SDL's events.
 * See events.c.
 */

#ifndef SKINKMAX_EVENTS_H
#define SKINKMAX_EVENTS_H

#include <SDL_events.h>

/* The first pad, if any; 1 if there's one */
int SM_EventsStart(void);
void SM_EventsStop(void);
/* The next event, 1; or 0, none */
int SM_PollEvent(SDL_Event *event);
/* The keys' events waiting, read and dropped */
void SM_FlushKeyEvents(void);

#endif
