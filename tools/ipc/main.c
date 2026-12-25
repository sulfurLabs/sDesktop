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
    printf("ipctest: closing in 3..2..1.. \n");

    sleep(3);

    desktop.DestroyWindow(AppWindow);

    printf("ipctest: closed, exit now\n");

    return 0;
}
