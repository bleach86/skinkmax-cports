#!/bin/sh
# alsa-state start|stop: the alsa-state service's commands. Started, at
# boot, it puts the sound cards' mixer back as it was saved; stopped, at
# shutdown, it saves it (alsactl, in /var/lib/alsa/asound.state). So the
# volumes set in alsamixer or a game last over a restart. With nothing
# saved yet they stay as the drivers start them, at full.
#
# A restore that fails (a state saved by a kernel with other controls)
# leaves the service started all the same: it's its stopping that saves
# the next state.

state=/var/lib/alsa/asound.state

case $1 in
start)
	[ -f "$state" ] || exit 0
	/usr/bin/alsactl -f "$state" restore ||
		echo "alsa-state: the saved volumes weren't all put back" >&2
	exit 0
	;;
stop)
	mkdir -p "${state%/*}" || exit 1
	exec /usr/bin/alsactl -f "$state" store
	;;
*)
	echo "alsa-state: start or stop, not '$1'" >&2
	exit 1
	;;
esac
