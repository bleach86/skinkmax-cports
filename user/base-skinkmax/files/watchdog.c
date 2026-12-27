// /usr/lib/skinkmax/watchdog, the watchdog service: feeds the core's watchdog
// (rtl/skinkmax_wdt.sv, the kernel's of_xilinx_wdt), which restarts Skink Max
// if this stops for 30 seconds: a kernel that hangs, or a system so stuck
// that nothing gets to run. It runs ahead of ordinary programs and stays in
// memory, so a busy system doesn't look like a stuck one.
//
// Asked to stop (at shutdown, or dinitctl stop watchdog) it turns the
// watchdog off first, or a powered-off Skink Max would start again.
//
// A core or kernel without a watchdog has no /dev/watchdog, and this ends.

#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define DEVICE  "/dev/watchdog"
#define SECONDS 5

int main(void)
{
	const struct timespec wait = {.tv_sec = SECONDS};
	const struct sched_param prio = {.sched_priority = 1};
	sigset_t stop;
	int fd;

	// Before it's on: a signal from here is waited for, never fatal
	sigemptyset(&stop);
	sigaddset(&stop, SIGTERM);
	sigaddset(&stop, SIGINT);
	sigprocmask(SIG_BLOCK, &stop, NULL);
	signal(SIGHUP, SIG_IGN);

	fd = open(DEVICE, O_WRONLY | O_CLOEXEC);
	if (fd < 0) {
		if (errno == ENOENT || errno == ENODEV)
			return 0;
		fprintf(stderr, "watchdog: " DEVICE ": %s\n", strerror(errno));
		return 1;
	}
	if (mlockall(MCL_CURRENT | MCL_FUTURE) < 0)
		perror("watchdog: mlockall");
	// musl's sched_setscheduler does nothing but fail
	if (syscall(SYS_sched_setscheduler, 0, SCHED_FIFO, &prio) < 0)
		perror("watchdog: sched_setscheduler");

	do {
		if (write(fd, "", 1) != 1)
			perror("watchdog: " DEVICE);
	} while (sigtimedwait(&stop, NULL, &wait) < 0);

	// The kernel's word for turning it off as it's closed
	if (write(fd, "V", 1) != 1 || close(fd) < 0) {
		perror("watchdog: turning it off");
		return 1;
	}
	return 0;
}
