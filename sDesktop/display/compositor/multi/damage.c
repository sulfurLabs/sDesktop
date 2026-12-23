//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: damage.c
//

#include "../damage.h"

int MultiDamageInit(comp_damage_t *damage, int width, int height)
{
    if (!damage) return 0;

    //full draw cuz its the first draw
    damage->dirty = 1;
    damage->dx = 0;
    damage->dy = 0;
    damage->dw = width;
    damage->dh = height;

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
    int ex;
    int ey;
    int nx;
    int ny;

    if (!damage) return;
    if (w <= 0 || h <= 0) return;

    //to screen
    if (x < 0) {  w += x;  x = 0;  }
    if (y < 0) {  h += y;  y = 0;  }
    if (x + w > screen_w) w = screen_w - x;
    if (y + h > screen_h) h = screen_h - y;
    if (w <= 0 || h <= 0) return;

    if (!damage->dirty)
    {
        damage->dirty = 1;
        damage->dx = x;
        damage->dy = y;
        damage->dw = w;
        damage->dh = h;

        return;
    }

    //expands the box
    nx = damage->dx < x ? damage->dx : x;
    ny = damage->dy < y ? damage->dy : y;
    ex = damage->dx + damage->dw > x + w ? damage->dx + damage->dw : x + w;
    ey = damage->dy + damage->dh > y + h ? damage->dy + damage->dh : y + h;

    damage->dx = nx;
    damage->dy = ny;
    damage->dw = ex - nx;
    damage->dh = ey - ny;
}

int MultiDamageIsDirty(const comp_damage_t *damage)
{
    if (!damage) return 0;

    return damage->dirty;
}

int MultiDamageGetRect(
    const comp_damage_t *damage,
    int *x,
    int *y,
    int *w,
    int *h
){
    if (!damage || !x || !y || !w || !h) return 0;

    *x = damage->dx;
    *y = damage->dy;
    *w = damage->dw;
    *h = damage->dh;

    return 1;
}

void MultiDamageReset(comp_damage_t *damage)
{
    if (!damage) return;

    damage->dirty = 0;
    damage->dx = 0;
    damage->dy = 0;
    damage->dw = 0;
    damage->dh = 0;
}
