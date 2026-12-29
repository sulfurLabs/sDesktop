//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: event.h
//

#pragma once

#include <stdint.h>

typedef enum
{
    S5ER_WINDOWCLOSE,
    S5ER_WINDOWRESIZE
} s5_event_type_t;

typedef struct
{
    s5_event_type_t type;
    int window;
    uint32_t width;
    uint32_t height;
    uint64_t serial;
} s5_event_t;

typedef int (*s5_poll_event_fn)(s5_event_t *event);
