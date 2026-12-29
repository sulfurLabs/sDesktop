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
#include "../wm/wm.h"
#include "../ids.h"
#include "../log.h"

#define WINDOW_CONTEXT "Window"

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

static int WindowGetProperty(
    window_t *win,
    const char *name,
    char *value,
    size_t value_size
){
    pui_Event event = { 0 };

    if (!win || !value) return 0;

    event.type = PUI_EVENT_GET_PROPERTY;
    event.context = WINDOW_CONTEXT;
    event.owner = win;
    event.request.get_property.name = name;
    event.request.get_property.value = value;
    event.request.get_property.size = value_size;

    return pyrit.Event(&event);
}

static int WindowSetProperty(
    window_t *win,
    const char *name,
    const char *value
){
    pui_Event event = { 0 };

    if (!win || !value) return 0;

    event.type = PUI_EVENT_SET_PROPERTY;
    event.context = WINDOW_CONTEXT;
    event.owner = win;
    event.request.set_property.name = name;
    event.request.set_property.value = value;

    return pyrit.Event(&event);
}

static int WindowRemoveProperty(window_t *win, const char *name)
{
    pui_Event event = { 0 };

    if (!win || !name) return 0;

    event.type = PUI_EVENT_REMOVE_PROPERTY;
    event.context = WINDOW_CONTEXT;
    event.owner = win;
    event.request.remove_property.name = name;

    return pyrit.Event(&event);
}

static void WindowRestoreProperty(
    window_t *win,
    const char *name,
    const char *old,
    int existed
){
    if (existed)
    {
        WindowSetProperty(win, name, old);
    }
    else
    {
        WindowRemoveProperty(win, name);
    }
}

static void WindowOnClick(const char *id, void *user)
{
    window_t *win = (window_t *)user;

    if (!win) return;
    if (DesktopIdMatch(id, WINCLOSE))
    {
        win->pending_close = 1;
    }
}

static int WindowSetInput(window_t *win)
{
    pui_Event event = { 0 };
    pui_Input input =
    {
        .OnClick = WindowOnClick,
        .OnHover = NULL,
        .user = win
    };

    if (!win) return 0;

    event.type = PUI_EVENT_SET_INPUT;
    event.context = WINDOW_CONTEXT;
    event.owner = win;
    event.request.set_input.input = &input;

    return pyrit.Event(&event);
}

static int WindowInitProperties(window_t *win)
{
    char width[24];
    char height[24];

    if (!win) return 0;

    snprintf(width, sizeof(width), "%d", win->outer_width);
    snprintf(height, sizeof(height), "%d", win->outer_height);

    if (!WindowSetProperty(win, "title", win->title)) return 0;
    if (!WindowSetProperty(win, "width", width)) return 0;
    if (!WindowSetProperty(win, "height", height)) return 0;
    if (!WindowSetInput(win)) return 0;

    return 1;
}

static void WindowReleaseContext(window_t *win)
{
    pui_Event event = { 0 };

    if (!win) return;

    event.type = PUI_EVENT_RELEASE;
    event.context = WINDOW_CONTEXT;
    event.owner = win;

    pyrit.Event(&event);
}

static int ReadInsets(window_t *win, int insets[4])
{
    char top[32];
    char right[32];
    char bottom[32];
    char left[32];
    int area[4];

    if (!insets) return 0;
    if (!win) return 0;

    if (!WindowGetProperty(win, "content.area[0]", top, sizeof(top))) return 0;
    if (!WindowGetProperty(win, "content.area[1]", right, sizeof(right))) return 0;
    if (!WindowGetProperty(win, "content.area[2]", bottom, sizeof(bottom))) return 0;
    if (!WindowGetProperty(win, "content.area[3]", left, sizeof(left))) return 0;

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
    if (!ReadInsets(win, insets)) return 0;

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
    int deco_stride,
    int dx,
    int dy,
    int dw,
    int dh,
    pui_EventResult *outResult
){
    pui_Target target;
    pui_Event event = { 0 };

    if (outResult) memset(outResult, 0, sizeof(*outResult));

    if (!win || !deco) return 0;
    if (outer_width <= 0 || outer_height <= 0) return 0;
    if (deco_stride < outer_width) return 0;

    target = (pui_Target)
    {
        deco,
        outer_width,
        outer_height,
        deco_stride,
        dx,
        dy,
        dw,
        dh
    };

    event.type = PUI_EVENT_RENDER;
    event.context = WINDOW_CONTEXT;
    event.owner = win;
    event.request.render.target = &target;

    if (!pyrit.Event(&event)) return 0;

    if (outResult) *outResult = event.result;

    return 1;
}

static int WindowRender(window_t *win)
{
    if (!win) return 0;

    if (!WindowRenderBuffer(
        win,
        win->deco,
        win->outer_width,
        win->outer_height,
        win->deco_stride,
        0,
        0,
        win->outer_width,
        win->outer_height,
        NULL
    )) return 0;

    WindowDamage(win);

    return 1;
}

//0 = failed, 1 = partial render, 2 = full render needed
static int WindowRenderRegion(
    window_t *win,
    int x,
    int y,
    int w,
    int h
){
    long long x1;
    long long y1;
    long long x2;
    long long y2;
    pui_EventResult renderResult;
    int cx;
    int cy;
    int cw;
    int ch;

    if (!win || !win->deco) return 0;
    if (w <= 0 || h <= 0) return 0;

    x1 = x;
    y1 = y;
    x2 = x1 + w;
    y2 = y1 + h;

    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > win->outer_width) x2 = win->outer_width;
    if (y2 > win->outer_height) y2 = win->outer_height;
    if (x2 <= x1 || y2 <= y1) return 0;

    cx = (int)x1;
    cy = (int)y1;
    cw = (int)(x2 - x1);
    ch = (int)(y2 - y1);

    if (!WindowRenderBuffer(
        win,
        win->deco,
        win->outer_width,
        win->outer_height,
        win->deco_stride,
        cx,
        cy,
        cw,
        ch,
        &renderResult
    )) return 0;

    //layout changes/full damage need the whole decor redrawn
    if (
        renderResult.full ||
        (renderResult.change & (PUI_CHANGE_LAYOUT | PUI_CHANGE_FULL_DAMAGE))
    ) {
        //if (!WindowRender(win)) return 0;

        return 2;
    }

    if (win->comp)
    {
        CompDamage(
            win->comp,
            win->x + cx,
            win->y + cy,
            cw,
            ch
        );
    }

    return 1;
}

static void WindowApplyDamage(window_t *win, const pui_EventResult *result)
{
    int rendered = 0;
    int needFull = 0;

    if (!win || !result) return;
    if (
        !(result->change & (
            PUI_CHANGE_PAINT |
            PUI_CHANGE_LAYOUT |
            PUI_CHANGE_FULL_DAMAGE
        ))
    ) return;

    if (
        result->full ||
        (result->change & (PUI_CHANGE_LAYOUT | PUI_CHANGE_FULL_DAMAGE))
    ){
        needFull = 1;
    }
    else
    {
        for (int i = 0; i < result->count; i++)
        {
            const pui_Damage *damage = &result->damage[i];
            int status;

            if (damage->width <= 0 || damage->height <= 0) continue;

            status = WindowRenderRegion(
                win,
                damage->x,
                damage->y,
                damage->width,
                damage->height
            );

            if (status != 1)
            {
                needFull = 1;

                break;
            }

            rendered = 1;
        }

        if (!rendered) needFull = 1;
    }

    if (needFull )
    {
        if (!WindowRender(win)) WindowDamage(win);
    }
}

window_t *WindowCreate(int id, int x, int y, int client_width, int client_height)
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

    win->id = id;
    win->x = x;
    win->y = y;
    win->client_width = client_width;
    win->client_height = client_height;
    win->visible = 1;
    win->front_buffer = 0;
    win->release_pending = 0;
    win->release_buffer = -1;
    win->release_serial = 0;
    win->commit_serial = 0;
    win->commit_buffer = -1;

    snprintf(win->title, sizeof(win->title), "sWindow");

    if (!WindowReadInsets(win))
    {
        WindowDestroy(win);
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
        WindowDestroy(win);
        return NULL;
    }

    if (!BufferBytes(outer_width, outer_height, &deco_bytes))
    {
        WindowDestroy(win);
        return NULL;
    }
    if (!BufferBytes(client_width, client_height, &client_bytes))
    {
        WindowDestroy(win);
        return NULL;
    }

    win->deco = malloc(deco_bytes);
    win->buffer = malloc(client_bytes);
    if (!win->deco)
    {
        WindowDestroy(win);
        return NULL;
    }
    if (!win->buffer)
    {
        WindowDestroy(win);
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

    if (!WindowInitProperties(win))
    {
        WindowDestroy(win);
        return NULL;
    }
    if (!WindowRender(win))
    {
        WindowDestroy(win);

        return NULL;
    }

    return win;
}

int WindowSetTitle(window_t *win, const char *title)
{
    char old[WINDOW_TITLE_MAX];
    char next[WINDOW_TITLE_MAX];
    char oldTitle[PUI_ARGS_MAX];
    int hadTitle;
    int changed;

    if (!win) return 0;

    snprintf(next, sizeof(next), "%s", title ? title : "");
    changed = strcmp(win->title, next) != 0;

    if (changed)
    {
        snprintf(old, sizeof(old), "%s", win->title);

        oldTitle[0] = '\0';
        hadTitle = WindowGetProperty(
            win,
            "title",
            oldTitle,
            sizeof(oldTitle)
        );

        if (!WindowSetProperty(win, "title", next))
        {
            return 0;
        }

        snprintf(win->title, sizeof(win->title), "%s", next);
    }

    //title is drawn by the Window context
    if (!WindowRender(win))
    {
        if (changed)
        {
            //keeps the old title if smth fails
            snprintf(win->title, sizeof(win->title), "%s", old);
            WindowRestoreProperty(win, "title", oldTitle, hadTitle);
        }

        return 0;
    }

    return 1;
}

static void WindowPoolDestroy(window_pool_t *pool)
{
    if (!pool) return;
    if (pool->shm.id == 0 || !pool->shm.mapping || pool->shm.size == 0)
    {
        pool->mapped = 0;
        return;
    }

    if (ShmUnmap(&pool->shm)) pool->mapped = 0;
}

void WindowDestroy(window_t *win)
{
    if (!win) return;

    WindowReleaseContext(win);

    WindowPoolDestroy(&win->active_pool);
    WindowPoolDestroy(&win->pending_pool);
    WindowPoolDestroy(&win->retired_pool);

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

int WindowResetContext(window_t *win)
{
    if (!win) return 0;

    WindowReleaseContext(win);

    if (!WindowInitProperties(win))
    {
        WindowReleaseContext(win);

        return 0;
    }

    return 1;
}

int WindowDecorationContains(const window_t *win, int x, int y)
{
    long long px = x;
    long long py = y;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long cx;
    long long cy;
    long long cr;
    long long cb;

    if (!win) return 0;

    left = win->x;
    top = win->y;
    right = left + win->outer_width;
    bottom = top + win->outer_height;

    if (px < left || px >= right || py < top || py >= bottom) return 0;

    //the client buffer covers this part
    cx = left + win->client_x;
    cy = top + win->client_y;
    cr = cx + win->client_width;
    cb = cy + win->client_height;

    if (px >= cx && px < cr && py >= cy && py < cb) return 0;

    return 1;
}

static int WindowSendInput(
    window_t *win,
    const pui_InputEvent *event,
    pui_EventResult *outResult
){
    pui_Event request = { 0 };
    int status;

    if (!win || !event) return PUI_INPUT_IGNORED;

    request.type = PUI_EVENT_INPUT;
    request.context = WINDOW_CONTEXT;
    request.owner = win;
    request.request.input.event = event;

    status = pyrit.Event(&request);
    if (outResult) *outResult = request.result;

    return status;
}

int WindowHandleInput(window_t *win, const pui_InputEvent *event)
{
    pui_EventResult result = { 0 };
    int status = WindowSendInput(win, event, &result);

    if (status == PUI_INPUT_REDRAW)
    {
        WindowApplyDamage(win, &result);
    }

    return status;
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
    int uses_shm;
    char width[24];
    char height[24];
    char oldWidth[PUI_ARGS_MAX];
    char oldHeight[PUI_ARGS_MAX];
    int hadWidth;
    int hadHeight;
    int setWidth = 0;
    int setHeight = 0;

    if (!win) return 0;
    if (client_width <= 0 || client_height <= 0) return 0;
    if (!ReadInsets(win, insets)) return 0;

    uses_shm =
        win->active_pool.valid &&
        win->active_pool.buffers[0] != NULL
    ;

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
    if (!uses_shm)
    {
        if (!BufferBytes(client_width, client_height, &client_bytes)) return 0;
    }

    newdeco = malloc(deco_bytes);
    newclient = NULL;
    if (!newdeco) return 0;

    if (!uses_shm)
    {
        newclient = malloc(client_bytes);
        if (!newclient)
        {
            free(newdeco);
            return 0;
        }
    }

    memset(newdeco, 0, deco_bytes);
    if (newclient) memset(newclient, 0, client_bytes);

    cpyw = client_width < win->client_width ? client_width : win->client_width;
    cpyh = client_height < win->client_height ? client_height : win->client_height;

    if (!uses_shm && win->buffer)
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

    if (outer_width != win->outer_width)
    {
        snprintf(width, sizeof(width), "%d", outer_width);
        oldWidth[0] = '\0';
        hadWidth = WindowGetProperty(
            win,
            "width",
            oldWidth,
            sizeof(oldWidth)
        );

        if (!WindowSetProperty(win, "width", width)) goto rollback;
        setWidth = 1;
    }
    if (outer_height != win->outer_height)
    {
        snprintf(height, sizeof(height), "%d", outer_height);
        oldHeight[0] = '\0';
        hadHeight = WindowGetProperty(
            win,
            "height",
            oldHeight,
            sizeof(oldHeight)
        );

        if (!WindowSetProperty(win, "height", height)) goto rollback;
        setHeight = 1;
    }

    //before old buffers r replaced
    if (!WindowRenderBuffer(
        win,
        newdeco,
        outer_width,
        outer_height,
        outer_width,
        0,
        0,
        outer_width,
        outer_height,
        NULL
    )) goto rollback;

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

    if (!uses_shm)
    {
        free(win->buffer);
        win->buffer = newclient;
        win->stride = client_width;
    }

    win->deco = newdeco;
    win->deco_stride = outer_width;
    //win->buffer = newclient;
    //win->stride = client_width;

    if (
        win->client_width != client_width ||
        win->client_height != client_height
    ){
        if (win->configure_serial == (uint64_t)-1)
        {
            win->configure_serial = 1;
        }
        else
        {
            win->configure_serial++;
        }

        win->resize_pending = 1;
        win->resize_width = client_width;
        win->resize_height = client_height;
        win->resize_serial = win->configure_serial;
    }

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

    return 1;

rollback:
    if (setHeight)
    {
        WindowRestoreProperty(win, "height", oldHeight, hadHeight);
    }
    if (setWidth)
    {
        WindowRestoreProperty(win, "width", oldWidth, hadWidth);
    }

    free(newdeco);
    free(newclient);

    return 0;
}

static void WindowClearInput(window_t *win)
{
    pui_InputEvent ev;

    if (!win) return;

    //drops hover
    memset(&ev, 0, sizeof(ev));
    ev.type = PUI_INPUT_POINTER_MOVE;
    ev.x = -1;
    ev.y = -1;
    WindowSendInput(win, &ev, NULL);

    //releases button presses
    memset(&ev, 0, sizeof(ev));
    ev.type = PUI_INPUT_POINTER_BUTTON;
    ev.x = -1;
    ev.y = -1;
    ev.button = PUI_INPUT_BUTTON_LEFT;
    ev.pressed = 0;
    WindowSendInput(win, &ev, NULL);
}

//also needs a event when its back so the
// ui system knows when it needs to draw again
void WindowShow(window_t *win)
{
    if (!win) return;

    win->visible = 1;
    if (!WindowRender(win)) WindowDamage(win);
}

//the ui lib needs to get a event when a window is hidden so its content
// will not be drawn to save power and a bit memory
void WindowHide(window_t *win)
{
    if (!win) return;

    WindowClearInput(win);
    WindowDamage(win);
    win->visible = 0;

    if (win->wm) WMWindowHidden(win->wm, win);
}
