//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: render.h
//

#ifndef RENDER_H
#define RENDER_H 1

#include <pui.h>

#include "node.h"
#include "value.h"

struct pui_Context;

void pui_RenderTree(
    pui_Node *root,
    pui_Target *t,
    struct pui_Context *context,
    int sx,
    int sy,
    int sw,
    int sh
);

#endif
