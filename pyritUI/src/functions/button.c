//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: button.c
//

#include <pui.h>

#include "button.h"
#include "../commands.h"
#include "../parser/node.h"

int pui_Button(pui_Call *call)
{
    if (!call || !call->element) return 0;

    call->node = pui_NodeCreate(
        call->exec,
        call->element,
        "Button"
    );

    return call->node != NULL;
}
