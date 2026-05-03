/*
 * Copyright (c) 2025      Moore Threads Technology Co., Ltd.
 *                         All rights reserved.
 * $COPYRIGHT$
 *
 * Additional copyrights may follow
 *
 * $HEADER$
 *
 */

#include "ompi_config.h"

#include <stdio.h>
#include <string.h>

#include "opal/mca/accelerator/base/base.h"
#include "ompi/mpiext/musa/c/mpiext_musa_c.h"

int MPIX_Query_musa_support(void)
{
    return 0 == strcmp(opal_accelerator_base_selected_component.base_version.mca_component_name, "musa");
}
