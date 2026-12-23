//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: damage.c
//

#include <stdint.h>
#include <stdio.h>

#include "../damage.h"

static int MultiDamageRectTouches(
    const comp_damage_rect_t *a,
    const comp_damage_rect_t *b
){
    int64_t ax1 = a->x;
    int64_t ay1 = a->y;
    int64_t ax2 = ax1 + a->w;
    int64_t ay2 = ay1 + a->h;
    int64_t bx1 = b->x;
    int64_t by1 = b->y;
    int64_t bx2 = bx1 + b->w;
    int64_t by2 = by1 + b->h;

    return ax1 <= bx2 && bx1 <= ax2 && ay1 <= by2 && by1 <= ay2;
}

static comp_damage_rect_t MultiDamageRectUnion(
    const comp_damage_rect_t *a,
    const comp_damage_rect_t *b
){
    comp_damage_rect_t out;
    int64_t ax1 = a->x;
    int64_t ay1 = a->y;
    int64_t ax2 = ax1 + a->w;
    int64_t ay2 = ay1 + a->h;
    int64_t bx1 = b->x;
    int64_t by1 = b->y;
    int64_t bx2 = bx1 + b->w;
    int64_t by2 = by1 + b->h;
    int64_t nx = ax1 < bx1 ? ax1 : bx1;
    int64_t ny = ay1 < by1 ? ay1 : by1;
    int64_t ex = ax2 > bx2 ? ax2 : bx2;
    int64_t ey = ay2 > by2 ? ay2 : by2;

    out.x = (int)nx;
    out.y = (int)ny;
    out.w = (int)(ex - nx);
    out.h = (int)(ey - ny);

    return out;
}

int MultiDamageInit(comp_damage_t *damage, int width, int height)
{
    if (!damage) return 0;

    for (int i = 0; i < COMP_DAMAGE_MAX_RECTS; i++)
    {
        damage->rects[i].x = 0;
        damage->rects[i].y = 0;
        damage->rects[i].w = 0;
        damage->rects[i].h = 0;
    }

    //full draw cuz its the first draw
    if (width <= 0 || height <= 0)
    {
        damage->count = 0;
        return 1;
    }

    damage->count = 1;
    damage->rects[0].x = 0;
    damage->rects[0].y = 0;
    damage->rects[0].w = width;
    damage->rects[0].h = height;

    return 1;
}

void MultiDamageDestroy(comp_damage_t *damage)
{
    MultiDamageReset(damage);
}

void MultiDamageAddRect(
    comp_damage_t *damage,
    int screen_w,
    int screen_h,
    int x,
    int y,
    int w,
    int h
){
    comp_damage_rect_t merged;
    int64_t x1;
    int64_t y1;
    int64_t x2;
    int64_t y2;
    int any;

    if (!damage) return;
    if (screen_w <= 0 || screen_h <= 0) return;
    if (w <= 0 || h <= 0) return;

    //to screen
    x1 = x;
    y1 = y;
    x2 = x1 + (int64_t)w;
    y2 = y1 + (int64_t)h;

    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > screen_w) x2 = screen_w;
    if (y2 > screen_h) y2 = screen_h;

    if (x2 <= x1 || y2 <= y1) return;

    merged.x = (int)x1;
    merged.y = (int)y1;
    merged.w = (int)(x2 - x1);
    merged.h = (int)(y2 - y1);

    do {
        any = 0;

        for (int i = 0; i < damage->count; )
        {
            if (!MultiDamageRectTouches(&damage->rects[i], &merged))
            {
                i++;
                continue;
            }

            //expands the box
            merged = MultiDamageRectUnion(&damage->rects[i], &merged);
            damage->rects[i] = damage->rects[damage->count - 1];
            damage->count--;
            any = 1;
        }
    } while (any);

    if (damage->count >= COMP_DAMAGE_MAX_RECTS)
    {
        damage->count = 1;
        damage->rects[0].x = 0;
        damage->rects[0].y = 0;
        damage->rects[0].w = screen_w;
        damage->rects[0].h = screen_h;

        return;
    }

    damage->rects[damage->count] = merged;
    damage->count++;
}

int MultiDamageIsDirty(const comp_damage_t *damage)
{
    if (!damage) return 0;

    return damage->count > 0;
}

int MultiDamageGetRects(
    const comp_damage_t *damage,
    comp_damage_rect_t *rects,
    int capacity
){
    if (!damage) return -1;
    if (damage->count < 0 || damage->count > COMP_DAMAGE_MAX_RECTS) return -1;
    if (damage->count == 0) return 0;
    if (!rects || capacity < damage->count) return -1;

    for (int i = 0; i < damage->count; i++)
    {
        rects[i] = damage->rects[i];
    }

    return damage->count;
}

void MultiDamageReset(comp_damage_t *damage)
{
    if (!damage) return;

    damage->count = 0;

    for (int i = 0; i < COMP_DAMAGE_MAX_RECTS; i++)
    {
        damage->rects[i].x = 0;
        damage->rects[i].y = 0;
        damage->rects[i].w = 0;
        damage->rects[i].h = 0;
    }
}
