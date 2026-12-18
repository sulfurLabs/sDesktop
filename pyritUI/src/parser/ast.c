//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: ast.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "lexer.h"

pui_Ast *pui_AstNew(
    int kind,
    const char *text,
    const char *file,
    int line,
    int column
){
    pui_Ast *a = malloc(sizeof(pui_Ast));

    if (!a) return NULL;

    memset(a, 0, sizeof(pui_Ast));

    a->kind = kind;
    a->file = file;
    a->line = line;
    a->column = column;

    if (text)
    {
        a->text = strdup(text);
        if (!a->text)
        {
            free(a);

            return NULL;
        }
    }

    return a;
}

int pui_AstAddArg(pui_Ast *call, pui_Ast *arg)
{
    if (!call || !arg) return 0;

    pui_Ast **grown = realloc(
        call->args,
        (size_t)(call->argCount + 1) * sizeof(pui_Ast *)
    );

    if (!grown) return 0;

    call->args = grown;
    call->args[call->argCount] = arg;
    call->argCount++;

    return 1;
}

int pui_AstAddBlock(pui_Ast *call, pui_Ast *stmt)
{
    if (!call || !stmt) return 0;

    pui_Ast **grown = realloc(
        call->block,
        (size_t)(call->blockCount + 1) * sizeof(pui_Ast *)
    );

    if (!grown) return 0;

    call->block = grown;
    call->block[call->blockCount] = stmt;
    call->blockCount++;

    return 1;
}

void pui_AstFree(pui_Ast *ast)
{
    if (!ast) return;

    for (int i = 0; i < ast->argCount; i++) pui_AstFree(ast->args[i]);
    for (int i = 0; i < ast->blockCount; i++) pui_AstFree(ast->block[i]);

    free(ast->args);
    free(ast->block);
    free(ast->text);
    free(ast);
}

void pui_AstListFree(pui_Ast **list, int count)
{
    if (!list) return;

    for (int i = 0; i < count; i++) pui_AstFree(list[i]);

    free(list);
}

static void DumpIndent(int depth)
{
    printf("pui:ast> ");

    for (int i = 0; i < depth; i++) printf("  ");
}
void pui_AstDump(const pui_Ast *ast, int depth)
{
    if (!ast) return;

    DumpIndent(depth);

    if (ast->kind == PUI_AST_STRING)
    {
        printf("\"%s\"\n", ast->text ? ast->text : "");
    }
    else
    {
        printf("%s\n", ast->text ? ast->text : "");
    }

    for (int i = 0; i < ast->argCount; i++)
    {
        pui_AstDump(ast->args[i], depth + 1);
    }
    for (int i = 0; i < ast->blockCount; i++)
    {
        pui_AstDump(ast->block[i], depth + 1);
    }
}
void pui_AstListDump(pui_Ast **list, int count)
{
    if (!list) return;

    for (int i = 0; i < count; i++)
    {
        pui_AstDump(list[i], 1);
    }
}

int pui_IsNameText(const char *text)
{
    if (!text || !text[0]) return 0;

    for (const char *p = text; *p; p++)
    {
        if (!pui_IsNameChar((unsigned char)*p)) return 0;
    }

    return 1;
}
