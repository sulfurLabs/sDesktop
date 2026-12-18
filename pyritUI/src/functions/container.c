//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: container.c
//

#include <pui.h>

#include "container.h"
#include "../commands.h"
#include "../parser/node.h"

int pui_Container(pui_Call *call)
{
    if (!call || !call->element) return 0;

    call->node = pui_NodeCreate(
        call->exec,
        call->element,
        "Container"
    );

    return call->node != NULL;
}
