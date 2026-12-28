//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: comp.c
//

#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include "../os.h"
#include "../log.h"
#include "comp.h"

typedef struct comp_damage_ops
{
    int (*Init)(
        comp_damage_t *damage,
        int width,
        int height
    );

    void (*Destroy)(
        comp_damage_t *damage
    );
    void (*AddRect)(
        comp_damage_t *damage,
        int screen_w,
        int screen_h,
        int x,
        int y,
        int w,
        int h
    );

    int (*IsDirty)(
        const comp_damage_t *damage
    );
    int (*GetRects)(
        const comp_damage_t *damage,
        comp_damage_rect_t *rects,
        int capacity
    );

    void (*Reset)(
        comp_damage_t *damage
    );
} comp_damage_ops_t;

static const comp_damage_ops_t DamageOps[] =
{
    [COMP_DAMAGE_MULTI] =
    {
        .Init = MultiDamageInit,
        .Destroy = MultiDamageDestroy,
        .AddRect = MultiDamageAddRect,
        .IsDirty = MultiDamageIsDirty,
        .GetRects = MultiDamageGetRects,
        .Reset = MultiDamageReset,
    },

    [COMP_DAMAGE_TILE] =
    {
        //TODO:
        // Tilebased damage system
        // only for GPU tho
    },
};

static const comp_damage_ops_t *CompDamageOps(comp_damage_id_t id)
{
    if (id < 0 || id >= COMP_DAMAGE_COUNT) return NULL;

    return &DamageOps[id];
}

int CompInit(compositor_t *comp)
{
    const comp_damage_ops_t *ops;

    if (!comp) return 0;
    memset(comp, 0, sizeof(*comp));

    if (fbInit(&comp->fb) == 0) return 0;

    comp->damage.backend = COMP_DAMAGE_MULTI;
    ops = CompDamageOps(comp->damage.backend);

    if (!ops || !ops->Init)
    {
        return 0;
    }
    if (!ops->Init(&comp->damage, comp->fb.width, comp->fb.height))
    {
        fbUnInit(&comp->fb);

        return 0;
    }

    return 1;
}


void CompUnInit(compositor_t *comp)
{
    const comp_damage_ops_t *ops;

    if (!comp) return;

    ops = CompDamageOps(comp->damage.backend);
    if (ops && ops->Destroy) ops->Destroy(&comp->damage);

    fbUnInit(&comp->fb);
}


void CompSetSize(compositor_t *comp, int width, int height)
{
    unsigned int *back;
    const comp_damage_ops_t *ops;

    //for the shadow buffer which needs the new size
    back = malloc((size_t)width * height * 4);
    if (!back) return;

    free(comp->fb.back);
    comp->fb.back = back;

    memset(back, 0, (size_t)width * height * 4);

    comp->fb.width = width;
    comp->fb.height = height;

    //everything changed this would be a full redraw
    ops = CompDamageOps(comp->damage.backend);
    if (ops && ops->Reset) ops->Reset(&comp->damage);
    if (ops && ops->AddRect)
    {
        ops->AddRect(&comp->damage, width, height, 0, 0, width, height);
    }
}


int CompRun(compositor_t *comp)
{
    const comp_damage_ops_t *ops;
    comp_damage_rect_t rects[COMP_DAMAGE_MAX_RECTS];
    int flushed = 1;

    if (!comp) return 0;

    ops = CompDamageOps(comp->damage.backend);

    //we present and then clean
    if (ops && ops->IsDirty && ops->IsDirty(&comp->damage))
    {
        int count = -1;

        if (ops->GetRects)
        {
            count = ops->GetRects(
                &comp->damage,
                rects,
                COMP_DAMAGE_MAX_RECTS
            );
        }

        if (count < 0)
        {
            flushed = 0;
        }
        else
        {
            for (int i = 0; i < count; i++)
            {
                fbFlush(
                    &comp->fb,
                    rects[i].x,
                    rects[i].y,
                    rects[i].w,
                    rects[i].h
                );
            }
        }
    }

    fbPoll(&comp->fb);

    //sets the damage to 0
    if (flushed && ops && ops->Reset) ops->Reset(&comp->damage);

    return flushed;
}


void CompDamage(
    compositor_t *comp,
    int x,
    int y,
    int w,
    int h
){
    const comp_damage_ops_t *ops;

    if (!comp) return;

    ops = CompDamageOps(comp->damage.backend);
    if (!ops || !ops->AddRect) return;

    ops->AddRect(
        &comp->damage,
        CompWidth(comp),
        CompHeight(comp),
        x,
        y,
        w,
        h
    );
}


int CompIsDirty(compositor_t *comp)
{
    const comp_damage_ops_t *ops;

    if (!comp) return 0;

    ops = CompDamageOps(comp->damage.backend);
    if (!ops || !ops->IsDirty) return 0;

    return ops->IsDirty(&comp->damage);
}


int CompDirtyRects(
    compositor_t *comp,
    comp_damage_rect_t *rects,
    int capacity
) {
    const comp_damage_ops_t *ops;

    if (!comp) return -1;

    ops = CompDamageOps(comp->damage.backend);
    if (!ops || !ops->GetRects) return -1;

    return ops->GetRects(&comp->damage, rects, capacity);
}


void CompDirtyRect(
    compositor_t *comp,
    int *x,
    int *y,
    int *w,
    int *h
){
    comp_damage_rect_t rects[COMP_DAMAGE_MAX_RECTS];
    int count;
    int nx;
    int ny;
    int ex;
    int ey;

    if (x) *x = 0;
    if (y) *y = 0;
    if (w) *w = 0;
    if (h) *h = 0;

    if (!comp || !x || !y || !w || !h) return;

    count = CompDirtyRects(comp, rects, COMP_DAMAGE_MAX_RECTS);
    if (count <= 0) return;

    nx = rects[0].x;
    ny = rects[0].y;
    ex = rects[0].x + rects[0].w;
    ey = rects[0].y + rects[0].h;

    for (int i = 1; i < count; i++)
    {
        int rx = rects[i].x;
        int ry = rects[i].y;
        int rex = rx + rects[i].w;
        int rey = ry + rects[i].h;

        if (rx < nx) nx = rx;
        if (ry < ny) ny = ry;
        if (rex > ex) ex = rex;
        if (rey > ey) ey = rey;
    }

    *x = nx;
    *y = ny;
    *w = ex - nx;
    *h = ey - ny;
}


void putPixel(
    compositor_t *comp,
    int x,
    int y,
    uint32_t color
){
    if (!comp) return;

    fbPutPixel(&comp->fb, x, y, color);
    CompDamage(comp, x, y, 1, 1);
}


void createRect(
    compositor_t *comp,
    int x,
    int y,
    int width,
    int height,
    uint32_t color
){
    if (!comp) return;
    if (width <= 0 || height <= 0) return;
    if (x < 0) {  width += x;  x = 0;  }
    if (y < 0) {  height += y;  y = 0;  }
    if (x + width > comp->fb.width) width = comp->fb.width - x;
    if (y + height > comp->fb.height) height = comp->fb.height - y;
    if (width <= 0 || height <= 0) return;

    //if we write row by row instead of pixel per pixel its faster
    for (int py = 0; py < height; py++)
    {
        unsigned int *row = comp->fb.back + (size_t)(y + py) * comp->fb.width + x;
        for (int px = 0; px < width; px++) row[px] = color;
    }

    CompDamage(comp, x, y, width, height);
}
