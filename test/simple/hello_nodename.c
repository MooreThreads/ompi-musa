/* -*- C -*-
 *
 * $HEADER$
 *
 * The most basic of MPI applications
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "mpi.h"

int main(int argc, char *argv[])
{
    int rank, size;
    char hostname[1024];
    void *appnum = NULL;
    void *univ_size = NULL;
    char appstr[32], unistr[32];
    int flag;
    char *envar;

    envar = getenv("OMPI_UNIVERSE_SIZE");

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    MPI_Comm_get_attr(MPI_COMM_WORLD, MPI_APPNUM, &appnum, &flag);
    if (!flag || NULL == appnum) {
        snprintf(appstr, sizeof(appstr), "UNDEFINED");
    } else {
        snprintf(appstr, sizeof(appstr), "%d", *(int *) appnum);
    }
    MPI_Comm_get_attr(MPI_COMM_WORLD, MPI_UNIVERSE_SIZE, &univ_size, &flag);
    if (!flag || NULL == univ_size) {
        snprintf(unistr, sizeof(unistr), "UNDEFINED");
    } else {
        snprintf(unistr, sizeof(unistr), "%d", *(int *) univ_size);
    }

    if (0 != gethostname(hostname, sizeof(hostname))) {
        snprintf(hostname, sizeof(hostname), "unknown");
    }
    printf("Hello, World, I am %d of %d on host %s from app number %s universe size %s universe "
           "envar %s\n",
           rank, size, hostname, appstr, unistr, (NULL == envar) ? "NULL" : envar);

    MPI_Finalize();
    return 0;
}
