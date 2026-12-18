/*
 * Cosmo-Engine on Skink Max: the core's OPL3. See opl.c.
 */

#ifndef SKINKMAX_OPL_H
#define SKINKMAX_OPL_H

#ifdef __cplusplus
extern "C" {
#endif

/* /dev/opl3, in OPL2 mode, as the game sets the AdLib up; 0, or -1
   with the reason printed */
int SM_OplOpen(void);
/* A register of the AdLib's */
void SM_OplWrite(int reg, int val);
/* Closed: the kernel resets the chip */
void SM_OplClose(void);

#ifdef __cplusplus
}
#endif

#endif
