//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: main.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <pui.h>
#include "pui.h"

#include "display/comp.h"
#include "input/input.h"
#include "os.h"
#include "log.h"
#include "cfg.h"
#include "wm/wm.h"
#include "window/window.h"
#include "shortcuts/shortcuts.h"
#include "ipc/server.h"

#ifdef __sulfur
    #include <sys/fb.h>
#endif

int main(void)
{
    Log("starting sDesktop for " GREETER);

    //sleep(2); // i want to see output text

    compositor_t comp;
    wm_t wm;
    cursor_t cursor;
    int haveMouse = 0;
    int haveKeyboard = 0;

    if (CompInit(&comp) == 0)
    {
        Log("could not set up sDesktop");
        return 1;
    }

    Log("framebuffer ");
    printf("%dx%d\n", CompWidth(&comp), CompHeight(&comp));

    //theres no screen with under 100x70.... i hope..
    //if (CompWidth(&comp) <= 100) CompSetSize(&comp, 1024, CompHeight(&comp));
    //if (CompHeight(&comp) <= 70) CompSetSize(&comp, CompWidth(&comp), 768);

    //init mouse, cuz desktop without mouse?? eh
    // keyboard too, same thing

    for (int i = 0; i < 30 && (!haveMouse || !haveKeyboard); i++)
    {
        if (!haveMouse) haveMouse = OpenMouse();
        if (!haveKeyboard) haveKeyboard = OpenKeyboard();
        if (!haveMouse || !haveKeyboard) usleep(100000);
    }

    if (haveMouse == 0)
    {
        Log("could not open mouse, continuing without it");
    }

    if (haveKeyboard == 0)
    {
        Log("could not open keyboard, continuing without it");
    }

    if (!WMInit(&wm, &comp, &cursor))
    {
        Log("could not start wm, continuing without it");
    }

    //disables the sulfurOS VT screen output
    #if defined(__sulfur__) || defined(PUIDEBUGOUT) && PUIDEBUGOUT == 1
        ioctl(comp.fb.fd, FB_IOCTL_VT_DISABLE, 0);
    #endif

    PyritUILoad(NULL);
    PyritUIDesktopSync(&comp);

    //some demo windows
    window_t *win1 = WMCreateWindow(&wm, 390, 150, 500, 300);
    window_t *win2 = WMCreateWindow(&wm, 465, 225, 350, 180);

    /*WindowDrawRect(win1, 0, 0, win1->width, win1->height, 0x002222aa);
    WindowDrawRect(win1, 0, 0, win1->width, 1, 0x00ffffff);
    WindowDrawRect(win1, 0, win1->height - 1, win1->width, 1, 0x00ffffff);
    WindowDrawRect(win1, 0, 0, 1, win1->height, 0x00ffffff);
    WindowDrawRect(win1, win1->width - 1, 0, 1, win1->height, 0x00ffffff);

    WindowDrawRect(win2, 0, 0, win2->width, win2->height, 0x00aa2222);
    WindowDrawRect(win2, 0, 0, win2->width, 1, 0x00ffffff);
    WindowDrawRect(win2, 0, win2->height - 1, win2->width, 1, 0x00ffffff);
    WindowDrawRect(win2, 0, 0, 1, win2->height, 0x00ffffff);
    WindowDrawRect(win2, win2->width - 1, 0, 1, win2->height, 0x00ffffff);*/

    WindowSetTitle(win1, "sWindow 1");
    WindowSetTitle(win2, "sWindow 2");

    //default cursor
    MouseSetCursor(&cursor, CUR_NORMAL);

    //bg switching glitched the windows so
    // now its just one color
    //TODO:
    // background
    unsigned int bg = 0x000080ff;
    int noMouseTick = 0;
    int noKbdTick = 0;
    int quit = 0;

    //fbcon would draw its text over the desktop
    // (the refresh shortcut turns it on again for a short time tho)
    #if defined(__linux__) && !defined(__sulfur__)
        fbConsoleDisable();
    #endif

    DesktopDraw: {
        //full screen draw at begin
        // just a solid blue background
        /*createRect(
            &comp,
            0, 0,
            CompWidth(&comp),
            CompHeight(&comp),
            bg
        );*/

        PyritUIDesktopDraw(
            &comp,
            0,
            0,
            CompWidth(&comp),
            CompHeight(&comp)
        );

        WMComposite(&wm);
        DrawMouse(&comp, &cursor);
        CompRun(&comp);
    }

    event_queue_t events;
    EventQueueInit(&events);

    printf(
        "input: mouse %s, keyboard %s\n",
        haveMouse ? "ok" : "missing",
        haveKeyboard ? "ok" : "missing"
    );

    //enables the VT screen output after PUI init is finished
    #if defined(__sulfur__) || defined(PUIDEBUGOUT) && PUIDEBUGOUT == 1
        ioctl(comp.fb.fd, FB_IOCTL_VT_ENABLE, 0);
    #endif

    //late enough so that the desktop is ready to answer
    if (!DesktopIpcInit())
    {
        Log("error: couldnt start IPC \n   continues without it, desktop has no use tho");
    }

    DesktopLoop: {
        int desktopPressed = 0;

        #ifdef EVENT_DEBUG
            int dbgTick = 0;
        #endif
        for (;!quit;)
        {
            #ifdef EVENT_DEBUG
                printf("tick %d\n", ++dbgTick);
            #endif

            if (!haveMouse)
            {
                if (++noMouseTick >= 120) // 2 secs
                {
                    noMouseTick = 0;
                    haveMouse = OpenMouse();
                    if (haveMouse)
                    {
                        Log("mouse showed up late, nice");
                        //bg = 0x000080ff;
                        //full redraw
                        CompDamage(&comp, 0, 0, CompWidth(&comp), CompHeight(&comp));
                    }
                }
            }

            if (!haveKeyboard)
            {
                if (++noKbdTick >= 120) //same as mouse
                {
                    noKbdTick = 0;
                    haveKeyboard = OpenKeyboard();
                    if (haveKeyboard) Log("keyboard showed up late, nice");
                }
            }

            //all input lands here first
            if (haveMouse && PollMouse(&events) < 0)
            {
                //if the mouse is gone
                // we restart scanning
                CloseMouse();
                haveMouse = 0;
                noMouseTick = 0;
                //bg = 0x00800000;

                CompDamage(&comp, 0, 0, CompWidth(&comp), CompHeight(&comp));
            }

            if (haveKeyboard && PollKeyboard(&events) < 0)
            {
                CloseKeyboard();
                haveKeyboard = 0;
                noKbdTick = 0;
                //dont leave a held mod stuck after a disconnect
                ShortcutsReset();
                Log("keyboard is gone, scanning again");
            }

            event_t ev;
            while (EventPop(&events, &ev))
            {
                if (ev.type == EV_MOUSE_MOVE)
                {
                    int hotx;
                    int hoty;

                    //the old cursor pos needs a redraw too
                    CursorGetHotspot(&cursor, &hotx, &hoty);
                    CompDamage(
                        &comp,
                        cursor.x - hotx,
                        cursor.y - hoty,
                        cursor.w,
                        cursor.h
                    );

                    CursorMove(
                        &cursor,
                        ev.x,
                        ev.y,
                        CompWidth(&comp),
                        CompHeight(&comp)
                    );

                    CompDamage(
                        &comp,
                        cursor.x - hotx,
                        cursor.y - hoty,
                        cursor.w,
                        cursor.h
                    );
                    WMHandleInput(&wm, &ev, cursor.x, cursor.y);

                    pui_InputEvent puiEv = { 0 };
                    puiEv.type = PUI_INPUT_POINTER_MOVE;
                    if (WMWindowAt(&wm, cursor.x, cursor.y))
                    {
                        puiEv.x = -1;
                        puiEv.y = -1;
                    }
                    else
                    {
                        puiEv.x = cursor.x;
                        puiEv.y = cursor.y;
                    }
                    PyritUIDesktopInput(&comp, &puiEv);
                }
                else if (ev.type == EV_MOUSE_BUTTON)
                {
                    //click = booooop :3
                    //printf("boop, %d\n", ev.code);

                    WMHandleInput(&wm, &ev, cursor.x, cursor.y);

                    if (ev.code == 1)
                    {
                        int covered = WMWindowAt(&wm, cursor.x, cursor.y) != NULL;

                        if (ev.value)
                        {
                            //a new press drops any older desktop capture
                            if (desktopPressed)
                            {
                                pui_InputEvent cancel = { 0 };

                                cancel.type = PUI_INPUT_POINTER_BUTTON;
                                cancel.x = -1;
                                cancel.y = -1;
                                cancel.button = PUI_INPUT_BUTTON_LEFT;
                                cancel.pressed = 0;
                                PyritUIDesktopInput(&comp, &cancel);
                                desktopPressed = 0;
                            }
                            if (!covered)
                            {
                                pui_InputEvent puiEv = { 0 };
                                int status;

                                puiEv.type = PUI_INPUT_POINTER_BUTTON;
                                puiEv.x = cursor.x;
                                puiEv.y = cursor.y;
                                puiEv.button = PUI_INPUT_BUTTON_LEFT;
                                puiEv.pressed = 1;

                                status = PyritUIDesktopInput(&comp, &puiEv);

                                if (status == PUI_INPUT_CAPTURED)
                                {
                                    desktopPressed = 1;
                                }
                            }
                        }
                        else if (desktopPressed || !covered)
                        {
                            //captured releases always go back to the desktop
                            pui_InputEvent puiEv = { 0 };

                            puiEv.type = PUI_INPUT_POINTER_BUTTON;
                            puiEv.x = cursor.x;
                            puiEv.y = cursor.y;
                            puiEv.button = PUI_INPUT_BUTTON_LEFT;
                            puiEv.pressed = 0;
                            PyritUIDesktopInput(&comp, &puiEv);
                            desktopPressed = 0;
                        }
                    }
                }
                else if (ev.type == EV_KEY)
                {
                    //beep beeeep
                    //printf("beeep, %d %s\n", ev.code, ev.value ? "down" : "up");

                    //we quit with esc in linux
                    if (ev.code == 1 && ev.value) quit = 1;

                    ShortcutsHandleEvent(&wm, &ev);
                }
            }

            //the pickup shouldnt block the desktop normaly
            DesktopIpcProcess(&wm);

            if (CompIsDirty(&comp))
            {
                int x, y, w, h;
                //int ix, iy, ex, ey;

                CompDirtyRect(&comp, &x, &y, &w, &h);

                //redraws inside the damage box
                createRect(&comp, x, y, w, h, bg);

                PyritUIDesktopDraw(&comp, x, y, w, h);

                WMCompositeRegion(&wm, x, y, w, h);

                DrawMouse(&comp, &cursor);
            }

            CompRun(&comp);

            //idle
            usleep(16000);
        }
    }

    DesktopIpcUnInit();
    WMUnInit(&wm);

    {
        pui_Event event = { 0 };

        event.type = PUI_EVENT_SHUTDOWN;
        pyrit.Event(&event);
    }

    CompUnInit(&comp);
    return 0;
}
