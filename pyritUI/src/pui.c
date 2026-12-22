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
#include "gen.h"
#include "parser/parse.h"
#include "parser/context.h"
#include "parser/node.h"
#include "parser/render.h"
#include "parser/value.h"
#include "parser/source.h"
#include "text/font.h"

int GetArrayItem(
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
int SplitPropertyName(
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

int PropertyAffectsLayout(const char *name)
{
    pui_Cmd *cmd = pui_Find(name);

    //unknown commands change
    // the bounds noone checked
    if (!cmd || !cmd->style) return 1;

    return (cmd->style & PUI_STYLE_GEOMETRY) != 0;
}

int DefinePropertyGet(
    const char *name,
    size_t index,
    int has_index,
    char *out,
    size_t out_size
){
    pui_Value root;
    int ok = 0;

    if (!name || !out || !out_size) return 0;
    if (out_size > (size_t)INT_MAX) return 0;

    out[0] = '\0';

    pui_ValueInit(&root);

    if (!pui_ValueResolveName(NULL, name, &root)) goto done;

    if (has_index)
    {
        pui_Array array;

        if (!pui_ValueArray(&root, &array)) goto done;
        if (index >= (size_t)array.count) goto done;

        ok = pui_ValueString(
            array.items[index],
            out,
            (int)out_size
        );
    }
    else
    {
        ok = pui_ValueString(&root, out, (int)out_size);
    }

    if (!ok) out[0] = '\0';

done:
    pui_ValueFree(&root);

    return ok;
}

int RenderContext(
    pui_Context *c,
    pui_Target *target,
    pui_EventResult *result
){
    long long x1;
    long long y1;
    long long x2;
    long long y2;
    int dx;
    int dy;
    int dw;
    int dh;
    int wasLaidOut;

    if (!c || !c->root) return 0;
    if (!target || !target->fp) return 0;
    if (target->w <= 0 || target->h <= 0) return 0;

    //needs a real stride
    if (target->stride < target->w) return 0;
    if ((size_t)target->stride > (size_t)-1 / (size_t)target->h)
    {
        return 0;
    }

    wasLaidOut = c->laidOut;

    //only draw this area
    if (target->dw <= 0 || target->dh <= 0) return 1;

    x1 = target->dx;
    y1 = target->dy;
    x2 = x1 + (long long)target->dw;
    y2 = y1 + (long long)target->dh;

    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > target->w) x2 = target->w;
    if (y2 > target->h) y2 = target->h;
    if (x2 <= x1 || y2 <= y1) return 1;

    dx = (int)x1;
    dy = (int)y1;
    dw = (int)(x2 - x1);
    dh = (int)(y2 - y1);

    pui_RenderTree(
        c->root,
        target,
        c,
        dx,
        dy,
        dw,
        dh
    );

    //rects are ready for input now
    c->laidOut = 1;

    if (result)
    {
        result->change = PUI_CHANGE_PAINT;

        if (!wasLaidOut)
        {
            result->change |= PUI_CHANGE_LAYOUT;
            DamageFull(result);
        }
        else
        {
            DamageAdd(result, (pui_Rect){ dx, dy, dw, dh });
        }
    }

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
    pui_EventResult *result,
    int *geometry
){
    unsigned int bits = pui_NodeHoverStyle(n);

    if (!bits) return;

    if (result) result->change |= PUI_CHANGE_PAINT;

    if (bits & PUI_STYLE_GEOMETRY)
    {
        *geometry = 1;

        return;
    }

    DamageNode(result, n);
}

void ClearHoverDamage(
    pui_Node *n,
    pui_EventResult *result,
    int laidOut,
    int *activity,
    int *geometry,
    int *unknown
){
    //drop hovered flags
    for (; n; n = n->next)
    {
        if (n->hovered)
        {
            unsigned int bits = pui_NodeHoverStyle(n);

            if (bits)
            {
                *activity = 1;

                if (result) result->change |= PUI_CHANGE_PAINT;

                if (bits & PUI_STYLE_GEOMETRY)
                {
                    *geometry = 1;
                }
                else if (!laidOut)
                {
                    *unknown = 1;
                }
                else
                {
                    DamageNode(result, n);
                }
            }

            n->hovered = 0;
        }

        ClearHoverDamage(
            n->kids,
            result,
            laidOut,
            activity,
            geometry,
            unknown
        );
    }
}

int HandleInputContext(
    pui_Context *c,
    const pui_InputEvent *event,
    pui_EventResult *result
){
    pui_Node *hit;
    pui_Node *prev;
    pui_Node *pressed;
    pui_Node *n;
    int redraw = 0;
    int geometry = 0;

    if (!c || !event) return PUI_INPUT_IGNORED;

    //no render yet
    if (!c->laidOut)
    {
        //still allow clearing stale state without reporting a change
        if (event->type == PUI_INPUT_POINTER_MOVE)
        {
            if (c->root) pui_NodeHoverClear(c->root);
            c->hovered = NULL;
        }
        else if (
            event->type == PUI_INPUT_POINTER_BUTTON &&
            event->button == PUI_INPUT_BUTTON_LEFT &&
            !event->pressed
        ) {
            c->pressed = NULL;
        }

        return PUI_INPUT_IGNORED;
    }

    if (event->type == PUI_INPUT_POINTER_MOVE)
    {
        pui_Input input = c->input;
        char prevId[PUI_ID_MAX];
        char hitId[PUI_ID_MAX];
        int hasPrev = 0;
        int hasHit = 0;

        hit = InputFindNode(c, event->x, event->y, 0);
        prev = c->hovered;

        if (hit == prev) return PUI_INPUT_HANDLED;

        //drops if pointer is gone
        for (n = prev; n && n != c->root; n = n->parent)
        {
            if (NodeOnPath(hit, n)) continue;
            if (!n->hovered) continue;

            n->hovered = 0;
            HoverStyleBits(n, result, &geometry);
        }
        //stay hovered with kids
        for (n = hit; n && n != c->root; n = n->parent)
        {
            if (NodeOnPath(prev, n)) continue;
            if (n->hovered) continue;

            n->hovered = 1;
            HoverStyleBits(n, result, &geometry);
        }

        if (prev)
        {
            snprintf(prevId, sizeof(prevId), "%s", prev->id);
            hasPrev = 1;
        }
        if (hit)
        {
            snprintf(hitId, sizeof(hitId), "%s", hit->id);
            hasHit = 1;
        }

        c->hovered = hit;

        if (geometry) c->laidOut = 0;

        // removes node pointers after here because callbacks maybe change the tree
        if (hasPrev && input.OnHover)
        {
            input.OnHover(prevId, 0, input.user);
        }
        if (hasHit && input.OnHover)
        {
            input.OnHover(hitId, 1, input.user);
        }

        if (result && !c->laidOut)
        {
            result->change |= PUI_CHANGE_LAYOUT | PUI_CHANGE_PAINT;
            DamageFull(result);
        }

        return
            result && result->change != PUI_CHANGE_NONE
            ? PUI_INPUT_REDRAW
            : PUI_INPUT_HANDLED
        ;
    }
    if (event->type == PUI_INPUT_POINTER_BUTTON)
    {
        //other buttons dont do anything
        if (event->button != PUI_INPUT_BUTTON_LEFT) return PUI_INPUT_HANDLED;

        if (event->pressed)
        {
            c->pressed = InputFindNode(c, event->x, event->y, 1);

            //buttons hold the press
            if (c->pressed) return PUI_INPUT_CAPTURED;

            return PUI_INPUT_HANDLED;
        }

        pressed = c->pressed;
        hit = InputFindNode(c, event->x, event->y, 1);
        c->pressed = NULL;

        //only the release on the same button counts
        if (pressed && pressed == hit)
        {
            pui_Input input = c->input;
            char id[PUI_ID_MAX];
            const pui_Ast *action = hit->onClick;
            int redraw;

            //we need to keep a copy because the action
            // changes the tree
            snprintf(id, sizeof(id), "%s", hit->id);

            if (action) pui_RunAction(c, action);

            if (input.OnClick)
            {
                input.OnClick(id, input.user);
            }

            //invalidates layout
            if (!c->laidOut && result)
            {
                result->change |= PUI_CHANGE_LAYOUT | PUI_CHANGE_PAINT;
                DamageFull(result);
            }

            return
                result && result->change != PUI_CHANGE_NONE
                ? PUI_INPUT_REDRAW
                : PUI_INPUT_HANDLED
            ;
        }

        return PUI_INPUT_HANDLED;
    }

    return PUI_INPUT_IGNORED;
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
    pui_Context *context,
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

void DrawDiag(void)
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
        printf("pui: context '%s'", c->name);

        if (!c->definition) printf(" runtime");

        printf("\n");

        for (pui_Property *p = c->properties; p; p = p->next)
        {
            printf("pui:   property %s.%s = %s\n", c->name, p->name, p->value);
        }

        for (pui_Property *p = c->runtime; p; p = p->next)
        {
            printf("pui:   runtime %s.%s = %s\n", c->name, p->name, p->value);
        }

        DumpNodes(c->root, c, 2);
    }
}

void Shutdown(void)
{
    pui_FontClear();
    pui_ContextClear();
    pui_DefineClear();
    pui_DocumentRelease();
    pui_ResetResourceRoot();
}

/*const struct pyrit pyrit =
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
*/
