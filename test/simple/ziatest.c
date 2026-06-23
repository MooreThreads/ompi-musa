/* -*- C -*-
 *
 * Copyright (c) 2008 Los Alamos National Security, LLC.  All rights reserved.
 *
 * Copyright (c) 2015 Cisco Systems, Inc.  All rights reserved.
 * Copyright (c) 2018      Intel, Inc.  All rights reserved.
 * $COPYRIGHT$
 *
 * Additional copyrights may follow
 *
 * $HEADER$
 *
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include <mpi.h>

int main(int argc, char *argv[])
{
    int nppn;
    struct timeval tv;
    char cmd[256];
    int rc;

    /* check for proper usage */
    if (argc != 2) {
        printf("usage: ziatest <#procs/node>\n");
        exit(1);
    }

    nppn = strtol(argv[1], NULL, 10);

    /* THIS BEGINS THE OFFICIAL TIMING POINT */

    /* get a starting time stamp */
    gettimeofday(&tv, NULL);

    /* form the command */
    snprintf(cmd, sizeof(cmd), "mpirun --bind-to none --oversubscribe -npernode %d ./ziaprobe %ld %ld",
             nppn, (long) tv.tv_sec, (long) tv.tv_usec);

    /* execute it */
    rc = system(cmd);

    /* done */
    return (0 == rc) ? 0 : 1;
}
