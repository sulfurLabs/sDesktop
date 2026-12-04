//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: parse.h
//

#ifndef PARSE_H
#define PARSE_H 1

#include "../cfg.h"
#include "context.h"

typedef struct
{
    char file[PUI_PATH_MAX]; //file which is parsed rn
    int depth; // for includes

    pui_Context *context; //the context SetContext() has selected
    pui_Node *parent; //nesting level
    pui_Node *lastNode; //last element before }‚

    pui_Node *nest[PUI_NEST_MAX];
    int nestCount;

    //pending styles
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

    int nodes; //element counter for the auto ids
} pui_ParseState;

pui_ParseState *pui_State(void);

//main file + includes
int pui_LoadFile(const char *path);
//one file
int pui_ParseFile(const char *path);
int pui_DispatchArgs(const char *args, char *buf, int max);
int pui_ResolveResourcePath(const char *spec, char *out, int max);
void pui_ResetResourceRoot(void);

void pui_ParseText(const char *text);

#endif
