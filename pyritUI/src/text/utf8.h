//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: utf8.h
//

#ifndef PUI_TEXT_UTF8_H
#define PUI_TEXT_UTF8_H 1

#include <stddef.h>
#include <stdint.h>

#define PUI_UTF8_REPLACEMENT 0xFFFDu

size_t pui_Utf8Decode(const char *str, const char *end, uint32_t *codepoint);

#endif
