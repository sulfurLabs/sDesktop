//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: label.c
//

#include <pui.h>

#include "label.h"
#include "../commands.h"
#include "../parser/node.h"

//the first arg that is not a style property is the label
static const pui_Ast *LabelExpr(const pui_Ast *ast)
{
    if (!ast) return NULL;

    for (int i = 0; i < ast->argCount; i++)
    {
        const pui_Ast *arg = ast->args[i];

        if (pui_IsPropertyCall(arg)) continue;

        return arg;
    }

    return NULL;
}

int pui_TextNode(const char *type, pui_Call *call)
{
    if (!call || !call->element) return 0;

    call->node = pui_NodeCreate(
        call->exec,
        call->element,
        type
    );

    if (!call->node) return 0;

    //the ast stays alive with the document
    // so GetArg works at render
    call->node->label = (pui_Ast *)LabelExpr(call->ast);

    return 1;
}

int pui_Label(pui_Call *call)
{
    return pui_TextNode("Label", call);
}
