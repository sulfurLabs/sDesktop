//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: winshm.c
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

#include "../internal/winshm.h"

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

static int ShmName(char *name, size_t nameSize, uint64_t id)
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

int s5ShmCreate(size_t size, s5_shm_t *shm)
{
    char name[SHM_NAME_MAX];
    uint64_t id;
    int fd;
    int tries;
    void *address;

    if (!shm) return 0;
    memset(shm, 0, sizeof(*shm));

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

    address = mmap(
        NULL,
        size,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    if (address == MAP_FAILED)
    {
        close(fd);
        shm_unlink(name);
        return 0;
    }

    close(fd);

    shm->id = id;
    shm->address = address;
    shm->size = size;

    return 1;
}

int s5ShmAttach(uint64_t id, size_t size, s5_shm_t *shm)
{
    char name[SHM_NAME_MAX];
    struct stat st;
    int fd;
    void *address;

    if (!shm) return 0;
    memset(shm, 0, sizeof(*shm));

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

    address = mmap(
        NULL,
        size,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    if (address == MAP_FAILED)
    {
        close(fd);
        return 0;
    }

    close(fd);

    shm->id = id;
    shm->address = address;
    shm->size = size;

    return 1;
}

int s5ShmDetach(s5_shm_t *shm)
{
    if (!shm) return 0;
    if (shm->id == 0 || !shm->address || shm->size == 0) return 0;

    if (munmap(shm->address, shm->size) < 0) return 0;

    memset(shm, 0, sizeof(*shm));

    return 1;
}

int s5ShmDestroy(s5_shm_t *shm)
{
    char name[SHM_NAME_MAX];

    if (!shm) return 0;
    if (shm->id == 0 || !shm->address || shm->size == 0) return 0;
    if (!ShmName(name, sizeof(name), shm->id)) return 0;

    if (shm_unlink(name) < 0 && errno != ENOENT) return 0;

    return s5ShmDetach(shm);
}
