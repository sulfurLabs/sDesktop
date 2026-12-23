//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: shortcuts.h
//

#ifndef SHORTCUTS_H
#define SHORTCUTS_H 1

#include "keys.h"
#include "../input/event.h"
#include "../wm/wm.h"

//refresh.c
void ShortcutRefresh(wm_t *wm);
//winfresh.c
void ShortcutWindowRefresh(wm_t *wm);

//this file
void ShortcutsHandleEvent(wm_t *wm, const event_t *ev);
void ShortcutsReset(void);

#endif
