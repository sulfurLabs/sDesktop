//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: layer.h
//

#ifndef SHM_LAYER_H
#define SHM_LAYER_H 1

#include <stddef.h>
#include <stdint.h>

typedef uint64_t shm_id_t;

typedef struct
{
    shm_id_t id; //is shared
    void *mapping; //process local mapping address
    size_t size; //segment request (in bytes)
} shm_handle_t;

int ShmCreate(size_t size, shm_handle_t *out);
int ShmMap(shm_id_t id, size_t size, shm_handle_t *out);
int ShmUnmap(shm_handle_t *handle);
//linux Destroy here
// rn theres no linux support

#endif
