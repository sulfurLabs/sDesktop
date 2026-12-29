//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: layers.c
//

#include "layers.h"
#include "../pui.h"

static int DesktopLayerRender(
    desktop_layers_t *layers,
    int x,
    int y,
    int w,
    int h
){
    compositor_t *comp;

    if (!layers) return 0;

    comp = layers->comp;
    if (!comp || !comp->fb.back) return 0;

    createRect(comp, x, y, w, h, layers->background);
    if (!PyritUIDesktopDraw(comp, x, y, w, h)) return 0;

    return 1;
}

static int WindowLayerRender(
    desktop_layers_t *layers,
    int x,
    int y,
    int w,
    int h
){
    if (!layers || !layers->comp || !layers->wm) return 0;
    if (!layers->wm->comp) return 0;

    WMCompositeRegion(layers->wm, x, y, w, h);

    for (int i = 0; i < layers->wm->count; i++)
    {
        window_t *win = layers->wm->windows[i];

        if (!win) continue;
        if (!win->retired_pool.valid) continue;

        win->retired_pool.rendered = 1;
    }

    return 1;
}

static int WindowCaptureActive(const wm_t *wm)
{
    if (!wm) return 0;

    return wm->pressed_win != NULL || wm->dragging || wm->resizing;
}

static desktop_layer_input_t WindowLayerInput(
    desktop_layers_t *layers,
    const event_t *event,
    int mouse_x,
    int mouse_y,
    int blocked,
    int captured_above
){
    wm_t *wm;
    int covered;
    int had_capture;

    //(void)blocked;

    if (!layers || !layers->wm || !event) return DESKTOP_LAYER_INPUT_PASS;
    if (
        event->type != EV_MOUSE_MOVE &&
        event->type != EV_MOUSE_BUTTON
    ) return DESKTOP_LAYER_INPUT_PASS;

    wm = layers->wm;
    had_capture = WindowCaptureActive(wm);

    WMHandleInput(wm, event, mouse_x, mouse_y, blocked, captured_above);

    if (captured_above) return DESKTOP_LAYER_INPUT_PASS;

    if (blocked)
    {
        if (
            had_capture &&
            (
                event->type == EV_MOUSE_MOVE ||
                (
                    event->type == EV_MOUSE_BUTTON &&
                    event->code == 1 &&
                    !event->value
                )
            )
        ){
            return DESKTOP_LAYER_INPUT_CAPTURED;
        }

        return DESKTOP_LAYER_INPUT_PASS;
    }
    if (
        event->type == EV_MOUSE_MOVE ||
        (
            event->type == EV_MOUSE_BUTTON &&
            event->code == 1 &&
            !event->value
        )
    ) {
        if (had_capture) return DESKTOP_LAYER_INPUT_CAPTURED;
    }

    covered = WMWindowAt(wm, mouse_x, mouse_y) != NULL;
    if (!covered) return DESKTOP_LAYER_INPUT_PASS;

    if (WindowCaptureActive(wm))
    {
        return DESKTOP_LAYER_INPUT_CAPTURED;
    }

    return DESKTOP_LAYER_INPUT_HANDLED;
}

static void DesktopCancelCapture(
    compositor_t *comp,
    desktop_layers_t *layers
){
    pui_InputEvent cancel = { 0 };

    if (!comp || !layers || !layers->desktopPressed) return;

    cancel.type = PUI_INPUT_POINTER_BUTTON;
    cancel.x = -1;
    cancel.y = -1;
    cancel.button = PUI_INPUT_BUTTON_LEFT;
    cancel.pressed = 0;

    PyritUIDesktopInput(comp, &cancel);
    layers->desktopPressed = 0;
}

static desktop_layer_input_t DesktopLayerInput(
    desktop_layers_t *layers,
    const event_t *event,
    int mouse_x,
    int mouse_y,
    int blocked,
    int captured_above
){
    compositor_t *comp;

    if (!layers || !layers->comp || !event) return DESKTOP_LAYER_INPUT_PASS;

    comp = layers->comp;

    if (captured_above)
    {
        DesktopCancelCapture(comp, layers);
    }
    if (event->type == EV_MOUSE_MOVE)
    {
        pui_InputEvent puiEv = { 0 };

        puiEv.type = PUI_INPUT_POINTER_MOVE;
        if (blocked)
        {
            puiEv.x = -1;
            puiEv.y = -1;
        }
        else
        {
            puiEv.x = mouse_x;
            puiEv.y = mouse_y;
        }
        PyritUIDesktopInput(comp, &puiEv);

        if (blocked) return DESKTOP_LAYER_INPUT_PASS;

        return DESKTOP_LAYER_INPUT_HANDLED;
    }
    else if (event->type == EV_MOUSE_BUTTON)
    {
        if (event->code != 1) return DESKTOP_LAYER_INPUT_PASS;

        if (event->value)
        {
            //a new press drops any older desktop capture
            DesktopCancelCapture(comp, layers);

            if (!blocked)
            {
                pui_InputEvent puiEv = { 0 };
                int status;

                puiEv.type = PUI_INPUT_POINTER_BUTTON;
                puiEv.x = mouse_x;
                puiEv.y = mouse_y;
                puiEv.button = PUI_INPUT_BUTTON_LEFT;
                puiEv.pressed = 1;

                status = PyritUIDesktopInput(comp, &puiEv);

                if (status == PUI_INPUT_CAPTURED)
                {
                    layers->desktopPressed = 1;

                    return DESKTOP_LAYER_INPUT_CAPTURED;
                }

                return DESKTOP_LAYER_INPUT_HANDLED;
            }

            return DESKTOP_LAYER_INPUT_PASS;
        }
        else
        {
            if (captured_above) return DESKTOP_LAYER_INPUT_PASS;

            if (layers->desktopPressed || !blocked)
            {
                //captured releases always go back to the desktop
                pui_InputEvent puiEv = { 0 };

                puiEv.type = PUI_INPUT_POINTER_BUTTON;
                puiEv.x = mouse_x;
                puiEv.y = mouse_y;
                puiEv.button = PUI_INPUT_BUTTON_LEFT;
                puiEv.pressed = 0;
                PyritUIDesktopInput(comp, &puiEv);
                layers->desktopPressed = 0;

                return DESKTOP_LAYER_INPUT_HANDLED;
            }
        }
    }

    return DESKTOP_LAYER_INPUT_PASS;
}

//shell & overlay arent used rn ik but the shell is over window
// so the taskbar or start menu are over the window
// and system overlay is for notifications
static const desktop_layer_t DesktopLayers[] =
{
    [DESKTOP_LAYER_DESKTOP] =
    {
        .name   = "Desktop",
        .Render = DesktopLayerRender,
        .Input  = DesktopLayerInput,
    },

    [DESKTOP_LAYER_WINDOW] =
    {
        .name   = "Window",
        .Render = WindowLayerRender,
        .Input  = WindowLayerInput,
    },

    [DESKTOP_LAYER_SHELL] =
    {
        .name   = "Shell",
        .Render = NULL,
        .Input  = NULL,
    },

    [DESKTOP_LAYER_SYSTEM_OVERLAY] =
    {
        .name   = "SystemOverlay",
        .Render = NULL,
        .Input  = NULL,
    },
};

int DesktopLayersRender(
    desktop_layers_t *layers,
    int x,
    int y,
    int w,
    int h
){
    if (!layers) return 0;

    for (int i = 0; i < DESKTOP_LAYER_COUNT; i++)
    {
        const desktop_layer_t *layer = &DesktopLayers[i];

        if (!layer->Render) continue;
        if (!layer->Render(layers, x, y, w, h)) return 0;
    }

    return 1;
}

int DesktopLayersInput(
    desktop_layers_t *layers,
    const event_t *event,
    int mouse_x,
    int mouse_y
){
    int blocked = 0;
    int captured_above = 0;
    desktop_layer_input_t result = DESKTOP_LAYER_INPUT_PASS;

    if (!layers || !event) return DESKTOP_LAYER_INPUT_PASS;

    for (int i = DESKTOP_LAYER_COUNT - 1; i >= 0; i--)
    {
        const desktop_layer_t *layer = &DesktopLayers[i];
        desktop_layer_input_t status;

        if (!layer->Input) continue;

        status = layer->Input(
            layers,
            event,
            mouse_x,
            mouse_y,
            blocked,
            captured_above
        );

        if (status != DESKTOP_LAYER_INPUT_PASS)
        {
            blocked = 1;

            if (status == DESKTOP_LAYER_INPUT_CAPTURED)
            {
                captured_above = 1;
                result = DESKTOP_LAYER_INPUT_CAPTURED;
            }
            else if (result != DESKTOP_LAYER_INPUT_CAPTURED)
            {
                result = DESKTOP_LAYER_INPUT_HANDLED;
            }
        }
    }

    return result;
}
