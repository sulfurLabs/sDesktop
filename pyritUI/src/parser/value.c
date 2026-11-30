//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: value.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#include "value.h"
#include "context.h"
#include "lexer.h"
#include "commands.h"

static pui_DefineEntry defines[PUI_DEFINES_MAX];
static int defineCount;

int pui_DefineSet(const char *name, const char *value)
{
    if (!name || !value) return 0;
    if (strlen(name) >= PUI_NAME_MAX) return 0;
    if (pui_DefineGet(name)) return 1; //redefines r ignored
    if (defineCount >= PUI_DEFINES_MAX) return 0;

    pui_DefineEntry *d = &defines[defineCount];

    //store the raw value
    // when its used it expands
    d->name = strdup(name);
    d->value = strdup(value);

    if (!d->name || !d->value)
    {
        free(d->name);
        free(d->value);
        return 0;
    }

    defineCount++;

    return 1;
}

const char *pui_DefineGet(const char *name)
{
    if (!name) return NULL;

    for (int i = 0; i < defineCount; i++)
    {
        if (strcmp(defines[i].name, name) == 0) return defines[i].value;
    }

    return NULL;
}

void pui_DefineClear(void)
{
    for (int i = 0; i < defineCount; i++)
    {
        free(defines[i].name);
        free(defines[i].value);
    }

    defineCount = 0;
}

void pui_DefineDiag(void)
{
    printf("pui: %d defines\n", defineCount);

    for (int i = 0; i < defineCount; i++)
    {
        printf("pui: define %s = %s\n", defines[i].name, defines[i].value);
    }
}

int pui_DefineCount(void)
{
    return defineCount;
}

const char *pui_DefineName(int index)
{
    if (index < 0 || index >= defineCount) return NULL;

    return defines[index].name;
}
const char *pui_DefineValue(int index)
{
    if (index < 0 || index >= defineCount) return NULL;

    return defines[index].value;
}

//sulfur doesnt have strtoul yet
//TODO:
// sulflibc needs strtoul
// remove this then
static int ParseUInt(const char **pp, unsigned int max, unsigned int *out)
{
    const char *p = *pp;
    unsigned int v = 0;

    if (*p < '0' || *p > '9') return 0;

    while (*p >= '0' && *p <= '9')
    {
        unsigned int digit = (unsigned int)(*p - '0');

        if (digit > max || v > (max - digit) / 10) return 0;

        v = v * 10 + digit;
        p++;
    }

    *pp = p;
    *out = v;

    return 1;
}

static const char *SkipSpace(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;

    return p;
}

static int HexDigit(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;

    return -1;
}

int pui_ValueColor(const char *value, unsigned int *out)
{
    if (!value || !out) return 0;

    unsigned int slots[4];
    int want = 0;
    //int count = 0;

    const char *p = SkipSpace(value);

    //TODO
    // bracket parser
    if (!strncmp(p, "argb(", 5))
    {
        p += 5;
        want = 4;
    }
    else if (!strncmp(p, "rgb(", 4))
    {
        p += 4;
        want = 3;
    }
    else if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
    {
        const char *hex = p + 2;
        int digits = 0;
        unsigned int v = 0;

        while (HexDigit((unsigned char)hex[digits]) >= 0) digits++;

        //0xRRGGBB or 0xAARRGGBB but nothin else
        if (digits != 6 && digits != 8) return 0;

        for (int i = 0; i < digits; i++)
        {
            v = v << 4 | (unsigned int)HexDigit((unsigned char)hex[i]);
        }

        p = SkipSpace(hex + digits);
        if (*p) return 0;

        *out = digits == 6 ? 0xFF000000u | v : v;

        return 1;
    }

    if (want)
    {
        for (int i = 0; i < want; i++)
        {
            p = SkipSpace(p);
            if (!ParseUInt(&p, 255, &slots[i])) return 0;
            p = SkipSpace(p);

            if (i + 1 < want)
            {
                if (*p != ',') return 0;
                p++;
            }
        }

        if (*p != ')') return 0;

        p = SkipSpace(p + 1);
        if (*p) return 0;

        unsigned int a = 255, r = slots[0], g = slots[1], b = slots[2];

        if (want == 4)
        {
            a = slots[0];
            r = slots[1];
            g = slots[2];
            b = slots[3];
        }

        *out = a << 24 | r << 16 | g << 8 | b;

        return 1;
    }

    unsigned int gray;

    if (!ParseUInt(&p, 255, &gray)) return 0;

    p = SkipSpace(p);
    if (*p) return 0;

    *out = 255u << 24 | gray << 16 | gray << 8 | gray;

    return 1;
}

//20px / 20 / 50% / fill
// and later other measurements
int pui_ValueSize(const char *value, pui_Size *out)
{
    if (!value || !out) return 0;

    const char *p = SkipSpace(value);
    unsigned int v;

    if (!strncmp(p, "fill", 4))
    {
        p = SkipSpace(p + 4);
        if (*p) return 0;

        out->unit = PUI_SIZE_FILL;
        out->value = 0;

        return 1;
    }

    if (!ParseUInt(&p, (unsigned int)INT_MAX, &v)) return 0;

    p = SkipSpace(p);

    if (*p == '%')
    {
        p = SkipSpace(p + 1);
        if (*p) return 0;

        out->unit = PUI_SIZE_PERCENT;
        out->value = (int)v;

        return 1;
    }

    if (p[0] == 'p' && p[1] == 'x') p += 2;

    p = SkipSpace(p);
    if (*p) return 0;

    out->unit = PUI_SIZE_PX;
    out->value = (int)v;

    return 1;
}

//Array(WindowTitleHeight, 3px, 3px, 3px)
// only name is checked, defines stay "raw"
int pui_ValueIsArray(const char *value)
{
    const char *p;

    if (!value) return 0;

    p = SkipSpace(value);

    if (strncmp(p, "Array", 5) != 0) return 0;

    p = SkipSpace(p + 5);

    return *p == '(';
}

//splits those raw elements from array
// into different values
int pui_ValueArray(const char *value, pui_Array *out)
{
    char args[PUI_ARGS_MAX];
    const char *p;
    const char *open;
    const char *end;
    const char *item;
    char *after;
    int fit;
    int count = 0;
    int level = 0;
    int quoted = 0;

    if (!value || !out) return 0;

    out->count = 0;

    //same limit the argument scanner uses
    if (strlen(value) >= PUI_ARGS_MAX) return 0;

    p = SkipSpace(value);

    if (strncmp(p, "Array", 5) != 0) return 0;

    open = SkipSpace(p + 5);
    if (*open != '(') return 0;

    //only reads docs
    fit = pui_ScanCall((char *)(open + 1), &after, args, sizeof(args));
    if (fit != 1) return 0;

    end = after - 1;
    if (end < open + 1) return 0;

    p = SkipSpace(after);
    if (*p) return 0;

    item = open + 1;

    //array with just spaces is just useless
    if (SkipSpace(item) == end) return 1;

    for (p = open + 1; p < end; p++)
    {
        if (*p == '"')
        {
            quoted = !quoted;
        }
        else if (!quoted)
        {
            if (*p == '(')
            {
                level++;
            }
            else if (*p == ')')
            {
                if (level == 0) return 0;

                level--;
            }
            else if (*p == ',' && level == 0)
            {
                const char *start = SkipSpace(item);
                const char *stop = p;

                while (stop > start && pui_IsSpace((unsigned char)stop[-1])) stop--;

                //empty elements r broken
                if (start == stop) return 0;
                if (count >= PUI_ARRAY_MAX) return 0;

                out->items[count].start = start;
                out->items[count].len = (int)(stop - start);
                count++;

                item = p + 1;
            }
        }
    }

    if (quoted || level != 0) return 0;

    //last element
    // (trailing comma leaves it empty)
    {
        const char *start = SkipSpace(item);
        const char *stop = end;

        while (stop > start && pui_IsSpace((unsigned char)stop[-1])) stop--;

        if (start == stop) return 0;
        if (count >= PUI_ARRAY_MAX) return 0;

        out->items[count].start = start;
        out->items[count].len = (int)(stop - start);
        count++;
    }

    out->count = count;

    return 1;
}

static int QuotedCopy(const char *text, size_t len, char *out, int max, int *outLen)
{
    int n = 0;

    if (len < 2 || text[0] != '"' || text[len - 1] != '"') return 0;

    for (size_t i = 1; i + 1 < len; i++)
    {
        char c = text[i];

        if (c == '\\' && i + 2 < len)
        {
            char next = text[i + 1];

            if (next == 'n')
            {
                c = '\n';
                i++;
            }
            else if (next == 'r')
            {
                c = '\r';
                i++;
            }
            else if (next == 't')
            {
                c = '\t';
                i++;
            }
            else if (next == '\\' || next == '"')
            {
                c = next;
                i++;
            }
        }

        if (n >= max - 1) return -1;

        out[n++] = c;
    }

    out[n] = '\0';
    *outLen = n;

    return 1;
}

int pui_ExpandArg(const char *arg, char *out, int max)
{
    if (!arg || !out || max <= 0) return 0;

    size_t len = strlen(arg);
    int outLen = 0;
    int quoted = QuotedCopy(arg, len, out, max, &outLen);

    if (quoted < 0) return 0;
    if (quoted > 0) return outLen;

    for (int depth = 0; ; depth++)
    {
        if (depth >= PUI_DEPTH_MAX)
        {
            printf("pui: define '%s' chained to strong\n", arg);
            return 0;
        }

        const char *def = pui_DefineGet(arg);

        if (!def) break;

        len = strlen(def);

        int defQuoted = QuotedCopy(def, len, out, max, &outLen);
        if (defQuoted < 0) return 0;
        if (defQuoted > 0) return outLen;

        arg = def;
    }

    if ((int)len >= max) return 0;

    strcpy(out, arg);

    return (int)len;
}

int pui_LookupName(const char *start, const char *end, char *name, int max)
{
    if (!start || !end || !name || max <= 0 || end < start) return 0;

    while (start < end && pui_IsSpace((unsigned char)*start)) start++;
    while (end > start && pui_IsSpace((unsigned char)end[-1])) end--;

    if (start == end) return 0;
    if ((size_t)(end - start) >= (size_t)max) return 0;

    memcpy(name, start, (size_t)(end - start));
    name[end - start] = '\0';

    return 1;
}

//render args are ownered by caller
int pui_ArgsValid(const pui_Args *args)
{
    if (!args) return 1;
    if (args->count == 0) return 1;
    if (!args->items) return 0;

    for (size_t i = 0; i < args->count; i++)
    {
        const char *name = args->items[i].name;
        const char *value = args->items[i].value;

        if (!name || !value) return 0;
        if (!name[0]) return 0;
        if (strlen(name) >= PUI_NAME_MAX) return 0;

        for (size_t j = 0; j < i; j++)
        {
            if (strcmp(args->items[j].name, name) == 0) return 0;
        }
    }

    return 1;
}

static const char *ArgsValue(const pui_Args *args, const char *name)
{
    if (!args || args->count == 0 || !args->items) return NULL;

    for (size_t i = 0; i < args->count; i++)
    {
        if (strcmp(args->items[i].name, name) == 0)
        {
            return args->items[i].value;
        }
    }

    return NULL;
}

//Window.title would be
// the title of the Window
static const char *ContextValue(const char *context, const char *name)
{
    pui_Context *c;
    size_t len;

    if (!context || !context[0] || !name) return NULL;

    len = strlen(context);

    if (strncmp(name, context, len) != 0) return NULL;
    if (name[len] != '.') return NULL;
    if (!name[len + 1]) return NULL;

    c = pui_ContextFind(context);
    if (!c) return NULL;

    return pui_ContextPropertyGet(c, name + len + 1);
}

const char *pui_Lookup(
    const pui_Args *args,
    const char *context,
    const pui_Var *vars,
    int varCount,
    const char *name
){
    char trimmed[PUI_NAME_MAX];
    const char *val;

    if (!name) return NULL;
    if (!pui_ArgsValid(args)) return NULL;

    if (!pui_LookupName(name, name + strlen(name), trimmed, sizeof(trimmed)))
    {
        return NULL;
    }

    name = trimmed;

    val = ArgsValue(args, name);
    if (val) return val;

    val = pui_Value(name);
    if (val) return val;

    //instance value / default copied
    if (vars)
    {
        for (int i = 0; i < varCount; i++)
        {
            if (strcmp(vars[i].name, name) == 0) return vars[i].value;
        }
    }

    //default context
    val = ContextValue(context, name);
    if (val) return val;

    //global fallback
    return pui_DefineGet(name);
}

int pui_ResolveLabel(
    const char *raw,
    const pui_Args *args,
    const char *context,
    const pui_Var *vars,
    int varCount,
    char *out,
    int max
){
    if (!raw || !out || max <= 0) return 0;

    const char *p = raw;
    const char *limit;
    const char *inner = NULL;
    const char *val;
    char name[PUI_NAME_MAX];

    while (*p == ' ' || *p == '\t') p++;

    limit = p + strlen(p);
    while (limit > p && pui_IsSpace((unsigned char)limit[-1])) limit--;

    //GetArg(name) or Bind(name) read from the live values
    if (limit - p >= 7 && !strncmp(p, "GetArg(", 7))
    {
        inner = p + 7;
    }
    else if (limit - p >= 5 && !strncmp(p, "Bind(", 5))
    {
        inner = p + 5;
    }

    if (inner)
    {
        if (limit <= inner || limit[-1] != ')') return 0;
        if (!pui_LookupName(inner, limit - 1, name, sizeof(name))) return 0;

        val = pui_Lookup(args, context, vars, varCount, name);

        if (!val) return 0;
        if ((int)strlen(val) >= max) return 0;

        strcpy(out, val);

        return (int)strlen(val);
    }

    //plain text or a define name
    val = pui_Value(p);
    if (val)
    {
        if ((int)strlen(val) >= max) return 0;

        strcpy(out, val);

        return (int)strlen(val);
    }

    return pui_ExpandArg(p, out, max);
}
