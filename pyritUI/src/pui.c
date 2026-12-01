//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: pui.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <pui.h>

#include "cfg.h"
#include "commands.h"
#include "parser/parse.h"
#include "parser/context.h"
#include "parser/node.h"
#include "parser/render.h"
#include "parser/value.h"
#include "text/font.h"

int pui_SetProperty(
    const char *context,
    const char *name,
    const char *value
){
    pui_Context *c = pui_ContextFind(context);

    if (!c) return 0;

    return pui_ContextPropertySet(c, name, value);
}

int pui_GetProperty(
    const char *context,
    const char *name,
    char *value,
    size_t value_size
){
    pui_Context *c;
    const char *property;
    size_t len;

    if (!value || !value_size) return 0;

    c = pui_ContextFind(context);
    if (!c) return 0;

    property = pui_ContextPropertyGet(c, name);
    if (!property) return 0;

    len = strlen(property);
    if (len >= value_size) return 0;

    memcpy(value, property, len + 1);

    return 1;
}

int pui_RemoveProperty(const char *context, const char *name)
{
    pui_Context *c = pui_ContextFind(context);

    if (!c) return 0;

    return pui_ContextPropertyRemove(c, name);
}

//renders context directly from the tree
// also nothing is saved after this function
int pui_RenderContext(
    const char *name,
    pui_Target *target,
    const pui_Args *args
){
    pui_Context *c;
    int dx;
    int dy;
    int dw;
    int dh;

    if (!name || !name[0]) return 0;
    if (strlen(name) >= PUI_NAME_MAX) return 0;
    if (!target || !target->fp) return 0;
    if (target->w <= 0 || target->h <= 0) return 0;

    //needs a real stride
    if (target->stride < target->w) return 0;

    //reject bad args before any pixel gets touched
    if (!pui_ArgsValid(args)) return 0;

    c = pui_ContextFind(name);
    if (!c || !c->root) return 0;

    //only draw this area
    dx = target->dx;
    dy = target->dy;
    dw = target->dw;
    dh = target->dh;

    if (dw <= 0 || dh <= 0) return 1;

    if (dx < 0) { dw += dx; dx = 0; }
    if (dy < 0) { dh += dy; dy = 0; }
    if (dx + dw > target->w) dw = target->w - dx;
    if (dy + dh > target->h) dh = target->h - dy;
    if (dw <= 0 || dh <= 0) return 1;

    pui_RenderTree(
        c->root,
        target,
        c->name,
        args,
        dx,
        dy,
        dw,
        dh
    );

    return 1;
}

static void DumpSize(const pui_Size *s)
{
    if (s->unit == PUI_SIZE_FILL)
    {
        printf("fill");
    }
    else if (s->unit == PUI_SIZE_PERCENT)
    {
        printf("%d%%", s->value);
    }
    else
    {
        printf("%dpx", s->value);
    }
}

static void DumpNodes(
    const pui_Node *n,
    const char *context,
    const pui_Args *args,
    int depth
){
    for (; n; n = n->next)
    {
        printf("pui: ");

        for (int i = 0; i < depth; i++) printf(" ");

        printf("- %s '%s'", n->type, n->id);

        if (n->w.unit == PUI_SIZE_FILL && n->h.unit == PUI_SIZE_FILL)
        {
            printf(" fill");
        }
        else
        {
            printf(" ");
            DumpSize(&n->w);
            printf("x");
            DumpSize(&n->h);
        }

        if (n->hasColor)
        {
            printf(" bg %06x", n->color & 0xffffff);
        }

        if (n->label)
        {
            char text[PUI_ARGS_MAX];
            if (
                pui_ResolveLabel(
                    n->label,
                    args,
                    context,
                    text,
                    sizeof(text)
                )
            ){
                printf(" label '%s'", text);
            }
        }

        printf("\n");

        DumpNodes(n->kids, context, args, depth + 2);
    }
}

void pui_DrawDiag(void)
{
    printf("pui: %d nodes\n", pui_NodeCount());
    pui_DefineDiag();

    for (pui_Context *c = pui_ContextFirst(); c; c = c->next)
    {
        printf("pui: context '%s'\n", c->name);

        for (pui_Property *p = c->properties; p; p = p->next)
        {
            printf("pui:   property %s.%s = %s\n", c->name, p->name, p->value);
        }

        DumpNodes(c->root, c->name, NULL, 2);
    }
}

void pui_Shutdown(void)
{
    pui_FontClear();
    pui_ContextClear();
    pui_DefineClear();
    pui_ResetResourceRoot();
}

const struct pyrit pyrit =
{
    .Init = pui_Init,
    .RegisterFunction = pui_RegisterFunction,
    .RunFunction = pui_RunFunction,
    .ExpandArg = pui_ExpandArg,
    .Unregister = pui_Unregister,
    .SetProperty = pui_SetProperty,
    .GetProperty = pui_GetProperty,
    .RemoveProperty = pui_RemoveProperty,
    .SetContext = pui_SetContext,
    .LoadFile = pui_LoadFile,
    .RenderContext = pui_RenderContext,
    .DrawDiag = pui_DrawDiag,
    .Shutdown = pui_Shutdown
};
