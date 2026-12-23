//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: pui.h
//

#ifndef SPUI_H
//(s)Desktop (p)yrit(U)(I) btw
#define SPUI_H 1

#include <pui.h>

#include "display/comp.h"
#include "window/window.h"

void PyritUILoad(const char *path);
void PyritUIDesktopSync(compositor_t *comp);
int PyritUIDesktopInput(compositor_t *comp, const pui_InputEvent *event);
int PyritUIDesktopDraw(compositor_t *comp, int x, int y, int w, int h);

#endif /*pui.h */
