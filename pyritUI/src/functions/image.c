//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: image.c
//

#include <stdio.h>

#include <pui.h>

#include "image.h"
#include "../commands.h"
#include "../parser/ast.h"
#include "../parser/node.h"
#include "../parser/value.h"

int pui_ImageElement(pui_Call *call)
{
    const pui_Ast *path = NULL;
    pui_Node *node;
    pui_Size size;

    if (!call || !call->element) return 0;

    if (call->argCount > 1)
    {
        if (!pui_ValueSize(&call->args[1], &size)) return 0;

        call->element->w = size;
        call->element->wFill = size.unit == PUI_SIZE_FILL;
        call->element->styleSet |= PUI_STYLE_WIDTH;
    }
    if (call->argCount > 2)
    {
        if (!pui_ValueSize(&call->args[2], &size)) return 0;

        call->element->h = size;
        call->element->styleSet |= PUI_STYLE_HEIGHT;
    }
    else if (call->argCount <= 1)
    {
        //if theres no explicit size
        call->element->positioned = 1;
    }

    for (int i = 0; i < call->ast->argCount; i++)
    {
        const pui_Ast *arg = call->ast->args[i];

        if (pui_IsPropertyCall(arg)) continue;
        if (arg->kind == PUI_AST_CALL)
        {
            pui_Cmd *cmd = pui_Find(arg->text);

            if (cmd && cmd->block == PUI_BLOCK_RETAIN) continue;
        }

        path = arg;
        break;
    }

    node = pui_NodeCreate(call->exec, call->element, "Image");
    if (!node) return 0;

    call->node = node;
    node->image = (pui_Ast *)path;

    if (!path)
    {
        printf(
            "pui: %s:%d: Image needs a path\n",
            call->ast && call->ast->file ? call->ast->file : "",
            call->ast ? call->ast->line : 0
        );
    }

    return 1;
}
