//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: render.c
//

#include <limits.h>
#include <string.h>

#include <pui.h>

#include "render.h"
#include "value.h"

typedef struct
{
    pui_Target *t;

    const char *context;
    const pui_Args *args;
    const pui_Var *values;
    int valueCount;

    //the damage region on screen
    int sx;
    int sy;
    int sw;
    int sh;

    //pixels per row
    int stride;
} pui_Render;

//a rectangle in target space
typedef struct
{
    int x;
    int y;
    int w;
    int h;
} pui_Rect;

static int ClampInt(long long v)
{
    if (v < INT_MIN) return INT_MIN;
    if (v > INT_MAX) return INT_MAX;

    return (int)v;
}

// (overlap)
static pui_Rect RectIntersect(pui_Rect a, pui_Rect b)
{
    pui_Rect r;
    //right + bottom edges of a rectangle
    long long ax2 = (long long)a.x + a.w;
    long long ay2 = (long long)a.y + a.h;
    long long bx2 = (long long)b.x + b.w;
    long long by2 = (long long)b.y + b.h;

    //bigger x/y for overlap start
    long long x1 = a.x > b.x ? a.x : b.x;
    long long y1 = a.y > b.y ? a.y : b.y;
    //smaller right/bottom edge for where it ends
    long long x2 = ax2 < bx2 ? ax2 : bx2;
    long long y2 = ay2 < by2 ? ay2 : by2;

    //position overlap
    // if they dont overlap the size is zero
    r.x = ClampInt(x1);
    r.y = ClampInt(y1);
    r.w = x2 > x1 ? ClampInt(x2 - x1) : 0;
    r.h = y2 > y1 ? ClampInt(y2 - y1) : 0;

    return r;
}

static int SizePixels(const pui_Size *s, int parent)
{
    if (s->unit == PUI_SIZE_PERCENT)
    {
        return ClampInt((long long)parent * s->value / 100);
    }

    if (s->unit == PUI_SIZE_FILL) return 0;

    return s->value;
}

static int WidthFills(const pui_Node *n)
{
    if (n->w.unit != PUI_SIZE_FILL) return 0;
    if (n->wFill) return 1;

    //dont fill the width by default
    return strcmp(n->type, "Button") != 0;
}

static int PosOffset(const pui_Pos *p, int area, int size)
{
    long long off;

    switch (p->mode)
    {
        //where to place smth
        case PUI_POS_END:
            off = (long long)area - size;
            break;

        case PUI_POS_CENTER:
            off = ((long long)area - size) / 2;
            break;

        case PUI_POS_COORD:
            off = p->percent
                ? (long long)area * p->value / 100
                : p->value;
            break;

        case PUI_POS_START:
        default:
            off = 0; //beginning
            break;
    }

    return ClampInt(off); //to fit in an int
}

static void DrawRect(
    pui_Render *l,
    pui_Rect clip,
    int x,
    int y,
    int w,
    int h,
    unsigned int color
){
    pui_Target *t = l->t;
    long long tx;
    long long ty;
    long long bx;
    long long by;
    long long cx;
    long long cy;
    long long cbx;
    long long cby;
    long long ix;
    long long iy;
    long long endx;
    long long endy;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long w2;
    long long h2;

    if (w <= 0 || h <= 0) return;

    //target rect in screen space
    tx = (long long)t->x + x;
    ty = (long long)t->y + y;
    bx = tx + w;
    by = ty + h;

    //parent content area
    cx = (long long)t->x + clip.x;
    cy = (long long)t->y + clip.y;
    cbx = cx + clip.w;
    cby = cy + clip.h;

    //damage region
    ix = l->sx > tx ? l->sx : tx;
    iy = l->sy > ty ? l->sy : ty;
    endx = (long long)l->sx + l->sw < bx ? (long long)l->sx + l->sw : bx;
    endy = (long long)l->sy + l->sh < by ? (long long)l->sy + l->sh : by;

    //parent content area
    if (ix < cx) ix = cx;
    if (iy < cy) iy = cy;
    if (endx > cbx) endx = cbx;
    if (endy > cby) endy = cby;

    //target is a border itself
    left = t->x;
    top = t->y;
    right = (long long)t->x + t->w;
    bottom = (long long)t->y + t->h;

    if (ix < left) ix = left;
    if (iy < top) iy = top;
    if (endx > right) endx = right;
    if (endy > bottom) endy = bottom;

    w2 = endx - ix;
    h2 = endy - iy;
    if (w2 <= 0 || h2 <= 0) return;

    for (long long row = 0; row < h2; row++)
    {
        uint32_t *dst =
            t->fp + (row + iy - t->y) * l->stride + (ix - t->x)
        ;

        for (long long col = 0; col < w2; col++) dst[col] = color;
    }
}

//TODO:
// there is no font here yet
// so it does nothing
static void DrawLabel(pui_Render *l, const char *text)
{
    (void)l;
    (void)text;
}

//cuz RenderChildren needs RenderNode
static void RenderNode(
    pui_Render *l,
    const pui_Node *n,
    pui_Rect rect,
    pui_Rect area,
    pui_Rect clip
);

static void RenderChildren(
    pui_Render *l,
    const pui_Node *first,
    int layout,
    pui_Rect area,
    pui_Rect clip
){
    const pui_Node *n;
    long long fixed;
    long long remaining;
    long long cursor;
    int fills;
    int base;
    int extra;
    int fillIndex;

    if (area.w < 0) area.w = 0;
    if (area.h < 0) area.h = 0;

    fixed = 0;
    fills = 0;

    for (n = first; n; n = n->next)
    {
        //they come later
        if (n->anchorBottom || n->positioned) continue;

        if (layout == PUI_LAYOUT_ROW)
        {
            if (n->w.unit == PUI_SIZE_FILL)
            {
                if (WidthFills(n)) fills++;
                else fixed += PUI_BUTTON_W;
            }
            else
            {
                fixed += SizePixels(&n->w, area.w);
            }
        }
        else
        {
            if (n->h.unit == PUI_SIZE_FILL)
            {
                fills++;
            }
            else
            {
                fixed += SizePixels(&n->h, area.h);
            }
        }
    }

    remaining = (layout == PUI_LAYOUT_ROW ? area.w : area.h) - fixed;
    if (remaining < 0) remaining = 0;

    base = fills ? (int)(remaining / fills) : 0;
    extra = fills ? (int)(remaining % fills) : 0;
    fillIndex = 0;

    cursor = layout == PUI_LAYOUT_ROW ? area.x : area.y;

    for (n = first; n; n = n->next)
    {
        pui_Rect rect;

        //render afterwards
        if (n->positioned) continue;

        if (layout == PUI_LAYOUT_ROW)
        {
            if (n->w.unit != PUI_SIZE_FILL)
            {
                rect.w = SizePixels(&n->w, area.w);
            }
            else if (WidthFills(n))
            {
                //they are out of the "flow" so they fill the whole area
                if (n->anchorBottom)
                {
                    rect.w = area.w;
                }
                else
                {
                    rect.w = base + (fillIndex < extra ? 1 : 0);
                    fillIndex++;
                }
            }
            else
            {
                rect.w = PUI_BUTTON_W;
            }

            rect.h =
                n->h.unit != PUI_SIZE_FILL
                ? SizePixels(&n->h, area.h)
                : area.h
            ;
        }
        else
        {
            if (n->w.unit != PUI_SIZE_FILL)
            {
                rect.w = SizePixels(&n->w, area.w);
            }
            else if (WidthFills(n))
            {
                rect.w = area.w;
            }
            else
            {
                rect.w = PUI_BUTTON_W;
            }

            if (n->h.unit != PUI_SIZE_FILL)
            {
                rect.h = SizePixels(&n->h, area.h);
            }
            else if (n->anchorBottom)
            {
                //anchored fills whole area
                rect.h = area.h;
            }
            else
            {
                rect.h = base + (fillIndex < extra ? 1 : 0);
                fillIndex++;
            }
        }

        if (rect.w < 0) rect.w = 0;
        if (rect.h < 0) rect.h = 0;

        if (n->anchorBottom)
        {
            //bottom of the parent content (not screen)
            rect.x = area.x;
            rect.y = area.y + area.h - rect.h;
        }
        else if (layout == PUI_LAYOUT_ROW)
        {
            rect.x = ClampInt(cursor);
            rect.y = area.y;
            cursor += rect.w;
        }
        else
        {
            rect.x = area.x;
            rect.y = ClampInt(cursor);
            cursor += rect.h;
        }

        RenderNode(l, n, rect, area, clip);
    }

    //(document order for positioned kids)
    for (n = first; n; n = n->next)
    {
        pui_Rect rect;

        if (!n->positioned) continue;

        if (n->w.unit != PUI_SIZE_FILL)
        {
            rect.w = SizePixels(&n->w, area.w);
        }
        else if (WidthFills(n))
        {
            rect.w = area.w;
        }
        else
        {
            rect.w = PUI_BUTTON_W;
        }

        rect.h =
            n->h.unit != PUI_SIZE_FILL
            ? SizePixels(&n->h, area.h)
            : area.h
        ;

        if (rect.w < 0) rect.w = 0;
        if (rect.h < 0) rect.h = 0;

        rect.x = ClampInt(
            (long long)area.x + PosOffset(&n->posX, area.w, rect.w)
        );
        rect.y = ClampInt(
            (long long)area.y + PosOffset(&n->posY, area.h, rect.h)
        );

        RenderNode(l, n, rect, area, clip);
    }
}

static void RenderNode(
    pui_Render *l,
    const pui_Node *n,
    pui_Rect rect,
    pui_Rect area,
    pui_Rect clip
){
    pui_Rect inner;
    pui_Rect childClip;
    long long ix;
    long long iy;
    long long iw;
    long long ih;
    int padTop;
    int padRight;
    int padBottom;
    int padLeft;

    //bg covers the whole outer rect
    if (n->hasColor)
    {
        DrawRect(l, clip, rect.x, rect.y, rect.w, rect.h, n->color);
    }

    //labels r resolved while rendered
    if (n->label)
    {
        char text[PUI_ARGS_MAX];

        if (
            pui_ResolveLabel(
                n->label,
                l->args,
                l->context,
                l->values,
                l->valueCount,
                text,
                sizeof(text)
            )
        ){
            DrawLabel(l, text);
        }
    }

    //uses the size of parent/ element around this one rn
    padTop = SizePixels(&n->paddingTop, area.h);
    padRight = SizePixels(&n->paddingRight, area.w);
    padBottom = SizePixels(&n->paddingBottom, area.h);
    padLeft = SizePixels(&n->paddingLeft, area.w);

    //kids r inside the padding
    ix = (long long)rect.x + padLeft;
    iy = (long long)rect.y + padTop;
    iw = (long long)rect.w - padLeft - padRight;
    ih = (long long)rect.h - padTop - padBottom;

    inner.x = ClampInt(ix);
    inner.y = ClampInt(iy);
    inner.w = iw > 0 ? (int)iw : 0;
    inner.h = ih > 0 ? (int)ih : 0;

    //kids stay in the parent area
    childClip = RectIntersect(clip, inner);

    RenderChildren(l, n->kids, n->layout, inner, childClip);
}

void pui_RenderTree(
    const pui_Node *root,
    pui_Target *t,
    const char *context,
    const pui_Args *args,
    const pui_Var *values,
    int valueCount,
    int sx,
    int sy,
    int sw,
    int sh
){
    pui_Render l;
    pui_Rect area;
    int stride;

    if (!root || !t || !t->fp) return;
    if (t->w <= 0 || t->h <= 0) return;
    if (args && !pui_ArgsValid(args)) return;

    //old api has 0
    if (t->stride < 0) return;

    stride = t->stride ? t->stride : t->w;
    if (stride < t->w) return;

    l.t = t;
    l.context = context;
    l.args = args;
    l.values = values;
    l.valueCount = valueCount;
    l.stride = stride;
    l.sx = sx;
    l.sy = sy;
    l.sw = sw;
    l.sh = sh;
    area.x = 0;
    area.y = 0;
    area.w = t->w;
    area.h = t->h;

    RenderChildren(&l, root->kids, root->layout, area, area);
}
