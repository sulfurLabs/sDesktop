//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: node.h
//

#ifndef NODE_H
#define NODE_H 1

#include "../cfg.h"

#define PUI_LAYOUT_COLUMN 0
#define PUI_LAYOUT_ROW    1

//20px, 20%, fill
#define PUI_SIZE_PX      0
#define PUI_SIZE_PERCENT 1
#define PUI_SIZE_FILL    2

typedef struct
{
    int unit;
    int value;
} pui_Size;

// starts on left/top and goes to right/bottom in end
#define PUI_POS_START      0
#define PUI_POS_END        1
#define PUI_POS_CENTER     2
#define PUI_POS_COORD      3
#define PUI_POS_END_OFFSET 4 // END_OFFSET is gap for right/bottom

typedef struct
{
    int mode;
    int value; //pixels or percent
    int percent;
} pui_Pos;

//align() start is left/top
#define PUI_ALIGN_START  0
#define PUI_ALIGN_CENTER 1
#define PUI_ALIGN_END    2

typedef struct
{
    int x;
    int y;
    int w;
    int h;
} pui_Rect;

struct pui_Ast;
struct pui_ExecContext;
struct pui_Element;
struct pui_Context;
struct pui_Image;

//one element of the ui tree
typedef struct pui_Node
{
    char type[PUI_NAME_MAX]; // type == element/label/command
                             //         (Container,Button,Label,...)
    char id[PUI_ID_MAX]; //the full path for explicit ids
    int explicitId; //id comes from ID() not the cN counter
    int visible; //toggle hides the node but keeps it
    int hovered; //ptr is on node or on its childs
    unsigned int caps; //other flags

    struct pui_Node *parent;
    struct pui_Node *kids; //first child/kid
    struct pui_Node *next; //next (sibling)

    //size
    pui_Size w;
    pui_Size h;
    int wFill;
    int layout;
    int anchorBottom;
    int alignH;
    int alignV;

    int positioned;
    pui_Pos posX;
    pui_Pos posY;

    //padding
    // top right bottom left
    pui_Size paddingTop;
    pui_Size paddingRight;
    pui_Size paddingBottom;
    pui_Size paddingLeft;

    int hasColor;
    unsigned int color;
    int hasFg;
    unsigned int fgColor;
    char *font;

    struct pui_Element *hover; //sparse hover style

    struct pui_Ast *label;
    struct pui_Ast *image;
    struct pui_Image *imageData; //decoded image
    char *imagePath; //last path (resolved)
    struct pui_Ast *onClick;
    struct pui_Ast *onHover;

    //filled by RenderContext
    // input uses the same rects
    pui_Rect rect;
    pui_Rect clip;
} pui_Node;


pui_Node *pui_NodeCreate(
    struct pui_ExecContext *exec,
    const struct pui_Element *element,
    const char *type
);

pui_Node *pui_NodeRoot(void);

int pui_NodeId(
    const pui_Node *parent,
    const char *local,
    char *out,
    int max
);

pui_Node *pui_NodeFind(const pui_Node *first, const char *id);

int pui_NodeStyleSet(const pui_Node *n, unsigned int prop);
unsigned int pui_NodeHoverStyle(const pui_Node *n);

void pui_NodeHoverClear(pui_Node *n);

pui_Size pui_NodeWidth(const pui_Node *n);
pui_Size pui_NodeHeight(const pui_Node *n);

int pui_NodeWidthFill(const pui_Node *n);
int pui_NodeLayout(const pui_Node *n);
int pui_NodeAnchorBottom(const pui_Node *n);
int pui_NodeAlignH(const pui_Node *n);
int pui_NodeAlignV(const pui_Node *n);
int pui_NodePositioned(const pui_Node *n);

pui_Pos pui_NodePosX(const pui_Node *n);
pui_Pos pui_NodePosY(const pui_Node *n);

pui_Size pui_NodePadTop(const pui_Node *n);
pui_Size pui_NodePadRight(const pui_Node *n);
pui_Size pui_NodePadBottom(const pui_Node *n);
pui_Size pui_NodePadLeft(const pui_Node *n);

int pui_NodeHasBg(const pui_Node *n);
unsigned int pui_NodeBg(const pui_Node *n);
int pui_NodeHasFg(const pui_Node *n);
unsigned int pui_NodeFg(const pui_Node *n);

const char *pui_NodeFont(const pui_Node *n);

int pui_NodeToggle(struct pui_Context *context, pui_Node *node);

//void pui_NodeUse(pui_Node *n);
void pui_NodeFree(pui_Node *n);

int pui_NodeCount(void);

#endif
