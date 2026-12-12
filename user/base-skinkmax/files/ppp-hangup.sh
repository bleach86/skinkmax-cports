#!/bin/sh
# ppp-hangup start|stop: the ppp-hangup service's commands. Started, it
# does nothing; stopped, which happens before pppd stops (the service
# depends on pppd, and dinit stops a service only after its hard
# dependents), so at shutdown, it ends every process but init, itself and
# pppd while the link to the MiSTer is still up: an ssh session's last
# packets (its end) need it, without which its client waits on. dinit's
# shutdown otherwise ends them after the services, pppd too, so too late.
#
# As a terminal closing does, they're hung up on first: an interactive
# shell ignores TERM, and bash writes its history (~/.bash_history) as a
# hang-up ends it. Then asked to end, given 3 seconds, and made to.

case $1 in
start) exit 0 ;;
stop) ;;
*)
	echo "ppp-hangup: start or stop, not '$1'" >&2
	exit 1
	;;
esac

keep=" 1 $$ $(pidof pppd) "

# Each process but those kept, kernel threads (kthreadd, pid 2, and its
# children) and zombies, into $pids: its /proc/PID/stat, read past the
# command's name (which may hold spaces) to the state and parent. In this
# shell, not a subshell, which would be one of them
others() {
	pids=
	for d in /proc/[0-9]*; do
		p=${d#/proc/}
		case $keep in *" $p "*) continue ;; esac
		read -r s 2>/dev/null <"$d/stat" || continue
		set -- ${s##*) }
		[ "$p" = 2 ] || [ "$2" = 2 ] || [ "$1" = Z ] || pids="$pids $p"
	done
}

# A signal to each of them
signal() {
	others
	for p in $pids; do
		kill -s "$1" "$p" 2>/dev/null
	done
}

signal HUP
signal TERM
for i in 1 2 3 4 5 6; do
	others
	[ -n "$pids" ] || exit 0
	sleep 0.5
done
signal KILL
exit 0
