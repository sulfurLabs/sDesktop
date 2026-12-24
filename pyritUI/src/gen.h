//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: gen.h
//

#ifndef GEN_H
#define GEN_H 1

#include <pui.h>

#include "parser/context.h"
#include "parser/node.h"

typedef struct pui_Image
{
    int width;
    int height;

    //decoded pixels
    uint32_t *pixels;
} pui_Image;

pui_Image *pui_ImageLoad(const char *spec);
void pui_ImageFree(pui_Image *image);
void pui_ImageDraw(
    const pui_Image *image,
    pui_Target *target,
    int stride,
    pui_Rect dst,
    pui_Rect clip
);

void DamageFull(pui_EventResult *r);
void DamageAdd(pui_EventResult *r, pui_Rect rect);
void DamageNode(pui_EventResult *r, const pui_Node *n);

int GetArrayItem(
    const char *context,
    const char *value,
    size_t index,
    char *out,
    size_t out_size
);

int SplitPropertyName(
    const char *name,
    char *base,
    size_t base_size,
    size_t *index,
    int *has_index
);

int PropertyAffectsLayout(
    const char *name
);

int DefinePropertyGet(
    const char *name,
    size_t index,
    int has_index,
    char *out,
    size_t out_size
);

int RenderContext(
    pui_Context *c,
    pui_Target *target,
    pui_EventResult *result
);

void ClearHoverDamage(
    pui_Node *n,
    pui_EventResult *result,
    int laidOut,
    int *activity,
    int *geometry,
    int *unknown
);

int HandleInputContext(
    pui_Context *c,
    const pui_InputEvent *event,
    pui_EventResult *result
);

void DrawDiag(void);
void Shutdown(void);

#endif
