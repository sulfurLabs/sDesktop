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
