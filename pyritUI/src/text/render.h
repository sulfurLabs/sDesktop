//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: render.h
//

#ifndef PUI_TEXT_RENDER_H
#define PUI_TEXT_RENDER_H 1

#include <pui.h>
#include <psf.h>

void pui_TextDraw(
    pui_Target *t,
    int stride,
    int ax,
    int ay,
    int aw,
    int ah,
    int cx,
    int cy,
    int cw,
    int ch,
    const psf_font_t *font,
    unsigned int color,
    const char *text,
    int wrap
);

#endif
