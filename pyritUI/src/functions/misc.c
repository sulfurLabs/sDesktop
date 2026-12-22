//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: misc.c
//

#include <stdio.h>
#include <string.h>

#include "misc.h"
#include "../commands.h"
#include "../parser/ast.h"
#include "../parser/context.h"
#include "../parser/value.h"

//Define name value
// Define(name, value) also works
// a block after the name becomes an array define
int pui_Define(pui_Call *call)
{
    const pui_Ast *nameArg;
    char name[PUI_NAME_MAX];
    pui_Ast **exprs = NULL;
    int exprCount = 0;
    int start = 1;

    if (!call || !call->ast) return 0;
    if (call->ast->argCount < 1) return 0;

    //the name is raw dont resolve!
    nameArg = call->ast->args[0];

    if (nameArg->kind != PUI_AST_ATOM && nameArg->kind != PUI_AST_STRING)
    {
        return 0;
    }

    if (!nameArg->text || strlen(nameArg->text) >= sizeof(name)) return 0;

    snprintf(name, sizeof(name), "%s", nameArg->text);

    if (!pui_IsNameText(name)) return 0;

    //a single name arg with a block is a block define
    if (call->ast->blockCount > 0)
    {
        if (!pui_DefineSet(
            name,
            NULL,
            0,
            call->ast->block,
            call->ast->blockCount
        )) {
            printf("pui: Define '%s' couldnt store the block\n", name);

            return 0;
        }

        return 1;
    }

    if (call->ast->argCount <= start) return 0;

    exprCount = call->ast->argCount - start;
    exprs = &call->ast->args[start];

    if (!pui_DefineSet(name, exprs, exprCount, NULL, 0))
    {
        printf("pui: Define '%s' couldnt store the value\n", name);

        return 0;
    }

    return 1;
}

//GetArg reads argument/value
int pui_Bind(pui_Call *call)
{
    char text[PUI_ARGS_MAX];

    if (!call || !call->argCount) return 0;

    if (!pui_ValueText(&call->args[0], text, sizeof(text)))
    {
        printf("pui: GetArg() has no value\n");

        return 0;
    }

    return 1;
}

// SetArg writes
// GetArg reads
int pui_SetArg(pui_Call *call)
{
    pui_Context *c;
    const pui_Ast *nameArg;
    char name[PUI_NAME_MAX];
    char value[PUI_ARGS_MAX];
    const char *local;
    size_t contextLen;

    if (!call || !call->ast) return 0;
    if (call->ast->argCount < 2) return 0;
    if (!call->args || call->argCount < 2) return 0;
    if (!call->context) return 0;

    //the property name is raw
    // dont resolve cuz it would read the old name
    nameArg = call->ast->args[0];

    if (nameArg->kind != PUI_AST_ATOM && nameArg->kind != PUI_AST_STRING)
    {
        return 0;
    }

    if (!nameArg->text || strlen(nameArg->text) >= sizeof(name)) return 0;

    snprintf(name, sizeof(name), "%s", nameArg->text);

    if (!pui_ValueText(&call->args[1], value, sizeof(value))) return 0;

    c = call->context;

    //the property needs to belong to the current context
    contextLen = strlen(c->scope);
    if (strlen(name) <= contextLen) return 0;
    if (strncmp(name, c->scope, contextLen) != 0) return 0;
    if (name[contextLen] != '.') return 0;

    local = name + contextLen + 1;

    return pui_ContextPropertySetDefault(c, local, value);
}

//Toggle(...)
int pui_Toggle(pui_Call *call)
{
    pui_ExecContext exec;
    const pui_Ast *expr;
    pui_Cmd *cmd;

    if (!call || !call->ast || !call->exec || !call->context) return 0;
    if (!call->context->root) return 0;

    if (call->ast->argCount != 1)
    {
        printf(
            "pui: %s:%d: Toggle needs 1 element\n",
            call->ast->file ? call->ast->file : "",
            call->ast->line
        );

        return 0;
    }

    expr = call->ast->args[0];

    if (!expr || expr->kind != PUI_AST_CALL)
    {
        printf(
            "pui: %s:%d: Toggle needs a element call\n",
            call->ast->file ? call->ast->file : "",
            call->ast->line
        );

        return 0;
    }

    cmd = pui_Find(expr->text);

    if (!cmd || cmd->type != PUI_CMD_ELEMENT)
    {
        printf(
            "pui: %s:%d: Toggle '%s' is not a element\n",
            call->ast->file ? call->ast->file : "",
            call->ast->line,
            expr->text ? expr->text : ""
        );

        return 0;
    }

    exec = *call->exec;
    exec.context = call->context;
    exec.parent = call->context->root;
    exec.last = call->context->root;
    exec.mode = PUI_EXEC_TOGGLE;
    exec.file = call->ast->file;
    exec.line = call->ast->line;

    return pui_Dispatch(&exec, expr, NULL);
}

//only remembers the block but runs later
static int Retain(pui_Call *call, int hover)
{
    pui_Node *node;

    if (!call || !call->exec) return 0;

    node = call->exec->parent;

    if (!node || !strcmp(node->type, "Context")) return 0;

    if (hover) node->onHover = (pui_Ast *)call->ast;
    else node->onClick = (pui_Ast *)call->ast;

    return 1;
}

int pui_OnHover(pui_Call *call)
{
    return Retain(call, 1);
}

int pui_OnClick(pui_Call *call)
{
    return Retain(call, 0);
}

int pui_Noop(pui_Call *call)
{
    (void)call;

    return 1;
}

//for not finished functions
int pui_Quiet(pui_Call *call)
{
    (void)call;

    return 1;
}
