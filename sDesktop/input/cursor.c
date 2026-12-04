//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: cursor.c
//

#include "mouse.h"
#include "cursor.h"

const unsigned int *CursorGetTexture(const cursor_t *c, int *w, int *h)
{
    int type = c ? c->type : CUR_NORMAL;

    //picks texture + size for the current cursor
    if (type == CUR_HRESIZE)
    {
        if (w) *w = CUR_RESIZE_W;
        if (h) *h = CUR_RESIZE_H;
        return HresizeCursor;
    }
    else if (type == CUR_VRESIZE)
    {
        if (w) *w = CUR_RESIZE_W;
        if (h) *h = CUR_RESIZE_H;
        return VresizeCursor;
    }
    else if (type == CUR_TLBRRESIZE)
    {
        if (w) *w = CUR_RESIZE_W;
        if (h) *h = CUR_RESIZE_H;
        return TLBRresizeCursor;
    }
    else if (type == CUR_TRBLRESIZE)
    {
        if (w) *w = CUR_RESIZE_W;
        if (h) *h = CUR_RESIZE_H;
        return TRBLresizeCursor;
    }
    else
    {
        if (w) *w = CUR_NORMAL_W;
        if (h) *h = CUR_NORMAL_H;
        return NormalCursor;
    }
}

void MouseSetCursor(cursor_t *c, int type)
{
    c->type = type;

    //set the size so the damage rects match the texture
    if (
        type == CUR_HRESIZE    || type == CUR_VRESIZE ||
        type == CUR_TLBRRESIZE || type == CUR_TRBLRESIZE)
    {
        c->w = CUR_RESIZE_W;
        c->h = CUR_RESIZE_H;
    }
    else
    {
        c->w = CUR_NORMAL_W;
        c->h = CUR_NORMAL_H;
    }
}
