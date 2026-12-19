//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: exec.h
//

#ifndef EXEC_H
#define EXEC_H 1

#include "node.h"

//element props live as long as the element is built
typedef struct pui_Element
{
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

    pui_Size paddingTop;
    pui_Size paddingRight;
    pui_Size paddingBottom;
    pui_Size paddingLeft;

    char name[PUI_NAME_MAX];

    int hasColor;
    unsigned int color;
    int hasFg;
    unsigned int fgColor;

    int hasFont;
    char font[PUI_PATH_MAX];

    unsigned int styles; //style support
    unsigned int caps; //other flags
    unsigned int styleSet; //what this builder has
    int hasStyle;

    struct pui_Element *hover; //sparse hover layer
} pui_Element;

//no global parse
#define PUI_EXEC_LOAD 0
#define PUI_EXEC_DEFERRED 1
#define PUI_EXEC_TOGGLE 2 //first element is toggled by its id

typedef struct pui_ExecContext
{
    struct pui_Context *context;
    struct pui_Document *document;

    pui_Node *parent;
    pui_Node *last;

    int mode;
    const char *file;
    int line;
} pui_ExecContext;

void pui_ExecContextInit(pui_ExecContext *e);
void pui_ElementInit(pui_Element *e);
pui_Element *pui_ElementCopy(const pui_Element *e);
void pui_ElementFree(pui_Element *e);

#endif
