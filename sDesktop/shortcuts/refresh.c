//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: refresh.c
//

#include "../pui.h"
#include "shortcuts.h"

void ShortcutRefresh(wm_t *wm)
{
    #if defined(__linux__) && !defined(__sulfur__)
        //the pui reload prints stuff
        // which should be displayed for debug
        fbConsoleEnable();
    #endif

    PyritUILoad(NULL);

    if (!wm)
    {
        #if defined(__linux__) && !defined(__sulfur__)
            fbConsoleDisable();
        #endif

        return;
    }

    PyritUIDesktopSync(wm->comp);

    //rebuilds every decoration with new Window Context
    // while client/content size stays the same
    for (int i = 0; i < wm->count; i++)
    {
        window_t *win = wm->windows[i];

        if (!win) continue;

        if (!WindowResetContext(win)) continue;

        WindowResize(win, win->client_width, win->client_height);
    }

    //the whole desktop probably changed completly
    if (wm->comp)
    {
        CompDamage(
            wm->comp,
            0,
            0,
            CompWidth(wm->comp),
            CompHeight(wm->comp)
        );
    }

    #if defined(__linux__) && !defined(__sulfur__)
        //and back to a clean desktop
        fbConsoleDisable();
    #endif
}
