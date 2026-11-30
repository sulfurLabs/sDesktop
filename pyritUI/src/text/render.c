//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: render.c
//

#include "render.h"
#include "utf8.h"
#include "font.h"

static void DrawGlyph(
    pui_Target *t,
    int stride,
    int cx,
    int cy,
    int cw,
    int ch,
    const psf_font_t *font,
    uint32_t cp,
    int gx,
    int gy,
    unsigned int color
){
    int gw = psf_width(font);
    int gh = psf_height(font);
    int x0;
    int y0;
    int x1;
    int y1;
    int glyph;

    if (gw <= 0 || gh <= 0) return;

    x0 = gx > cx ? gx : cx;
    y0 = gy > cy ? gy : cy;
    x1 = gx + gw < cx + cw ? gx + gw : cx + cw;
    y1 = gy + gh < cy + ch ? gy + gh : cy + ch;

    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > t->w) x1 = t->w;
    if (y1 > t->h) y1 = t->h;
    if (x0 >= x1 || y0 >= y1) return;

    glyph = pui_FontGlyph(font, cp);
    if (glyph < 0) return;

    for (int py = y0; py < y1; py++)
    {
        uint32_t *row = t->fp + (size_t)py * (size_t)stride;
        int ly = py - gy;

        for (int px = x0; px < x1; px++)
        {
            if (psf_get_pixel(font, (uint32_t)glyph, px - gx, ly))
            {
                row[px] = color;
            }
        }
    }
}

static int IsHorizSpace(char c)
{
    return c == ' ' || c == '\t';
}

static const char *ScanWord(const char *p, int *glyphCount)
{
    int count = 0;

    while (*p && !IsHorizSpace(*p) && *p != '\n' && *p != '\r')
    {
        uint32_t cp = 0;
        size_t step = pui_Utf8Decode(p, NULL, &cp);
        if (!step) break;

        p += step;
        count++;
    }

    if (glyphCount) *glyphCount = count;

    return p;
}

static void DrawSingleLine(
    pui_Target *t,
    int stride,
    int ax,
    int ay,
    int cx,
    int cy,
    int cw,
    int ch,
    const psf_font_t *font,
    unsigned int color,
    const char *text
){
    int gw = psf_width(font);
    int gh = psf_height(font);
    const char *p = text;
    int x = ax;

    if (ay >= cy + ch || ay + gh <= cy) return;

    while (*p)
    {
        uint32_t cp = 0;
        size_t step = pui_Utf8Decode(p, NULL, &cp);
        if (!step) break;
        p += step;

        if (cp == '\n' || cp == '\r') break;
        if (x >= cx + cw) break;

        if (cp == ' ' || cp == '\t')
        {
            int cols = (cp == '\t') ? 4 : 1;
            if ((long long)x + (long long)cols * gw >= cx + cw) break;
            x += cols * gw;
            continue;
        }

        if (x + gw > cx)
        {
            DrawGlyph(t, stride, cx, cy, cw, ch, font, cp, x, ay, color);
        }

        x += gw;
    }
}

static void DrawWrapped(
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
    const char *text
){
    int gw = psf_width(font);
    int gh = psf_height(font);
    const char *p = text;
    int x = ax;
    int y = ay;
    long long right = (long long)ax + aw;
    long long bottom = (long long)ay + ah;

    while (*p)
    {
        if (y >= cy + ch || y >= bottom) break;

        if (*p == '\r')
        {
            p++;
            continue;
        }
        if (*p == '\n')
        {
            p++;
            x = ax;
            y += gh;
            continue;
        }
        if (IsHorizSpace(*p))
        {
            const char *q = p;
            int wsCols = 0;

            while (IsHorizSpace(*q))
            {
                wsCols += (*q == '\t') ? 4 : 1;
                q++;
            }

            if (*q == '\0' || *q == '\n' || *q == '\r')
            {
                p = q;
                continue;
            }

            if (x == ax)
            {
                while (p < q)
                {
                    long long adv = (long long)((*p == '\t') ? 4 : 1) * gw;

                    if (x > ax && x + adv > right)
                    {
                        x = ax;
                        y += gh;
                        break;
                    }

                    x += (int)adv;
                    p++;
                }

                continue;
            }

            int wordGlyphs = 0;
            ScanWord(q, &wordGlyphs);

            long long wsWidth = (long long)wsCols * gw;
            long long wordWidth = (long long)wordGlyphs * gw;

            if ((long long)x + wsWidth + wordWidth <= right)
            {
                x += (int)wsWidth;
                p = q;
            }
            else
            {
                //(seperating whitespaces)
                x = ax;
                y += gh;
                p = q;

                continue;
            }
        }

        int wordGlyphs = 0;
        const char *wend = ScanWord(p, &wordGlyphs);
        long long wordWidth = (long long)wordGlyphs * gw;

        if (x > ax && (long long)x + wordWidth > right)
        {
            x = ax;
            y += gh;
        }

        while (p < wend)
        {
            uint32_t cp = 0;
            size_t step = pui_Utf8Decode(p, wend, &cp);
            if (!step) break;
            p += step;

            if (x > ax && (long long)x + gw > right)
            {
                x = ax;
                y += gh;
            }

            if (y >= cy + ch || y >= bottom) return;

            if (y + gh > cy && x + gw > cx && x < cx + cw)
            {
                DrawGlyph(t, stride, cx, cy, cw, ch, font, cp, x, y, color);
            }

            x += gw;
        }
    }
}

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
){
    int gw;
    int gh;

    if (!t || !t->fp || !font || !text || !text[0]) return;
    if (stride < t->w || aw <= 0 || ah <= 0 || cw <= 0 || ch <= 0) return;

    gw = psf_width(font);
    gh = psf_height(font);
    if (gw <= 0 || gh <= 0) return;

    if (wrap)
    {
        DrawWrapped(t, stride, ax, ay, aw, ah, cx, cy, cw, ch, font, color, text);
    }
    else
    {
        DrawSingleLine(t, stride, ax, ay, cx, cy, cw, ch, font, color, text);
    }
}
