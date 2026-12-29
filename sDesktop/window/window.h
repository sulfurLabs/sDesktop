//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: window.h
//

#ifndef WINDOW_H
#define WINDOW_H 1

#include <pui.h>

#include "../display/comp.h"
#include "../ipc/ipc.h"
#include "../shm/layer.h"

#define WINDOW_MAX 32 //i dont think if a maximum is good lol
//TODO:
// pyritUI should just replace the last lines with "..."
#define WINDOW_TITLE_MAX 64
#define WINDOW_OWNER_MAX 32

struct wm;

typedef struct
{
    int valid;
    int mapped;
    int rendered;
    uint64_t generation;
    shm_handle_t shm;
    uint32_t *buffers[IPC_WINDOW_BUFFER_COUNT];
    int width;
    int height;
    int stride;
    size_t buffer_size;
} window_pool_t;

typedef struct
{
    int id;
    int x; //(outer win pos)
    int y;

    int outer_width;
    int outer_height;

    int visible;
    int pending_close;
    int close_notified;
    int resize_pending;
    int resize_width;
    int resize_height;
    uint64_t resize_serial;
    uint64_t configure_serial;

    char title[WINDOW_TITLE_MAX];
    char owner[WINDOW_OWNER_MAX];

    uint32_t *deco; //decoration buffer
    int deco_stride;

    uint32_t *buffer; //the apps backbuffer, like wayland wl_shm
    int stride;
    window_pool_t active_pool;
    window_pool_t pending_pool;
    window_pool_t retired_pool;
    int front_buffer;
    int front_width;
    int front_height;

    int release_pending;
    int release_buffer;
    int commit_buffer;
    uint64_t release_serial;
    uint64_t commit_serial;
    uint64_t commit_generation;

    //client area inside the decoration
    // (from Window.content.area)
    int inset_top;
    int inset_right;
    int inset_bottom;
    int inset_left;

    int client_x;
    int client_y;
    int client_width;
    int client_height;

    compositor_t *comp;
    struct wm *wm; //owner for input state cleanup

    /*int dirty;
    int dx;
    int dy;
    int dw;
    int dh;*/
} window_t;

window_t *WindowCreate(int id, int x, int y, int client_width, int client_height);
void WindowDestroy(window_t *win);

void WindowPutPixel(window_t *win, int x, int y, uint32_t color);
void WindowDrawRect(
    window_t *win,
    int x,
    int y,
    int width,
    int height,
    uint32_t color
);

void WindowDamage(window_t *win);
void WindowMove(window_t *win, int x, int y);
void WindowShow(window_t *win);
void WindowHide(window_t *win);

int WindowResize(window_t *win, int client_width, int client_height);
int WindowSetTitle(window_t *win, const char *title);

int WindowResetContext(window_t *win);
int WindowDecorationContains(const window_t *win, int x, int y);
int WindowHandleInput(window_t *win, const pui_InputEvent *event);

#endif
