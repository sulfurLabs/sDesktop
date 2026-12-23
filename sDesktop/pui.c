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
static int DesktopPropInit;
static int DesktopPropWidth;
static int DesktopPropHeight;
static int DesktopOwner;

static int DesktopSetProperty(const char *name, const char *value)
{
    pui_Event event = { 0 };

    event.type = PUI_EVENT_SET_PROPERTY;
    event.context = "Desktop";
    event.owner = &DesktopOwner;
    event.request.set_property.name = name;
    event.request.set_property.value = value;

    return pyrit.Event(&event);
}

static int DesktopSetInput(const pui_Input *input)
{
    pui_Event event = { 0 };

    event.type = PUI_EVENT_SET_INPUT;
    event.context = "Desktop";
    event.owner = &DesktopOwner;
    event.request.set_input.input = input;

    return pyrit.Event(&event);
}

static int DesktopInit(void)
{
    pui_Event event = { 0 };

    event.type = PUI_EVENT_INIT;

    return pyrit.Event(&event);
}

static int DesktopLoad(const char *path)
{
    pui_Event event = { 0 };

    event.type = PUI_EVENT_LOAD;
    event.request.load.path = path;

    return pyrit.Event(&event);
}

static void DesktopDiag(void)
{
    pui_Event event = { 0 };

    event.type = PUI_EVENT_DIAGNOSTICS;

    pyrit.Event(&event);
}

//temporary
static void DesktopOnClick(const char *id, void *user)
{
    compositor_t *comp = (compositor_t *)user;
    int x, y, w, h;

    //tested it with a start menu but its not needed but this stays for events ig????

    if (!id || strcmp(id, "Desktop.Taskbar.StartButton") != 0) return;

    Log("> pressed the button yay");

    if (comp)
    {
        //StartMenuRect(comp, &x, &y, &w, &h);
        //CompDamage(comp, x, y, w, h);
    }
}

void PyritUIDesktopSync(compositor_t *comp)
{
    char width[24];
    char height[24];
    char pixels[24];
    int w;
    int h;

    if (!comp) return;

    w = CompWidth(comp);
    h = CompHeight(comp);

    if (DesktopPropInit && w == DesktopPropWidth && h == DesktopPropHeight)
    {
        return;
    }

    snprintf(width, sizeof(width), "%d", w);
    snprintf(height, sizeof(height), "%d", h);
    snprintf(pixels, sizeof(pixels), "%d", w * h);

    if (
        DesktopSetProperty("width", width) &&
        DesktopSetProperty("height", height) &&
        DesktopSetProperty("pixels", pixels)
    ){
        pui_Input input =
        {
            .OnClick = DesktopOnClick,
            .OnHover = NULL,
            .user = comp
        };

        DesktopSetInput(&input);
        DesktopPropInit = 1;
        DesktopPropWidth = w;
        DesktopPropHeight = h;
    }
}

int PyritUIDesktopInput(
    compositor_t *comp,
    const pui_InputEvent *event
){
    pui_Event request = { 0 };
    int status;
    int damaged = 0;

    if (!comp || !event) return PUI_INPUT_IGNORED;

    request.type = PUI_EVENT_INPUT;
    request.context = "Desktop";
    request.owner = &DesktopOwner;
    request.request.input.event = event;

    status = pyrit.Event(&request);

    if (status != PUI_INPUT_REDRAW) return status;

    if (
        request.result.full ||
        (request.result.change & PUI_CHANGE_FULL_DAMAGE)
    ){
        CompDamage(comp, 0, 0, CompWidth(comp), CompHeight(comp));

        return status;
    }

    for (int i = 0; i < request.result.count; i++)
    {
        pui_Damage *damage = &request.result.damage[i];

        if (damage->width <= 0 || damage->height <= 0) continue;

        CompDamage(
            comp,
            damage->x,
            damage->y,
            damage->width,
            damage->height
        );

        damaged = 1;
    }

    if (!damaged)
    {
        CompDamage(comp, 0, 0, CompWidth(comp), CompHeight(comp));
    }

    return status;
}

int PyritUIDesktopDraw(compositor_t *comp, int x, int y, int w, int h)
{
    pui_Target target;
    pui_Event event = { 0 };

    if (!comp || !comp->fb.back) return 0;
    if (w <= 0 || h <= 0) return 1;

    PyritUIDesktopSync(comp);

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

    event.type = PUI_EVENT_RENDER;
    event.context = "Desktop";
    event.owner = &DesktopOwner;
    event.request.render.target = &target;

    return pyrit.Event(&event);
}

void PyritUILoad(const char *path)
{
    DesktopPropInit = 0;
    DesktopPropWidth = 0;
    DesktopPropHeight = 0;

    if (!DesktopInit()) return;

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

    if (!DesktopLoad(path))
    {
        Log("could not load the pui config, coded ui stays");
    }

    #if DEBUGOUT
        //shows what the config pushed, catches stale configs fast
        DesktopDiag();
    #endif
}
