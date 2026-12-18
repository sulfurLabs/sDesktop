//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: pui.h
//

#pragma once

#include <pui.h>

#include "display/comp.h"
#include "window/window.h"

void PyritUILoad(const char *path);
void PyritUIDesktopSync(compositor_t *comp);
void PyritUIDesktopInput(compositor_t *comp, const pui_InputEvent *event);
void PyritUIDesktopDraw(compositor_t *comp, int x, int y, int w, int h);
