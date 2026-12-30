//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: commands.h
//

#ifndef COMMANDS_H
#define COMMANDS_H 1

#include <pui.h>

#include "cfg.h"
#include "parser/ast.h"
#include "parser/context.h"
#include "parser/exec.h"
#include "parser/value.h"

//what does a command do to the document
#define PUI_CMD_ELEMENT  1 //creates a node
#define PUI_CMD_PROPERTY 2 //changes the pending element
#define PUI_CMD_VALUE    3 //only has a value
#define PUI_CMD_CONTROL  4 //context/action
#define PUI_CMD_DEFINE   5 //keeps the raw ast as a define

//what happens to a trailing block
#define PUI_BLOCK_NONE   0 //self explaining, none
#define PUI_BLOCK_SCOPE  1 //runs as a nested scope
#define PUI_BLOCK_RETAIN 2 //stays on the node for later

//how a command gets its arguments
#define PUI_ARGS_VALUES  0 //resolved to pui_Value first
#define PUI_ARGS_AST     1 //handler gets the original ast

//loader directives
#define PUI_CMD_ROLE_NONE    0
#define PUI_CMD_ROLE_INCLUDE 1
#define PUI_CMD_ROLE_IMPORT  2

//style properties r bit flags
#define PUI_STYLE_WIDTH    (1u << 0)
#define PUI_STYLE_HEIGHT   (1u << 1)
#define PUI_STYLE_PADDING  (1u << 2)
#define PUI_STYLE_BG       (1u << 3)
#define PUI_STYLE_FG       (1u << 4)
#define PUI_STYLE_FONT     (1u << 5)
#define PUI_STYLE_ANCHOR   (1u << 6)
#define PUI_STYLE_ALIGN    (1u << 7)
#define PUI_STYLE_POSITION (1u << 8)
#define PUI_STYLE_LAYOUT   (1u << 9)

//style props that move or size things
#define PUI_STYLE_GEOMETRY ( \
    PUI_STYLE_WIDTH        | \
    PUI_STYLE_HEIGHT       | \
    PUI_STYLE_PADDING      | \
    PUI_STYLE_ANCHOR       | \
    PUI_STYLE_ALIGN        | \
    PUI_STYLE_POSITION     | \
    PUI_STYLE_LAYOUT         \
)

//how an element behaves in the tree
#define PUI_CAP_CLICK  (1u << 0)      //button clicks
#define PUI_CAP_LABEL  (1u << 1)       //draws its first value as text
#define PUI_CAP_WRAP   (1u << 2)      //text wrap
#define PUI_CAP_FIXED_WIDTH (1u << 3) //no default width fill
#define PUI_CAP_IMAGE       (1u << 4) //draws its first value as an image

typedef struct pui_Call pui_Call;

typedef int (*pui_Function)(pui_Call *call);

typedef struct
{
    char name[PUI_NAME_MAX];

    int type;
    int block;

    pui_Function fn;
    void *user;
    int args;

    unsigned int style; //one style property bit
    unsigned int styles; //element support
    unsigned int caps; //other flags
    int directive; //requires @
    int role; //loader directive role
} pui_Cmd;

struct pui_Call
{
    pui_ExecContext *exec;
    pui_Context *context;

    const pui_Ast *ast;

    pui_Value *args;
    int argCount;

    pui_Element *element;
    pui_Node *node;

    pui_Value result;
    int hasResult;

    void *user;
};

int pui_Init(void);
pui_Cmd *pui_Find(const char *name);

int pui_RegisterFunction(
    const char *name,
    int type,
    int block,
    pui_Function fn,
    void *user
);

void pui_Unregister(const char *name);

int pui_Dispatch(
    pui_ExecContext *exec,
    const pui_Ast *ast,
    pui_Element *element
);

int pui_RunAction(pui_Context *context, const pui_Ast *action);

int pui_IsPropertyCall(const pui_Ast *ast);

#endif
