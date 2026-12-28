//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: main.c
//

#include <libs5/s5_0.1.h> //ABI 0.1 from the sDesktop generation 5
#include <libs5/win.h> // window stuff
#include <pui.h>
#include <stdio.h>
#include <unistd.h>

static int IpctestOwner;

//very simple program to test if ipc even works
int main(void)
{
    int winW = 540;
    int winH = 380;
    int AppWindow;
    #define APP_TITLE "s5 ipc test"

    printf("ipctest: starting\n");
    printf("ipctest: checking sDesktop ABI\n");

    if (!sdCheckABI())
    {
        printf("ipctest: ERROR: Incompatible sDesktop ABI!\n");

        return 1;
    }

    AppWindow = desktop.CreateWindow
    (
        APP_TITLE,

        350,   250,
        winW,
        winH,

        WIN
    );

    if (AppWindow < 0)
    {
        printf("ipctest: couldnt create window\n");

        return 1;
    }

    printf("ipctest: created window %d with success\n", AppWindow);

    s5_surface_t surface;
    s5_rect_t damage[PUI_DAMAGE_MAX];
    pui_Target target;
    pui_Event event = { 0 };

    printf("ipctest: getting surface now...\n");

    desktop.AcquireSurface(AppWindow, &surface);

    event = (pui_Event){ 0 };
    event.type = PUI_EVENT_INIT;
    pyrit.Event(&event);

    event = (pui_Event){ 0 };
    event.type = PUI_EVENT_LOAD;
    event.request.load.path = "/system/pcheck.pui";
    //note:
    // the file isnt important, and ipctest program will be deleted anyway in future
    // and pcheck.pui is in the sulfurOS code, sulfurOS wont be updated anymore tho
    // but basicly you can load any file anyway, its pyritUI mess around with it
    // and learn how it works (if u want ofc)
    pyrit.Event(&event);

    target = (pui_Target)
    {
        surface.pixels,
        (int)surface.width,
        (int)surface.height,
        (int)surface.stride,
        0,
        0,
        (int)surface.width,
        (int)surface.height
    };

    event = (pui_Event){ 0 };
    event.type = PUI_EVENT_RENDER;
    event.context = "Ipctest"; //the main Context name has to be Ipctest
    //SetContext(IpcTest)
    event.owner = &IpctestOwner;
    event.request.render.target = &target;
    pyrit.Event(&event);

    if (event.result.full)
    {
        damage[0].x = 0;
        damage[0].y = 0;
        damage[0].width = (int)surface.width;
        damage[0].height = (int)surface.height;

        desktop.DamageWindow(AppWindow, damage, 1);
    }
    else
    {
        for (int i = 0; i < event.result.count; i++)
        {
            damage[i].x = event.result.damage[i].x;
            damage[i].y = event.result.damage[i].y;
            damage[i].width = event.result.damage[i].width;
            damage[i].height = event.result.damage[i].height;
        }

        desktop.DamageWindow(
            AppWindow,
            damage,
            (uint32_t)event.result.count
        );
    }

    desktop.CommitWindow(AppWindow);

    printf("ipctest: closing in 3..2..1.. \n");

    sleep(20);

    event = (pui_Event){ 0 };
    event.type = PUI_EVENT_RELEASE;
    event.context = "Ipctest";
    event.owner = &IpctestOwner;

    pyrit.Event(&event);

    desktop.DestroyWindow(AppWindow);

    printf("ipctest: closed, exit now\n");

    return 0;
}
