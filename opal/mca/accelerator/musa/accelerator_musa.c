/*
 * Copyright (c) 2024      NVIDIA Corporation.  All rights reserved.
 * Copyright (c) 2014-2015 Intel, Inc.  All rights reserved.
 * Copyright (c) 2014      Research Organization for Information Science
 *                         and Technology (RIST). All rights reserved.
 * Copyright (c) 2014      Mellanox Technologies, Inc.
 *                         All rights reserved.
 * Copyright (c)           Amazon.com, Inc. or its affiliates.
 *                         All Rights reserved.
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
#include "opal/mca/rcache/rcache.h"
#include "opal/util/show_help.h"
#include "opal/util/proc.h"
#include "ompi/info/info_memkind.h"
/* Accelerator API's */
static int accelerator_musa_check_addr(const void *addr, int *dev_id, uint64_t *flags);
static int accelerator_musa_create_stream(int dev_id, opal_accelerator_stream_t **stream);

static int accelerator_musa_create_event(int dev_id, opal_accelerator_event_t **event, bool enable_ipc);
static int accelerator_musa_record_event(int dev_id, opal_accelerator_event_t *event, opal_accelerator_stream_t *stream);
static int accelerator_musa_query_event(int dev_id, opal_accelerator_event_t *event);
static int accelerator_musa_wait_event(int dev_id, opal_accelerator_event_t *event, opal_accelerator_stream_t *stream);

static int accelerator_musa_memcpy_async(int dest_dev_id, int src_dev_id, void *dest, const void *src, size_t size,
                                  opal_accelerator_stream_t *stream, opal_accelerator_transfer_type_t type);
static int accelerator_musa_memcpy(int dest_dev_id, int src_dev_id, void *dest, const void *src,
                            size_t size, opal_accelerator_transfer_type_t type);
static int accelerator_musa_memmove_async(int dest_dev_id, int src_dev_id, void *dest, const void *src,
                                          size_t size, opal_accelerator_stream_t *stream,
                                          opal_accelerator_transfer_type_t type);
static int accelerator_musa_memmove(int dest_dev_id, int src_dev_id, void *dest, const void *src, size_t size,
                             opal_accelerator_transfer_type_t type);
static int accelerator_musa_mem_alloc(int dev_id, void **ptr, size_t size);
static int accelerator_musa_mem_release(int dev_id, void *ptr);
static int accelerator_musa_mem_alloc_stream(int dev_id, void **ptr, size_t size,
                                             opal_accelerator_stream_t *stream);
static int accelerator_musa_mem_release_stream(int dev_id, void *ptr, opal_accelerator_stream_t *stream);
static int accelerator_musa_get_address_range(int dev_id, const void *ptr, void **base,
                                              size_t *size);

static bool accelerator_musa_is_ipc_enabled(void);
static int accelerator_musa_get_ipc_handle(int dev_id, void *dev_ptr,
                                           opal_accelerator_ipc_handle_t *handle);
static int accelerator_musa_import_ipc_handle(int dev_id, uint8_t ipc_handle[IPC_MAX_HANDLE_SIZE],
                                              opal_accelerator_ipc_handle_t *handle);
static int accelerator_musa_open_ipc_handle(int dev_id, opal_accelerator_ipc_handle_t *handle,
                                            void **dev_ptr);
static int accelerator_musa_compare_ipc_handles(uint8_t handle_1[IPC_MAX_HANDLE_SIZE],
                                                uint8_t handle_2[IPC_MAX_HANDLE_SIZE]);
static int accelerator_musa_get_ipc_event_handle(opal_accelerator_event_t *event,
                                                 opal_accelerator_ipc_event_handle_t *handle);
static int accelerator_musa_import_ipc_event_handle(uint8_t ipc_handle[IPC_MAX_HANDLE_SIZE],
                                                    opal_accelerator_ipc_event_handle_t *handle);
static int accelerator_musa_open_ipc_event_handle(opal_accelerator_ipc_event_handle_t *handle,
                                                  opal_accelerator_event_t *event);

static int accelerator_musa_host_register(int dev_id, void *ptr, size_t size);
static int accelerator_musa_host_unregister(int dev_id, void *ptr);

static int accelerator_musa_get_device(int *dev_id);
static int accelerator_musa_get_device_pci_attr(int dev_id, opal_accelerator_pci_attr_t *pci_attr);
static int accelerator_musa_device_can_access_peer( int *access, int dev1, int dev2);

static int accelerator_musa_get_buffer_id(int dev_id, const void *addr, opal_accelerator_buffer_id_t *buf_id);

static int accelerator_musa_sync_stream(opal_accelerator_stream_t *stream);
static int accelerator_musa_get_num_devices(int *num_devices);
static int accelerator_musa_get_mem_bw(int device, float *bw);
static void accelerator_musa_get_memkind(ompi_memkind_t *memkind);

#define GET_STREAM(_stream) \
    ((_stream) == MCA_ACCELERATOR_STREAM_DEFAULT ? 0 : *((MUstream *) (_stream)->stream))

opal_accelerator_base_module_t opal_accelerator_musa_module =
{
    accelerator_musa_check_addr,

    accelerator_musa_create_stream,
    accelerator_musa_sync_stream,

    accelerator_musa_create_event,
    accelerator_musa_record_event,
    accelerator_musa_query_event,
    accelerator_musa_wait_event,

    accelerator_musa_memcpy_async,
    accelerator_musa_memcpy,
    accelerator_musa_memmove_async,
    accelerator_musa_memmove,
    accelerator_musa_mem_alloc,
    accelerator_musa_mem_release,
    accelerator_musa_mem_alloc_stream,
    accelerator_musa_mem_release_stream,
    accelerator_musa_get_address_range,

    accelerator_musa_is_ipc_enabled,
    accelerator_musa_get_ipc_handle,
    accelerator_musa_import_ipc_handle,
    accelerator_musa_open_ipc_handle,
    accelerator_musa_compare_ipc_handles,
    accelerator_musa_get_ipc_event_handle,
    accelerator_musa_import_ipc_event_handle,
    accelerator_musa_open_ipc_event_handle,

    accelerator_musa_host_register,
    accelerator_musa_host_unregister,

    accelerator_musa_get_device,
    accelerator_musa_get_device_pci_attr,
    accelerator_musa_device_can_access_peer,

    accelerator_musa_get_buffer_id,

    accelerator_musa_get_num_devices,
    accelerator_musa_get_mem_bw,
    accelerator_musa_get_memkind
};

static inline int opal_accelerator_musa_delayed_init_check(void)
{
    if (OPAL_UNLIKELY(true != mca_accelerator_musa_init_complete)) {
        return opal_accelerator_musa_delayed_init();
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_get_device_id(MUcontext mem_ctx) {
    int dev_id = -1;
    MUdevice ptr_dev;
    muCtxPushCurrent(mem_ctx);
    muCtxGetDevice(&ptr_dev);
    for (int i = 0; i < opal_accelerator_musa_num_devices; ++i) {
        MUdevice dev;
        muDeviceGet(&dev, i);
        if (dev == ptr_dev) {
            dev_id = i;
            break;
        }
    }
    muCtxPopCurrent(&mem_ctx);
    return dev_id;
}

static int accelerator_musa_check_vmm(MUdeviceptr dbuf, MUmemorytype *mem_type,
                                      int *dev_id)
{
#if OPAL_MUSA_VMM_SUPPORT
    static int device_count = -1;
    MUmemAllocationProp prop;
    MUresult result;
    unsigned long long flags;
    MUmemGenericAllocationHandle alloc_handle;

    if (device_count == -1) {
        result = muDeviceGetCount(&device_count);
        if (result != MUSA_SUCCESS) {
            return 0;
        }
    }

    result = muMemRetainAllocationHandle(&alloc_handle, (void*)dbuf);
    if (result != MUSA_SUCCESS) {
        return 0;
    }

    result = muMemGetAllocationPropertiesFromHandle(&prop, alloc_handle);
    if (result != MUSA_SUCCESS) {
        muMemRelease(alloc_handle);
        return 0;
    }

    if (prop.location.type == MU_MEM_LOCATION_TYPE_DEVICE) {
        *mem_type = MU_MEMORYTYPE_DEVICE;
        *dev_id  = prop.location.id;
        muMemRelease(alloc_handle);
        return 1;
    }

    if (prop.location.type == MU_MEM_LOCATION_TYPE_HOST_NUMA) {
        MUmemLocation location;
        for (int i = 0; i < device_count; i++) {
            location.type = MU_MEM_LOCATION_TYPE_DEVICE;
            location.id   = i;
            result = muMemGetAccess(&flags, &location, dbuf);
            if ((MUSA_SUCCESS == result) &&
                (MU_MEM_ACCESS_FLAGS_PROT_READWRITE == flags)) {
                *mem_type = MU_MEMORYTYPE_DEVICE;
                *dev_id  = i;
                muMemRelease(alloc_handle);
                return 1;
            }
        }
    }

    *mem_type = MU_MEMORYTYPE_HOST;
    *dev_id = MCA_ACCELERATOR_NO_DEVICE_ID;
    muMemRelease(alloc_handle);
    return 1;

#endif

    return 0;
}

static int accelerator_musa_check_mpool(MUdeviceptr dbuf, MUmemorytype *mem_type,
                                        int *dev_id)
{
    /* muMemPoolGetAccess is not available in current MUSA SDK */
    return 0;
}

static int accelerator_musa_get_primary_context(MUdevice dev_id, MUcontext *pctx)
{
    MUresult result;
    unsigned int flags;
    int active;

    result =  muDevicePrimaryCtxGetState(dev_id, &flags, &active);
    if (MUSA_SUCCESS != result) {
        return OPAL_ERROR;
    }

    if (active) {
        result = muDevicePrimaryCtxRetain(pctx, dev_id);
        return OPAL_SUCCESS;
    }

    return OPAL_ERROR;
}

static int accelerator_musa_check_addr(const void *addr, int *dev_id, uint64_t *flags)
{
    MUresult result;
    int is_vmm = 0;
    int vmm_dev_id = MCA_ACCELERATOR_NO_DEVICE_ID;
    MUmemorytype vmm_mem_type = 0;
    MUmemorytype mem_type = 0;
    MUdeviceptr dbuf = (MUdeviceptr) addr;
    MUcontext ctx = NULL, mem_ctx = NULL;
    *dev_id = MCA_ACCELERATOR_NO_DEVICE_ID;

    if (NULL == addr || NULL == flags) {
        return OPAL_ERR_BAD_PARAM;
    }

    *flags = 0;

#if OPAL_MUSA_GET_ATTRIBUTES
    uint32_t is_managed = 0;
    MUpointer_attribute attributes[3] = {MU_POINTER_ATTRIBUTE_MEMORY_TYPE,
                                         MU_POINTER_ATTRIBUTE_CONTEXT,
                                         MU_POINTER_ATTRIBUTE_IS_MANAGED};
    void *attrdata[] = {(void *) &mem_type, (void *) &mem_ctx, (void *) &is_managed};

    result = muPointerGetAttributes(3, attributes, attrdata, dbuf);
    OPAL_OUTPUT_VERBOSE((101, opal_accelerator_base_framework.framework_output,
                         "dbuf=%p, mem_type=%d, mem_ctx=%p, is_managed=%d, result=%d", (void *) dbuf,
                         (int) mem_type, (void *) mem_ctx, is_managed, result));

    if (1 == is_managed) {
        *flags |= MCA_ACCELERATOR_FLAGS_UNIFIED_MEMORY;
    }
    if (MUSA_SUCCESS != result) {
        if (MUSA_ERROR_NOT_INITIALIZED == result || MUSA_ERROR_INVALID_VALUE == result) {
            return 0;
        } else {
            return OPAL_ERROR;
        }
    }

    if (MU_MEMORYTYPE_DEVICE == mem_type && NULL != mem_ctx) {
        result = muCtxGetCurrent(&ctx);
        if (OPAL_UNLIKELY(NULL == ctx)) {
            muCtxSetCurrent(mem_ctx);
        }
        return 1;
    }

    is_vmm = accelerator_musa_check_vmm(dbuf, &vmm_mem_type, &vmm_dev_id);

    if (MU_MEMORYTYPE_HOST == mem_type) {
        if (is_vmm && (vmm_mem_type == MU_MEMORYTYPE_DEVICE)) {
            mem_type = MU_MEMORYTYPE_DEVICE;
            *dev_id = vmm_dev_id;
        } else {
            return 0;
        }
    } else if (0 == mem_type) {
        return 0;
    } else {
        if (is_vmm) {
            *dev_id = vmm_dev_id;
        } else {
            *dev_id = accelerator_musa_get_device_id(mem_ctx);
        }
    }
#else /* OPAL_MUSA_GET_ATTRIBUTES */
    is_vmm = accelerator_musa_check_vmm(dbuf, &vmm_mem_type, &vmm_dev_id);

    result = muPointerGetAttribute(&mem_type, MU_POINTER_ATTRIBUTE_MEMORY_TYPE, dbuf);
    if (MUSA_SUCCESS != result) {
        if (MUSA_ERROR_NOT_INITIALIZED == result) {
            return 0;
        } else {
            return OPAL_ERROR;
        }
    } else if (MU_MEMORYTYPE_HOST == mem_type) {
        if (is_vmm && (vmm_mem_type == MU_MEMORYTYPE_DEVICE)) {
            mem_type = MU_MEMORYTYPE_DEVICE;
            *dev_id = vmm_dev_id;
        } else {
            return 0;
        }
    } else {
        if (is_vmm) {
            *dev_id = vmm_dev_id;
        } else {
            result = muPointerGetAttribute(&mem_ctx,
                                           MU_POINTER_ATTRIBUTE_CONTEXT, dbuf);
            *dev_id = accelerator_musa_get_device_id(mem_ctx);
        }
    }
#endif /* OPAL_MUSA_GET_ATTRIBUTES */

    assert(MU_MEMORYTYPE_DEVICE == mem_type);

    result = muCtxGetCurrent(&ctx);
    if (OPAL_UNLIKELY(NULL == ctx)) {
        if (MUSA_SUCCESS == result) {
#if !OPAL_MUSA_GET_ATTRIBUTES
            result = muPointerGetAttribute(&mem_ctx, MU_POINTER_ATTRIBUTE_CONTEXT, dbuf);
            if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
                opal_output(0,
                            "MUSA: error calling muPointerGetAttribute: "
                            "result=%d, ptr=%p aborting...",
                            result, addr);
                return OPAL_ERROR;
            }
#endif /* OPAL_MUSA_GET_ATTRIBUTES */
            if (is_vmm) {
                if (OPAL_SUCCESS ==
                        accelerator_musa_get_primary_context(vmm_dev_id, &mem_ctx)) {
                } else {
                    opal_output(0,
                                "MUSA: unable to set ctx with the given pointer"
                                "ptr=%p aborting...", addr);
                    return OPAL_ERROR;
                }
            }

            result = muCtxSetCurrent(mem_ctx);
            if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
                opal_output(0,
                            "MUSA: error calling muCtxSetCurrent: "
                            "result=%d, ptr=%p aborting...",
                            result, addr);
                return OPAL_ERROR;
            } else {
                OPAL_OUTPUT_VERBOSE(
                    (10, opal_accelerator_base_framework.framework_output, "MUSA: muCtxSetCurrent passed: ptr=%p", addr));
            }
        } else {
            opal_output(0,
                        "MUSA: error calling muCtxGetCurrent: "
                        "result=%d, ptr=%p aborting...",
                        result, addr);
            return OPAL_ERROR;
        }
    }

    if (OPAL_LIKELY(((MUSA_VERSION > 7000) ? 0 : 1))) {
        MUdeviceptr pbase;
        size_t psize;
        result = muMemGetAddressRange(&pbase, &psize, dbuf);
        if (MUSA_SUCCESS != result) {
            opal_output_verbose(5, opal_accelerator_base_framework.framework_output,
                                "MUSA: muMemGetAddressRange failed on this pointer: result=%d, buf=%p "
                                "Overriding check and setting to host pointer. ",
                                result, (void *) dbuf);
            return 0;
        }
    }
    (void)opal_accelerator_musa_delayed_init_check();
    return 1;
}

static int accelerator_musa_create_stream(int dev_id, opal_accelerator_stream_t **stream)
{
    MUresult result;
    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }
    *stream = (opal_accelerator_stream_t*)OBJ_NEW(opal_accelerator_musa_stream_t);
    if (NULL == *stream) {
        return OPAL_ERR_OUT_OF_RESOURCE;
    }

    (*stream)->stream = malloc(sizeof(MUstream));
    if (NULL == (*stream)->stream) {
        OBJ_RELEASE(*stream);
        return OPAL_ERR_OUT_OF_RESOURCE;
    }

    result = muStreamCreate((*stream)->stream, 0);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muStreamCreate failed", true,
                       OPAL_PROC_MY_HOSTNAME, result);
        free((*stream)->stream);
        OBJ_RELEASE(*stream);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}

static void opal_accelerator_musa_stream_destruct(opal_accelerator_musa_stream_t *stream)
{
    MUresult result;

    if (MCA_ACCELERATOR_STREAM_DEFAULT != (opal_accelerator_stream_t *)stream &&
        NULL != stream->base.stream) {
        result = muStreamDestroy(*(MUstream *)stream->base.stream);
        if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
            opal_show_help("help-accelerator-musa.txt", "muStreamDestroy failed", true,
                           result);
        }
        free(stream->base.stream);
    }
}

OBJ_CLASS_INSTANCE(
    opal_accelerator_musa_stream_t,
    opal_accelerator_stream_t,
    NULL,
    opal_accelerator_musa_stream_destruct);

static int accelerator_musa_create_event(int dev_id, opal_accelerator_event_t **event, bool enable_ipc)
{
    MUresult result;
    MUcontext ctx = NULL;
    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    *event = (opal_accelerator_event_t*)OBJ_NEW(opal_accelerator_musa_event_t);
    if (NULL == *event) {
        return OPAL_ERR_OUT_OF_RESOURCE;
    }

    (*event)->event = malloc(sizeof(MUevent));
    if (NULL == (*event)->event) {
        OBJ_RELEASE(*event);
        return OPAL_ERR_OUT_OF_RESOURCE;
    }
    result = muEventCreate((*event)->event, enable_ipc ? MU_EVENT_DISABLE_TIMING|MU_EVENT_INTERPROCESS :
                   MU_EVENT_DISABLE_TIMING);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muEventCreate failed", true,
                       OPAL_PROC_MY_HOSTNAME, result);
        free((*event)->event);
        OBJ_RELEASE(*event);
        return OPAL_ERROR;
    }
    result = muCtxGetCurrent(&ctx);
    if (MUSA_SUCCESS == result) {
        (*event)->context = ctx;
    }
    (*event)->dev_id = dev_id;
    (*event)->destroy_event = true;
    return OPAL_SUCCESS;
}

static void opal_accelerator_musa_event_destruct(opal_accelerator_musa_event_t *event)
{
    MUresult result;
    if (NULL != event->base.event) {
        MUcontext original_ctx = NULL;
        MUcontext event_ctx = (MUcontext) event->base.context;
        bool restore_ctx = false;

        result = muCtxGetCurrent(&original_ctx);
        if (MUSA_SUCCESS == result && NULL != event_ctx && original_ctx != event_ctx) {
            result = muCtxSetCurrent(event_ctx);
            if (MUSA_SUCCESS == result) {
                restore_ctx = true;
            } else {
                opal_output_verbose(10, opal_accelerator_base_framework.framework_output,
                                    "MUSA: unable to restore event context before destroy: result=%d, event=%p, dev=%d",
                                    result, event->base.event, event->base.dev_id);
            }
        }

        result = event->base.destroy_event ?
                 muEventDestroy(*(MUevent *)event->base.event) : MUSA_SUCCESS;
        if (restore_ctx) {
            (void) muCtxSetCurrent(original_ctx);
        }
        if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
            if (MUSA_ERROR_INVALID_CONTEXT == result || MUSA_ERROR_DEINITIALIZED == result) {
                opal_output_verbose(10, opal_accelerator_base_framework.framework_output,
                                    "MUSA: skipping event destroy during context teardown: result=%d, event=%p, dev=%d",
                                    result, event->base.event, event->base.dev_id);
            } else {
                opal_show_help("help-accelerator-musa.txt", "muEventDestroy failed", true,
                               result);
            }
        }
        free(event->base.event);
    }
}

OBJ_CLASS_INSTANCE(
    opal_accelerator_musa_event_t,
    opal_accelerator_event_t,
    NULL,
    opal_accelerator_musa_event_destruct);

static int accelerator_musa_record_event(int dev_id, opal_accelerator_event_t *event, opal_accelerator_stream_t *stream)
{
    MUresult result;

    if ((MCA_ACCELERATOR_STREAM_DEFAULT != stream &&
        (NULL == stream || NULL == stream->stream)) ||
        NULL == event) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muEventRecord(*(MUevent *)event->event, GET_STREAM(stream));
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muEventRecord failed", true,
                       OPAL_PROC_MY_HOSTNAME, result);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_query_event(int dev_id, opal_accelerator_event_t *event)
{
    MUresult result;

    if (NULL == event) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muEventQuery(*(MUevent *)event->event);
    switch (result) {
        case MUSA_SUCCESS:
            {
                return OPAL_SUCCESS;
                break;
            }
        case MUSA_ERROR_NOT_READY:
            {
                return OPAL_ERR_RESOURCE_BUSY;
                break;
            }
        default:
            {
                opal_show_help("help-accelerator-musa.txt", "muEventQuery failed", true,
                               result);
                return OPAL_ERROR;
            }
    }
}
static int accelerator_musa_wait_event(int dev_id, opal_accelerator_event_t *event, opal_accelerator_stream_t *stream)
{
    return OPAL_ERR_NOT_IMPLEMENTED;
}

static int accelerator_musa_memcpy_async(int dest_dev_id, int src_dev_id, void *dest, const void *src, size_t size,
                                  opal_accelerator_stream_t *stream, opal_accelerator_transfer_type_t type)
{
    MUresult result;

    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    if ((MCA_ACCELERATOR_STREAM_DEFAULT != stream && NULL == stream) ||
        NULL == dest || NULL == src || size < 0) {
        return OPAL_ERR_BAD_PARAM;
    }
    if (0 == size) {
        return OPAL_SUCCESS;
    }

    result = muMemcpyAsync((MUdeviceptr) dest, (MUdeviceptr) src, size, GET_STREAM(stream));
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemcpyAsync failed", true, dest, src,
                       size, result);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_memcpy(int dest_dev_id, int src_dev_id, void *dest, const void *src,
                            size_t size, opal_accelerator_transfer_type_t type)
{
    MUresult result;

    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    if (NULL == dest || NULL == src || size < 0) {
        return OPAL_ERR_BAD_PARAM;
    }
    if (0 == size) {
        return OPAL_SUCCESS;
    }

    result = muMemcpyAsync((MUdeviceptr) dest, (MUdeviceptr) src, size,
                           *(MUstream *) opal_accelerator_musa_memcpy_stream.base.stream);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemcpyAsync failed", true, dest, src,
                       size, result);
        return OPAL_ERROR;
    }
    result = muStreamSynchronize(*(MUstream *) opal_accelerator_musa_memcpy_stream.base.stream);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muStreamSynchronize failed", true,
                       OPAL_PROC_MY_HOSTNAME, result);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_memmove_async(int dest_dev_id, int src_dev_id, void *dest,
                                          const void *src, size_t size,
                                          opal_accelerator_stream_t *stream,
                                          opal_accelerator_transfer_type_t type)
{
    MUdeviceptr tmp;
    MUresult result;
    void *ptr;

    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    if (NULL == dest || NULL == src || size <= 0) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = accelerator_musa_mem_alloc_stream(src_dev_id, &ptr, size, stream);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        return OPAL_ERROR;
    }
    tmp = (MUdeviceptr)ptr;
    result = muMemcpyAsync(tmp, (MUdeviceptr) src, size, *(MUstream*)stream->stream);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemcpyAsync failed", true, tmp, src, size,
                       result);
        return OPAL_ERROR;
    }
    result = muMemcpyAsync((MUdeviceptr) dest, tmp, size, *(MUstream*)stream->stream);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemcpyAsync failed", true, dest, tmp,
                       size, result);
        return OPAL_ERROR;
    }
    return accelerator_musa_mem_release_stream(src_dev_id, ptr, stream);
}

static int accelerator_musa_memmove(int dest_dev_id, int src_dev_id, void *dest, const void *src, size_t size,
                                    opal_accelerator_transfer_type_t type)
{
    int ret;

    ret = accelerator_musa_memmove_async(dest_dev_id, src_dev_id, dest, src, size, &opal_accelerator_musa_memcpy_stream.base, type);
    if (OPAL_SUCCESS != ret) {
        return OPAL_ERROR;
    }
    ret = accelerator_musa_sync_stream(&opal_accelerator_musa_memcpy_stream.base);
    if (OPAL_UNLIKELY(OPAL_SUCCESS != ret)) {
        opal_show_help("help-accelerator-musa.txt", "muStreamSynchronize failed", true,
                       OPAL_PROC_MY_HOSTNAME, ret);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_mem_alloc(int dev_id, void **ptr, size_t size)
{
    MUresult result;

    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    if (NULL == ptr || 0 == size) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muMemAlloc((MUdeviceptr *) ptr, size);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemAlloc failed", true,
                        OPAL_PROC_MY_HOSTNAME, result);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_mem_alloc_stream(int dev_id, void **addr, size_t size,
                                             opal_accelerator_stream_t *stream)
{
    int delayed_init = opal_accelerator_musa_delayed_init();
    if (OPAL_UNLIKELY(0 != delayed_init)) {
        return delayed_init;
    }

    MUresult result = muMemAllocAsync((MUdeviceptr*)addr, size, *(MUstream*)stream->stream);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemAlloc failed", true,
                        OPAL_PROC_MY_HOSTNAME, result);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_mem_release(int dev_id, void *ptr)
{
    MUresult result;
    if (NULL != ptr) {
        result = muMemFree((MUdeviceptr) ptr);
        if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
            opal_show_help("help-accelerator-musa.txt", "muMemFree failed", true,
                           OPAL_PROC_MY_HOSTNAME, result);
            return OPAL_ERROR;
        }
    }
    return 0;
}

static int accelerator_musa_mem_release_stream(int dev_id, void *addr,
                                               opal_accelerator_stream_t *stream)
{
    MUresult result;

    if (NULL == stream || NULL == addr) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muMemFreeAsync((MUdeviceptr)addr, *(MUstream*)stream->stream);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemFree failed", true,
                        OPAL_PROC_MY_HOSTNAME, result);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}


static int accelerator_musa_sync_stream(opal_accelerator_stream_t *stream)
{
    MUresult result;
    result = muStreamSynchronize(*(MUstream*)stream->stream);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muStreamSynchronize failed", true,
                       OPAL_PROC_MY_HOSTNAME, result);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}


static int accelerator_musa_get_address_range(int dev_id, const void *ptr, void **base,
                                       size_t *size)
{
    MUresult result;

    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    if (NULL == ptr || NULL == base || NULL == size) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muMemGetAddressRange((MUdeviceptr *) base, size, (MUdeviceptr) ptr);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemGetAddressRange failed 2", true,
                       OPAL_PROC_MY_HOSTNAME, result, ptr);
        return OPAL_ERROR;
    } else {
        opal_output_verbose(50, opal_accelerator_base_framework.framework_output,
                            "MUSA: muMemGetAddressRange passed: addr=%p, pbase=%p, psize=%lu ",
                            ptr, *(char **) base, *size);
    }
    return 0;
}

static bool accelerator_musa_is_ipc_enabled(void)
{
    return true;
}

static void mca_accelerator_musa_ipc_handle_destruct(opal_accelerator_musa_ipc_handle_t *handle)
{
    if (NULL != handle && NULL != handle->base.dev_ptr) {
        muIpcCloseMemHandle((MUdeviceptr) handle->base.dev_ptr);
        handle->base.dev_ptr = NULL;
    }
}

OBJ_CLASS_INSTANCE(
    opal_accelerator_musa_ipc_handle_t,
    opal_accelerator_ipc_handle_t,
    NULL,
    mca_accelerator_musa_ipc_handle_destruct);

static int accelerator_musa_get_ipc_handle(int dev_id, void *dev_ptr,
                                           opal_accelerator_ipc_handle_t *handle)
{
    if (NULL == dev_ptr || NULL == handle) {
        return OPAL_ERR_BAD_PARAM;
    }

    MUipcMemHandle musa_ipc_handle;
    opal_accelerator_musa_ipc_handle_t *musa_handle = (opal_accelerator_musa_ipc_handle_t *) handle;

    OBJ_CONSTRUCT(musa_handle, opal_accelerator_musa_ipc_handle_t);
    musa_handle->base.dev_ptr = NULL;

    MUresult err = muIpcGetMemHandle(&musa_ipc_handle,
                     (MUdeviceptr)dev_ptr);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != err)) {
        opal_output_verbose(10, opal_accelerator_base_framework.framework_output,
                            "Error in muIpcGetMemHandle dev_ptr %p", dev_ptr);
        OBJ_DESTRUCT(musa_handle);
        return OPAL_ERROR;
    }
    memcpy(musa_handle->base.handle, &musa_ipc_handle, IPC_MAX_HANDLE_SIZE);

    return OPAL_SUCCESS;
}

static int accelerator_musa_import_ipc_handle(int dev_id, uint8_t ipc_handle[IPC_MAX_HANDLE_SIZE],
                                              opal_accelerator_ipc_handle_t *handle)
{
    opal_accelerator_musa_ipc_handle_t *musa_handle = (opal_accelerator_musa_ipc_handle_t *) handle;
    OBJ_CONSTRUCT(musa_handle, opal_accelerator_musa_ipc_handle_t);
    memcpy(musa_handle->base.handle, ipc_handle, IPC_MAX_HANDLE_SIZE);

    return OPAL_SUCCESS;
}

static int accelerator_musa_open_ipc_handle(int dev_id, opal_accelerator_ipc_handle_t *handle,
                                            void **dev_ptr)
{
    if (NULL == dev_ptr || NULL == handle) {
        return OPAL_ERR_BAD_PARAM;
    }

    MUresult err = muIpcOpenMemHandle((MUdeviceptr *) &handle->dev_ptr,
                      *(MUipcMemHandle*)handle->handle,
                      MU_IPC_MEM_LAZY_ENABLE_PEER_ACCESS);
    if (MUSA_ERROR_ALREADY_MAPPED == err) {
        return OPAL_ERR_WOULD_BLOCK;
    }
    else if (MUSA_SUCCESS != err) {
        opal_output_verbose(10, opal_accelerator_base_framework.framework_output,
                            "error in muIpcOpenMemHandle");
        return OPAL_ERROR;
    }
    *dev_ptr = handle->dev_ptr;

    return OPAL_SUCCESS;
}

static int accelerator_musa_compare_ipc_handles(uint8_t handle_1[IPC_MAX_HANDLE_SIZE],
                                                uint8_t handle_2[IPC_MAX_HANDLE_SIZE])
{
    return memcmp(handle_1, handle_2, IPC_MAX_HANDLE_SIZE);
}

static void mca_accelerator_musa_ipc_event_handle_destruct(opal_accelerator_musa_ipc_handle_t *handle)
{
}

OBJ_CLASS_INSTANCE(
    opal_accelerator_musa_ipc_event_handle_t,
    opal_accelerator_ipc_event_handle_t,
    NULL,
    mca_accelerator_musa_ipc_event_handle_destruct);

static int accelerator_musa_get_ipc_event_handle(opal_accelerator_event_t *event,
                                                 opal_accelerator_ipc_event_handle_t *handle)
{
    if (NULL == event || NULL == handle) {
        return OPAL_ERR_BAD_PARAM;
    }

    MUipcEventHandle musa_ipc_handle;
    opal_accelerator_musa_ipc_event_handle_t *musa_handle = (opal_accelerator_musa_ipc_event_handle_t *) handle;
    OBJ_CONSTRUCT(musa_handle, opal_accelerator_musa_ipc_event_handle_t);

    memset(musa_ipc_handle.reserved, 0, MU_IPC_HANDLE_SIZE);
    MUresult err = muIpcGetEventHandle(&musa_ipc_handle,
                                          *((MUevent *)event->event));
    if (OPAL_UNLIKELY(MUSA_SUCCESS != err)) {
        opal_output_verbose(10, opal_accelerator_base_framework.framework_output,
                            "error in muIpcGetEventHandle");
        OBJ_DESTRUCT(musa_handle);
        return OPAL_ERROR;
    }
    memcpy(musa_handle->base.handle, &musa_ipc_handle, IPC_MAX_HANDLE_SIZE);

    return OPAL_SUCCESS;
}

static int accelerator_musa_import_ipc_event_handle(uint8_t ipc_handle[IPC_MAX_HANDLE_SIZE],
                                                    opal_accelerator_ipc_event_handle_t *handle)
{
    opal_accelerator_musa_ipc_handle_t *musa_handle = (opal_accelerator_musa_ipc_handle_t *) handle;

    OBJ_CONSTRUCT(musa_handle, opal_accelerator_musa_ipc_handle_t);
    memcpy(musa_handle->base.handle, ipc_handle, IPC_MAX_HANDLE_SIZE);

    return OPAL_SUCCESS;
}

static int accelerator_musa_open_ipc_event_handle(opal_accelerator_ipc_event_handle_t *handle,
                                                  opal_accelerator_event_t *event)
{
    if (NULL == event || NULL == handle) {
        return OPAL_ERR_BAD_PARAM;
    }

    opal_accelerator_musa_ipc_event_handle_t *musa_handle = (opal_accelerator_musa_ipc_event_handle_t *) handle;
    opal_accelerator_musa_event_t *musa_event = (opal_accelerator_musa_event_t *) event;
    OBJ_CONSTRUCT(musa_event, opal_accelerator_musa_event_t);
    musa_event->base.event = malloc(sizeof(MUevent));
    if (NULL == musa_event->base.event) {
        return OPAL_ERR_OUT_OF_RESOURCE;
    }

    MUresult err = muIpcOpenEventHandle( (MUevent *)musa_event->base.event,
                         *((MUipcEventHandle*)musa_handle->base.handle));
    if (OPAL_UNLIKELY(MUSA_SUCCESS != err)) {
        opal_output_verbose(10, opal_accelerator_base_framework.framework_output,
                            "error in muIpcOpenEventHandle");
        return OPAL_ERROR;
    }

    MUcontext ctx = NULL;
    err = muCtxGetCurrent(&ctx);
    if (MUSA_SUCCESS == err) {
        musa_event->base.context = ctx;
    }
    (void) accelerator_musa_get_device(&musa_event->base.dev_id);
    musa_event->base.destroy_event = true;

    return OPAL_SUCCESS;
}

static int accelerator_musa_host_register(int dev_id, void *ptr, size_t size)
{
    MUresult result;
    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    if (NULL == ptr && size > 0) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muMemHostRegister(ptr, size, 0);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muMemHostRegister failed", true,
                       ptr, size, OPAL_PROC_MY_HOSTNAME, result);
        return OPAL_ERROR;
    }

    return OPAL_SUCCESS;
}

static int accelerator_musa_host_unregister(int dev_id, void *ptr)
{
    MUresult result;
    if (NULL != ptr) {
        result = muMemHostUnregister(ptr);
        if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
            opal_show_help("help-accelerator-musa.txt", "muMemHostUnregister failed", true,
                           ptr, OPAL_PROC_MY_HOSTNAME, result);
            return OPAL_ERROR;
        }
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_get_device(int *dev_id)
{
    MUdevice muDev;
    MUresult result;

    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    if (NULL == dev_id) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muCtxGetDevice(&muDev);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muCtxGetDevice failed", true,
                       result);
        return OPAL_ERROR;
    }
    *dev_id = muDev;
    return 0;
}

static int accelerator_musa_get_device_pci_attr(int dev_id, opal_accelerator_pci_attr_t *pci_attr)
{
    MUresult result;
    int ret;
    static const int PCI_BUS_ID_LENGTH = 13;
    char pci_bus_id[PCI_BUS_ID_LENGTH];
    char domain_id[5] = {0}, bus_id[3] = {0}, device_id[3] = {0}, function_id[2] = {0};

    if (NULL == pci_attr) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muDeviceGetPCIBusId(pci_bus_id, PCI_BUS_ID_LENGTH, dev_id);

    if (MUSA_SUCCESS != result) {
        opal_output_verbose(5, opal_accelerator_base_framework.framework_output,
                            "MUSA: Failed to get device PCI bus id");
        return OPAL_ERROR;
    }

    ret = sscanf(pci_bus_id, "%4s:%2s:%2s.%1s", domain_id, bus_id, device_id, function_id);
    if (4 > ret) {
        opal_output_verbose(5, opal_accelerator_base_framework.framework_output,
                            "MUSA: Failed to parse device PCI bus id");
        return OPAL_ERROR;
    }

    errno = 0;
    pci_attr->domain_id = strtol(domain_id, NULL, 16);
    pci_attr->bus_id = strtol(bus_id, NULL, 16);
    pci_attr->device_id = strtol(device_id, NULL, 16);
    pci_attr->function_id = strtol(function_id, NULL, 16);
    if (0 != errno) {
        return OPAL_ERROR;
    }

    return OPAL_SUCCESS;
}

static int accelerator_musa_device_can_access_peer(int *access, int dev1, int dev2)
{
    MUresult result;

    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    if (NULL == access) {
        return OPAL_ERR_BAD_PARAM;
    }

    result = muDeviceCanAccessPeer(access, (MUdevice) dev1, (MUdevice) dev2);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muDeviceCanAccessPeer failed", true,
                       OPAL_PROC_MY_HOSTNAME, result);
        return OPAL_ERROR;
    }
    return 0;
}

static int accelerator_musa_get_buffer_id(int dev_id, const void *addr, opal_accelerator_buffer_id_t *buf_id)
{
    MUresult result;
    int enable = 1;

    int delayed_init = opal_accelerator_musa_delayed_init_check();
    if (OPAL_UNLIKELY(OPAL_SUCCESS != delayed_init)) {
        return delayed_init;
    }

    result = muPointerGetAttribute((unsigned long long *)buf_id, MU_POINTER_ATTRIBUTE_BUFFER_ID, (MUdeviceptr) addr);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "bufferID failed", true, OPAL_PROC_MY_HOSTNAME,
                       result);
        return OPAL_ERROR;
    }
    result = muPointerSetAttribute(&enable, MU_POINTER_ATTRIBUTE_SYNC_MEMOPS,
                                       (MUdeviceptr) addr);
    if (OPAL_UNLIKELY(MUSA_SUCCESS != result)) {
        opal_show_help("help-accelerator-musa.txt", "muPointerSetAttribute failed", true,
                       OPAL_PROC_MY_HOSTNAME, result, addr);
        return OPAL_ERROR;
    }
    return OPAL_SUCCESS;
}

static int accelerator_musa_get_num_devices(int *num_devices)
{
    int delayed_init = opal_accelerator_musa_delayed_init();
    if (OPAL_UNLIKELY(0 != delayed_init)) {
        return delayed_init;
    }

    *num_devices = opal_accelerator_musa_num_devices;
    return OPAL_SUCCESS;
}

static int accelerator_musa_get_mem_bw(int device, float *bw)
{
    int delayed_init = opal_accelerator_musa_delayed_init();
    if (OPAL_UNLIKELY(0 != delayed_init)) {
        return delayed_init;
    }
    assert(opal_accelerator_musa_mem_bw != NULL);

    *bw = opal_accelerator_musa_mem_bw[device];
    return OPAL_SUCCESS;
}

static void accelerator_musa_get_memkind (ompi_memkind_t *memkind)
{
  memkind->im_name = strdup("musa");
  memkind->im_no_restrictors = false;
  memkind->im_num_restrictors = 3;
  memkind->im_restrictors[0] = strdup("host");
  memkind->im_restrictors[1] = strdup("device");
  memkind->im_restrictors[2] = strdup("managed");

  return;
}
