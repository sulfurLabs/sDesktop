//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: text.c
//

#include "text.h"
#include "label.h"
#include "../commands.h"

int pui_Text(pui_Call *call)
{
    return pui_TextNode("Text", call);
}
