//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: shm.c
//

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "../layer.h"

#define SHM_NAME_MAX 32
#define SHM_CREATE_TRIES 128

static unsigned int ShmSeq;

static uint64_t ShmNextId(void)
{
    uint32_t pid = (uint32_t)getpid();
    uint32_t seq = ++ShmSeq;

    //never becomes 0
    if (pid == 0) pid = 1;
    if (seq == 0) seq = ++ShmSeq;

    return ((uint64_t)pid << 32) | (uint64_t)seq;
}

static int ShmName(char *name, size_t nameSize, shm_id_t id)
{
    int len;

    if (!name || id == 0) return 0;

    len = snprintf(
        name,
        nameSize,
        "/s5shm-%016llx",
        (unsigned long long)id
    );

    if (len < 0 || (size_t)len >= nameSize) return 0;

    return 1;
}

int ShmCreate(size_t size, shm_handle_t *out)
{
    char name[SHM_NAME_MAX];
    shm_id_t id;
    int fd;
    int tries;
    void *mapping;

    if (!out) return 0;
    memset(out, 0, sizeof(*out));

    if (size == 0) return 0;
    if ((uint64_t)size > (uint64_t)INT64_MAX) return 0;

    fd = -1;
    id = 0;

    for (tries = 0; tries < SHM_CREATE_TRIES; tries++)
    {
        id = ShmNextId();
        if (!ShmName(name, sizeof(name), id)) return 0;

        fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
        if (fd >= 0) break;
        if (errno != EEXIST) return 0;

        id = 0;
    }

    if (fd < 0) return 0;

    if (ftruncate(fd, (off_t)size) < 0)
    {
        close(fd);
        shm_unlink(name);
        return 0;
    }

    mapping = mmap(
        NULL,
        size,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    if (mapping == MAP_FAILED)
    {
        close(fd);
        shm_unlink(name);
        return 0;
    }

    close(fd);

    out->id = id;
    out->mapping = mapping;
    out->size = size;

    return 1;
}

int ShmMap(shm_id_t id, size_t size, shm_handle_t *out)
{
    char name[SHM_NAME_MAX];
    struct stat st;
    int fd;
    void *mapping;

    if (!out) return 0;
    memset(out, 0, sizeof(*out));

    if (id == 0 || size == 0) return 0;
    if ((uint64_t)size > (uint64_t)INT64_MAX) return 0;
    if (!ShmName(name, sizeof(name), id)) return 0;

    fd = shm_open(name, O_RDWR, 0);
    if (fd < 0) return 0;

    if (fstat(fd, &st) < 0)
    {
        close(fd);
        return 0;
    }

    if (st.st_size != (off_t)size)
    {
        close(fd);
        return 0;
    }

    mapping = mmap(
        NULL,
        size,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    if (mapping == MAP_FAILED)
    {
        close(fd);
        return 0;
    }

    close(fd);

    out->id = id;
    out->mapping = mapping;
    out->size = size;

    return 1;
}

int ShmUnmap(shm_handle_t *handle)
{
    if (!handle) return 0;
    if (handle->id == 0 || !handle->mapping || handle->size == 0) return 0;

    if (munmap(handle->mapping, handle->size) < 0) return 0;

    memset(handle, 0, sizeof(*handle));

    return 1;
}
