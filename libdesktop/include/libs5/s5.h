//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: s5.h
//

#pragma once

#include <libs5/event.h>
#include <libs5/win.h>

#define S5_ABI_VERSION 0x0001 //0.1
#define S5_ABI_NAME "s5Sr2901"

int sdCheckABI(void);

//generic functions
typedef struct
{
    //win.h
    s5_create_window_fn CreateWindow;
    s5_destroy_window_fn DestroyWindow;
    s5_damage_window_fn DamageWindow;
    s5_commit_window_fn CommitWindow;
    s5_acquire_surface_fn AcquireSurface;

    //event.h
    s5_poll_event_fn PollEvent;

} desktop_api_t;

extern desktop_api_t desktop;
