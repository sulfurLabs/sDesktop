//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: winshm.c
//

#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/shm.h>
#include <unistd.h>

#include "internal/winshm.h"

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

static int ShmUnmapRaw(uint64_t id, uint64_t vaddr)
{
    shm_ioctl_args_t args;

    if (id == 0 || vaddr == 0) return 0;

    memset(&args, 0, sizeof(args));
    args.id = id;
    args.vaddr = vaddr;

    if (ioctl(ShmFd, SHM_IOCTL_UNMAP, &args) < 0) return 0;
    return 1;
}

int s5ShmCreate(size_t size, s5_shm_t *shm)
{
    shm_ioctl_args_t args;
    uint64_t requested;

    if (!shm) return 0;
    memset(shm, 0, sizeof(*shm));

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
            ShmUnmapRaw((uint64_t)args.id, args.vaddr);
        }

        return 0;
    }

    shm->id = (uint64_t)args.id;
    shm->address = (void *)(uintptr_t)args.vaddr;
    shm->size = size;

    return 1;
}

int s5ShmAttach(uint64_t id, size_t size, s5_shm_t *shm)
{
    shm_ioctl_args_t args;
    uint64_t expected;

    if (!shm) return 0;
    memset(shm, 0, sizeof(*shm));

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

    shm->id = id;
    shm->address = (void *)(uintptr_t)args.vaddr;
    shm->size = size;

    return 1;
}

int s5ShmDetach(s5_shm_t *shm)
{
    if (!shm) return 0;
    if (shm->id == 0 || !shm->address || shm->size == 0) return 0;
    if (!ShmOpen()) return 0;

    if (!ShmUnmapRaw(shm->id, (uint64_t)(uintptr_t)shm->address)) return 0;

    memset(shm, 0, sizeof(*shm));

    return 1;
}

int s5ShmDestroy(s5_shm_t *shm)
{

    return s5ShmDetach(shm);
}
