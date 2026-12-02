//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: wm.c
//

#include <string.h>

#include <pui.h>

#include "wm.h"
#include "../log.h"

static int next_id = 1;

typedef struct
{
    int x;
    int y;
    int w;
    int h;
} wm_rect_t;

static wm_rect_t WMRectIntersect(wm_rect_t a, wm_rect_t b)
{
    wm_rect_t r;
    int ax2 = a.x + a.w;
    int ay2 = a.y + a.h;
    int bx2 = b.x + b.w;
    int by2 = b.y + b.h;
    int x1 = a.x > b.x ? a.x : b.x;
    int y1 = a.y > b.y ? a.y : b.y;
    int x2 = ax2 < bx2 ? ax2 : bx2;
    int y2 = ay2 < by2 ? ay2 : by2;

    r.x = x1;
    r.y = y1;
    r.w = x2 > x1 ? x2 - x1 : 0;
    r.h = y2 > y1 ? y2 - y1 : 0;

    return r;
}

int WMInit(wm_t *wm, compositor_t *comp)
{
    if (!wm || !comp) return 0;

    memset(wm, 0, sizeof(*wm));
    wm->comp = comp;
    wm->count = 0;

    Log(":: wm: wm started");
    return 1;
}

void WMUnInit(wm_t *wm)
{
    if (!wm) return;

    for (int i = 0; i < wm->count; i++)
    {
        WindowDestroy(wm->windows[i]);
    }

    wm->count = 0;
}

window_t *WMCreateWindow(
    wm_t *wm,
    int x,
    int y,
    int client_width,
    int client_height
){
    if (!wm) return NULL;
    if (wm->count >= WINDOW_MAX) return NULL;

    window_t *win = WindowCreate(x, y, client_width, client_height);
    if (!win) return NULL;

    win->id = next_id++;
    win->comp = wm->comp;
    wm->windows[wm->count] = win;
    wm->count++;

    //the window rendered its own Window context in WindowCreate
    WindowDamage(win);

    return win;
}

void WMDestroyWindow(wm_t *wm, window_t *win)
{
    if (!wm || !win) return;

    for (int i = 0; i < wm->count; i++)
    {
        if (wm->windows[i] == win)
        {
            if (wm->comp)
            {
                CompDamage(
                    wm->comp,
                    win->x,
                    win->y,
                    win->outer_width,
                    win->outer_height
                );
            }

            WindowDestroy(win);

            for (int j = i; j < wm->count - 1; j++)
            {
                wm->windows[j] = wm->windows[j + 1];
            }

            wm->count--;
            return;
        }
    }
}

static void WMBlitRect(
    wm_t *wm,
    const uint32_t *src,
    int stride,
    int sx,
    int sy,
    int w,
    int h,
    int srcx,
    int srcy
){
    compositor_t *comp = wm->comp;
    int sw = CompWidth(comp);
    int sh = CompHeight(comp);
    int ox = sx;
    int oy = sy;

    //clamp to screen
    if (sx < 0) { w += sx; sx = 0; }
    if (sy < 0) { h += sy; sy = 0; }
    if (sx + w > sw) w = sw - sx;
    if (sy + h > sh) h = sh - sy;
    if (w <= 0 || h <= 0) return;

    //the clamped part isnt drawn
    srcx += sx - ox;
    srcy += sy - oy;

    for (int row = 0; row < h; row++)
    {
        uint32_t *dst = comp->fb.back + (size_t)(sy + row) * comp->fb.width + sx;
        const uint32_t *s = src + (size_t)(srcy + row) * stride + srcx;
        for (int col = 0; col < w; col++) dst[col] = s[col];
    }

    CompDamage(comp, sx, sy, w, h);
}

void WMCompositeRegion(wm_t *wm, int x, int y, int w, int h)
{
    wm_rect_t damage;

    if (!wm || !wm->comp) return;
    if (w <= 0 || h <= 0) return;

    compositor_t *comp = wm->comp;
    int sw = CompWidth(comp);
    int sh = CompHeight(comp);

    //clamp to screen
    int dx = x < 0 ? 0 : x;
    int dy = y < 0 ? 0 : y;
    int dw = w;
    int dh = h;

    if (dx + dw > sw) dw = sw - dx;
    if (dy + dh > sh) dh = sh - dy;
    if (dw <= 0 || dh <= 0) return;

    damage = (wm_rect_t){ dx, dy, dw, dh };

    //when a window gets focused it will go into front of z order
    for (int i = 0; i < wm->count; i++)
    {
        window_t *win = wm->windows[i];
        wm_rect_t outer;
        wm_rect_t client;
        wm_rect_t deco;
        wm_rect_t content;

        if (!win || !win->visible) continue;

        outer = (wm_rect_t)
        {
            win->x,
            win->y,
            win->outer_width,
            win->outer_height
        };
        deco = WMRectIntersect(damage, outer);
        if (deco.w <= 0 || deco.h <= 0) continue;

        //decoration first
        if (win->deco)
        {
            WMBlitRect(
                wm,
                win->deco,
                win->deco_stride,
                deco.x,
                deco.y,
                deco.w,
                deco.h,
                deco.x - win->x,
                deco.y - win->y
            );
        }

        client = (wm_rect_t)
        {
            win->x + win->client_x,
            win->y + win->client_y,
            win->client_width,
            win->client_height
        };

        content = WMRectIntersect(damage, client);
        if (!win->buffer) continue;
        if (content.w <= 0 || content.h <= 0) continue;

        //app content goes over the decoration by client offset
        WMBlitRect(
            wm,
            win->buffer,
            win->stride,
            content.x,
            content.y,
            content.w,
            content.h,
            content.x - client.x,
            content.y - client.y
        );
    }
}

void WMComposite(wm_t *wm)
{
    if (!wm || !wm->comp) return;

    //first draw is a full screen draw
    WMCompositeRegion(wm, 0, 0, CompWidth(wm->comp), CompHeight(wm->comp));
}

void WMBlitWindow(wm_t *wm, window_t *win)
{
    if (!wm || !win) return;
    if (!win->visible) return;

    if (win->deco)
    {
        WMBlitRect(
            wm,
            win->deco,
            win->deco_stride,
            win->x,
            win->y,
            win->outer_width,
            win->outer_height,
            0,
            0
        );
    }

    if (!win->buffer) return;

    WMBlitRect(
        wm,
        win->buffer,
        win->stride,
        win->x + win->client_x,
        win->y + win->client_y,
        win->client_width,
        win->client_height,
        0,
        0
    );
}

window_t *WMWindowAt(wm_t *wm, int x, int y)
{
    if (!wm) return NULL;

    for (int i = wm->count - 1; i >= 0; i--)
    {
        window_t *win = wm->windows[i];
        if (!win || !win->visible) continue;
        if (
            x >= win->x && x < win->x + win->outer_width &&
            y >= win->y && y < win->y + win->outer_height
        ) return win;
    }

    return NULL;
}

void WMHandleInput(wm_t *wm, const event_t *ev, int mx, int my)
{
    if (!wm || !ev) return;

    if (ev->type == EV_MOUSE_BUTTON && ev->code == 1)
    {
        if (ev->value) //left button down
        {
            window_t *win = WMWindowAt(wm, mx, my);
            if (win)
            {
                //now bring clicked window to front
                for (int i = 0; i < wm->count; i++)
                {
                    if (wm->windows[i] == win)
                    {
                        //removes it from its current spot
                        for (int j = i; j < wm->count - 1; j++)
                        {
                            wm->windows[j] = wm->windows[j + 1];
                        }

                        wm->windows[wm->count - 1] = win;

                        break;
                    }
                }

                wm->dragging = 1;
                wm->drag_offx = mx - win->x;
                wm->drag_offy = my - win->y;

                wm->drag_win = wm->count - 1;
            }
        }
        else //left button up
        {
            wm->dragging = 0;
            wm->drag_win = -1;
        }
    }
    else if (ev->type == EV_MOUSE_MOVE && wm->dragging)
    {
        if (wm->drag_win >= 0 && wm->drag_win < wm->count)
        {
            window_t *win = wm->windows[wm->drag_win];
            if (!win) return;

            int nx = mx - wm->drag_offx;
            int ny = my - wm->drag_offy;

            WindowMove(win, nx, ny);

            //if (wm->comp) CompDamage(wm->comp, oldx, oldy, win->width, win->height);
            //if (wm->comp) CompDamage(wm->comp, win->x, win->y, win->width, win->height);
        }
    }
}
