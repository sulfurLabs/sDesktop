//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: utf8.c
//

#include "utf8.h"

static int IsCont(const char *p, const char *end)
{
    if (end && p >= end) return 0;

    return ((unsigned char)*p & 0xC0u) == 0x80u;
}

size_t pui_Utf8Decode(const char *str, const char *end, uint32_t *codepoint)
{
    uint32_t cp = PUI_UTF8_REPLACEMENT;
    size_t consumed = 1;
    uint8_t b0;

    if (!str || (end && str >= end) || *str == '\0') return 0;

    b0 = (uint8_t)str[0];

    if (b0 < 0x80u)
    {
        cp = b0;
    }
    else if ((b0 & 0xE0u) == 0xC0u)
    {
        //0xC0 and 0xC1 overlong
        if (b0 >= 0xC2u && IsCont(str + 1, end))
        {
            uint8_t b1 = (uint8_t)str[1];

            cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(b1 & 0x3Fu);
            consumed = 2;
        }
    }
    else if ((b0 & 0xF0u) == 0xE0u)
    {
        if (IsCont(str + 1, end))
        {
            uint8_t b1 = (uint8_t)str[1];

            //rejects overlong and utf-16 sur..- thing... i forgot the name...
            if (!(b0 == 0xE0u && b1 < 0xA0u) && !(b0 == 0xEDu && b1 >= 0xA0u))
            {
                if (IsCont(str + 2, end))
                {
                    uint8_t b2 = (uint8_t)str[2];

                    cp =
                        ((uint32_t)(b0 & 0x0Fu) << 12) |
                        ((uint32_t)(b1 & 0x3Fu) << 6)  |
                        (uint32_t)(b2 & 0x3Fu)
                    ;

                    consumed = 3;
                }
                else
                {
                    consumed = 2;
                }
            }
        }
    }
    else if ((b0 & 0xF8u) == 0xF0u)
    {
        if (b0 <= 0xF4u && IsCont(str + 1, end))
        {
            uint8_t b1 = (uint8_t)str[1];

            //rejects overlong
            if (!(b0 == 0xF0u && b1 < 0x90u) && !(b0 == 0xF4u && b1 > 0x8Fu))
            {
                if (IsCont(str + 2, end))
                {
                    if (IsCont(str + 3, end))
                    {
                        uint8_t b2 = (uint8_t)str[2];
                        uint8_t b3 = (uint8_t)str[3];

                        cp =
                            ((uint32_t)(b0 & 0x07u) << 18) |
                            ((uint32_t)(b1 & 0x3Fu) << 12) |
                            ((uint32_t)(b2 & 0x3Fu) << 6)  |
                            (uint32_t)(b3 & 0x3Fu)
                        ;

                        consumed = 4;
                    }
                    else
                    {
                        consumed = 3;
                    }
                }
                else
                {
                    consumed = 2;
                }
            }
        }
    }

    if (codepoint) *codepoint = cp;

    return consumed;
}
