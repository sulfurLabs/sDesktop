//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: shortcuts.c
//

#include "shortcuts/shortcuts.h"

typedef struct
{
    int mods;
    int key;
    void (*action)(wm_t *wm);
} shortcut_t;

//the shortcut table:
static const shortcut_t ShortcutTable[] =
{
    { SHORTCUT_MOD_SHIFT,  KEY_R,  ShortcutRefresh       },  //$mod + Shift + R
    { SHORTCUT_MOD_SHIFT,  KEY_W,  ShortcutWindowRefresh },  //$mod + Shift + W
};

#define SHORTCUT_COUNT ((int)(sizeof(ShortcutTable) / sizeof(ShortcutTable[0])))
static int modDown;
static int shiftLeftDown;
static int shiftRightDown;
static int shortcutDown[SHORTCUT_COUNT];

void ShortcutsReset(void)
{
    modDown = 0;
    shiftLeftDown = 0;
    shiftRightDown = 0;

    for (int i = 0; i < SHORTCUT_COUNT; i++)
    {
        shortcutDown[i] = 0;
    }
}

void ShortcutsHandleEvent(wm_t *wm, const event_t *ev)
{
    int down;
    int mods;

    if (!ev) return;
    if (ev->type != EV_KEY) return;

    down = ev->value != 0;

    //modifiers are always tracked
    if (ev->code == SHORTCUT_MOD)
    {
        modDown = down;
        return;
    }
    if (ev->code == KEY_LEFTSHIFT)
    {
        shiftLeftDown = down;
        return;
    }
    if (ev->code == KEY_RIGHTSHIFT)
    {
        shiftRightDown = down;
        return;
    }

    if (!down)
    {
        for (int i = 0; i < SHORTCUT_COUNT; i++)
        {
            if (ShortcutTable[i].key == (int)ev->code) shortcutDown[i] = 0;
        }
        return;
    }

    // key is down and repeat is ignored until key is up
    for (int i = 0; i < SHORTCUT_COUNT; i++)
    {
        if (ShortcutTable[i].key != (int)ev->code) continue;
        if (shortcutDown[i]) return;

        shortcutDown[i] = 1;
        break;
    }

    if (!modDown) return;

    mods = SHORTCUT_MOD_NONE;

    if (shiftLeftDown || shiftRightDown) mods |= SHORTCUT_MOD_SHIFT;

    for (int i = 0; i < SHORTCUT_COUNT; i++)
    {
        if (ShortcutTable[i].key != (int)ev->code) continue;
        if (ShortcutTable[i].mods != mods) continue;
        if (ShortcutTable[i].action) ShortcutTable[i].action(wm);

        return;
    }
}
