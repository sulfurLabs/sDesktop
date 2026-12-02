//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: pui.c
//

#include <limits.h>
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

static int ParseArrayValue(
    const char *value,
    char *expanded,
    size_t expanded_size,
    pui_Array *out
){
    if (!value || !expanded || !out) return 0;
    if (pui_ExpandArg(value, expanded, (int)expanded_size) <= 0) return 0;

    return pui_ValueArray(expanded, out);
}

static int GetArrayItem(
    const char *context,
    const char *value,
    size_t index,
    char *out,
    size_t out_size
){
    char expanded[PUI_ARGS_MAX];
    char item[PUI_ARGS_MAX];
    char resolved[PUI_ARGS_MAX];
    pui_Array array;
    int len;

    if (!out || !out_size || out_size > (size_t)INT_MAX) return 0;
    if (!ParseArrayValue(value, expanded, sizeof(expanded), &array)) return 0;
    if (index >= (size_t)array.count) return 0;

    if (array.items[index].len <= 0) return 0;
    if ((size_t)array.items[index].len >= sizeof(item)) return 0;

    memcpy(
        item,
        array.items[index].start,
        (size_t)array.items[index].len
    );
    item[array.items[index].len] = '\0';

    len = pui_ResolveLabel(item, context, resolved, sizeof(resolved));

    if (len <= 0)
    {
        if (strcmp(item, "\"\"") != 0) return 0;

        resolved[0] = '\0';
        len = 0;
    }

    if ((size_t)len >= out_size) return 0;

    memcpy(out, resolved, (size_t)len + 1);

    return 1;
}

//splits [index] (optional trailing) from the property name
static int SplitPropertyName(
    const char *name,
    char *base,
    size_t base_size,
    size_t *index,
    int *has_index
){
    const char *open;
    const char *p;
    size_t len;
    size_t value = 0;
    int digits = 0;

    if (!name || !base || !base_size || !index || !has_index) return 0;

    *has_index = 0;
    *index = 0;

    open = strchr(name, '[');

    if (!open)
    {
        if (strchr(name, ']')) return 0;

        len = strlen(name);
        if (len >= base_size) return 0;

        memcpy(base, name, len + 1);

        return 1;
    }

    len = (size_t)(open - name);
    if (!len || len >= base_size) return 0;

    memcpy(base, name, len);
    base[len] = '\0';

    p = open + 1;

    while (*p >= '0' && *p <= '9')
    {
        size_t digit = (size_t)(*p - '0');

        if (value > ((size_t)-1 - digit) / 10) return 0;

        value = value * 10 + digit;
        p++;
        digits++;
    }

    if (!digits) return 0;
    if (*p != ']') return 0;
    if (p[1] != '\0') return 0;

    *index = value;
    *has_index = 1;

    return 1;
}

int pui_GetProperty(
    const char *context,
    const char *name,
    char *value,
    size_t value_size
){
    pui_Context *c;
    const char *property;
    char base[PUI_NAME_MAX];
    size_t index;
    int has_index;
    size_t len;

    if (!value || !value_size) return 0;

    if (!SplitPropertyName
        (
            name,
            base,
            sizeof(base),
            &index,
            &has_index
        )
    ) return 0;

    c = pui_ContextFind(context);
    if (!c) return 0;

    property = pui_ContextPropertyGet(c, base);
    if (!property) return 0;

    if (has_index)
    {
        return GetArrayItem(
            context,
            property,
            index,
            value,
            value_size
        );
    }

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

//renders a context directly from the tree (with runtime properties)
// also nothing is saved after this function
// rendering of same named context doesnt work yet tho
int pui_RenderContext(
    const char *name,
    pui_Target *target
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
                    context,
                    text,
                    sizeof(text)
                )
            ){
                printf(" label '%s'", text);
            }
        }

        printf("\n");

        DumpNodes(n->kids, context, depth + 2);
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

        for (pui_Property *p = c->runtime; p; p = p->next)
        {
            printf("pui:   runtime %s.%s = %s\n", c->name, p->name, p->value);
        }

        DumpNodes(c->root, c->name, 2);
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
