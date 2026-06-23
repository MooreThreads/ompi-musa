/*
 * Compile with:
 * cc -I/usr/local/include -o time-test time-test.c -L/usr/local/lib -levent
 */

#ifdef HAVE_SYS_TYPES_H
#    include <sys/types.h>
#endif
#include <sys/stat.h>
#ifndef WIN32
#    ifdef HAVE_SYS_QUEUE_H
#        include <sys/queue.h>
#    endif
#    ifdef HAVE_UNISTD_H
#        include <unistd.h>
#    endif
#    ifdef HAVE_SYS_TIME_H
#        include <sys/time.h>
#    endif
#else
#    include <windows.h>
#endif
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opal/runtime/opal.h"
#include "opal/util/event.h"

static int called = 0;
static opal_event_t signal_int;
static opal_event_t signal_term;
static opal_event_t kick_event;

void signal_cb(int fd, short event, void *arg)
{
    opal_event_t *signal = arg;

    printf("%s: got signal %d\n", __func__, OPAL_EVENT_SIGNAL(signal));

    called++;
    if (called >= 2) {
        opal_event_del(&signal_int);
        opal_event_del(&signal_term);
        opal_event_base_loopbreak(opal_sync_event_base);
    }
}

static void kick_signals_cb(int fd, short event, void *arg)
{
    kill(getpid(), SIGUSR1);
    kill(getpid(), SIGUSR2);
}

int main(int argc, char **argv)
{
    struct timeval tv;

    /* Initialize the event library */
    opal_init(&argc, &argv);

    /* Initialize one event */
    opal_event_signal_set(opal_sync_event_base, &signal_term, SIGUSR1, signal_cb, &signal_term);
    opal_event_signal_set(opal_sync_event_base, &signal_int, SIGUSR2, signal_cb, &signal_int);

    opal_event_add(&signal_int, NULL);
    opal_event_add(&signal_term, NULL);

    timerclear(&tv);
    tv.tv_usec = 100000;
    opal_event_evtimer_set(opal_sync_event_base, &kick_event, kick_signals_cb, NULL);
    opal_event_add(&kick_event, &tv);

    opal_event_loop(opal_sync_event_base, 0);
    opal_event_del(&kick_event);
    opal_finalize();

    return (called >= 2) ? 0 : 1;
}
