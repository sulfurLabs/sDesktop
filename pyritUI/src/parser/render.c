//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: render.c
//

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include <pui.h>

#include "render.h"
#include "context.h"
#include "exec.h"
#include "value.h"
#include "../commands.h"
#include "../gen.h"
#include "../text/font.h"
#include "../text/render.h"
#include "../text/utf8.h"

typedef struct
{
    pui_Target *t;

    pui_Context *context;
    //const pui_Args *args;

    //the damage region on screen
    int sx;
    int sy;
    int sw;
    int sh;

    //pixels per row
    int stride;

    const char *font;
    int hasFg;
    unsigned int fg;
} pui_Render;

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
    pui_Size w = pui_NodeWidth(n);

    if (w.unit != PUI_SIZE_FILL) return 0;
    if (pui_NodeWidthFill(n)) return 1;

    //dont fill the width by default
    return (n->caps & PUI_CAP_FIXED_WIDTH) == 0;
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

        //keep offset to right/bottom edge
        case PUI_POS_END_OFFSET:
            off =
                (long long)area - size - (
                    p->percent
                    ? (long long)area * p->value / 100
                    : p->value
                )
            ;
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

static int AlignOffset(int mode, int area, long long size)
{
    long long off;

    if (mode == PUI_ALIGN_CENTER) off = ((long long)area - size) / 2;
    else if (mode == PUI_ALIGN_END) off = (long long)area - size;
    else off = 0;

    return ClampInt(off);
}

static pui_Rect VisibleClip(const pui_Render *l, pui_Rect clip, pui_Rect box)
{
    const pui_Target *t = l->t;
    pui_Rect vis = { 0, 0, 0, 0 };
    long long dx1;
    long long dy1;
    long long dx2;
    long long dy2;
    long long x1;
    long long y1;
    long long x2;
    long long y2;

    if (box.w <= 0 || box.h <= 0) return vis;
    if (clip.w <= 0 || clip.h <= 0) return vis;

    //damage region
    dx1 = l->sx;
    dy1 = l->sy;
    dx2 = dx1 + l->sw;
    dy2 = dy1 + l->sh;

    x1 = box.x;
    y1 = box.y;
    x2 = (long long)box.x + box.w;
    y2 = (long long)box.y + box.h;

    if (x1 < clip.x) x1 = clip.x;
    if (y1 < clip.y) y1 = clip.y;
    if (x2 > (long long)clip.x + clip.w) x2 = (long long)clip.x + clip.w;
    if (y2 > (long long)clip.y + clip.h) y2 = (long long)clip.y + clip.h;
    if (x1 < dx1) x1 = dx1;
    if (y1 < dy1) y1 = dy1;
    if (x2 > dx2) x2 = dx2;
    if (y2 > dy2) y2 = dy2;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > t->w) x2 = t->w;
    if (y2 > t->h) y2 = t->h;
    if (x2 <= x1 || y2 <= y1) return vis;

    vis.x = (int)x1;
    vis.y = (int)y1;
    vis.w = ClampInt(x2 - x1);
    vis.h = ClampInt(y2 - y1);

    return vis;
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
    pui_Rect box =
    {
        x,
        y,
        w,
        h
    };
    pui_Rect vis = VisibleClip(l, clip, box);

    if (vis.w <= 0 || vis.h <= 0) return;

    for (int row = 0; row < vis.h; row++)
    {
        uint32_t *dst =
            l->t->fp + (size_t)(vis.y + row) * (size_t)l->stride + vis.x
        ;

        for (int col = 0; col < vis.w; col++) dst[col] = color;
    }
}

static unsigned int ResolveFgColor(const pui_Render *l)
{
    pui_Value v;
    unsigned int color = 0xFF000000u;

    if (l->hasFg) return l->fg;
    if (!pui_DefineExists("DefaultTextColor")) return color;

    pui_ValueInit(&v);

    if (pui_ValueResolveName(NULL, "DefaultTextColor", &v))
    {
        if (pui_ValueColor(&v, &color))
        {
            pui_ValueFree(&v);

            return color;
        }
    }

    pui_ValueFree(&v);

    return 0xFF000000u;
}

static int TextLineWidth(const char *text, int glyphWidth)
{
    const char *p = text;
    long long cols = 0;

    if (!text || glyphWidth <= 0) return 0;

    while (*p)
    {
        uint32_t cp = 0;
        size_t step = pui_Utf8Decode(p, NULL, &cp);

        if (!step) break;

        p += step;

        if (cp == '\n' || cp == '\r') break;

        cols += cp == '\t' ? 4 : 1;
    }

    if (cols > INT_MAX / glyphWidth) return INT_MAX;

    return (int)cols * glyphWidth;
}

static void DrawTextNode(
    pui_Render *l,
    pui_Rect inner,
    pui_Rect childClip,
    const char *text,
    int wrap,
    int alignH,
    int alignV
){
    pui_Rect vis;
    const psf_font_t *font;
    unsigned int color;
    int gw;
    int gh;
    int textWidth;
    int tx = inner.x;
    int ty = inner.y;

    font = pui_FontGet(l->font);
    if (!font) return;

    //aligned inside their box
    if (!wrap)
    {
        gw = psf_width(font);
        gh = psf_height(font);

        textWidth = TextLineWidth(text, gw);

        tx = ClampInt(
            (long long)inner.x + AlignOffset(alignH, inner.w, textWidth)
        );
        ty = ClampInt(
            (long long)inner.y + AlignOffset(alignV, inner.h, gh)
        );
    }

    vis = VisibleClip(l, childClip, inner);

    if (vis.w <= 0 || vis.h <= 0) return;

    color = ResolveFgColor(l);

    pui_TextDraw(
        l->t,
        l->stride,
        tx,
        ty,
        inner.w,
        inner.h,
        vis.x,
        vis.y,
        vis.w,
        vis.h,
        font,
        color,
        text,
        wrap
    );
}

static int ResolveImagePath(
    const pui_Ast *expr,
    pui_Context *context,
    char *out,
    int max
){
    if (!expr || !out || max <= 0) return 0;

    //LoadImage(path) is just a marker
    if (
        expr->kind == PUI_AST_CALL &&
        expr->text &&
        !strcmp(expr->text, "LoadImage") &&
        expr->argCount == 1
    ){
        return pui_ResolveLabel(expr->args[0], context, out, max);
    }

    return pui_ResolveLabel(expr, context, out, max);
}

static void ClearNodeImage(pui_Node *n)
{
    if (!n) return;

    pui_ImageFree(n->imageData);
    n->imageData = NULL;

    free(n->imagePath);
    n->imagePath = NULL;
}

static void DrawImageNode(
    pui_Render *l,
    pui_Node *n,
    pui_Rect inner,
    pui_Rect childClip
){
    char path[PUI_PATH_MAX];
    pui_Rect vis;

    if (!n || !n->image) return;

    if (
        !ResolveImagePath(
            n->image,
            l->context,
            path,
            sizeof(path)
        ) ||
        !path[0]
    ){
        ClearNodeImage(n);

        return;
    }

    if (!n->imagePath || strcmp(n->imagePath, path) != 0)
    {
        ClearNodeImage(n);

        n->imagePath = strdup(path);
        if (!n->imagePath) return;

        n->imageData = pui_ImageLoad(path);
    }

    if (!n->imageData) return;

    vis = VisibleClip(l, childClip, inner);

    if (vis.w <= 0 || vis.h <= 0) return;

    pui_ImageDraw(n->imageData, l->t, l->stride, inner, vis);
}

//cuz RenderChildren needs RenderNode
static void RenderNode(
    pui_Render *l,
    pui_Node *n,
    pui_Rect rect,
    pui_Rect area,
    pui_Rect clip
);

static void RenderChildren(
    pui_Render *l,
    pui_Node *first,
    int layout,
    pui_Rect area,
    pui_Rect clip,
    int alignH,
    int alignV
){
    pui_Node *n;
    long long fixed;
    long long remaining;
    long long occupied;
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
        pui_Size w;
        pui_Size h;

        //they should never take space if they arent even visible
        if (!n->visible) continue;

        //they come later
        if (pui_NodeAnchorBottom(n) || pui_NodePositioned(n)) continue;

        w = pui_NodeWidth(n);
        h = pui_NodeHeight(n);

        if (layout == PUI_LAYOUT_ROW)
        {
            if (w.unit == PUI_SIZE_FILL)
            {
                if (WidthFills(n)) fills++;
                else fixed += PUI_BUTTON_W;
            }
            else
            {
                fixed += SizePixels(&w, area.w);
            }
        }
        else
        {
            if (h.unit == PUI_SIZE_FILL)
            {
                fills++;
            }
            else
            {
                fixed += SizePixels(&h, area.h);
            }
        }
    }

    remaining = (layout == PUI_LAYOUT_ROW ? area.w : area.h) - fixed;
    if (remaining < 0) remaining = 0;

    base = fills ? (int)(remaining / fills) : 0;
    extra = fills ? (int)(remaining % fills) : 0;
    fillIndex = 0;

    //the group takes its fixed size plus the fill share
    occupied = fixed;
    if (fills) occupied += (long long)base * fills + extra;

    if (layout == PUI_LAYOUT_ROW)
    {
        cursor = (long long)area.x + AlignOffset(alignH, area.w, occupied);
    }
    else
    {
        cursor = (long long)area.y + AlignOffset(alignV, area.h, occupied);
    }

    for (n = first; n; n = n->next)
    {
        pui_Rect rect;
        pui_Size w;
        pui_Size h;
        int anchor;

        if (!n->visible) continue;

        //render afterwards
        if (pui_NodePositioned(n)) continue;

        w = pui_NodeWidth(n);
        h = pui_NodeHeight(n);
        anchor = pui_NodeAnchorBottom(n);

        if (layout == PUI_LAYOUT_ROW)
        {
            if (w.unit != PUI_SIZE_FILL)
            {
                rect.w = SizePixels(&w, area.w);
            }
            else if (WidthFills(n))
            {
                //they are out of the "flow" so they fill the whole area
                if (anchor)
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
                h.unit != PUI_SIZE_FILL
                ? SizePixels(&h, area.h)
                : area.h
            ;
        }
        else
        {
            if (w.unit != PUI_SIZE_FILL)
            {
                rect.w = SizePixels(&w, area.w);
            }
            else if (WidthFills(n))
            {
                rect.w = area.w;
            }
            else
            {
                rect.w = PUI_BUTTON_W;
            }

            if (h.unit != PUI_SIZE_FILL)
            {
                rect.h = SizePixels(&h, area.h);
            }
            else if (anchor)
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

        if (anchor)
        {
            //bottom of the parent content (not screen)
            rect.x = area.x;
            rect.y = area.y + area.h - rect.h;
        }
        else if (layout == PUI_LAYOUT_ROW)
        {
            rect.x = ClampInt(cursor);
            rect.y = ClampInt(
                (long long)area.y + AlignOffset(alignV, area.h, rect.h)
            );
            cursor += rect.w;
        }
        else
        {
            rect.x = ClampInt(
                (long long)area.x + AlignOffset(alignH, area.w, rect.w)
            );
            rect.y = ClampInt(cursor);
            cursor += rect.h;
        }

        RenderNode(l, n, rect, area, clip);
    }

    //(document order for positioned kids)
    for (n = first; n; n = n->next)
    {
        pui_Rect rect;
        pui_Size w;
        pui_Size h;
        pui_Pos posX;
        pui_Pos posY;

        if (!n->visible) continue;
        if (!pui_NodePositioned(n)) continue;

        w = pui_NodeWidth(n);
        h = pui_NodeHeight(n);

        if (w.unit != PUI_SIZE_FILL)
        {
            rect.w = SizePixels(&w, area.w);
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
            h.unit != PUI_SIZE_FILL
            ? SizePixels(&h, area.h)
            : area.h
        ;

        if (rect.w < 0) rect.w = 0;
        if (rect.h < 0) rect.h = 0;

        posX = pui_NodePosX(n);
        posY = pui_NodePosY(n);

        rect.x = ClampInt(
            (long long)area.x + PosOffset(&posX, area.w, rect.w)
        );
        rect.y = ClampInt(
            (long long)area.y + PosOffset(&posY, area.h, rect.h)
        );

        RenderNode(l, n, rect, area, clip);
    }
}

static void RenderNode(
    pui_Render *l,
    pui_Node *n,
    pui_Rect rect,
    pui_Rect area,
    pui_Rect clip
){
    pui_Rect inner;
    pui_Rect childClip;
    const char *prevFont = l->font;
    const char *font;
    pui_Size pad;

    long long ix;
    long long iy;
    long long iw;
    long long ih;
    int prevHasFg = l->hasFg;
    int padTop;
    int padRight;
    int padBottom;
    int padLeft;
    unsigned int prevFg = l->fg;

    if (!n->visible) return;

    //keeps for input
    n->rect = rect;
    n->clip = clip;

    font = pui_NodeFont(n);
    if (font)
    {
        l->font = font;
    }
    if (pui_NodeHasFg(n))
    {
        l->hasFg = 1;
        l->fg = pui_NodeFg(n);
    }

    //bg covers the whole outer rect
    if (pui_NodeHasBg(n))
    {
        DrawRect(l, clip, rect.x, rect.y, rect.w, rect.h, pui_NodeBg(n));
    }

    //uses the size of parent/ element around this one rn
    pad = pui_NodePadTop(n);
    padTop = SizePixels(&pad, area.h);
    pad = pui_NodePadRight(n);
    padRight = SizePixels(&pad, area.w);
    pad = pui_NodePadBottom(n);
    padBottom = SizePixels(&pad, area.h);
    pad = pui_NodePadLeft(n);
    padLeft = SizePixels(&pad, area.w);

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

    //both resolved while rendering
    if (n->label && (n->caps & PUI_CAP_LABEL))
    {
        char text[PUI_ARGS_MAX];

        if (
            pui_ResolveLabel(
                n->label,
                l->context,
                text,
                sizeof(text)
            )
        ){
            DrawTextNode(
                l,
                inner,
                childClip,
                text,
                (n->caps & PUI_CAP_WRAP) != 0,
                pui_NodeAlignH(n),
                pui_NodeAlignV(n)
            );
        }
    }

    if (n->image && (n->caps & PUI_CAP_IMAGE))
    {
        DrawImageNode(l, n, inner, childClip);
    }

    RenderChildren(
        l,
        n->kids,
        pui_NodeLayout(n),
        inner,
        childClip,
        pui_NodeAlignH(n),
        pui_NodeAlignV(n)
    );

    l->font = prevFont;
    l->hasFg = prevHasFg;
    l->fg = prevFg;
}

void pui_RenderTree(
    pui_Node *root,
    pui_Target *t,
    pui_Context *context,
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
    //if (args && !pui_ArgsValid(args)) return;

    stride = t->stride;
    if (stride < t->w) return;
    if ((size_t)stride > (size_t)-1 / (size_t)t->h) return;

    l.t = t;
    l.context = context;
    l.stride = stride;
    l.sx = sx;
    l.sy = sy;
    l.sw = sw;
    l.sh = sh;
    l.font = NULL;
    l.hasFg = 0;
    l.fg = 0;
    area.x = 0;
    area.y = 0;
    area.w = t->w;
    area.h = t->h;

    root->rect = area;
    root->clip = area;

    RenderChildren(
        &l,
        root->kids,
        root->layout,
        area,
        area,
        root->alignH,
        root->alignV
    );
}
