//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: wm.c
//

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <pui.h>

#include "wm.h"
#include "../ipc/ipc.h"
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

int WMInit(wm_t *wm, compositor_t *comp, cursor_t *cursor)
{
    if (!wm || !comp) return 0;

    memset(wm, 0, sizeof(*wm));
    wm->comp = comp;
    wm->cursor = cursor;
    wm->count = 0;

    Log(":: wm: wm started");
    return 1;
}

void WMUnInit(wm_t *wm)
{
    if (!wm) return;

    wm->hover_win = NULL;
    wm->pressed_win = NULL;
    wm->dragging = 0;
    wm->drag_win = -1;
    wm->resizing = 0;
    wm->resize_win = -1;
    wm->resize_dir = WM_RESIZE_NONE;

    for (int i = 0; i < wm->count; i++)
    {
        window_t *win = wm->windows[i];

        if (!win) continue;

        win->wm = NULL;
        WindowDestroy(win);
        wm->windows[i] = NULL;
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
    int id;

    if (!wm) return NULL;
    if (wm->count >= WINDOW_MAX) return NULL;

    //before first decor render
    id = next_id;
    window_t *win = WindowCreate(
        id,
        x,
        y,
        client_width,
        client_height
    );

    if (!win) return NULL;

    next_id++;
    win->id = id;
    win->comp = wm->comp;
    win->wm = wm;
    wm->windows[wm->count] = win;
    wm->count++;

    //the window rendered its own Window context in WindowCreate
    WindowDamage(win);

    return win;
}

static void WMClearWindowRefs(wm_t *wm, window_t *win)
{
    int index = -1;

    if (!wm || !win) return;

    if (wm->hover_win == win) wm->hover_win = NULL;
    if (wm->pressed_win == win) wm->pressed_win = NULL;

    for (int i = 0; i < wm->count; i++)
    {
        if (wm->windows[i] == win)
        {
            index = i;
            break;
        }
    }

    if (index < 0)
    {
        return;
    }
    if (wm->dragging && wm->drag_win == index)
    {
        wm->dragging = 0;
        wm->drag_win = -1;
    }
    if (wm->resizing && wm->resize_win == index)
    {
        wm->resizing = 0;
        wm->resize_win = -1;
        wm->resize_dir = WM_RESIZE_NONE;
    }
}

void WMWindowHidden(wm_t *wm, window_t *win)
{
    WMClearWindowRefs(wm, win);
}

int WMDestroyWindow(wm_t *wm, window_t *win)
{
    if (!wm || !win) return 0;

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

            WMClearWindowRefs(wm, win);

            if (wm->dragging && wm->drag_win > i)
            {
                wm->drag_win--;
            }
            if (wm->resizing && wm->resize_win > i)
            {
                wm->resize_win--;
            }

            for (int j = i; j < wm->count - 1; j++)
            {
                wm->windows[j] = wm->windows[j + 1];
            }

            wm->count--;
            wm->windows[wm->count] = NULL;

            win->wm = NULL;
            WindowDestroy(win);

            return 1;
        }
    }

    return 0;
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

static void WMBlitScaledRect(
    wm_t *wm,
    const uint32_t *src,
    int stride,
    int src_width,
    int src_height,
    int dst_width,
    int dst_height,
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

    if (!src) return;
    if (src_width <= 0 || src_height <= 0) return;
    if (dst_width <= 0 || dst_height <= 0) return;
    if (stride < src_width) return;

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
        long long py = (long long)(srcy + row) * src_height / dst_height;
        const uint32_t *s;

        if (py < 0) py = 0;
        if (py >= src_height) py = src_height - 1;
        s = src + (size_t)py * stride;

        for (int col = 0; col < w; col++)
        {
            long long px = (long long)(srcx + col) * src_width / dst_width;

            if (px < 0) px = 0;
            if (px >= src_width) px = src_width - 1;
            dst[col] = s[px];
        }
    }

    CompDamage(comp, sx, sy, w, h);
}

static void WMBlitWindowClient(
    wm_t *wm,
    window_t *win,
    int sx,
    int sy,
    int w,
    int h,
    int srcx,
    int srcy
){
    const uint32_t *src = NULL;

    if (!wm || !win) return;

    if (
        win->active_pool.valid &&
        win->active_pool.mapped &&
        win->front_buffer >= 0 &&
        win->front_buffer < IPC_WINDOW_BUFFER_COUNT
    ){
        src = win->active_pool.buffers[win->front_buffer];
    }

    if (
        src &&
        win->active_pool.width > 0 &&
        win->active_pool.height > 0 &&
        win->active_pool.stride >= win->active_pool.width &&
        win->front_width > 0 &&
        win->front_height > 0 &&
        win->front_width <= win->active_pool.width &&
        win->front_height <= win->active_pool.height &&
        win->active_pool.stride >= win->front_width
    ){
        if (
            win->front_width == win->client_width &&
            win->front_height == win->client_height
        ){
            WMBlitRect(
                wm,
                src,
                win->active_pool.stride,
                sx,
                sy,
                w,
                h,
                srcx,
                srcy
            );
        }
        else
        {
            WMBlitScaledRect(
                wm,
                src,
                win->active_pool.stride,
                win->front_width,
                win->front_height,
                win->client_width,
                win->client_height,
                sx,
                sy,
                w,
                h,
                srcx,
                srcy
            );
        }

        return;
    }

    if (!win->buffer) return;

    WMBlitRect(wm, win->buffer, win->stride, sx, sy, w, h, srcx, srcy);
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
        //if (!win->buffer) continue;
        if (content.w <= 0 || content.h <= 0) continue;

        //app content goes over the decoration by client offset
        WMBlitWindowClient(
            wm,
            win,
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

    WMBlitWindowClient(
        wm,
        win,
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

window_t *WMWindowById(wm_t *wm, int id)
{
    if (!wm) return NULL;
    if (id <= 0) return NULL;

    for (int i = 0; i < wm->count; i++)
    {
        window_t *win = wm->windows[i];
        if (!win) continue;
        if (win->id == id) return win;
    }

    return NULL;
}

static int WMResizeDirection(window_t *win, int x, int y)
{
    int left;
    int right;
    int top;
    int bottom;
    int border;
    int dir = WM_RESIZE_NONE;

    if (!win) return WM_RESIZE_NONE;

    if (x < win->x || x >= win->x + win->outer_width) return WM_RESIZE_NONE;
    if (y < win->y || y >= win->y + win->outer_height) return WM_RESIZE_NONE;

    border = win->inset_left;
    if (border > WM_RESIZE_BORDER) border = WM_RESIZE_BORDER;
    left = x < win->x + border;

    border = win->inset_right;
    if (border > WM_RESIZE_BORDER) border = WM_RESIZE_BORDER;
    right = x >= win->x + win->outer_width - border;

    border = win->inset_top;
    if (border > WM_RESIZE_BORDER) border = WM_RESIZE_BORDER;
    top = y < win->y + border;

    border = win->inset_bottom;
    if (border > WM_RESIZE_BORDER) border = WM_RESIZE_BORDER;
    bottom = y >= win->y + win->outer_height - border;

    //keeps the nearest ones
    // cuz small windows overlap
    if (left && right)
    {
        if (x < win->x + win->outer_width / 2) right = 0;
        else left = 0;
    }
    if (top && bottom)
    {
        if (y < win->y + win->outer_height / 2) bottom = 0;
        else top = 0;
    }

    //corners > single edge
    if (left && top) dir = WM_RESIZE_LEFT | WM_RESIZE_TOP;
    else if (right && top) dir = WM_RESIZE_RIGHT | WM_RESIZE_TOP;
    else if (left && bottom) dir = WM_RESIZE_LEFT | WM_RESIZE_BOTTOM;
    else if (right && bottom) dir = WM_RESIZE_RIGHT | WM_RESIZE_BOTTOM;
    else if (left) dir = WM_RESIZE_LEFT;
    else if (right) dir = WM_RESIZE_RIGHT;
    else if (top) dir = WM_RESIZE_TOP;
    else if (bottom) dir = WM_RESIZE_BOTTOM;

    return dir;
}

int WMResizeAt(wm_t *wm, int x, int y)
{
    window_t *win;

    if (!wm) return WM_RESIZE_NONE;
    if (wm->resizing) return wm->resize_dir; //keeps active resize cursor
    if (wm->dragging) return WM_RESIZE_NONE;

    win = WMWindowAt(wm, x, y);
    if (!win) return WM_RESIZE_NONE;

    return WMResizeDirection(win, x, y);
}

static int WMCursorForResize(int dir)
{
    if (
        dir == (WM_RESIZE_LEFT | WM_RESIZE_TOP) ||
        dir == (WM_RESIZE_RIGHT | WM_RESIZE_BOTTOM)
    ) return CUR_TLBRRESIZE;

    if (
        dir == (WM_RESIZE_RIGHT | WM_RESIZE_TOP)  ||
        dir == (WM_RESIZE_LEFT | WM_RESIZE_BOTTOM)
    ) return CUR_TRBLRESIZE;

    if (
        dir == WM_RESIZE_LEFT ||
        dir == WM_RESIZE_RIGHT
    ) return CUR_HRESIZE;

    if (
        dir == WM_RESIZE_TOP ||
        dir == WM_RESIZE_BOTTOM
    ) return CUR_VRESIZE;

    return CUR_NORMAL;
}

static void WMUpdateCursor(wm_t *wm, int mx, int my)
{
    int dir;
    int type;
    int hotx;
    int hoty;

    if (!wm || !wm->cursor) return;

    dir = WMResizeAt(wm, mx, my);
    type = WMCursorForResize(dir);

    if (wm->cursor->type == type) return;

    if (wm->comp)
    {
        CursorGetHotspot(wm->cursor, &hotx, &hoty);
        CompDamage(
            wm->comp,
            wm->cursor->x - hotx,
            wm->cursor->y - hoty,
            wm->cursor->w,
            wm->cursor->h
        );
    }

    MouseSetCursor(wm->cursor, type);

    if (wm->comp)
    {
        CursorGetHotspot(wm->cursor, &hotx, &hoty);
        CompDamage(
            wm->comp,
            wm->cursor->x - hotx,
            wm->cursor->y - hoty,
            wm->cursor->w,
            wm->cursor->h
        );
    }
}

static void WMBringToFront(wm_t *wm, window_t *win)
{
    for (int i = 0; i < wm->count; i++)
    {
        if (wm->windows[i] == win)
        {
            for (int j = i; j < wm->count - 1; j++)
            {
                wm->windows[j] = wm->windows[j + 1];
            }

            wm->windows[wm->count - 1] = win;

            return;
        }
    }
}

static int WMResizeToInt(long long value, int *out)
{
    if (value < INT_MIN || value > INT_MAX) return 0;

    *out = (int)value;

    return 1;
}

static int WMResizeWindow(wm_t *wm, int mx, int my)
{
    window_t *win;
    long long dx;
    long long dy;
    long long x;
    long long y;
    long long w;
    long long h;
    long long min_w;
    long long min_h;
    long long cw;
    long long ch;
    int new_x;
    int new_y;
    int client_width;
    int client_height;
    int old_x;
    int old_y;
    int old_outer_width;
    int old_outer_height;

    if (!wm || !wm->resizing) return 0;
    if (wm->resize_win < 0 || wm->resize_win >= wm->count) return 0;

    win = wm->windows[wm->resize_win];
    if (!win) return 0;

    dx = (long long)mx - wm->resize_mouse_x;
    dy = (long long)my - wm->resize_mouse_y;

    x = wm->resize_win_x;
    y = wm->resize_win_y;
    w = wm->resize_outer_width;
    h = wm->resize_outer_height;

    if (wm->resize_dir & WM_RESIZE_LEFT)
    {
        x += dx;
        w -= dx;
    }
    if (wm->resize_dir & WM_RESIZE_RIGHT)
    {
       w += dx;
    }
    if (wm->resize_dir & WM_RESIZE_TOP)
    {
        y += dy;
        h -= dy;
    }
    if (wm->resize_dir & WM_RESIZE_BOTTOM)
    {
        h += dy;
    }

    //at least one client pixel has to stay inside the decoration
    min_w = 1 + (long long)win->inset_left + win->inset_right;
    min_h = 1 + (long long)win->inset_top + win->inset_bottom;

    if (w < min_w)
    {
        if (wm->resize_dir & WM_RESIZE_LEFT)
        {
            x =
                (long long)wm->resize_win_x +
                wm->resize_outer_width -
                min_w
            ;
        }

        w = min_w;
    }

    if (h < min_h)
    {
        if (wm->resize_dir & WM_RESIZE_TOP)
        {
            y =
                (long long)wm->resize_win_y +
                wm->resize_outer_height -
                min_h
            ;
        }

        h = min_h;
    }

    if (!WMResizeToInt(x, &new_x)) return 0;
    if (!WMResizeToInt(y, &new_y)) return 0;

    cw = w - win->inset_left - win->inset_right;
    ch = h - win->inset_top - win->inset_bottom;

    if (cw < 1 || ch < 1) return 0;
    if (!WMResizeToInt(cw, &client_width)) return 0;
    if (!WMResizeToInt(ch, &client_height)) return 0;

    if (
        new_x == win->x &&
        new_y == win->y &&
        client_width == win->client_width &&
        client_height == win->client_height
    ) return 1;

    old_x = win->x;
    old_y = win->y;
    old_outer_width = win->outer_width;
    old_outer_height = win->outer_height;

    if (!WindowResize(win, client_width, client_height)) return 0;

    //left/top outer window
    // other edge stays
    if (new_x != win->x || new_y != win->y)
    {
        win->x = new_x;
        win->y = new_y;

        if (win->comp)
        {
            CompDamage(
                win->comp,
                old_x,
                old_y,
                old_outer_width,
                old_outer_height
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

    return 1;
}

static int WMWindowListed(wm_t *wm, window_t *win)
{
    if (!wm || !win) return 0;

    for (int i = 0; i < wm->count; i++)
    {
        if (wm->windows[i] == win) return 1;
    }

    return 0;
}

static void WMPuiMove(window_t *win, int mx, int my)
{
    pui_InputEvent ev;

    if (!win || !win->visible) return;

    memset(&ev, 0, sizeof(ev));
    ev.type = PUI_INPUT_POINTER_MOVE;
    ev.x = mx - win->x;
    ev.y = my - win->y;
    WindowHandleInput(win, &ev);
}

static void WMPuiLeave(window_t *win)
{
    pui_InputEvent ev;

    if (!win) return;

    memset(&ev, 0, sizeof(ev));
    ev.type = PUI_INPUT_POINTER_MOVE;
    ev.x = -1;
    ev.y = -1;
    WindowHandleInput(win, &ev);
}

static void WMRouteWindowMove(wm_t *wm, int mx, int my)
{
    window_t *target = NULL;
    window_t *hit;

    if (!wm) return;

    hit = WMWindowAt(wm, mx, my);
    if (hit && WindowDecorationContains(hit, mx, my)) target = hit;

    //drop dead hidden refs firts
    if (
        wm->hover_win &&
        (
            !WMWindowListed(wm, wm->hover_win) ||
            !wm->hover_win->visible
        )
    ){
        wm->hover_win = NULL;
    }

    if (wm->hover_win && wm->hover_win != target)
    {
        WMPuiLeave(wm->hover_win);
        wm->hover_win = NULL;
    }

    if (target)
    {
        wm->hover_win = target;
        WMPuiMove(target, mx, my);
    }
}

static int WMPuiPress(wm_t *wm, window_t *win, int mx, int my)
{
    pui_InputEvent ev;
    int status;

    if (!wm || !win) return 0;
    if (!WindowDecorationContains(win, mx, my)) return 0;

    memset(&ev, 0, sizeof(ev));
    ev.type = PUI_INPUT_POINTER_BUTTON;
    ev.x = mx - win->x;
    ev.y = my - win->y;
    ev.button = PUI_INPUT_BUTTON_LEFT;
    ev.pressed = 1;

    status = WindowHandleInput(win, &ev);
    if (status != PUI_INPUT_CAPTURED) return 0;

    wm->pressed_win = win;

    return 1;
}

static int WMSendWindowClose(window_t *win)
{
    ipc_msg_t msg;
    ipc_window_close_t close_event;

    if (!win) return 0;
    if (!win->owner[0]) return 0;

    memset(&close_event, 0, sizeof(close_event));
    close_event.id = win->id;

    memset(&msg, 0, sizeof(msg));
    msg.type = IM_WINDOWCLOSE;
    msg.size = sizeof(close_event);
    msg.id = 0;
    snprintf(msg.to, sizeof(msg.to), "%s", win->owner);
    memcpy(msg.payload, &close_event, sizeof(close_event));

    return IpcSend(&msg);
}

static void WMPuiRelease(wm_t *wm, int mx, int my)
{
    window_t *win;
    pui_InputEvent ev;
    int pending_close = 0;

    if (!wm) return;

    win = wm->pressed_win;
    if (!win) return;

    if (WMWindowListed(wm, win) && win->visible)
    {
        memset(&ev, 0, sizeof(ev));
        ev.type = PUI_INPUT_POINTER_BUTTON;
        ev.x = mx - win->x;
        ev.y = my - win->y;
        ev.button = PUI_INPUT_BUTTON_LEFT;
        ev.pressed = 0;
        WindowHandleInput(win, &ev);
        pending_close = win->pending_close;
        win->pending_close = 0;
    }

    wm->pressed_win = NULL;

    if (pending_close && !win->close_notified)
    {
        if (WMSendWindowClose(win))
        {
            win->close_notified = 1;
        }
    }
}

static void WMPuiCancel(window_t *win)
{
    pui_InputEvent ev;

    if (!win) return;

    memset(&ev, 0, sizeof(ev));
    ev.type = PUI_INPUT_POINTER_BUTTON;
    ev.x = -1;
    ev.y = -1;
    ev.button = PUI_INPUT_BUTTON_LEFT;
    ev.pressed = 0;
    WindowHandleInput(win, &ev);
}

static int WMCaptureActive(const wm_t *wm)
{
    if (!wm) return 0;

    return wm->pressed_win != NULL || wm->dragging || wm->resizing;
}

static void WMDropWindowCapture(wm_t *wm)
{
    if (!wm) return;

    if (wm->pressed_win)
    {
        window_t *old = wm->pressed_win;

        wm->pressed_win = NULL;
        if (WMWindowListed(wm, old)) WMPuiCancel(old);
    }

    wm->dragging = 0;
    wm->drag_win = -1;
    wm->resizing = 0;
    wm->resize_win = -1;
    wm->resize_dir = WM_RESIZE_NONE;
}

static void WMClearWindowHover(wm_t *wm)
{
    if (!wm) return;
    if (!wm->hover_win) return;

    if (WMWindowListed(wm, wm->hover_win) && wm->hover_win->visible)
    {
        WMPuiLeave(wm->hover_win);
    }

    wm->hover_win = NULL;
}

void WMHandleInput(
    wm_t *wm,
    const event_t *ev,
    int mx,
    int my,
    int blocked,
    int captured_above
){
    if (!wm || !ev) return;

    if (blocked || captured_above)
    {
        WMClearWindowHover(wm);

        if (captured_above)
        {
            WMDropWindowCapture(wm);
            return;
        }
        if (ev->type == EV_MOUSE_BUTTON && ev->code == 1 && ev->value)
        {
            WMDropWindowCapture(wm);
            return;
        }

        if (!WMCaptureActive(wm))
        {
            return;
        }
    }

    if (ev->type == EV_MOUSE_BUTTON && ev->code == 1)
    {
        if (ev->value) //left button down
        {
            window_t *win = WMWindowAt(wm, mx, my);

            //drops older presses
            if (wm->pressed_win)
            {
                window_t *old = wm->pressed_win;

                wm->pressed_win = NULL;

                if (WMWindowListed(wm, old)) WMPuiCancel(old);
            }

            //a press should always stop draging or resizing
            wm->dragging = 0;
            wm->drag_win = -1;
            wm->resizing = 0;
            wm->resize_win = -1;
            wm->resize_dir = WM_RESIZE_NONE;

            if (win)
            {
                int dir;
                int captured;

                captured = WMPuiPress(wm, win, mx, my);

                //now bring clicked window to front
                WMBringToFront(wm, win);
                WindowDamage(win);

                //a pui button keeps this press
                if (!captured)
                {
                    dir = WMResizeDirection(win, mx, my);

                    if (dir != WM_RESIZE_NONE)
                    {
                        wm->resizing = 1;
                        wm->resize_win = wm->count - 1;
                        wm->resize_dir = dir;
                        wm->resize_mouse_x = mx;
                        wm->resize_mouse_y = my;
                        wm->resize_win_x = win->x;
                        wm->resize_win_y = win->y;
                        wm->resize_outer_width = win->outer_width;
                        wm->resize_outer_height = win->outer_height;
                    }
                    else
                    {
                        wm->dragging = 1;
                        wm->drag_offx = mx - win->x;
                        wm->drag_offy = my - win->y;
                        wm->drag_win = wm->count - 1;
                    }
                }
            }
        }
        else //left button up
        {
            WMPuiRelease(wm, mx, my);

            wm->dragging = 0;
            wm->drag_win = -1;
            wm->resizing = 0;
            wm->resize_win = -1;
            wm->resize_dir = WM_RESIZE_NONE;
        }

        if (!blocked) WMUpdateCursor(wm, mx, my);
    }
    else if (ev->type == EV_MOUSE_MOVE)
    {
        if (wm->resizing)
        {
            WMResizeWindow(wm, mx, my);
        }
        else if (wm->dragging)
        {
            if (wm->drag_win >= 0 && wm->drag_win < wm->count)
            {
                window_t *win = wm->windows[wm->drag_win];
                if (win)
                {
                    int nx = mx - wm->drag_offx;
                    int ny = my - wm->drag_offy;

                    WindowMove(win, nx, ny);
                }
            }
        }

        if (!blocked)
        {
            WMUpdateCursor(wm, mx, my);
            WMRouteWindowMove(wm, mx, my);
        }
    }
}
