//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: damage.h
//

#ifndef DAMAGE_H
#define DAMAGE_H 1

typedef enum comp_damage_id
{
    COMP_DAMAGE_MULTI,
    COMP_DAMAGE_TILE,
    COMP_DAMAGE_COUNT
} comp_damage_id_t;

typedef struct comp_damage
{
    comp_damage_id_t backend;

    //the damage system so we dont need a full redraw
    int dirty;
    int dx;
    int dy;
    int dw;
    int dh;
} comp_damage_t;

int MultiDamageInit(
    comp_damage_t *damage,
    int width,
    int height
);

void MultiDamageDestroy(
    comp_damage_t *damage
);
void MultiDamageAddRect(
    comp_damage_t *damage,
    int screen_w,
    int screen_h,
    int x,
    int y,
    int w,
    int h
);

int MultiDamageIsDirty(
    const comp_damage_t *damage
);
int MultiDamageGetRect(
    const comp_damage_t *damage,
    int *x,
    int *y,
    int *w,
    int *h
);

void MultiDamageReset(
    comp_damage_t *damage
);

#endif
