//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: shm.c
//

#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/shm.h>
#include <unistd.h>

#include "../layer.h"

//one fd per process
static int ShmFd = -1;

static int ShmOpen(void)
{
    long fd;

    if (ShmFd >= 0) return 1;

    fd = open(SHM_DEV, O_RDWR);
    if (fd < 0) return 0;

    ShmFd = (int)fd;
    return 1;
}

static int ShmUnmapRaw(shm_id_t id, uint64_t vaddr)
{
    shm_ioctl_args_t args;

    if (id == 0 || vaddr == 0) return 0;

    memset(&args, 0, sizeof(args));
    args.id = id;
    args.vaddr = vaddr;

    if (ioctl(ShmFd, SHM_IOCTL_UNMAP, &args) < 0) return 0;
    return 1;
}

int ShmCreate(size_t size, shm_handle_t *out)
{
    shm_ioctl_args_t args;
    uint64_t requested;

    if (!out) return 0;
    memset(out, 0, sizeof(*out));

    if (size == 0) return 0;
    if ((uint64_t)size > UINT64_MAX - 4095ULL) return 0;
    if (!ShmOpen()) return 0;

    requested = (uint64_t)size;

    memset(&args, 0, sizeof(args));
    args.size = requested;

    if (ioctl(ShmFd, SHM_IOCTL_ALLOC, &args) < 0) return 0;

    if (args.id == 0 || args.vaddr == 0 || args.size < requested)
    {
        if (args.id != 0 && args.vaddr != 0)
        {
            ShmUnmapRaw((shm_id_t)args.id, args.vaddr);
        }

        return 0;
    }

    out->id = (shm_id_t)args.id;
    out->mapping = (void *)(uintptr_t)args.vaddr;
    out->size = size;

    return 1;
}

int ShmMap(shm_id_t id, size_t size, shm_handle_t *out)
{
    shm_ioctl_args_t args;
    uint64_t expected;

    if (!out) return 0;
    memset(out, 0, sizeof(*out));

    if (id == 0 || size == 0) return 0;
    if (!ShmOpen()) return 0;

    expected = (uint64_t)size;

    memset(&args, 0, sizeof(args));
    args.id = id;

    if (ioctl(ShmFd, SHM_IOCTL_GET_SIZE, &args) < 0) return 0;
    if (args.size != expected) return 0;

    memset(&args, 0, sizeof(args));
    args.id = id;

    if (ioctl(ShmFd, SHM_IOCTL_MAP, &args) < 0) return 0;

    if (args.vaddr == 0 || args.size != expected)
    {
        if (args.vaddr != 0)
        {
            ShmUnmapRaw(id, args.vaddr);
        }

        return 0;
    }

    out->id = id;
    out->mapping = (void *)(uintptr_t)args.vaddr;
    out->size = size;

    return 1;
}

int ShmUnmap(shm_handle_t *handle)
{
    if (!handle) return 0;
    if (handle->id == 0 || !handle->mapping || handle->size == 0) return 0;
    if (!ShmOpen()) return 0;
    if (!ShmUnmapRaw(handle->id, (uint64_t)(uintptr_t)handle->mapping)) return 0;

    memset(handle, 0, sizeof(*handle));

    return 1;
}

//sulfurOS doesnt have any destroy
