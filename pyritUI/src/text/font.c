//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: font.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font.h"
#include "utf8.h"
#include "../cfg.h"
#include "../parser/parse.h"
#include "../parser/value.h"

typedef struct pui_FontEntry
{
    char path[PUI_PATH_MAX];
    psf_font_t psf;
    int loaded;

    struct pui_FontEntry *next;
} pui_FontEntry;

static pui_FontEntry *fontsFirst;
static int warnedNoDefault;

static pui_FontEntry *FindFont(const char *path)
{
    for (pui_FontEntry *e = fontsFirst; e; e = e->next)
    {
        if (strcmp(e->path, path) == 0) return e;
    }

    return NULL;
}

static void AddFailedEntry(const char *key)
{
    pui_FontEntry *e = malloc(sizeof(pui_FontEntry));
    if (!e) return;

    memset(e, 0, sizeof(pui_FontEntry));
    snprintf(e->path, sizeof(e->path), "%s", key);
    e->loaded = 0;
    e->next = fontsFirst;
    fontsFirst = e;
}

const psf_font_t *pui_FontGet(const char *spec)
{
    char defBuf[PUI_ARGS_MAX];
    char resolved[PUI_PATH_MAX];
    const char *useSpec = spec;
    pui_FontEntry *e;

    if (!useSpec || !useSpec[0])
    {
        if (!pui_DefineGet("DefaultFont"))
        {
            if (!warnedNoDefault)
            {
                printf("pui: DefaultFont is not defined\n");
                warnedNoDefault = 1;
            }

            return NULL;
        }
        if (!pui_ExpandArg("DefaultFont", defBuf, sizeof(defBuf)) || !defBuf[0])
        {
            if (!warnedNoDefault)
            {
                printf("pui: DefaultFont is invalid\n");
                warnedNoDefault = 1;
            }

            return NULL;
        }

        useSpec = defBuf;
    }

    if (pui_ResolveResourcePath(useSpec, resolved, sizeof(resolved)) <= 0)
    {
        char key[PUI_PATH_MAX];
        snprintf(key, sizeof(key), "err:%s", useSpec);

        if (!FindFont(key))
        {
            printf("pui: invalid font path '%s'\n", useSpec);
            AddFailedEntry(key);
        }

        return NULL;
    }

    e = FindFont(resolved);
    if (e)
    {
        return e->loaded ? &e->psf : NULL;
    }

    e = malloc(sizeof(pui_FontEntry));
    if (!e)
    {
        printf("pui: no memory for font '%s'\n", resolved);
        return NULL;
    }

    memset(e, 0, sizeof(pui_FontEntry));
    snprintf(e->path, sizeof(e->path), "%s", resolved);

    if (psf_load(resolved, &e->psf) == 0)
    {
        e->loaded = 1;
    }
    else
    {
        psf_free(&e->psf);
        e->loaded = 0;
        printf("pui: could not load font '%s'\n", resolved);
    }

    e->next = fontsFirst;
    fontsFirst = e;

    return e->loaded ? &e->psf : NULL;
}

int pui_FontGlyph(const psf_font_t *font, uint32_t codepoint)
{
    int g;

    if (!font) return -1;

    g = psf_glyph_index(font, codepoint);
    if (g >= 0) return g;

    if (codepoint != PUI_UTF8_REPLACEMENT)
    {
        g = psf_glyph_index(font, PUI_UTF8_REPLACEMENT);
        if (g >= 0) return g;
    }

    if (codepoint != '?')
    {
        g = psf_glyph_index(font, '?');
        if (g >= 0) return g;
    }

    return -1;
}

void pui_FontClear(void)
{
    pui_FontEntry *e = fontsFirst;

    while (e)
    {
        pui_FontEntry *next = e->next;

        if (e->loaded) psf_free(&e->psf);
        free(e);

        e = next;
    }

    fontsFirst = NULL;
    warnedNoDefault = 0;
}
