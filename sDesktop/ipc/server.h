//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: server.h
//

#ifndef SERVER_H
#define SERVER_H 1

#include "../wm/wm.h"

int DesktopIpcInit(void);
//called from the desktop loop
// shouldnt be a big performance problem
void DesktopIpcProcess(wm_t *wm);
void DesktopIpcReleaseBuffers(wm_t *wm);
void DesktopIpcResizeWindows(wm_t *wm);
void DesktopIpcUnInit(void);

#endif
