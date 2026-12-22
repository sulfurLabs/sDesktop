//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: damage.c
//

#include <limits.h>

#include <pui.h>

#include "gen.h"

static int ClampInt(long long v)
{
    if (v < INT_MIN) return INT_MIN;
    if (v > INT_MAX) return INT_MAX;

    return (int)v;
}

static pui_Rect IntersectRect(pui_Rect a, pui_Rect b)
{
    pui_Rect r;
    long long ax2 = (long long)a.x + a.w;
    long long ay2 = (long long)a.y + a.h;
    long long bx2 = (long long)b.x + b.w;
    long long by2 = (long long)b.y + b.h;
    long long x1 = a.x > b.x ? a.x : b.x;
    long long y1 = a.y > b.y ? a.y : b.y;
    long long x2 = ax2 < bx2 ? ax2 : bx2;
    long long y2 = ay2 < by2 ? ay2 : by2;

    r.x = ClampInt(x1);
    r.y = ClampInt(y1);
    r.w = x2 > x1 ? ClampInt(x2 - x1) : 0;
    r.h = y2 > y1 ? ClampInt(y2 - y1) : 0;

    return r;
}

void DamageFull(pui_EventResult *r)
{
    if (!r) return;

    r->full = 1;
    r->count = 0;
    r->change |= PUI_CHANGE_FULL_DAMAGE;
}

static int DamageTouches(const pui_Damage *d, pui_Rect rect)
{
    long long dx2 = (long long)d->x + d->width;
    long long dy2 = (long long)d->y + d->height;
    long long rx2 = (long long)rect.x + rect.w;
    long long ry2 = (long long)rect.y + rect.h;

    if ((long long)rect.x > dx2) return 0;
    if (rx2 < d->x) return 0;
    if ((long long)rect.y > dy2) return 0;
    if (ry2 < d->y) return 0;

    return 1;
}

static pui_Rect DamageUnion(const pui_Damage *d, pui_Rect rect)
{
    long long dx2 = (long long)d->x + d->width;
    long long dy2 = (long long)d->y + d->height;
    long long rx2 = (long long)rect.x + rect.w;
    long long ry2 = (long long)rect.y + rect.h;
    long long x1 = d->x < rect.x ? d->x : rect.x;
    long long y1 = d->y < rect.y ? d->y : rect.y;
    long long x2 = dx2 > rx2 ? dx2 : rx2;
    long long y2 = dy2 > ry2 ? dy2 : ry2;
    pui_Rect u;

    u.x = ClampInt(x1);
    u.y = ClampInt(y1);
    u.w = ClampInt(x2 - x1);
    u.h = ClampInt(y2 - y1);

    return u;
}

void DamageAdd(pui_EventResult *r, pui_Rect rect)
{
    if (!r || r->full) return;
    if (rect.w <= 0 || rect.h <= 0) return;

    for (int i = 0; i < r->count; )
    {
        if (!DamageTouches(&r->damage[i], rect))
        {
            i++;

            continue;
        }

        rect = DamageUnion(&r->damage[i], rect);

        r->count--;
        r->damage[i] = r->damage[r->count];

        i = 0;
    }

    //never silently drop damage
    if (r->count >= PUI_DAMAGE_MAX)
    {
        DamageFull(r);

        return;
    }

    r->damage[r->count].x = rect.x;
    r->damage[r->count].y = rect.y;
    r->damage[r->count].width = rect.w;
    r->damage[r->count].height = rect.h;
    r->count++;
}

void DamageNode(pui_EventResult *r, const pui_Node *n)
{
    pui_Rect vis;

    if (!r || !n || r->full) return;

    vis = IntersectRect(n->rect, n->clip);
    DamageAdd(r, vis);
}
