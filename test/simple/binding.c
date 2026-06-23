/* -*- C -*-
 *
 * Portable binding observation test.  The original version used OPAL/ORTE
 * internal hwloc state; this version keeps the test focused on public MPI
 * launch behavior and the process affinity mask visible to the OS.
 */

#define _GNU_SOURCE

#include "mpi.h"
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    int rank, size;
    char hostname[1024];
    cpu_set_t *mask;
    int nrcpus, c;
    size_t csize;
    const char *local_rank;
    const char *local_size;

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (0 != gethostname(hostname, sizeof(hostname))) {
        snprintf(hostname, sizeof(hostname), "unknown");
    }

    local_rank = getenv("OMPI_COMM_WORLD_LOCAL_RANK");
    local_size = getenv("OMPI_COMM_WORLD_LOCAL_SIZE");
    printf("[%s;%d] Hello, World, I am %d of %d [local rank %s local size %s]\n", hostname,
           (int) getpid(), rank, size, NULL == local_rank ? "unknown" : local_rank,
           NULL == local_size ? "unknown" : local_size);

    nrcpus = sysconf(_SC_NPROCESSORS_ONLN);
    mask = CPU_ALLOC(nrcpus);
    csize = CPU_ALLOC_SIZE(nrcpus);
    CPU_ZERO_S(csize, mask);
    if (sched_getaffinity(0, csize, mask) == -1) {
        perror("sched_getaffinity");
    } else {
        for (c = 0; c < nrcpus; c++) {
            if (CPU_ISSET_S(c, csize, mask)) {
                printf("[%s:%d] CPU %d is set\n", hostname, (int) getpid(), c);
            }
        }
    }

    CPU_FREE(mask);

    MPI_Finalize();
    return 0;
}
