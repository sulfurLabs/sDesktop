//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: layers.h
//

#ifndef LAYERS_H
#define LAYERS_H 1

#include <stdint.h>

#include "comp.h"
#include "../wm/wm.h"
#include "../input/event.h"

typedef enum desktop_layer_id
{
    DESKTOP_LAYER_DESKTOP,
    DESKTOP_LAYER_WINDOW,
    DESKTOP_LAYER_SHELL, //will be e.g. taskbar & startmenu
    DESKTOP_LAYER_SYSTEM_OVERLAY, //e.g. messages or ig popups???

    DESKTOP_LAYER_COUNT
} desktop_layer_id_t;

typedef enum desktop_layer_input
{
    DESKTOP_LAYER_INPUT_PASS    = 0,
    DESKTOP_LAYER_INPUT_HANDLED,
    DESKTOP_LAYER_INPUT_CAPTURED
} desktop_layer_input_t;

typedef struct desktop_layers
{
    compositor_t *comp;
    wm_t *wm;

    //existing desktop pointer capture
    int desktopPressed;

    //desktop background clear color
    uint32_t background;
} desktop_layers_t;

typedef struct desktop_layer
{
    const char *name;

    int (*Render)(
        desktop_layers_t *layers,
        int x,
        int y,
        int w,
        int h
    );

    desktop_layer_input_t (*Input)(
        desktop_layers_t *layers,
        const event_t *event,
        int mouse_x,
        int mouse_y,
        int blocked,
        int captured_above
    );
} desktop_layer_t;

int DesktopLayersRender(
    desktop_layers_t *layers,
    int x,
    int y,
    int w,
    int h
);

int DesktopLayersInput(
    desktop_layers_t *layers,
    const event_t *event,
    int mouse_x,
    int mouse_y
);

#endif
