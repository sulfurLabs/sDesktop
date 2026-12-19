//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: exec.c
//

#include <stdlib.h>
#include <string.h>

#include "exec.h"

void pui_ExecContextInit(pui_ExecContext *e)
{
    if (!e) return;

    memset(e, 0, sizeof(pui_ExecContext));

    e->mode = PUI_EXEC_LOAD;
}

void pui_ElementInit(pui_Element *e)
{
    if (!e) return;

    memset(e, 0, sizeof(pui_Element));

    e->w.unit = PUI_SIZE_FILL;
    e->h.unit = PUI_SIZE_FILL;
    e->layout = PUI_LAYOUT_COLUMN;
    e->alignH = PUI_ALIGN_START;
    e->alignV = PUI_ALIGN_START;
    e->posX.mode = PUI_POS_START;
    e->posY.mode = PUI_POS_START;
    e->paddingTop.unit = PUI_SIZE_PX;
    e->paddingRight.unit = PUI_SIZE_PX;
    e->paddingBottom.unit = PUI_SIZE_PX;
    e->paddingLeft.unit = PUI_SIZE_PX;
}

pui_Element *pui_ElementCopy(const pui_Element *e)
{
    pui_Element *copy;

    if (!e) return NULL;

    copy = malloc(sizeof(pui_Element));
    if (!copy) return NULL;

    *copy = *e;
    copy->hover = NULL;

    if (e->hover)
    {
        copy->hover = pui_ElementCopy(e->hover);

        if (!copy->hover)
        {
            free(copy);

            return NULL;
        }
    }

    return copy;
}

void pui_ElementFree(pui_Element *e)
{
    if (!e) return;

    if (e->hover)
    {
        pui_ElementFree(e->hover);
        free(e->hover);
        e->hover = NULL;
    }
}
