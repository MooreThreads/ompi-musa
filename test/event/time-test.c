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
#else
#    include <time.h>
#endif
#ifdef HAVE_SYS_TIME_H
#    include <sys/time.h>
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opal/runtime/opal.h"
#include "opal/util/event.h"

int lasttime;
static int timeout_count = 0;

void timeout_cb(int fd, short event, void *arg)
{
    struct timeval tv;
    opal_event_t *timeout = arg;
    int newtime = time(NULL);

    printf("%s: called at %d: %d\n", __func__, newtime, newtime - lasttime);
    lasttime = newtime;

    timeout_count++;
    if (timeout_count >= 2) {
        opal_event_base_loopbreak(opal_sync_event_base);
        return;
    }

    timerclear(&tv);
    tv.tv_sec = 1;
    opal_event_add(timeout, &tv);
}

int main(int argc, char **argv)
{
    opal_event_t timeout;
    struct timeval tv;

    /* Initialize the event library */
    opal_init(&argc, &argv);

    /* Initialize one event */
    opal_event_evtimer_set(opal_sync_event_base, &timeout, timeout_cb, &timeout);

    timerclear(&tv);
    tv.tv_sec = 1;
    opal_event_add(&timeout, &tv);

    lasttime = time(NULL);

    opal_event_loop(opal_sync_event_base, 0);
    opal_event_del(&timeout);
    opal_finalize();

    return (0);
}
