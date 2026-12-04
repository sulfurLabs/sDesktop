//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: node.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "node.h"
#include "parse.h"

static int nodeCount;

static int CheckCount(const char *what)
{
    if (nodeCount >= PUI_NODES_MAX)
    {
        printf(
            "pui: too many nodes (%d max), dropped '%s' in %s\n",
            PUI_NODES_MAX,
            what,
            pui_State()->file
        );

        return 0;
    }

    return 1;
}

pui_Node *pui_NodeCreate(const char *type)
{
    pui_ParseState *s = pui_State();
    pui_Node *p;
    pui_Node *n;

    if (!CheckCount(type)) return NULL;

    p = s->parent ? s->parent : (s->context ? s->context->root : NULL);
    if (!p)
    {
        printf(
            "pui: '%s' outside of SetContext in %s\n",
            type,
            s->file
        );

        return NULL;
    }

    n = malloc(sizeof(pui_Node));
    if (!n)
    {
        printf(
            "pui: no memory for '%s' in %s\n",
            type,
            s->file
        );

        return NULL;
    }

    memset(n, 0, sizeof(pui_Node));

    snprintf(
        n->type,
        sizeof(n->type),
        "%s",
        type ? type : ""
    );

    n->parent = p;
    n->w.unit = PUI_SIZE_FILL;
    n->w.value = 0;
    n->h.unit = PUI_SIZE_FILL;
    n->h.value = 0;
    n->alignH = PUI_ALIGN_START;
    n->alignV = PUI_ALIGN_START;

    //kids stay in document order
    if (p->kids)
    {
        pui_Node *last = p->kids;
        while (last->next) last = last->next;

        last->next = n;
    }
    else
    {
        p->kids = n;
    }

    nodeCount++;
    s->lastNode = n;

    return n;
}

pui_Node *pui_NodeRoot(void)
{
    pui_Node *n = malloc(sizeof(pui_Node));
    if (!n)
    {
        printf("pui: no memory for a context root\n");

        return NULL;
    }

    memset(n, 0, sizeof(pui_Node));
    snprintf(
        n->type,
        sizeof(n->type),
        "Context"
    );

    nodeCount++;

    return n;
}

void pui_NodeUse(pui_Node *n)
{
    pui_ParseState *s = pui_State();

    if (!n) return;

    if (s->name[0])
    {
        snprintf(
            n->id,
            sizeof(n->id),
            "%s",
            s->name
        );
    }
    else
    {
        snprintf(
            n->id,
            sizeof(n->id),
            "c%d",
            s->nodes
        );
    }

    n->w = s->w;
    n->h = s->h;
    n->wFill = s->wFill;
    n->layout = s->layout;
    n->anchorBottom = s->anchorBottom;
    n->alignH = s->alignH;
    n->alignV = s->alignV;
    n->positioned = s->positioned;
    n->posX = s->posX;
    n->posY = s->posY;
    n->paddingTop = s->paddingTop;
    n->paddingRight = s->paddingRight;
    n->paddingBottom = s->paddingBottom;
    n->paddingLeft = s->paddingLeft;
    n->hasColor = s->hasColor;
    n->color = s->color;
    n->hasFg = s->hasFg;
    n->fgColor = s->fgColor;
    if (s->hasFont && s->font[0])
    {
        n->font = strdup(s->font);
    }

    s->w.unit = PUI_SIZE_FILL;
    s->w.value = 0;
    s->h.unit = PUI_SIZE_FILL;
    s->h.value = 0;
    s->wFill = 0;
    s->layout = PUI_LAYOUT_COLUMN;
    s->anchorBottom = 0;
    s->alignH = PUI_ALIGN_START;
    s->alignV = PUI_ALIGN_START;
    s->positioned = 0;
    s->posX.mode = PUI_POS_START;
    s->posX.value = 0;
    s->posX.percent = 0;
    s->posY.mode = PUI_POS_START;
    s->posY.value = 0;
    s->posY.percent = 0;
    s->paddingTop.unit = PUI_SIZE_PX;
    s->paddingTop.value = 0;
    s->paddingRight.unit = PUI_SIZE_PX;
    s->paddingRight.value = 0;
    s->paddingBottom.unit = PUI_SIZE_PX;
    s->paddingBottom.value = 0;
    s->paddingLeft.unit = PUI_SIZE_PX;
    s->paddingLeft.value = 0;
    s->name[0] = '\0';
    s->hasColor = 0;
    s->color = 0;
    s->hasFg = 0;
    s->fgColor = 0;
    s->hasFont = 0;
    s->font[0] = '\0';
    s->nodes++;
}

void pui_NodeFree(pui_Node *n)
{
    if (!n) return;

    pui_NodeFree(n->kids);
    pui_NodeFree(n->next);

    if (n->font) free(n->font);
    if (n->label) free(n->label);

    free(n);

    nodeCount--;
}

int pui_NodeCount(void)
{
    return nodeCount;
}
