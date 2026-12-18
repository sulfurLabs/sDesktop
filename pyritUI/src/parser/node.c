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
#include "exec.h"
#include "context.h"
#include "lexer.h"

static int nodeCount;

static int CheckCount(const char *what, const char *file, int line)
{
    if (nodeCount >= PUI_NODES_MAX)
    {
        printf(
            "pui: %s:%d: too many nodes (%d max), dropped '%s'\n",
            file ? file : "",
            line,
            PUI_NODES_MAX,
            what
        );

        return 0;
    }

    return 1;
}

//generated cN dont count
static const char *ParentPath(const pui_Node *p)
{
    while (p)
    {
        if (p->explicitId || !strcmp(p->type, "Context")) return p->id;

        p = p->parent;
    }

    return "";
}

//local ids are allowed to have dots but nothing empty
// (should rethink that tho, ig no dots allowed?)
static int IdOk(const char *id)
{
    if (!id || !id[0]) return 0;
    if (strlen(id) >= PUI_NAME_MAX) return 0;

    for (const char *p = id; *p; p++)
    {
        if (!pui_IsNameChar((unsigned char)*p)) return 0;
    }

    if (id[0] == '.') return 0;
    if (id[strlen(id) - 1] == '.') return 0;
    if (strstr(id, "..")) return 0;

    return 1;
}
/*
static int IdTaken(const pui_Node *n, const char *id)
{
    for (; n; n = n->next)
    {
        if (n->explicitId && !strcmp(n->id, id)) return 1;
        if (IdTaken(n->kids, id)) return 1;
    }

    return 0;
}*/

//Desktop + TaskbarStart => Desktop.TaskbarStart
static int FullId(const pui_Node *parent, const char *local, char *out, int max)
{
    const char *prefix = ParentPath(parent);
    int n;

    if (prefix[0])
    {
        n = snprintf(out, (size_t)max, "%s.%s", prefix, local);
    }
    else
    {
        n = snprintf(out, (size_t)max, "%s", local);
    }

    if (n < 0 || n >= max) return 0;

    return 1;
}

int pui_NodeId(
    const pui_Node *parent,
    const char *local,
    char *out,
    int max
){
    if (!parent || !local || !out) return 0;
    if (!IdOk(local)) return 0;

    return FullId(parent, local, out, max);
}

pui_Node *pui_NodeFind(const pui_Node *n, const char *id)
{
    if (!id) return NULL;

    for (; n; n = n->next)
    {
        if (n->explicitId && !strcmp(n->id, id)) return (pui_Node *)n;

        pui_Node *found = pui_NodeFind(n->kids, id);

        if (found) return found;
    }

    return NULL;
}

//node inside this hidden root
static int NodeInside(const pui_Node *node, const pui_Node *root)
{
    for (; node; node = node->parent)
    {
        if (node == root) return 1;
    }

    return 0;
}

int pui_NodeToggle(struct pui_Context *context, pui_Node *node)
{
    if (!context || !node) return 0;

    node->visible = !node->visible;

    if (!node->visible)
    {
        if (NodeInside(context->hovered, node)) context->hovered = NULL;
        if (NodeInside(context->pressed, node)) context->pressed = NULL;
    }

    context->laidOut = 0;

    return 1;
}

pui_Node *pui_NodeCreate(
    struct pui_ExecContext *exec,
    const struct pui_Element *element,
    const char *type
){
    pui_Context *context;
    pui_Node *parent;
    pui_Node *n;
    char full[PUI_ID_MAX];
    const char *file;
    int line;
    int explicit;

    if (!exec || !element || !type) return 0;

    context = exec->context;
    parent = exec->parent ? exec->parent : (context ? context->root : NULL);
    file = exec->file;
    line = exec->line;

    if (!CheckCount(type, file, line)) return NULL;

    if (!parent || !context)
    {
        printf(
            "pui: %s:%d: '%s' outside of SetContext\n",
            file ? file : "",
            line,
            type
        );

        return NULL;
    }

    explicit = element->name[0] != '\0';

    //the whole path is checked
    // before anything touches the tree
    if (explicit)
    {
        if (!IdOk(element->name))
        {
            printf(
                "pui: %s:%d: ID '%s' is broken, %s dropped\n",
                file ? file : "",
                line,
                element->name,
                type
            );

            return NULL;
        }
        if (!FullId(parent, element->name, full, (int)sizeof(full)))
        {
            printf(
                "pui: %s:%d: ID '%s.%s' too long, %s dropped\n",
                file ? file : "",
                line,
                ParentPath(parent),
                element->name,
                type
            );

            return NULL;
        }
        if (pui_NodeFind(context->root, full))
        {
            printf(
                "pui: %s:%d: ID '%s' already exists, %s dropped\n",
                file ? file : "",
                line,
                full,
                type
            );

            return NULL;
        }
    }

    n = malloc(sizeof(pui_Node));
    if (!n)
    {
        printf(
            "pui: %s:%d: no memory for '%s'\n",
            file ? file : "",
            line,
            type
        );

        return NULL;
    }

    memset(n, 0, sizeof(pui_Node));

    n->visible = 1;

    snprintf(
        n->type,
        sizeof(n->type),
        "%s",
        type
    );

    //generated ids stay short
    // also never join the path
    if (explicit)
    {
        snprintf(n->id, sizeof(n->id), "%s", full);
        n->explicitId = 1;
    }
    else
    {
        snprintf(
            n->id,
            sizeof(n->id),
            "c%d",
            context->nodes
        );
    }

    //the element builder is copied into the node
    n->parent = parent;
    n->w = element->w;
    n->h = element->h;
    n->wFill = element->wFill;
    n->layout = element->layout;
    n->anchorBottom = element->anchorBottom;
    n->alignH = element->alignH;
    n->alignV = element->alignV;
    n->positioned = element->positioned;
    n->posX = element->posX;
    n->posY = element->posY;
    n->paddingTop = element->paddingTop;
    n->paddingRight = element->paddingRight;
    n->paddingBottom = element->paddingBottom;
    n->paddingLeft = element->paddingLeft;
    n->hasColor = element->hasColor;
    n->color = element->color;
    n->hasFg = element->hasFg;
    n->fgColor = element->fgColor;

    if (element->hasFont && element->font[0])
    {
        n->font = strdup(element->font);
    }

    //kids stay in document order
    if (parent->kids)
    {
        pui_Node *last = parent->kids;
        while (last->next) last = last->next;

        last->next = n;
    }
    else
    {
        parent->kids = n;
    }

    nodeCount++;
    context->nodes++;
    exec->last = n;

    //the next render has to calculate the new geometry
    context->laidOut = 0;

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

    n->visible = 1;

    snprintf(
        n->type,
        sizeof(n->type),
        "Context"
    );

    nodeCount++;

    return n;
}

void pui_NodeFree(pui_Node *n)
{
    if (!n) return;

    pui_NodeFree(n->kids);
    pui_NodeFree(n->next);

    if (n->font) free(n->font);
    //if (n->label) free(n->label);

    free(n);

    if (nodeCount > 0) nodeCount--;
}

int pui_NodeCount(void)
{
    return nodeCount;
}
