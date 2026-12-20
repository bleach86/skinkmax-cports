#!/bin/sh
# A network's up: chrony looks up its servers again and asks them now, so
# the time is right soon after, wherever the MiSTer's clock left it
/usr/bin/chronyc refresh >/dev/null 2>&1
/usr/bin/chronyc burst 4/4 >/dev/null 2>&1
exit 0
