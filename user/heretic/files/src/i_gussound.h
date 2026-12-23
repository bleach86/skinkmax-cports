//
// The GUS's sound effects module (i_gussound.c) sharing the card with
// the music (i_gusmusic.c), as the DOS games' music played beside their
// sound effects on an UltraSound.
//

#ifndef I_GUSSOUND_H
#define I_GUSSOUND_H

// The voices past the effects', as many as there are up to most, the
// card reset to them: how many, the first in *first, or 0 if the
// effects don't have the card. closing is called as the card closes.
int I_GUS_ShareCard(int most, int *first, void (*closing)(void));
void I_GUS_UnshareCard(void);

// The sounds that aren't playing out of the card's memory, for the
// music's instruments; they go back in as they're played again
void I_GUS_FreeSounds(void);

#endif
