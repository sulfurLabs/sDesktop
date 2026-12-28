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
#include <stdio.h>
#include <unistd.h>

//very simple program to test if ipc even works
int main(void)
{
    int winW = 540;
    int winH = 380;
    int AppWindow;
    s5_surface_t surface;
    s5_rect_t damage;
    uint32_t x, y;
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

    desktop.AcquireSurface(AppWindow, &surface);

    x = surface.width / 2;
    y = surface.height / 2;

    surface.pixels[y * surface.stride + x] = 0xffffffffu;

    damage.x = x;
    damage.y = y;
    damage.width = 1;
    damage.height = 1;

    desktop.DamageWindow(AppWindow, &damage, 1);
    desktop.CommitWindow(AppWindow);

    printf("ipctest: closing in 3..2..1.. \n");

    sleep(3);

    desktop.DestroyWindow(AppWindow);

    printf("ipctest: closed, exit now\n");

    return 0;
}
