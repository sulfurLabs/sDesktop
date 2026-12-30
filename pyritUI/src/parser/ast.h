//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: ast.h
//

#ifndef AST_H
#define AST_H 1

#include "../cfg.h"

//ast doesnt know commands and shouldnt
#define PUI_AST_ATOM   0 //bare name/literal
#define PUI_AST_STRING 1 //quoted string
#define PUI_AST_CALL   2 //name(args) or { block }
#define PUI_AST_ANGLE  3 //<include path>

typedef struct pui_Ast
{
    int kind;
    char *text; //atom text

    const char *file; //owned by the document
    struct pui_Ast **args;
    struct pui_Ast **block;
    int line;
    int column;
    int argCount;
    int blockCount;

    int parenthesized;
    int directive;
} pui_Ast;

pui_Ast *pui_AstNew(
    int kind,
    const char *text,
    const char *file,
    int line,
    int column
);

void pui_AstFree(pui_Ast *ast);
void pui_AstDump(const pui_Ast *ast, int depth);
void pui_AstListFree(pui_Ast **list, int count);
void pui_AstListDump(pui_Ast **list, int count);

int pui_AstAddArg(pui_Ast *call, pui_Ast *arg);
int pui_AstAddBlock(pui_Ast *call, pui_Ast *stmt);
int pui_IsNameText(const char *text);

#endif
