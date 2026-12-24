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
#include "../commands.h"
#include "../gen.h"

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
        if (p->explicitId || !p->parent) return p->id;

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
        pui_NodeHoverClear(node);

        if (NodeInside(context->hovered, node)) context->hovered = NULL;
        if (NodeInside(context->pressed, node)) context->pressed = NULL;
    }

    context->laidOut = 0;

    return 1;
}

int pui_NodeStyleSet(const pui_Node *n, unsigned int prop)
{
    if (!n || !n->hovered || !n->hover) return 0;

    return (n->hover->styleSet & prop) != 0;
}
unsigned int pui_NodeHoverStyle(const pui_Node *n)
{
    if (!n || !n->hover) return 0;

    return n->hover->styleSet;
}

void pui_NodeHoverClear(pui_Node *n)
{
    if (!n) return;

    n->hovered = 0;

    for (pui_Node *kid = n->kids; kid; kid = kid->next)
    {
        pui_NodeHoverClear(kid);
    }
}

pui_Size pui_NodeWidth(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_WIDTH)) return n->hover->w;
    return n->w;
}
pui_Size pui_NodeHeight(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_HEIGHT)) return n->hover->h;
    return n->h;
}

int pui_NodeWidthFill(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_WIDTH)) return n->hover->wFill;
    return n->wFill;
}
int pui_NodeLayout(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_LAYOUT)) return n->hover->layout;
    return n->layout;
}
int pui_NodeAnchorBottom(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_ANCHOR)) return n->hover->anchorBottom;
    return n->anchorBottom;
}
int pui_NodeAlignH(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_ALIGN)) return n->hover->alignH;
    return n->alignH;
}
int pui_NodeAlignV(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_ALIGN)) return n->hover->alignV;
    return n->alignV;
}
int pui_NodePositioned(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_POSITION)) return n->hover->positioned;
    return n->positioned;
}

pui_Pos pui_NodePosX(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_POSITION)) return n->hover->posX;
    return n->posX;
}
pui_Pos pui_NodePosY(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_POSITION)) return n->hover->posY;
    return n->posY;
}

pui_Size pui_NodePadTop(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_PADDING)) return n->hover->paddingTop;
    return n->paddingTop;
}
pui_Size pui_NodePadRight(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_PADDING)) return n->hover->paddingRight;
    return n->paddingRight;
}
pui_Size pui_NodePadBottom(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_PADDING)) return n->hover->paddingBottom;
    return n->paddingBottom;
}
pui_Size pui_NodePadLeft(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_PADDING)) return n->hover->paddingLeft;
    return n->paddingLeft;
}

int pui_NodeHasBg(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_BG)) return n->hover->hasColor;
    return n->hasColor;
}
unsigned int pui_NodeBg(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_BG)) return n->hover->color;
    return n->color;
}

int pui_NodeHasFg(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_FG)) return n->hover->hasFg;
    return n->hasFg;
}
unsigned int pui_NodeFg(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_FG)) return n->hover->fgColor;
    return n->fgColor;
}

const char *pui_NodeFont(const pui_Node *n)
{
    if (pui_NodeStyleSet(n, PUI_STYLE_FONT)) return n->hover->font;
    return n->font;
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
    n->caps = element->caps;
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
    if (element->hover)
    {
        n->hover = pui_ElementCopy(element->hover);

        if (!n->hover)
        {
            free(n->font);
            free(n);

            return NULL;
        }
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

    pui_ImageFree(n->imageData);
    free(n->imagePath);

    if (n->font) free(n->font);
    if (n->hover)
    {
        pui_ElementFree(n->hover);
        free(n->hover);
    }
    //if (n->label) free(n->label);

    free(n);

    if (nodeCount > 0) nodeCount--;
}

int pui_NodeCount(void)
{
    return nodeCount;
}
