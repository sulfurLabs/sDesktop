//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: wm.h
//

#ifndef WM_H
#define WM_H 1

#include "../window/window.h"
#include "../display/comp.h"
#include "../input/event.h"
#include "../input/mouse.h"

#define WM_TITLE_HEIGHT 20

//resizes
#define WM_RESIZE_NONE   0

#define WM_RESIZE_LEFT   1
#define WM_RESIZE_RIGHT  2
#define WM_RESIZE_TOP    4
#define WM_RESIZE_BOTTOM 8

#define WM_RESIZE_BORDER 6

typedef struct wm
{
    window_t *windows[WINDOW_MAX];
    int count;

    compositor_t *comp;
    cursor_t *cursor;

    //window drag/movement
    int dragging;
    int drag_win;
    int drag_offx;
    int drag_offy;

    //window decoration pui routing
    window_t *hover_win;
    window_t *pressed_win;

    //(corner/edge) resizing
    int resizing;
    int resize_win;
    int resize_dir;
    int resize_mouse_x;
    int resize_mouse_y;
    int resize_win_x;
    int resize_win_y;
    int resize_outer_width;
    int resize_outer_height;
} wm_t;

int WMInit(wm_t *wm, compositor_t *comp, cursor_t *cursor);
void WMUnInit(wm_t *wm);

window_t *WMCreateWindow(
    wm_t *wm,
    int x,
    int y,
    int client_width,
    int client_height
);
int WMDestroyWindow(wm_t *wm, window_t *win);
void WMWindowHidden(wm_t *wm, window_t *win);
void WMCompositeRegion(wm_t *wm, int x, int y, int w, int h);
void WMComposite(wm_t *wm);
void WMBlitWindow(wm_t *wm, window_t *win);
void WMHandleInput(
    wm_t *wm,
    const event_t *ev,
    int mx,
    int my,
    int blocked,
    int captured_above
);

window_t *WMWindowAt(wm_t *wm, int x, int y);
window_t *WMWindowById(wm_t *wm, int id);
int WMResizeAt(wm_t *wm, int x, int y);

#endif
