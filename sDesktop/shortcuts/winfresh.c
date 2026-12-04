//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: winfresh.c
//

#include "shortcuts.h"

void ShortcutWindowRefresh(wm_t *wm)
{
    if (!wm) return;

    //rebuilds every window decoration
    for (int i = 0; i < wm->count; i++)
    {
        window_t *win = wm->windows[i];

        if (!win) continue;

        WindowResize(win, win->client_width, win->client_height);
    }
}
