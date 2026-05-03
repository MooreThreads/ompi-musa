/*
 * Copyright (c) 2014      Intel, Inc.  All rights reserved.
 * Copyright (c) 2014      Research Organization for Information Science
 *                         and Technology (RIST). All rights reserved.
 * Copyright (c) 2015      Los Alamos National Security, LLC. All rights
 *                         reserved.
 * Copyright (c) 2017-2022 Amazon.com, Inc. or its affiliates.
 *                         All Rights reserved.
 * Copyright (c) 2024      NVIDIA Corporation.  All rights reserved.
 * Copyright (c) 2024      The University of Tennessee and The University
 *                         of Tennessee Research Foundation.  All rights
 *                         reserved.
 * Copyright (c) 2025      Moore Threads Technology Co., Ltd.
 *                         All rights reserved.
 * $COPYRIGHT$
 *
 * Additional copyrights may follow
 *
 * $HEADER$
 */

#include "opal_config.h"

#include <musa.h>

#include "accelerator_musa.h"
#include "opal/mca/accelerator/base/base.h"
#include "opal/mca/dl/base/base.h"
#include "opal/runtime/opal_params.h"
#include "opal/util/argv.h"
#include "opal/util/printf.h"
#include "opal/util/proc.h"
#include "opal/util/show_help.h"
#include "opal/sys/atomic.h"

/* Define global variables, used in accelerator_musa.c */
opal_accelerator_musa_stream_t opal_accelerator_musa_memcpy_stream = {0};
int opal_accelerator_musa_num_devices = 0;

/* Initialization lock for delayed musa initialization */
static opal_mutex_t accelerator_musa_init_lock;
bool mca_accelerator_musa_init_complete = false;

float *opal_accelerator_musa_mem_bw = NULL;

#define STRINGIFY2(x) #x
#define STRINGIFY(x)  STRINGIFY2(x)

static int checkmem;
static int ctx_ok = 1;

const char *opal_accelerator_musa_component_version_string
    = "OPAL musa accelerator MCA component version " OPAL_VERSION;

static int accelerator_musa_open(void);
static int accelerator_musa_close(void);
static int accelerator_musa_component_register(void);
static opal_accelerator_base_module_t* accelerator_musa_init(void);
static void accelerator_musa_finalize(opal_accelerator_base_module_t* module);

opal_accelerator_musa_component_t mca_accelerator_musa_component = {{

    .base_version =
        {
            OPAL_ACCELERATOR_BASE_VERSION_1_0_0,

            .mca_component_name = "musa",
            MCA_BASE_MAKE_VERSION(component, OPAL_MAJOR_VERSION, OPAL_MINOR_VERSION,
                                  OPAL_RELEASE_VERSION),

            .mca_open_component = accelerator_musa_open,
            .mca_close_component = accelerator_musa_close,
            .mca_register_component_params = accelerator_musa_component_register,

        },
    .base_data =
        {
         MCA_BASE_METADATA_PARAM_CHECKPOINT},
    .accelerator_init = accelerator_musa_init,
    .accelerator_finalize = accelerator_musa_finalize,
}};
MCA_BASE_COMPONENT_INIT(opal, accelerator, musa)

static int accelerator_musa_open(void)
{
    return OPAL_SUCCESS;
}

static int accelerator_musa_close(void)
{
    return OPAL_SUCCESS;
}

static int accelerator_musa_component_register(void)
{
    return OPAL_SUCCESS;
}

int opal_accelerator_musa_delayed_init()
{
    int result = OPAL_SUCCESS;
    MUcontext muContext;

    opal_atomic_rmb();
    if (true == mca_accelerator_musa_init_complete) {
        return OPAL_SUCCESS;
    }
    OPAL_THREAD_LOCK(&accelerator_musa_init_lock);

    if (true == mca_accelerator_musa_init_complete) {
        goto out;
    }

    muDeviceGetCount(&opal_accelerator_musa_num_devices);

    result = muCtxGetCurrent(&muContext);
    if (MUSA_SUCCESS != result) {
        result = OPAL_ERR_NOT_INITIALIZED;
        opal_output_verbose(20, opal_accelerator_base_framework.framework_output, "MUSA: muCtxGetCurrent failed");
        goto out;
    } else if ((MUSA_SUCCESS == result) && (NULL == muContext)) {
        opal_output_verbose(20, opal_accelerator_base_framework.framework_output, "MUSA: muCtxGetCurrent returned NULL context");

        for (int i = 0; i < opal_accelerator_musa_num_devices; ++i) {
            MUdevice dev;
            result = muDeviceGet(&dev, i);
            if (MUSA_SUCCESS != result) {
                opal_output_verbose(20, opal_accelerator_base_framework.framework_output,
                                    "MUSA: muDeviceGet failed");
                result = OPAL_ERROR;
                goto out;
            }
            result = muDevicePrimaryCtxRetain(&muContext, dev);
            if (MUSA_SUCCESS != result) {
                opal_output_verbose(20, opal_accelerator_base_framework.framework_output,
                                    "MUSA: muDevicePrimaryCtxRetain failed");
                result = OPAL_ERROR;
                goto out;
            }
            if (0 == i) {
                result = muCtxPushCurrent(muContext);
                if (MUSA_SUCCESS != result) {
                    opal_output_verbose(20, opal_accelerator_base_framework.framework_output,
                                        "MUSA: muCtxPushCurrent failed");
                    result = OPAL_ERROR;
                    goto out;
                }
            }
        }

    } else {
        opal_output_verbose(20, opal_accelerator_base_framework.framework_output, "MUSA: muCtxGetCurrent succeeded");
    }

    /* Create stream for use in muMemcpyAsync synchronous copies */
    MUstream memcpy_stream;
    result = muStreamCreate(&memcpy_stream, 0);
    if (OPAL_UNLIKELY(result != MUSA_SUCCESS)) {
        opal_show_help("help-accelerator-musa.txt", "muStreamCreate failed", true,
                       OPAL_PROC_MY_HOSTNAME, result);
        goto out;
    }
    opal_accelerator_musa_memcpy_stream.base.stream = malloc(sizeof(MUstream));
    *(MUstream*)opal_accelerator_musa_memcpy_stream.base.stream = memcpy_stream;

    result = muMemHostRegister(&checkmem, sizeof(int), 0);
    if (result != MUSA_SUCCESS) {
        opal_show_help("help-accelerator-musa.txt", "muMemHostRegister during init failed", true,
                       &checkmem, sizeof(int), OPAL_PROC_MY_HOSTNAME, result, "checkmem");
    } else {
        opal_output_verbose(20, opal_accelerator_base_framework.framework_output,
                            "MUSA: muMemHostRegister OK on test region");
    }

    /* determine the memory bandwidth */
    opal_accelerator_musa_mem_bw = malloc(sizeof(float)*opal_accelerator_musa_num_devices);
    for (int i = 0; i < opal_accelerator_musa_num_devices; ++i) {
        MUdevice dev;
        result = muDeviceGet(&dev, i);
        if (MUSA_SUCCESS != result) {
            opal_output_verbose(20, opal_accelerator_base_framework.framework_output,
                                "MUSA: muDeviceGet failed");
            goto out;
        }
        int mem_clock_rate; // kHz
        result = muDeviceGetAttribute(&mem_clock_rate,
                                MU_DEVICE_ATTRIBUTE_MEMORY_CLOCK_RATE,
                                dev);
        int bus_width; // bit
        result = muDeviceGetAttribute(&bus_width,
                                MU_DEVICE_ATTRIBUTE_GLOBAL_MEMORY_BUS_WIDTH,
                                dev);
        float bw = ((float)mem_clock_rate*(float)bus_width*2.0) / 1024 / 1024 / 8;
        opal_accelerator_musa_mem_bw[i] = bw;
    }

    result = OPAL_SUCCESS;
    opal_atomic_wmb();
    mca_accelerator_musa_init_complete = true;
out:
    OPAL_THREAD_UNLOCK(&accelerator_musa_init_lock);
    return result;
}

static opal_accelerator_base_module_t* accelerator_musa_init(void)
{
    OBJ_CONSTRUCT(&accelerator_musa_init_lock, opal_mutex_t);
    OBJ_CONSTRUCT(&opal_accelerator_musa_memcpy_stream, opal_accelerator_musa_stream_t);

    if (!opal_musa_support) {
        return NULL;
    }

    (void)opal_accelerator_musa_delayed_init();
    return &opal_accelerator_musa_module;
}

static void accelerator_musa_finalize(opal_accelerator_base_module_t* module)
{
    MUresult result;
    result = muMemHostUnregister(&checkmem);
    if (MUSA_SUCCESS != result) {
        ctx_ok = 0;
    }

    if ((NULL != opal_accelerator_musa_memcpy_stream.base.stream) && ctx_ok) {
        OBJ_DESTRUCT(&opal_accelerator_musa_memcpy_stream);
    }

    free(opal_accelerator_musa_mem_bw);
    opal_accelerator_musa_mem_bw = NULL;

    OBJ_DESTRUCT(&accelerator_musa_init_lock);
    return;
}
