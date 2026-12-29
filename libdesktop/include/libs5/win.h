//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: win.h
//

#pragma once

#include <stdint.h>

/* window styles */
#define WIN 0x0000

typedef struct
{
    int x;
    int y;
    int width;
    int height;
} s5_rect_t;

typedef struct
{
    uint32_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
} s5_surface_t;

{
    typedef int (*s5_create_window_fn)(
        const char *title,
        int x,
        int y,
        int width,
        int height,
        int style
    );

    typedef int (*s5_destroy_window_fn)(
        int window
    );

    typedef int (*s5_damage_window_fn)(
        int window,
        const s5_rect_t *rects,
        uint32_t count
    );

    typedef int (*s5_commit_window_fn)(
        int window
    );

    typedef int (*s5_acquire_surface_fn)(
        int window,
        s5_surface_t *surface
    );
}
