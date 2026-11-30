//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: label.c
//

#include <stdlib.h>
#include <string.h>

#include <pui.h>

#include "label.h"
#include "../commands.h"
#include "../parser/lexer.h"
#include "../parser/parse.h"
#include "../parser/node.h"

static int IsStyleCall(const char *start, int len)
{
    char name[PUI_NAME_MAX];
    int i = 0;

    if (len <= 0 || start[0] == '"') return 0;

    while (i < len && pui_IsNameChar((unsigned char)start[i]))
    {
        if (i >= PUI_NAME_MAX - 1) return 0;
        name[i] = start[i];
        i++;
    }

    if (i == 0) return 0;
    name[i] = '\0';

    while (i < len && pui_IsSpace((unsigned char)start[i])) i++;
    if (i >= len || start[i] != '(') return 0;
    if (start[len - 1] != ')') return 0;

    if (strcmp(name, "GetArg") == 0 || strcmp(name, "Bind") == 0) return 0;

    return pui_Find(name) != NULL;
}

int pui_TextNode(const char *type, const char *args)
{
    char styleBuf[PUI_ARGS_MAX];
    char dispatchBuf[PUI_ARGS_MAX];
    int styleLen = 0;
    const char *textStart = NULL;
    int textLen = 0;
    pui_Node *n;

    styleBuf[0] = '\0';

    if (args)
    {
        const char *item = args;
        const char *p = args;
        int level = 0;
        int quoted = 0;

        for (;;)
        {
            int atEnd = (*p == '\0');
            if (!atEnd)
            {
                if (*p == '"')
                {
                    quoted = !quoted;
                }
                else if (!quoted)
                {
                    if (*p == '(') level++;
                    else if (*p == ')' && level > 0) level--;
                }
            }

            if (atEnd || (*p == ',' && !quoted && level == 0))
            {
                const char *start = item;
                const char *stop = p;

                while (start < stop && pui_IsSpace((unsigned char)*start)) start++;
                while (stop > start && pui_IsSpace((unsigned char)stop[-1])) stop--;

                if (stop > start)
                {
                    int len = (int)(stop - start);

                    if (IsStyleCall(start, len))
                    {
                        if (styleLen > 0)
                        {
                            if (styleLen + 1 >= (int)sizeof(styleBuf)) return 0;
                            styleBuf[styleLen++] = ',';
                        }

                        if (styleLen + len >= (int)sizeof(styleBuf)) return 0;

                        memcpy(styleBuf + styleLen, start, (size_t)len);
                        styleLen += len;
                        styleBuf[styleLen] = '\0';
                    }
                    else
                    {
                        if (textStart) return 0;
                        textStart = start;
                        textLen = len;
                    }
                }

                if (atEnd) break;
                item = p + 1;
            }

            p++;
        }

        if (styleLen > 0 && !pui_DispatchArgs(styleBuf, dispatchBuf, sizeof(dispatchBuf)))
        {
            return 0;
        }
    }

    n = pui_NodeCreate(type);
    if (!n) return 0;

    pui_NodeUse(n);

    if (textStart && textLen > 0)
    {
        n->label = malloc((size_t)textLen + 1);
        if (n->label)
        {
            memcpy(n->label, textStart, (size_t)textLen);
            n->label[textLen] = '\0';
        }
    }

    return 1;
}

int pui_Label(const char *args, void *user)
{
    (void)user;

    return pui_TextNode("Label", args);
}
