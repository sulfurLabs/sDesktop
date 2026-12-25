//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: win.h
//

#pragma once

/* window styles */
#define WIN 0x0000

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

} desktop_api_t;

extern desktop_api_t desktop;
