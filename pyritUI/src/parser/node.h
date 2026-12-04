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
#define PUI_POS_START  0
#define PUI_POS_END    1
#define PUI_POS_CENTER 2
#define PUI_POS_COORD  3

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

//one element of the ui tree
typedef struct pui_Node
{
    char type[PUI_NAME_MAX]; // type == element/label/command
                             //         (Container,Button,Label,...)
    char id[PUI_NAME_MAX];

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

    char *label;
} pui_Node;


pui_Node *pui_NodeCreate(const char *type);
pui_Node *pui_NodeRoot(void);

void pui_NodeUse(pui_Node *n);
void pui_NodeFree(pui_Node *n);

int pui_NodeCount(void);

#endif
