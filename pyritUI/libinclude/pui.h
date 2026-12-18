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

//typedef int (*pui_Function)(const char *args, void *user);

typedef struct
{
    uint32_t *fp;
    int w, h;
    int stride;

    //damage region in target pixels
    // set it to the target size for a full redraw
    int dx, dy, dw, dh;
} pui_Target;

//input comes from the app
#define PUI_INPUT_POINTER_MOVE 1
#define PUI_INPUT_POINTER_BUTTON 2

#define PUI_INPUT_BUTTON_LEFT 1

//what HandleInput did
#define PUI_INPUT_IGNORED 0
#define PUI_INPUT_HANDLED 1
#define PUI_INPUT_REDRAW  2

typedef struct
{
    int type;
    int x;
    int y;
    int button;
    int pressed;
} pui_InputEvent;

typedef struct
{
    void (*OnClick)(const char *id, void *user);
    void (*OnHover)(const char *id, int entered, void *user);

    void *user;
} pui_Input;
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

    int (*LoadFile)(const char *path);

    void (*DrawDiag)(void);

    void (*Shutdown)(void);

    int (*RenderContext)(
        const char *name,
        pui_Target *target
    );

    int (*SetInput)(const char *name, const pui_Input *input);
    int (*HandleInput)(const char *name, const pui_InputEvent *event);
};

//pyrit. prefix
extern const struct pyrit pyrit;
