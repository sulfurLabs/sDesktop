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
#include "parser/source.h"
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

static int GetArrayItem(
    const char *context,
    const char *value,
    size_t index,
    char *out,
    size_t out_size
){
    pui_Value root;
    pui_Array array;
    int ok = 0;

    (void)context;

    if (!value || !out || !out_size) return 0;
    if (out_size > (size_t)INT_MAX) return 0;

    pui_ValueInit(&root);

    if (!pui_ValueParseText(value, &root)) goto done;
    if (!pui_ValueArray(&root, &array)) goto done;
    if (index >= (size_t)array.count) goto done;

    ok = pui_ValueString(array.items[index], out, (int)out_size);

done:
    pui_ValueFree(&root);

    return ok;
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

    //rects are ready for input now
    c->laidOut = 1;

    return 1;
}

static int InputRectHasPoint(pui_Rect r, int x, int y)
{
    long long px = x;
    long long py = y;

    if (r.w <= 0 || r.h <= 0) return 0;

    if (px < r.x || px >= (long long)r.x + r.w) return 0;
    if (py < r.y || py >= (long long)r.y + r.h) return 0;

    return 1;
}

static int InputNodeHasPoint(const pui_Node *n, int x, int y)
{
    if (!InputRectHasPoint(n->rect, x, y)) return 0;
    return InputRectHasPoint(n->clip, x, y);
}

static pui_Node *InputList(
    pui_Node *first,
    int x,
    int y,
    int positioned,
    int click
);

static pui_Node *InputNode(
    pui_Node *n,
    int x,
    int y,
    int click
){
    pui_Node *hit;

    //kids r drawn over the node
    hit = InputList(n->kids, x, y, 1, click);
    if (hit) return hit;

    hit = InputList(n->kids, x, y, 0, click);
    if (hit) return hit;

    if (click && !(n->caps & PUI_CAP_CLICK)) return NULL;
    if (!InputNodeHasPoint(n, x, y)) return NULL;

    return n;
}

static pui_Node *InputList(
    pui_Node *first,
    int x,
    int y,
    int positioned,
    int click
){
    pui_Node *hit;

    if (!first) return NULL;

    //last drawn is first
    hit = InputList(first->next, x, y, positioned, click);
    if (hit) return hit;

    //they also dont get any input
    if (!first->visible) return NULL;

    if ((pui_NodePositioned(first) != 0) != (positioned != 0)) return NULL;

    return InputNode(first, x, y, click);
}

static pui_Node *InputFindNode(
    pui_Context *c,
    int x,
    int y,
    int click
){
    pui_Node *hit;

    if (!c || !c->laidOut || !c->root) return NULL;

    hit = InputList(c->root->kids, x, y, 1, click);
    if (hit) return hit;

    return InputList(c->root->kids, x, y, 0, click);
}

static int NodeOnPath(const pui_Node *n, const pui_Node *want)
{
    for (; n; n = n->parent)
    {
        if (n == want) return 1;
    }

    return 0;
}

static void HoverStyleBits(
    const pui_Node *n,
    int *redraw,
    int *geometry
){
    unsigned int bits = pui_NodeHoverStyle(n);

    if (!bits) return;

    *redraw = 1;

    if (bits & PUI_STYLE_GEOMETRY) *geometry = 1;
}

int pui_SetInput(const char *name, const pui_Input *input)
{
    pui_Context *c = pui_ContextFind(name);

    if (!c) return 0;

    if (!input)
    {
        //no callbacks means no hover or press
        memset(&c->input, 0, sizeof(c->input));

        c->hovered = NULL;
        c->pressed = NULL;

        if (c->root) pui_NodeHoverClear(c->root);

        return 1;
    }

    c->input = *input;

    return 1;
}

int pui_HandleInput(const char *name, const pui_InputEvent *event)
{
    pui_Context *c;
    pui_Node *hit;
    pui_Node *prev;
    pui_Node *pressed;
    pui_Node *n;
    int redraw = 0;
    int geometry = 0;

    if (!name || !event) return PUI_INPUT_IGNORED;

    c = pui_ContextFind(name);
    if (!c) return PUI_INPUT_IGNORED;

    //no render yet
    if (!c->laidOut) return PUI_INPUT_IGNORED;

    if (event->type == PUI_INPUT_POINTER_MOVE)
    {
        hit = InputFindNode(c, event->x, event->y, 0);
        prev = c->hovered;

        if (hit == prev) return PUI_INPUT_HANDLED;

        //drops if pointer is gone
        for (n = prev; n && n != c->root; n = n->parent)
        {
            if (NodeOnPath(hit, n)) continue;
            if (!n->hovered) continue;

            n->hovered = 0;
            HoverStyleBits(n, &redraw, &geometry);
        }
        //stay hovered with kids
        for (n = hit; n && n != c->root; n = n->parent)
        {
            if (NodeOnPath(prev, n)) continue;
            if (n->hovered) continue;

            n->hovered = 1;
            HoverStyleBits(n, &redraw, &geometry);
        }

        c->hovered = hit;

        if (geometry) c->laidOut = 0;

        if (prev && c->input.OnHover)
        {
            c->input.OnHover(prev->id, 0, c->input.user);
        }
        if (hit && c->input.OnHover)
        {
            c->input.OnHover(hit->id, 1, c->input.user);
        }

        return redraw ? PUI_INPUT_REDRAW : PUI_INPUT_HANDLED;
    }
    if (event->type == PUI_INPUT_POINTER_BUTTON)
    {
        //other buttons dont do anything
        if (event->button != PUI_INPUT_BUTTON_LEFT) return PUI_INPUT_HANDLED;

        if (event->pressed)
        {
            c->pressed = InputFindNode(c, event->x, event->y, 1);
            return PUI_INPUT_HANDLED;
        }

        pressed = c->pressed;
        hit = InputFindNode(c, event->x, event->y, 1);
        c->pressed = NULL;

        //only the release on the same button counts
        if (pressed && pressed == hit)
        {
            char id[PUI_ID_MAX];
            const pui_Ast *action = hit->onClick;
            int redraw;

            //we need to keep a copy because the action
            // changes the tree
            snprintf(id, sizeof(id), "%s", hit->id);

            if (action) pui_RunAction(c, action);

            //invalidates layout
            redraw = !c->laidOut;

            if (c->input.OnClick)
            {
                c->input.OnClick(id, c->input.user);
            }

            return redraw ? PUI_INPUT_REDRAW : PUI_INPUT_HANDLED;
        }

        return PUI_INPUT_HANDLED;
    }

    return 0;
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
    pui_Document *doc = pui_DocumentCurrent();

    printf("pui: %d nodes\n", pui_NodeCount());
    pui_DefineDiag();

    if (doc)
    {
        printf("pui: ast\n");
        pui_AstListDump(doc->statements, doc->statementCount);
    }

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
    pui_DocumentRelease();
    pui_ResetResourceRoot();
}

const struct pyrit pyrit =
{
    .Init = pui_Init,
    .SetProperty = pui_SetProperty,
    .GetProperty = pui_GetProperty,
    .RemoveProperty = pui_RemoveProperty,
    //.SetContext = pui_SetContext,
    .LoadFile = pui_LoadFile,
    .RenderContext = pui_RenderContext,
    .SetInput = pui_SetInput,
    .HandleInput = pui_HandleInput,
    .DrawDiag = pui_DrawDiag,
    .Shutdown = pui_Shutdown
};
