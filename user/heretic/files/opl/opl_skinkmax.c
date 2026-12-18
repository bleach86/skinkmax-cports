//
// Skink Max: the OPL driver for its own OPL3, the YMF262 in its core,
// through libopl3. The chip's four ports are as an ISA card's are at
// 0x388 (port_base is ignored), read and written as Chocolate Doom's
// Linux driver does with inb and outb; each access takes an ISA bus
// cycle's time, as inb and outb take on a card, so OPL_WriteRegister's
// reads of the ports after each write (6 and 24) wait as they did there.
// Timing comes from opl_timer.c's thread, as with that driver.
//

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <libopl3.h>

#include "opl.h"
#include "opl_internal.h"
#include "opl_timer.h"

static int OPL_SkinkMax_Init(unsigned int port_base)
{
    if (opl3_open() < 0)
    {
        fprintf(stderr, "OPL_SkinkMax_Init: /dev/opl3: %s\n", strerror(errno));
        return 0;
    }

    // Start callback thread

    if (!OPL_Timer_StartThread())
    {
        opl3_close();
        return 0;
    }

    return 1;
}

static void OPL_SkinkMax_Shutdown(void)
{
    // Stop callback thread

    OPL_Timer_StopThread();

    opl3_close();
}

static unsigned int OPL_SkinkMax_PortRead(opl_port_t port)
{
    return opl3_in(port);
}

static void OPL_SkinkMax_PortWrite(opl_port_t port, unsigned int value)
{
    opl3_out(port, value);
}

opl_driver_t opl_skinkmax_driver =
{
    "Skink Max",
    OPL_SkinkMax_Init,
    OPL_SkinkMax_Shutdown,
    OPL_SkinkMax_PortRead,
    OPL_SkinkMax_PortWrite,
    OPL_Timer_SetCallback,
    OPL_Timer_ClearCallbacks,
    OPL_Timer_Lock,
    OPL_Timer_Unlock,
    OPL_Timer_SetPaused,
    OPL_Timer_AdjustCallbacks,
};
