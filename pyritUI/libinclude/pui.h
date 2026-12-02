//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: pui.h
//

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifndef PUI_ARGS_MAX
#define PUI_ARGS_MAX 1024
#endif

typedef int (*pui_Function)(const char *args, void *user);

typedef struct
{
    uint32_t *fp;
    int w, h;
    int stride;

    //damage region in target pixels
    // set it to the target size for a full redraw
    int dx, dy, dw, dh;
} pui_Target;
/*
//per-render args
typedef struct
{
    const char *name;
    const char *value;
} pui_Arg;
typedef struct
{
    const pui_Arg *items;
    size_t count;
} pui_Args;
*/
struct pyrit
{
    int (*Init)(void);

    void (*Unregister)(const char *name);
    int (*RegisterFunction)(const char *name, pui_Function fn, void *user);
    int (*RunFunction)(const char *name, const char *args);
    int (*ExpandArg)(const char *arg, char *out, int max);

    int (*SetProperty)(
        const char *context,
        const char *name,
        const char *value
    );
    int (*GetProperty)(
        const char *context,
        const char *name,
        char *value,
        size_t value_size
    );
    int (*RemoveProperty)(const char *context, const char *name);

    //default handler
    int (*SetContext)(const char *args, void *user);
    int (*LoadFile)(const char *path);

    void (*DrawDiag)(void);

    void (*Shutdown)(void);

    int (*RenderContext)(
        const char *name,
        pui_Target *target
    );
};

//pyrit. prefix
extern const struct pyrit pyrit;
