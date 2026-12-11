//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: window.c
//

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <pui.h>

#include "window.h"
#include "../log.h"

static int ParsePixels(const char *value, int *out)
{
    const char *p = value;
    int pixels = 0;
    int digits = 0;

    if (!value || !out) return 0;

    while (*p == ' ' || *p == '\t') p++;

    while (*p >= '0' && *p <= '9')
    {
        int digit = *p - '0';

        if (pixels > (INT_MAX - digit) / 10) return 0;

        pixels = pixels * 10 + digit;
        p++;
        digits++;
    }

    if (!digits) return 0;

    while (*p == ' ' || *p == '\t') p++;

    if (p[0] == 'p' && p[1] == 'x') p += 2;

    while (*p == ' ' || *p == '\t') p++;

    if (*p) return 0;

    *out = pixels;

    return 1;
}

static int ReadInsets(int insets[4])
{
    char top[32];
    char right[32];
    char bottom[32];
    char left[32];
    int area[4];

    if (!insets) return 0;

    if (!pyrit.GetProperty("Window", "content.area[0]", top, sizeof(top))) return 0;
    if (!pyrit.GetProperty("Window", "content.area[1]", right, sizeof(right))) return 0;
    if (!pyrit.GetProperty("Window", "content.area[2]", bottom, sizeof(bottom))) return 0;
    if (!pyrit.GetProperty("Window", "content.area[3]", left, sizeof(left))) return 0;

    if (!ParsePixels(top, &area[0])) return 0;
    if (!ParsePixels(right, &area[1])) return 0;
    if (!ParsePixels(bottom, &area[2])) return 0;
    if (!ParsePixels(left, &area[3])) return 0;

    if (area[0] < 0 || area[1] < 0 || area[2] < 0 || area[3] < 0) return 0;

    insets[0] = area[0];
    insets[1] = area[1];
    insets[2] = area[2];
    insets[3] = area[3];

    return 1;
}

static int WindowReadInsets(window_t *win)
{
    int insets[4];

    if (!win) return 0;
    if (!ReadInsets(insets)) return 0;

    //top right bottom left
    win->inset_top = insets[0];
    win->inset_right = insets[1];
    win->inset_bottom = insets[2];
    win->inset_left = insets[3];

    return 1;
}

static int SizeAdd(int a, int b, int *out)
{
    if (a < 0 || b < 0) return 0;
    if (a > INT_MAX - b) return 0;

    *out = a + b;

    return 1;
}

static int BufferBytes(int width, int height, size_t *out)
{
    size_t pixels;

    if (width <= 0 || height <= 0) return 0;

    if ((size_t)height > (size_t)-1 / (size_t)width) return 0;

    pixels = (size_t)width * (size_t)height;
    if (pixels > (size_t)-1 / 4) return 0;

    *out = pixels * 4;

    return 1;
}

static int CalcOuter(
    int client_width,
    int client_height,
    const int insets[4],
    int *outer_width,
    int *outer_height
){
    int width;
    int height;

    if (!insets || !outer_width || !outer_height) return 0;
    if (client_width <= 0 || client_height <= 0) return 0;

    if (!SizeAdd(client_width, insets[3], &width)) return 0;
    if (!SizeAdd(width, insets[1], &width)) return 0;
    if (!SizeAdd(client_height, insets[0], &height)) return 0;
    if (!SizeAdd(height, insets[2], &height)) return 0;

    *outer_width = width;
    *outer_height = height;

    return 1;
}

//just decoration is made with pyritUI
static int WindowRenderBuffer(
    window_t *win,
    uint32_t *deco,
    int outer_width,
    int outer_height,
    int deco_stride
){
    char width[24];
    char height[24];
    //pui_Arg args[3];
    //pui_Args list;
    pui_Target target;

    if (!win || !deco) return 0;
    if (outer_width <= 0 || outer_height <= 0) return 0;
    if (deco_stride < outer_width) return 0;

    snprintf(width, sizeof(width), "%d", outer_width);
    snprintf(height, sizeof(height), "%d", outer_height);

    //all windows have the same property names
    // so we need to reset them every new draw
    if (!pyrit.SetProperty("Window", "title", win->title)) return 0;
    if (!pyrit.SetProperty("Window", "width", width)) return 0;
    if (!pyrit.SetProperty("Window", "height", height)) return 0;

    target = (pui_Target)
    {
        deco,
        outer_width,
        outer_height,
        deco_stride,
        0,
        0,
        outer_width,
        outer_height
    };

    return pyrit.RenderContext("Window", &target);
}

static int WindowRender(window_t *win)
{
    if (!win) return 0;

    if (!WindowRenderBuffer(
        win,
        win->deco,
        win->outer_width,
        win->outer_height,
        win->deco_stride
    )) return 0;

    WindowDamage(win);

    return 1;
}

window_t *WindowCreate(int x, int y, int client_width, int client_height)
{
    window_t *win;
    size_t deco_bytes;
    size_t client_bytes;
    int outer_width;
    int outer_height;
    int insets[4];

    if (client_width <= 0 || client_height <= 0) return NULL;

    win = malloc(sizeof(window_t));
    if (!win) return NULL;

    memset(win, 0, sizeof(*win));

    win->id = -1;
    win->x = x;
    win->y = y;
    win->client_width = client_width;
    win->client_height = client_height;
    win->visible = 1;

    snprintf(win->title, sizeof(win->title), "sWindow");

    if (!WindowReadInsets(win))
    {
        free(win);
        return NULL;
    }

    insets[0] = win->inset_top;
    insets[1] = win->inset_right;
    insets[2] = win->inset_bottom;
    insets[3] = win->inset_left;

    if (
        !CalcOuter(
            client_width,
            client_height,
            insets,
            &outer_width,
            &outer_height
        )
    ){
        free(win);
        return NULL;
    }

    if (!BufferBytes(outer_width, outer_height, &deco_bytes))
    {
        free(win);
        return NULL;
    }
    if (!BufferBytes(client_width, client_height, &client_bytes))
    {
        free(win);
        return NULL;
    }

    win->deco = malloc(deco_bytes);
    win->buffer = malloc(client_bytes);
    if (!win->deco)
    {
        free(win);
        return NULL;
    }
    if (!win->buffer)
    {
        free(win->deco);
        free(win);
        return NULL;
    }

    memset(win->deco, 0, deco_bytes);
    memset(win->buffer, 0, client_bytes);

    win->outer_width = outer_width;
    win->outer_height = outer_height;
    win->deco_stride = outer_width;
    win->stride = client_width;
    win->client_x = win->inset_left;
    win->client_y = win->inset_top;

    if (!WindowRender(win))
    {
        free(win->deco);
        free(win->buffer);
        free(win);

        return NULL;
    }

    return win;
}

int WindowSetTitle(window_t *win, const char *title)
{
    char old[WINDOW_TITLE_MAX];

    if (!win) return 0;

    snprintf(old, sizeof(old), "%s", win->title);
    snprintf(win->title, sizeof(win->title), "%s", title ? title : "");

    //title is drawn by the Window context
    if (!WindowRender(win))
    {
        //keeps the old title if smth fails
        snprintf(win->title, sizeof(win->title), "%s", old);

        return 0;
    }

    return 1;
}

void WindowDestroy(window_t *win)
{
    if (!win) return;

    if (win->deco)
    {
        free(win->deco);
        win->deco = NULL;
    }
    if (win->buffer)
    {
        free(win->buffer);
        win->buffer = NULL;
    }

    free(win);
}

void WindowPutPixel(window_t *win, int x, int y, uint32_t color)
{
    if (!win) return;
    if (!win->buffer) return;
    if (x < 0 || x >= win->client_width) return;
    if (y < 0 || y >= win->client_height) return;

    win->buffer[y * win->stride + x] = color;
    WindowDamage(win);
}

//this as a test for the window buffer
// cuz we dont have a libdesktop yet
void WindowDrawRect(
    window_t *win,
    int x,
    int y,
    int width,
    int height,
    uint32_t color
){
    if (!win) return;
    if (!win->buffer) return;
    if (width <= 0 || height <= 0) return;
    if (x < 0) { width += x; x = 0; }
    if (y < 0) { height += y; y = 0; }
    if (x + width > win->client_width) width = win->client_width - x;
    if (y + height > win->client_height) height = win->client_height - y;
    if (width <= 0 || height <= 0) return;

    for (int py = 0; py < height; py++)
    {
        uint32_t *row = win->buffer + (size_t)(y + py) * win->stride + x;
        for (int px = 0; px < width; px++) row[px] = color;
    }

    WindowDamage(win);
}

void WindowDamage(window_t *win)
{
    int ex;
    int ey;
    int nx;
    int ny;
    if (!win) return;

    //outer window is dirty
    /*win->dirty = 1;
    win->dx = 0;
    win->dy = 0;
    win->dw = win->outer_width;
    win->dh = win->outer_height;*/

    if (win->comp)
    {
        CompDamage(
            win->comp,
            win->x,
            win->y,
            win->outer_width,
            win->outer_height
        );
    }
/*
    nx = win->dx < x ? win->dx : x;
    ny = win->dy < y ? win->dy : y;
    ex = win->dx + win->dw > x + w ? win->dx + win->dw : x + w;
    ey = win->dy + win->dh > y + h ? win->dy + win->dh : y + h;*/

    /*win->dx = 0;
    win->dy = 0;
    win->dw = win->outer_;
    win->dh = ey - ny;*/
}

void WindowMove(window_t *win, int x, int y)
{
    int oldx;
    int oldy;

    if (!win) return;

    oldx = win->x;
    oldy = win->y;

    win->x = x;
    win->y = y;

    //moving only changes where the buffer is composited
    // the ui doesnt need to rerender
    if (win->comp)
    {
        CompDamage(
            win->comp,
            oldx,
            oldy,
            win->outer_width,
            win->outer_height
        );

        CompDamage(
            win->comp,
            win->x,
            win->y,
            win->outer_width,
            win->outer_height
        );
    }
}

int WindowResize(window_t *win, int client_width, int client_height)
{
    uint32_t *newdeco;
    uint32_t *newclient;
    size_t deco_bytes;
    size_t client_bytes;
    int insets[4];
    int outer_width;
    int outer_height;
    int old_outer_width;
    int old_outer_height;
    int cpyw;
    int cpyh;

    if (!win) return 0;
    if (client_width <= 0 || client_height <= 0) return 0;
    if (!ReadInsets(insets)) return 0;

    if (
        !CalcOuter(
            client_width,
            client_height,
            insets,
            &outer_width,
            &outer_height
        )
    ) return 0;

    if (!BufferBytes(outer_width, outer_height, &deco_bytes)) return 0;
    if (!BufferBytes(client_width, client_height, &client_bytes)) return 0;

    newdeco = malloc(deco_bytes);
    newclient = malloc(client_bytes);
    if (!newdeco) return 0;
    if (!newclient)
    {
        free(newdeco);
        return 0;
    }

    memset(newdeco, 0, deco_bytes);
    memset(newclient, 0, client_bytes);

    cpyw = client_width < win->client_width ? client_width : win->client_width;
    cpyh = client_height < win->client_height ? client_height : win->client_height;

    if (win->buffer)
    {
        for (int y = 0; y < cpyh; y++)
        {
            memcpy(
                newclient + (size_t)y * client_width,
                win->buffer + (size_t)y * win->stride,
                (size_t)cpyw * 4
            );
        }
    }

    //before old buffers r replaced
    if (!WindowRenderBuffer(
        win,
        newdeco,
        outer_width,
        outer_height,
        outer_width
    )){
        free(newdeco);
        free(newclient);

        return 0;
    }

    old_outer_width = win->outer_width;
    old_outer_height = win->outer_height;

    //the old outer window needs a redraw too
    if (win->comp)
    {
        CompDamage(
            win->comp,
            win->x,
            win->y,
            old_outer_width,
            old_outer_height
        );
    }

    free(win->deco);
    free(win->buffer);

    win->deco = newdeco;
    win->deco_stride = outer_width;
    win->buffer = newclient;
    win->stride = client_width;

    win->outer_width = outer_width;
    win->outer_height = outer_height;
    win->client_width = client_width;
    win->client_height = client_height;
    win->inset_top = insets[0];
    win->inset_right = insets[1];
    win->inset_bottom = insets[2];
    win->inset_left = insets[3];
    win->client_x = win->inset_left;
    win->client_y = win->inset_top;

    //outer rect
    WindowDamage(win);
}

//also needs a event when its back so the
// ui system knows when it needs to draw again
void WindowShow(window_t *win)
{
    if (!win) return;

    win->visible = 1;
    WindowDamage(win);
}

//the ui lib needs to get a event when a window is hidden so its content
// will not be drawn to save power and a bit memory
void WindowHide(window_t *win)
{
    if (!win) return;

    WindowDamage(win);
    win->visible = 0;
}
