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

int pui_Text(const char *args, void *user)
{
    (void)user;

    return pui_TextNode("Text", args);
}
