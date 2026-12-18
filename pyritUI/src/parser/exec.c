//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: exec.c
//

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
