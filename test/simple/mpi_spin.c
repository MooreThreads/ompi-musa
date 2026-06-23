/* -*- C -*-
 *
 * A pure MPI spin program used for user-driven abnormal termination tests.
 * The historical version registered an OPAL/ORTE-internal PMIx event handler;
 * Open MPI 6 no longer exposes that ORTE path to this test directory.
 */

#include "mpi.h"
#include <stdio.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    int rank, size;
    volatile int i = 0;
    double pi;

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    printf("mpi_spin rank %d of %d pid %ld\n", rank, size, (long) getpid());
    fflush(stdout);

    while (1) {
        i++;
        pi = i / 3.14159256;
        if (pi < 0) {
            break;
        }
        if (i > 1000000) {
            i = 0;
        }
    }

    MPI_Finalize();
    return 0;
}
