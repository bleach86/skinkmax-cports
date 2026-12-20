#!/bin/sh
# The time, now that PPP's up (ntp-now says how)
/usr/lib/skinkmax/ntp-now </dev/null >/dev/null 2>&1 &
