//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: ids.c
//

#include <string.h>

#include "ids.h"

int DesktopIdMatch(
    const char *full_id,
    const char *suffix
){
    const char *name;

    if (!full_id || !full_id[0]) return 0;
    if (!suffix || !suffix[0]) return 0;

    name = strrchr(full_id, '.');
    if (name) name++;
    else name = full_id;

    return strcmp(name, suffix) == 0;
}
