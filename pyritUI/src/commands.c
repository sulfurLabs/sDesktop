//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: commands.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commands.h"

//the command implementations live in functions/
#include "parser/context.h"
#include "parser/source.h"
#include "functions/container.h"
#include "functions/button.h"
#include "functions/label.h"
#include "functions/text.h"
#include "functions/image.h"
#include "functions/style.h"
#include "functions/misc.h"

static const pui_Cmd builtins[] =
{
    //main elements
    { "Container", PUI_CMD_ELEMENT,  PUI_BLOCK_SCOPE,  pui_Container, NULL },
    { "Button",    PUI_CMD_ELEMENT,  PUI_BLOCK_SCOPE,  pui_Button,    NULL },
    { "Label",     PUI_CMD_ELEMENT,  PUI_BLOCK_SCOPE,  pui_Label,     NULL },
    { "Text",      PUI_CMD_ELEMENT,  PUI_BLOCK_SCOPE,  pui_Text,      NULL },
    { "Image",     PUI_CMD_ELEMENT,  PUI_BLOCK_NONE,   pui_ImageElement, NULL },

    //style functions
    { "Style",      PUI_CMD_PROPERTY, PUI_BLOCK_NONE,   pui_Style,      NULL, PUI_ARGS_AST },
    { "StyleHover", PUI_CMD_PROPERTY, PUI_BLOCK_NONE,   pui_StyleHover, NULL, PUI_ARGS_AST },

    //style properties
    { "Name",      PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Name,     NULL },
    { "ID",        PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Name,     NULL },
    { "width",     PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Width,    NULL, 0, PUI_STYLE_WIDTH    },
    { "height",    PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Height,   NULL, 0, PUI_STYLE_HEIGHT   },
    { "padding",   PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Padding,  NULL, 0, PUI_STYLE_PADDING  },
    { "bg",        PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Bg,       NULL, 0, PUI_STYLE_BG       },
    { "fg",        PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Fg,       NULL, 0, PUI_STYLE_FG       },
    { "font",      PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Font,     NULL, 0, PUI_STYLE_FONT     },
    { "anchor",    PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Anchor,   NULL, 0, PUI_STYLE_ANCHOR   },
    { "align",     PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Align,    NULL, 0, PUI_STYLE_ALIGN    },
    { "position",  PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Position, NULL, 0, PUI_STYLE_POSITION },
    { "layout",    PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Layout,   NULL, 0, PUI_STYLE_LAYOUT   },
    { "icon",      PUI_CMD_PROPERTY, PUI_BLOCK_NONE, pui_Quiet,    NULL },

    //values/defines
    { "Define",  PUI_CMD_DEFINE,  PUI_BLOCK_NONE, pui_Define, NULL },
    { "Bind",    PUI_CMD_VALUE,   PUI_BLOCK_NONE, pui_Bind,   NULL },
    { "GetArg",  PUI_CMD_VALUE,   PUI_BLOCK_NONE, pui_Bind,   NULL },
    { "SetArg",  PUI_CMD_CONTROL, PUI_BLOCK_NONE, pui_SetArg, NULL },

    { "Toggle",     PUI_CMD_CONTROL, PUI_BLOCK_NONE,   pui_Toggle,     NULL, PUI_ARGS_AST },
    { "SetContext", PUI_CMD_CONTROL, PUI_BLOCK_SCOPE,  pui_SetContext, NULL },
    { "OnHover",    PUI_CMD_CONTROL, PUI_BLOCK_RETAIN, pui_OnHover,    NULL, PUI_ARGS_AST },
    { "OnClick",    PUI_CMD_CONTROL, PUI_BLOCK_RETAIN, pui_OnClick,    NULL, PUI_ARGS_AST },

    { "Import",    PUI_CMD_CONTROL, PUI_BLOCK_NONE, pui_Noop, NULL },
    { "Include",   PUI_CMD_CONTROL, PUI_BLOCK_NONE, pui_Noop, NULL },

    //resolved as values
    { "Array",     PUI_CMD_VALUE, PUI_BLOCK_NONE, pui_Quiet, NULL },
    { "rgb",       PUI_CMD_VALUE, PUI_BLOCK_NONE, pui_Quiet, NULL },
    { "argb",      PUI_CMD_VALUE, PUI_BLOCK_NONE, pui_Quiet, NULL },
    { "LoadImage", PUI_CMD_VALUE, PUI_BLOCK_NONE, pui_Quiet, NULL },
    { "Execute",   PUI_CMD_VALUE, PUI_BLOCK_NONE, pui_Quiet, NULL },
    { "tooltip",   PUI_CMD_VALUE, PUI_BLOCK_NONE, pui_Quiet, NULL },
};

static pui_Cmd registry[PUI_FUNCTIONS_MAX];
static int registryCount;

//styles every element can use
#define PUI_STYLE_BOX   ( \
    PUI_STYLE_WIDTH     | \
    PUI_STYLE_HEIGHT    | \
    PUI_STYLE_PADDING   | \
    PUI_STYLE_BG        | \
    PUI_STYLE_FG        | \
    PUI_STYLE_FONT      | \
    PUI_STYLE_ANCHOR    | \
    PUI_STYLE_ALIGN     | \
    PUI_STYLE_POSITION    \
)

typedef struct
{
    const char *name;
    unsigned int styles;
    unsigned int caps;
} pui_ElementInfo;

//this list tells what every element can do
// and which styles it allows
static const pui_ElementInfo elementInfo[] =
{
    { "Container", PUI_STYLE_BOX | PUI_STYLE_LAYOUT, 0 },
    { "Button",    PUI_STYLE_BOX | PUI_STYLE_LAYOUT, PUI_CAP_CLICK | PUI_CAP_FIXED_WIDTH },
    { "Label",     PUI_STYLE_BOX, PUI_CAP_LABEL },
    { "Text",      PUI_STYLE_BOX, PUI_CAP_LABEL | PUI_CAP_WRAP },
    { "Image",     PUI_STYLE_BOX, PUI_CAP_IMAGE }, //draws its path inside the box
};

static const pui_ElementInfo *ElementInfoFor(const char *name)
{
    if (!name) return NULL;

    for (size_t i = 0; i < sizeof(elementInfo) / sizeof(elementInfo[0]); i++)
    {
        if (strcmp(elementInfo[i].name, name) == 0)
        {
            return &elementInfo[i];
        }
    }

    return NULL;
}

static void ApplyElementInfo(pui_Cmd *cmd)
{
    const pui_ElementInfo *info;

    if (!cmd || cmd->type != PUI_CMD_ELEMENT) return;

    info = ElementInfoFor(cmd->name);
    if (!info) return;

    cmd->styles = info->styles;
    cmd->caps = info->caps;
}

int pui_Init(void)
{
    registryCount = 0;
    memset(registry, 0, sizeof(registry));

    for (size_t i = 0; i < sizeof(builtins) / sizeof(builtins[0]); i++)
    {
        if (registryCount >= PUI_FUNCTIONS_MAX) break;

        registry[registryCount++] = builtins[i];
    }

    for (int i = 0; i < registryCount; i++)
    {
        ApplyElementInfo(&registry[i]);
    }

    return 1;
}

pui_Cmd *pui_Find(const char *name)
{
    if (!name) return NULL;

    for (int i = 0; i < registryCount; i++)
    {
        if (strcmp(registry[i].name, name) == 0) return &registry[i];
    }

    return NULL;
}

int pui_RegisterFunction(
    const char *name,
    int type,
    int block,
    pui_Function fn,
    void *user
){
    pui_Cmd *cmd;

    if (!name || !name[0] || strlen(name) >= PUI_NAME_MAX) return 0;
    if (!fn) return 0;

    cmd = pui_Find(name);

    if (!cmd)
    {
        if (registryCount >= PUI_FUNCTIONS_MAX) return 0;

        cmd = &registry[registryCount++];
        memset(cmd, 0, sizeof(pui_Cmd));

        snprintf(cmd->name, sizeof(cmd->name), "%s", name);
    }

    cmd->type = type;
    cmd->block = block;
    cmd->fn = fn;
    cmd->user = user;

    if (type == PUI_CMD_ELEMENT)
    {
        cmd->styles = 0;
        cmd->caps = 0;
        ApplyElementInfo(cmd);
    }

    return 1;
}

void pui_Unregister(const char *name)
{
    pui_Cmd *cmd = pui_Find(name);

    if (!cmd) return;

    int index = (int)(cmd - registry);

    registryCount--;

    memmove(
        &registry[index],
        &registry[index + 1],
        sizeof(pui_Cmd) * (size_t)(registryCount - index)
    );

    memset(&registry[registryCount], 0, sizeof(pui_Cmd));
}

int pui_IsPropertyCall(const pui_Ast *ast)
{
    pui_Cmd *cmd;

    if (!ast || ast->kind != PUI_AST_CALL) return 0;

    cmd = pui_Find(ast->text);

    return cmd && cmd->type == PUI_CMD_PROPERTY;
}

//OnClick/OnHover keep their original ast
static int IsRetainedCall(const pui_Ast *ast)
{
    pui_Cmd *cmd;

    if (!ast || ast->kind != PUI_AST_CALL) return 0;

    cmd = pui_Find(ast->text);

    return cmd && cmd->block == PUI_BLOCK_RETAIN;
}

static int ResolveArgs(pui_Call *call)
{
    pui_Resolve resolve;
    int ok = 1;

    if (!call->ast || call->ast->argCount == 0) return 1;

    call->args = calloc(
        (size_t)call->ast->argCount,
        sizeof(pui_Value)
    );

    if (!call->args) return 0;

    call->argCount = call->ast->argCount;

    for (int i = 0; i < call->argCount; i++)
    {
        pui_ValueInit(&call->args[i]);
    }

    pui_ResolveInitContext(&resolve, call->context);

    for (int i = 0; i < call->argCount; i++)
    {
        if (!pui_ValueResolve(
            &resolve,
            call->ast->args[i],
            &call->args[i]
        )) {
            printf(
                "pui: %s:%d: argument %d of '%s' is broken\n",
                call->ast->file ? call->ast->file : "",
                call->ast->line,
                i + 1,
                call->ast->text
            );

            ok = 0;
        }
    }

    return ok;
}

//element args have the property calls and real values
static int PrepareElement(pui_Call *call, pui_Element *element)
{
    const pui_Ast *ast = call->ast;
    int values = 0;
    int at = 0;

    if (!ast || !element) return 0;

    call->element = element;

    for (int i = 0; i < ast->argCount; i++)
    {
        if (IsRetainedCall(ast->args[i])) continue;

        if (pui_IsPropertyCall(ast->args[i]))
        {
            if (!pui_Dispatch(call->exec, ast->args[i], element))
            {
                return 0;
            }
        }
        else
        {
            values++;
        }
    }

    if (element->hover && !element->hasStyle)
    {
        printf(
            "pui: %s:%d: StyleHover needs Style before itself\n",
            ast->file ? ast->file : "",
            ast->line
        );

        return 0;
    }

    if (values == 0) return 1;

    call->args = calloc((size_t)values, sizeof(pui_Value));
    if (!call->args) return 0;

    call->argCount = values;

    for (int i = 0; i < values; i++)
    {
        pui_ValueInit(&call->args[i]);
    }

    pui_Resolve resolve;
    int ok = 1;

    pui_ResolveInitContext(&resolve, call->context);

    for (int i = 0; i < ast->argCount; i++)
    {
        if (IsRetainedCall(ast->args[i])) continue;
        if (pui_IsPropertyCall(ast->args[i])) continue;

        if (!pui_ValueResolve(&resolve, ast->args[i], &call->args[at]))
        {
            printf(
                "pui: %s:%d: argument %d of '%s' is broken\n",
                ast->file ? ast->file : "",
                ast->line,
                i + 1,
                ast->text
            );

            ok = 0;
        }

        at++;
    }

    return ok;
}

static void FreeCall(pui_Call *call)
{
    for (int i = 0; i < call->argCount; i++)
    {
        pui_ValueFree(&call->args[i]);
    }

    free(call->args);
    call->args = NULL;
    call->argCount = 0;

    if (call->hasResult) pui_ValueFree(&call->result);
}

static int IsDirectiveName(const char *name)
{
    if (!name) return 0;

    return
        !strcmp(name, "Define") ||
        !strcmp(name, "SetArg") ||
        !strcmp(name, "SetContext") ||
        !strcmp(name, "Import") ||
        !strcmp(name, "Include")
    ;
}

int pui_Dispatch(
    pui_ExecContext *exec,
    const pui_Ast *ast,
    pui_Element *element
){
    pui_Cmd *cmd;
    pui_Call call;
    pui_Element local;
    const char *oldFile;
    int oldLine;
    int ok;

    if (!exec) return 0;

    if (!ast)
    {
        return 0;
    }

    if (ast->kind != PUI_AST_CALL)
    {
        printf(
            "pui: %s:%d: unexpected value\n",
            ast->file ? ast->file : "",
            ast->line
        );

        return 0;
    }

    cmd = pui_Find(ast->text);

    if (!cmd)
    {
        printf(
            "pui: %s:%d: not knowing '%s'\n",
            ast->file ? ast->file : "",
            ast->line,
            ast->text
        );

        return 0;
    }

    if (ast->directive && !IsDirectiveName(cmd->name))
    {
        printf(
            "pui: %s:%d: '@%s' is not a directive\n",
            ast->file ? ast->file : "",
            ast->line,
            ast->text
        );

        return 0;
    }
    if (!ast->directive && IsDirectiveName(cmd->name))
    {
        printf(
            "pui: %s:%d: directive '%s' needs '@'\n",
            ast->file ? ast->file : "",
            ast->line,
            ast->text
        );

        return 0;
    }

    //known style prop that this element cant use
    if (cmd->style && element && !(element->styles & cmd->style))
    {
        return 1;
    }

    memset(&call, 0, sizeof(pui_Call));
    pui_ValueInit(&call.result);

    call.exec = exec;
    call.context = exec->context;
    call.ast = ast;
    call.user = cmd->user;
    call.element = element;

    oldFile = exec->file;
    oldLine = exec->line;

    exec->file = ast->file;
    exec->line = ast->line;

    if (cmd->type == PUI_CMD_ELEMENT)
    {
        pui_ElementInit(&local);
        local.styles = cmd->styles;
        local.caps = cmd->caps;

        if (!PrepareElement(&call, &local))
        {
            exec->file = oldFile;
            exec->line = oldLine;

            pui_ElementFree(&local);
            FreeCall(&call);

            return 0;
        }

        if (exec->mode == PUI_EXEC_TOGGLE)
        {
            pui_Node *parent = exec->parent;
            pui_Node *found;
            char full[PUI_ID_MAX];

            //only the root element of this toggle is special
            exec->mode = PUI_EXEC_DEFERRED;

            if (!parent)
            {
                parent = exec->context ? exec->context->root : NULL;
            }

            if (!exec->context || !parent)
            {
                printf(
                    "pui: %s:%d: '%s' outside of SetContext\n",
                    ast->file ? ast->file : "",
                    ast->line,
                    ast->text
                );

                exec->file = oldFile;
                exec->line = oldLine;

                pui_ElementFree(&local);
                FreeCall(&call);

                return 0;
            }
            if (!local.name[0])
            {
                printf(
                    "pui: %s:%d: Toggle '%s' needs an ID\n",
                    ast->file ? ast->file : "",
                    ast->line,
                    ast->text
                );

                exec->file = oldFile;
                exec->line = oldLine;

                pui_ElementFree(&local);
                FreeCall(&call);

                return 0;
            }
            if (!pui_NodeId(parent, local.name, full, (int)sizeof(full)))
            {
                printf(
                    "pui: %s:%d: ID '%s' is broken, %s dropped\n",
                    ast->file ? ast->file : "",
                    ast->line,
                    local.name,
                    ast->text
                );

                exec->file = oldFile;
                exec->line = oldLine;

                pui_ElementFree(&local);
                FreeCall(&call);

                return 0;
            }

            found = pui_NodeFind(exec->context->root, full);

            if (found)
            {
                pui_NodeToggle(exec->context, found);

                exec->file = oldFile;
                exec->line = oldLine;

                pui_ElementFree(&local);
                FreeCall(&call);

                return 1;
            }
        }
    }
    else if (cmd->type == PUI_CMD_DEFINE)
    {
        //the handler needs the raw ast no resolved values
    }
    else if (cmd->args == PUI_ARGS_AST)
    {
        //the handler keeps the raw ast
    }
    else
    {
        if (!ResolveArgs(&call))
        {
            exec->file = oldFile;
            exec->line = oldLine;

            FreeCall(&call);

            return 0;
        }

        //call.element = element;
    }

    ok = cmd->fn ? cmd->fn(&call) : 0;

    if (!ok)
    {
        printf(
            "pui: %s:%d: '%s' failed\n",
            ast->file ? ast->file : "",
            ast->line,
            ast->text
        );
    }

    //those belong to element node
    if (ok && cmd->type == PUI_CMD_ELEMENT && call.node)
    {
        pui_ExecContext child = *exec;

        //retained calls
        child.parent = call.node;
        child.last = call.node;

        for (int i = 0; i < ast->argCount; i++)
        {
            if (!IsRetainedCall(ast->args[i])) continue;

            if (!pui_Dispatch(&child, ast->args[i], NULL)) ok = 0;
        }
    }

    //element blokc runs when the element exists
    if (
        ok &&
        cmd->block == PUI_BLOCK_SCOPE &&
        ast->blockCount > 0
    ){
        if (!(cmd->type == PUI_CMD_ELEMENT && !call.node))
        {
            pui_ExecContext child = *exec;

            if (call.node)
            {
                child.parent = call.node;
                child.last = call.node;
            }

            for (int i = 0; i < ast->blockCount; i++)
            {
                if (!pui_Dispatch(&child, ast->block[i], NULL))
                {
                    ok = 0;
                    break;
                }
            }
        }
    }

    exec->file = oldFile;
    exec->line = oldLine;

    if (cmd->type == PUI_CMD_ELEMENT) pui_ElementFree(&local);

    FreeCall(&call);

    return ok;
}

int pui_RunAction(pui_Context *context, const pui_Ast *action)
{
    pui_Document *doc = pui_DocumentCurrent();
    pui_ExecContext exec;
    int ok = 1;

    if (!context || !context->root || !action || !doc) return 0;

    pui_ExecContextInit(&exec);

    exec.context = context;
    exec.document = doc;
    exec.parent = context->root;
    exec.last = context->root;
    exec.mode = PUI_EXEC_DEFERRED;
    exec.file = action->file;
    exec.line = action->line;

    for (int i = 0; i < action->argCount; i++)
    {
        if (!pui_Dispatch(&exec, action->args[i], NULL)) ok = 0;
    }

    return ok;
}
