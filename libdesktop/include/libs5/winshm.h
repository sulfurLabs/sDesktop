//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: winshm.h
//

#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct s5_shm
{
    uint64_t id;
    void *address;
    size_t size;
} s5_shm_t;

int s5ShmCreate(size_t size, s5_shm_t *shm);
int s5ShmAttach(uint64_t id, size_t size, s5_shm_t *shm);
int s5ShmDetach(s5_shm_t *shm);
int s5ShmDestroy(s5_shm_t *shm);
