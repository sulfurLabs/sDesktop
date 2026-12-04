//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: parse.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <pui.h>

#include "parse.h"
#include "lexer.h"
#include "context.h"
#include "value.h"
#include "commands.h"
#include "../text/font.h"

static pui_ParseState state;
static char rootFile[PUI_PATH_MAX];

//includes only load once
static char loaded[PUI_INCLUDES_MAX][PUI_PATH_MAX];
static int loadedCount;

//smth broken stays
static int scanDepth;

pui_ParseState *pui_State(void)
{
    return &state;
}

//to make fancy error output with lines :D
static int RowOf(const char *doc, const char *p)
{
    int line = 1;

    if (!doc) return 0;

    for (const char *c = doc; *c && c < p; c++)
    {
        if (*c == '\n') line++;
    }

    return line;
}

//%*s crashes on sulfurOS, means we remove it
static const char *Snip(const char *w, int size, char *buf, int max)
{
    if (size > max - 1) size = max - 1;
    if (size < 0) size = 0;

    memcpy(buf, w, (size_t)size);
    buf[size] = '\0';

    return buf;
}

static int LoadedHas(const char *path)
{
    if (!path) return 0;

    for (int i = 0; i < loadedCount; i++)
    {
        if (strcmp(loaded[i], path) == 0) return 1;
    }

    return 0;
}
static int LoadedAdd(const char *path)
{
    if (loadedCount >= PUI_INCLUDES_MAX) return 0;
    if (!path || !path[0]) return 0;

    size_t n;
    n = strlen(path);
    if (n >= PUI_PATH_MAX) return 0;

    memcpy(loaded[loadedCount], path, n + 1);
    loadedCount++;

    return 1;
}

static char *SkipWs(char *p)
{
    while (
        *p == ' '  ||
        *p == '\t' ||
        *p == '\r' ||
        *p == '\n'
    ) p++;

    return p;
}

static char *LineEnd(char *p)
{
    while (*p && *p != '\n') p++;

    return p;
}

static int CrossedLine(const char *from, const char *to)
{
    for (const char *p = from; p < to; p++)
    {
        if (*p == '\n') return 1;
    }

    return 0;
}
static char *FailAt(char *start, char *cur)
{
    if (CrossedLine(start, cur)) return cur;

    return LineEnd(cur);
}

//stuff after statement (samel ine)
static int RestIsJunk(char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r') p++;

    return *p != '\0' && *p != '\n';
}

static int ScanIncludePath(char **pp, char *buf, int max)
{
    char *cur;
    int n;
    int toolong;

    buf[0] = '\0';

    if (!pp || !*pp || max < 2) return -1;

    cur = *pp;
    if (*cur != '"') return -1;

    cur++;
    n = 0;
    toolong = 0;

    //read till quote or end of line
    while (*cur && *cur != '"' && *cur != '\n')
    {
        if (n < max - 1)
        {
            buf[n] = *cur;
            n++;
        }
        else
        {
            //keeps reading
            toolong = 1;
        }

        cur++;
    }

    buf[n] = '\0';

    if (*cur != '"')
    {
        *pp = cur;

        return 0;
    }

    cur++;
    *pp = cur;

    //buffer
    if (toolong) return 2;

    return 1;
}

static int NormalizePath(const char *in, char *out, int max)
{
    const char *comp[PUI_PATH_MAX];
    int compLen[PUI_PATH_MAX];
    int count;
    int absolute;
    int pos;
    const char *p;
    size_t n;

    if (!in || !out || max < 2) return 0;

    //failed still gives a usable string (empty)
    out[0] = '\0';

    if (!in[0]) return 0;

    n = strlen(in);
    if (n >= PUI_PATH_MAX || n >= (size_t)max) return -1;

    absolute = in[0] == '/';
    count = 0;
    p = in;

    while (*p)
    {
        const char *start;
        int len;

        while (*p == '/') p++;
        if (!*p) break;

        start = p;
        while (*p && *p != '/') p++;

        len = (int)(p - start);

        if (len == 1 && start[0] == '.') continue;

        if (len == 2 && start[0] == '.' && start[1] == '.')
        {
            if (count > 0)
            {
                const char *top = comp[count - 1];
                int topLen = compLen[count - 1];

                //couldnt resolve the ".."
                if (!(topLen == 2 && top[0] == '.' && top[1] == '.'))
                {
                    count--;
                    continue;
                }
            }

            // root /
            if (absolute) continue;
        }

        if (count >= PUI_PATH_MAX) return -1;

        comp[count] = start;
        compLen[count] = len;
        count++;
    }

    if (count == 0)
    {
        if (!absolute) return 0;

        out[0] = '/';
        out[1] = '\0';

        return 1;
    }

    pos = 0;

    if (absolute)
    {
        if (pos + 1 >= max) return -1;

        out[pos++] = '/';
    }

    for (int i = 0; i < count; i++)
    {
        if (i > 0)
        {
            if (pos + 1 >= max) return -1;

            out[pos++] = '/';
        }

        if (compLen[i] < 0 || pos + compLen[i] >= max) return -1;

        memcpy(out + pos, comp[i], (size_t)compLen[i]);
        pos += compLen[i];
    }

    out[pos] = '\0';

    return 1;
}

static int ResolvePath(const char *baseFile, const char *spec, char *out, int max)
{
    char joined[PUI_PATH_MAX];
    const char *slash;
    size_t speclen;
    size_t dirlen;

    if (!out || max < 2) return 0;

    out[0] = '\0';

    if (!spec || !spec[0]) return 0;

    speclen = strlen(spec);
    if (speclen >= PUI_PATH_MAX || speclen >= (size_t)max) return -1;

    if (spec[0] == '/' || !baseFile || !baseFile[0])
    {
        return NormalizePath(spec, out, max);
    }

    slash = strrchr(baseFile, '/');
    if (!slash) return NormalizePath(spec, out, max);

    // "/window.pui" is in /
    if (slash == baseFile)
    {
        if (1 + speclen >= PUI_PATH_MAX) return -1;

        joined[0] = '/';
        memcpy(joined + 1, spec, speclen + 1);

        return NormalizePath(joined, out, max);
    }

    dirlen = (size_t)(slash - baseFile);
    if (dirlen >= PUI_PATH_MAX) return -1;
    if (dirlen + 1 + speclen >= PUI_PATH_MAX) return -1;

    memcpy(joined, baseFile, dirlen);
    joined[dirlen] = '/';
    memcpy(joined + dirlen + 1, spec, speclen + 1);

    return NormalizePath(joined, out, max);
}

int pui_ResolveResourcePath(const char *spec, char *out, int max)
{
    return ResolvePath(rootFile, spec, out, max);
}
void pui_ResetResourceRoot(void)
{
    rootFile[0] = '\0';
}

static int ShowLen(const char *s, int max)
{
    int n;

    n = 0;
    if (!s || max <= 0) return 0;

    while (n < max && s[n]) n++;

    return n;
}

static void CallDispatch(const char *doc, const char *name, char *argstart, char **after)
{
    char args[PUI_ARGS_MAX];
    char snip[PUI_NAME_MAX];
    int fit = pui_ScanCall(argstart, after, args, sizeof(args));

    //everything after broken stuff stays alive tho
    if (fit == 0 || fit == 3)
    {
        printf(
            "pui: line %d: %s( %s in %s\n",
            RowOf(doc, argstart), name,
            fit == 3 ? "string not ended" : "missing ')'",
            state.file
        );

        return;
    }

    //call ended but args r too long
    if (fit == 2)
    {
        printf(
            "pui: line %d: %s( args too long in %s\n",
            RowOf(doc, argstart), name, state.file
        );

        return;
    }

    if (!pui_Find(name))
    {
        printf(
            "pui: line %d: not knowing '%s' in %s\n",
            RowOf(doc, argstart),
            Snip(
                name,
                (int)strlen(name),
                snip,
                sizeof(snip)
            ),
            state.file
        );

        return;
    }

    if (!pui_RunFunction(name, args))
    {
        printf(
            "pui: line %d: '%s' failed at '%s'  in %s\n",
            RowOf(doc, argstart),
            name,
            Snip(
                args,
                24,
                snip,
                sizeof(snip)
            ),
            state.file
        );
    }
}

//Include("file") / Import "file" both work
// a broken doesnt break the next line
static void ParseInclude(const char *doc, const char *name, char *cur, char **after)
{
    char quotebuf[PUI_PATH_MAX];
    char target[PUI_PATH_MAX];
    char snip[PUI_PATH_MAX];
    char *where;
    int call;
    int quote;
    int resolved;

    where = cur;
    cur = SkipWs(cur);
    call = 0;

    if (*cur == '(')
    {
        call = 1;
        cur++;
        cur = SkipWs(cur);
    }

    quote = ScanIncludePath(&cur, quotebuf, (int)sizeof(quotebuf));

    if (quote < 0)
    {
        printf(
            "pui: line %d: %s missing quotes in %s\n",
            RowOf(doc, where),
            name,
            state.file
        );

        *after = FailAt(where, cur);

        return;
    }

    if (quote == 0)
    {
        printf(
            "pui: line %d: %s string not ended in %s\n",
            RowOf(doc, where),
            name,
            state.file
        );

        *after = cur;

        return;
    }

    if (call)
    {
        cur = SkipWs(cur);

        if (*cur != ')')
        {
            printf(
                "pui: line %d: %s missing ')' in %s\n",
                RowOf(doc, where),
                name,
                state.file
            );

            *after = FailAt(where, cur);

            return;
        }

        cur++;
    }

    // statement is done
    if (RestIsJunk(cur))
    {
        printf(
            "pui: line %d: %s trailing junk in %s\n",
            RowOf(doc, where),
            name,
            state.file
        );

        *after = LineEnd(cur);

        return;
    }

    *after = cur;

    if (quote == 2)
    {
        printf(
            "pui: line %d: %s path too long in %s\n",
            RowOf(doc, where),
            name,
            state.file
        );

        return;
    }

    if (!quotebuf[0])
    {
        printf(
            "pui: line %d: %s having no filename in %s\n",
            RowOf(doc, where),
            name,
            state.file
        );

        return;
    }

    if (state.depth >= PUI_DEPTH_MAX)
    {
        printf(
            "pui: line %d: include '%s' nested too deep (max %d) in %s\n",
            RowOf(doc, where),
            Snip(
                quotebuf,
                ShowLen(quotebuf, 24),
                snip,
                sizeof(snip)
            ),
            PUI_DEPTH_MAX,
            state.file
        );

        return;
    }

    resolved = ResolvePath(state.file, quotebuf, target, PUI_PATH_MAX);

    if (resolved == 0)
    {
        printf(
            "pui: line %d: %s having no filename in %s\n",
            RowOf(doc, where),
            name,
            state.file
        );

        return;
    }
    if (resolved < 0)
    {
        printf(
            "pui: line %d: include '%s' path too long in %s\n",
            RowOf(doc, where),
            Snip(
                quotebuf,
                ShowLen(quotebuf, 24),
                snip,
                sizeof(snip)
            ),
            state.file
        );

        return;
    }

    //already in load
    if (LoadedHas(target)) return;

    if (loadedCount >= PUI_INCLUDES_MAX)
    {
        printf(
            "pui: line %d: too many includes, '%s' not loaded (max %d) in %s\n",
            RowOf(doc, where),
            target,
            PUI_INCLUDES_MAX,
            state.file
        );

        return;
    }

    if (!pui_ParseFile(target))
    {
        printf(
            "pui: line %d: %s could not load '%s' in %s\n",
            RowOf(doc, where),
            name,
            target,
            state.file
        );
    }
}

//Define name {...} reads until the bracket
// "{" wont count
static char *ScanDefineBlock(char *start, char **end, int *closed)
{
    char *p = start;
    int level = 0;
    int quotes = 0;

    *closed = 0;

    while (*p)
    {
        if (*p == '"')
        {
            quotes = !quotes;
        }
        else if (*p == '\n')
        {
            quotes = 0;
        }
        else if (!quotes)
        {
            if (*p == '{')
            {
                level++;
            }
            else if (*p == '}')
            {
                level--;

                if (level == 0)
                {
                    *end = p;
                    *closed = 1;

                    return p + 1;
                }
            }
        }

        p++;
    }

    *end = p;

    return p;
}

static void ScanText(char *text)
{
    char *cur = text;
    char *doc = text;

    //if a nested is broken it doesnt ercurse forever
    if (scanDepth >= PUI_SCAN_MAX) return;
    scanDepth++;

    for (;;)
    {
        cur = pui_SkipSpace(cur);
        if (!*cur) break;

        //everything inside brackets is part of
        // the element before the brackets
        if (*cur == '{')
        {
            if (state.lastNode)
            {
                if (state.nestCount < PUI_NEST_MAX)
                {
                    state.nest[state.nestCount++] = state.parent;
                    state.parent = state.lastNode;
                }
                else
                {
                    printf(
                        "pui: line %d: braces nested to deep in %s\n",
                        RowOf(doc, cur),
                        state.file
                    );
                }
            }
            else
            {
                printf(
                    "pui: line %d: '{' with nothing before it in %s\n",
                    RowOf(doc, cur),
                    state.file
                );
            }

            cur++;

            continue;
        }

        if (*cur == '}')
        {
            if (state.nestCount > 0) state.parent = state.nest[--state.nestCount];
            else printf("pui: line %d: unexpected '}' in %s\n", RowOf(doc, cur), state.file);

            cur++;

            continue;
        }

        char *w = cur;
        char snip[PUI_NAME_MAX];
        char name[PUI_NAME_MAX];
        int size;

        while (*cur && pui_IsNameChar((unsigned char)*cur)) cur++;

        size = (int)(cur - w);

        if (*cur == '(')
        {
            if (size >= PUI_NAME_MAX)
            {
                printf(
                    "pui: line %d: name too long in %s\n",
                    RowOf(doc, w),
                    state.file
                );

                char rest[PUI_ARGS_MAX];
                if (pui_ScanCall(cur + 1, &cur, rest, sizeof(rest)) == 0) cur++;

                continue;
            }

            memcpy(name, w, (size_t)size);
            name[size] = '\0';

            //include or import, idk what to use tbh..
            // so we support both
            if (size == 7 && !strcmp(name, "Include"))
            {
                //completly forgot about this here
                // the + 1 destroyed the including, i searched for so long :sob:
                ParseInclude(doc, name, cur, &cur);
                continue;
            }
            if (size == 6 && !strcmp(name, "Import"))
            {
                ParseInclude(doc, name, cur, &cur);
                continue;
            }

            if (size == 6 && !strcmp(name, "Define"))
            {
                //defines dont have ; so we wait for new line
                char *line = strchr(cur, '\n');
                char args[PUI_ARGS_MAX];

                if (!line) line = cur + strlen(cur);

                if ((int)(line - cur) >= PUI_ARGS_MAX)
                {
                    printf(
                        "pui: line %d: Define too long in %s\n",
                        RowOf(doc, cur),
                        state.file
                    );

                    cur = line;

                    continue;
                }

                memcpy(args, cur, (size_t)(line - cur));
                args[line - cur] = '\0';
                pui_TrimTail(args, args + strlen(args));

                if (!pui_RunFunction("Define", args))
                {
                    printf(
                        "pui: line %d: Define '%s' is broken in %s\n",
                        RowOf(doc, w),
                        Snip(
                            w,
                            24,
                            snip,
                            sizeof(snip)
                        ),
                        state.file
                    );
                }

                cur = line;

                continue;
            }

            CallDispatch(doc, name, cur + 1, &cur);

            continue;
        }

        //Import "file"
        // Include "file"
        if (size == 6 && !strncmp(w, "Import", 6))
        {
            ParseInclude(doc, "Import", cur, &cur);
            continue;
        }
        if (size == 7 && !strncmp(w, "Include", 7))
        {
            ParseInclude(doc, "Include", cur, &cur);
            continue;
        }

        //Define name value needs no parens
        if (size == 6 && !strncmp(w, "Define", 6))
        {
            char *p = cur;
            char *nameStart;
            char *brace;
            char *line;
            char args[PUI_ARGS_MAX];
            int nameLen;

            while (*p == ' ' || *p == '\t') p++;

            nameStart = p;
            while (pui_IsNameChar((unsigned char)*p)) p++;

            nameLen = (int)(p - nameStart);

            brace = p;
            while (pui_IsSpace((unsigned char)*brace)) brace++;

            //Define name {...}
            // whole block stays as a value
            if (nameLen > 0 && *brace == '{')
            {
                char *end;
                char *after;
                char *vstart;
                char *vend;
                int closed;
                int valueLen;

                after = ScanDefineBlock(brace, &end, &closed);

                if (!closed)
                {
                    printf(
                        "pui: line %d: Define '%s' missing '}' in %s\n",
                        RowOf(doc, brace),
                        Snip(
                            nameStart,
                            nameLen,
                            snip,
                            sizeof(snip)
                        ),
                        state.file
                    );

                    //only eats its line the rest still parses
                    line = strchr(brace, '\n');
                    cur = line ? line : after;

                    continue;
                }

                vstart = brace + 1;
                vend = end;

                while (vstart < vend && pui_IsSpace((unsigned char)*vstart)) vstart++;
                while (vend > vstart && pui_IsSpace((unsigned char)vend[-1])) vend--;

                valueLen = (int)(vend - vstart);

                if (nameLen >= PUI_NAME_MAX)
                {
                    printf(
                        "pui: line %d: Define name too long in %s\n",
                        RowOf(doc, nameStart),
                        state.file
                    );

                    cur = after;

                    continue;
                }

                if (nameLen + 1 + valueLen >= PUI_ARGS_MAX)
                {
                    printf(
                        "pui: line %d: Define too long in %s\n",
                        RowOf(doc, brace),
                        state.file
                    );

                    cur = after;

                    continue;
                }

                memcpy(args, nameStart, (size_t)nameLen);
                args[nameLen] = ' ';
                memcpy(args + nameLen + 1, vstart, (size_t)valueLen);
                args[nameLen + 1 + valueLen] = '\0';

                if (!pui_RunFunction("Define", args))
                {
                    printf(
                        "pui: line %d: Define '%s' is broken in %s\n",
                        RowOf(doc, nameStart),
                        Snip(
                            nameStart,
                            nameLen,
                            snip,
                            sizeof(snip)
                        ),
                        state.file
                    );
                }

                cur = after;

                continue;
            }

            line = strchr(cur, '\n');

            if (!line) line = cur + strlen(cur);

            if ((int)(line - cur) >= PUI_ARGS_MAX)
            {
                printf(
                    "pui: line %d: Define too long in %s\n",
                    RowOf(doc, cur),
                    state.file
                );
                cur = line;

                continue;
            }

            memcpy(args, cur, (size_t)(line - cur));
            args[line - cur] = '\0';
            pui_TrimTail(args, args + strlen(args));

            if (!pui_RunFunction("Define", args))
            {
                printf(
                    "pui: line %d: Define '%s' is broken in %s\n",
                    RowOf(doc, w),
                    Snip(
                        w,
                        24,
                        snip,
                        sizeof(snip)
                    ),
                    state.file
                );
            }

            cur = line;

            continue;
        }

        printf(
            "pui: line %d: unexpected '%s' in %s\n",
            RowOf(doc, w),
            Snip(
                w,
                size ? size : 1,
                snip,
                sizeof(snip)
            ),
            state.file
        );

        //the name scan already moved cur behind the token
        if (!size) cur++;
    }

    scanDepth--;
}

static int LoadText(const char *path, char **out)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size < 0)
    {
        fclose(f);
        return 0;
    }

    char *text = malloc((size_t)size + 1);
    if (!text)
    {
        printf("pui: no memory for '%s'\n", path);

        fclose(f);
        return 0;
    }

    size_t got = fread(text, 1, (size_t)size, f);

    fclose(f);

    text[got] = '\0';
    *out = text;

    return 1;
}

int pui_ParseFile(const char *path)
{
    char norm[PUI_PATH_MAX];
    char oldFile[PUI_PATH_MAX];
    char snip[64];
    char *text;
    int oldDepth;
    int folded;
    size_t n;

    if (!path || !path[0])
    {
        printf("pui: empty path\n");

        return 0;
    }

    folded = NormalizePath(path, norm, PUI_PATH_MAX);
    if (folded <= 0)
    {
        printf(
            "pui: %s '%s'\n",
            folded < 0 ? "path too long" : "bad path",
            Snip(
                path,
                ShowLen(path, 24),
                snip,
                sizeof(snip)
            )
        );

        return 0;
    }

    //same file is already in this loop
    if (LoadedHas(norm)) return 1;

    text = NULL;
    if (!LoadText(norm, &text))
    {
        printf("pui: cannot open '%s'\n", norm);

        return 0;
    }

    //file which wasnt loaded stays off the list
    if (!LoadedAdd(norm))
    {
        printf(
            "pui: too many includes, '%s' not loaded (max %d)\n",
            norm,
            PUI_INCLUDES_MAX
        );

        free(text);

        return 0;
    }

    pui_StripComments(text);

    printf("pui: parsed %s (%u bytes)\n", norm, (unsigned)strlen(text));

    //nested files put the old pathback
    // even when the yfail later
    n = strlen(state.file);
    if (n >= PUI_PATH_MAX) n = PUI_PATH_MAX - 1;

    memcpy(oldFile, state.file, n);
    oldFile[n] = '\0';

    n = strlen(norm);
    memcpy(state.file, norm, n + 1);

    oldDepth = state.depth;
    state.depth++;

    //LoadedAdd(path);
    ScanText(text);

    state.depth = oldDepth;

    n = strlen(oldFile);
    memcpy(state.file, oldFile, n + 1);

    free(text);

    return 1;
}

int pui_LoadFile(const char *path)
{
    if (!path) return 0;

    pui_FontClear();
    pui_ContextClear();
    pui_DefineClear();
    loadedCount = 0;

    if (NormalizePath(path, rootFile, PUI_PATH_MAX) <= 0)
    {
        rootFile[0] = '\0';
    }

    state.context = NULL;
    state.parent = NULL;
    state.lastNode = NULL;
    state.nestCount = 0;
    state.depth = 0;
    state.file[0] = '\0';

    //old doc stuff gets reset
    state.w.unit = PUI_SIZE_FILL;
    state.w.value = 0;
    state.h.unit = PUI_SIZE_FILL;
    state.h.value = 0;
    state.wFill = 0;
    state.layout = PUI_LAYOUT_COLUMN;
    state.anchorBottom = 0;
    state.alignH = PUI_ALIGN_START;
    state.alignV = PUI_ALIGN_START;
    state.positioned = 0;
    state.posX.mode = PUI_POS_START;
    state.posX.value = 0;
    state.posX.percent = 0;
    state.posY.mode = PUI_POS_START;
    state.posY.value = 0;
    state.posY.percent = 0;
    state.paddingTop.unit = PUI_SIZE_PX;
    state.paddingTop.value = 0;
    state.paddingRight.unit = PUI_SIZE_PX;
    state.paddingRight.value = 0;
    state.paddingBottom.unit = PUI_SIZE_PX;
    state.paddingBottom.value = 0;
    state.paddingLeft.unit = PUI_SIZE_PX;
    state.paddingLeft.value = 0;
    state.name[0] = '\0';
    state.hasColor = 0;
    state.color = 0;
    state.hasFg = 0;
    state.fgColor = 0;
    state.hasFont = 0;
    state.font[0] = '\0';

    return pui_ParseFile(path);
}

void pui_ParseText(const char *text)
{
    if (!text) return;

    char buf[PUI_ARGS_MAX];
    if ((int)strlen(text) >= PUI_ARGS_MAX) return;

    strcpy(buf, text);
    ScanText(buf);
}

int pui_DispatchArgs(const char *args, char *buf, int max)
{
    if ((int)strlen(args) >= max) return 0;

    strcpy(buf, args);
    pui_ParseText(buf);

    return 1;
}
