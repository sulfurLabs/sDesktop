//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: font.h
//

#ifndef PUI_TEXT_FONT_H
#define PUI_TEXT_FONT_H 1

#include <stdint.h>
#include <psf.h>

const psf_font_t *pui_FontGet(const char *spec);
int pui_FontGlyph(const psf_font_t *font, uint32_t codepoint);

//transactional load support: keep new entries or drop them
void *pui_FontMark(void);
void pui_FontRollback(void *mark);
void pui_FontCommit(void *mark);

void pui_FontClear(void);

#endif
