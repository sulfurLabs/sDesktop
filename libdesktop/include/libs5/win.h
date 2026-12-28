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

typedef struct
{
    uint32_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
} s5_surface_t;

typedef struct
{
    int (*CreateWindow)(
        const char *title,
        int x,
        int y,
        int width,
        int height,
        int style
    );
    int (*DestroyWindow)(
        int window
    );
    int (*DamageWindow)(
        int window,
        const s5_rect_t *rects,
        uint32_t count
    );
    int (*CommitWindow)(
        int window
    );
    int (*PollEvent)(
        s5_event_t *event
    );
    int (*AcquireSurface)(
        int window,
        s5_surface_t *surface
    );

} desktop_api_t;

extern desktop_api_t desktop;
