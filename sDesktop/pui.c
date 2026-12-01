//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: pui.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pui.h>

#include "pui.h"
#include "cfg.h"
#include "log.h"

//pyritUI itself should never know what a desktop is, or a window
// programs like the Desktop need to call a generic pyrit api

static char PyritUIDesktopValue[3][24];
static char PyritUIPath[256];

void PyritUIDesktopDraw(compositor_t *comp, int x, int y, int w, int h)
{
    char width[24];
    char height[24];
    char pixels[24];
    pui_Arg args[3];
    pui_Args list;
    pui_Target target;

    if (!comp || !comp->fb.back) return;
    if (w <= 0 || h <= 0) return;

    snprintf(width, sizeof(width), "%d", CompWidth(comp));
    snprintf(height, sizeof(height), "%d", CompHeight(comp));
    snprintf(
        pixels,
        sizeof(pixels),
        "%d",
        CompWidth(comp) * CompHeight(comp)
    );

    args[0] = (pui_Arg){ "Desktop.width", width };
    args[1] = (pui_Arg){ "Desktop.height", height };
    args[2] = (pui_Arg){ "Desktop.pixels", pixels };

    list.items = args;
    list.count = 3;

    target = (pui_Target)
    {
        comp->fb.back,
        CompWidth(comp),
        CompHeight(comp),
        CompWidth(comp),
        x,
        y,
        w,
        h
    };

    pyrit.RenderContext("Desktop", &target, &list);
}

void PyritUILoad(const char *path)
{
    if (!pyrit.Init()) return;

    //linux has env but sulfurOS not so
    // sulfd config path is used
    if (!path)
    {
        const char *home = getenv("HOME");

        if (
            home &&
            snprintf(PyritUIPath, sizeof(PyritUIPath), "%s/.config/desktop/desktop.pui", home) > 0
        ){
            path = PyritUIPath;
        }
    }

    #ifdef __sulfur__
        if (!path) path = PUI_DM_CONFIG;
    #else
        //sulfurOS name is always pc for now
        if (!path) path = "/users/pc/.config/desktop/desktop.pui";
    #endif

    if (!pyrit.LoadFile(path))
    {
        Log("could not load the pui config, coded ui stays");
    }

    #if DEBUGOUT
        //shows what the config pushed, catches stale configs fast
        pyrit.DrawDiag();
    #endif
}
