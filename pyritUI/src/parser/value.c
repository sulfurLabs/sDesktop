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
#include "parse.h"
#include "lexer.h"

typedef struct
{
    char name[PUI_NAME_MAX];

    pui_Ast **exprs;
    int exprCount;

    pui_Ast **block;
    int blockCount;
} pui_DefineEntry;

static pui_DefineEntry defines[PUI_DEFINES_MAX];
static int defineCount;

static pui_DefineEntry *DefineFind(const char *name)
{
    if (!name) return NULL;

    for (int i = 0; i < defineCount; i++)
    {
        if (strcmp(defines[i].name, name) == 0) return &defines[i];
    }

    return NULL;
}

void pui_ValueInit(pui_Value *v)
{
    if (!v) return;

    memset(v, 0, sizeof(pui_Value));
    v->kind = PUI_VALUE_NONE;
}

void pui_ValueFree(pui_Value *v)
{
    if (!v) return;

    free(v->text);
    free(v->unit);

    for (int i = 0; i < v->count; i++)
    {
        if (v->items[i])
        {
            pui_ValueFree(v->items[i]);
            free(v->items[i]);
        }
    }

    free(v->items);

    memset(v, 0, sizeof(pui_Value));
    v->kind = PUI_VALUE_NONE;
}

static int ValueTextDup(pui_Value *v, const char *text)
{
    if (!text) text = "";

    v->text = strdup(text);

    return v->text != NULL;
}

static int ValueUnitDup(pui_Value *v, const char *unit)
{
    if (!unit || !unit[0]) return 1;

    v->unit = strdup(unit);

    return v->unit != NULL;
}

static int ValueAdd(pui_Value *v, pui_Value *item)
{
    pui_Value **grown = realloc(
        v->items,
        (size_t)(v->count + 1) * sizeof(pui_Value *)
    );

    if (!grown) return 0;

    v->items = grown;
    v->items[v->count] = item;
    v->count++;

    return 1;
}

static int HexDigit(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;

    return -1;
}

//parses 0x... or digits with %/px
static int NumberText(const char *text, pui_Value *out)
{
    const char *p = text;
    long value = 0;
    int digits = 0;
    int hex = 0;

    if (!text || !text[0]) return 0;

    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
    {
        hex = 1;
        p += 2;

        while (HexDigit((unsigned char)*p) >= 0)
        {
            long digit = HexDigit((unsigned char)*p);

            if (value > (LONG_MAX - digit) / 16) return 0;

            value = value * 16 + digit;
            p++;
            digits++;
        }

        if (!digits) return 0;
        if (*p) return 0;

        out->kind = PUI_VALUE_NUMBER;
        out->number = value;
        out->isHex = 1;

        return ValueTextDup(out, text);
    }

    while (*p >= '0' && *p <= '9')
    {
        long digit = (long)(*p - '0');

        if (value > (LONG_MAX - digit) / 10) return 0;

        value = value * 10 + digit;
        p++;
        digits++;
    }

    if (!digits) return 0;

    const char *unit = "";

    if (*p == '%')
    {
        unit = "%";
        p++;
    }
    else if (p[0] == 'p' && p[1] == 'x')
    {
        unit = "px";
        p += 2;
    }

    if (*p) return 0;

    out->kind = PUI_VALUE_NUMBER;
    out->number = value;

    return ValueUnitDup(out, unit);
}

static int ResolveText(pui_Resolve *r, const char *text, pui_Value *out);

static int ResolveDefine(pui_Resolve *r, pui_DefineEntry *def, pui_Value *out)
{
    if (!r || !def || !out) return 0;

    for (int i = 0; i < r->nameCount; i++)
    {
        if (strcmp(r->names[i], def->name) == 0)
        {
            printf("pui: define '%s' is circular\n", def->name);

            return 0;
        }
    }

    if (r->nameCount >= PUI_DEPTH_MAX)
    {
        printf("pui: define '%s' chained too strong\n", def->name);

        return 0;
    }

    r->names[r->nameCount++] = def->name;

    if (def->blockCount > 0)
    {
        out->kind = PUI_VALUE_ARRAY;

        for (int i = 0; i < def->blockCount; i++)
        {
            pui_Ast *item = def->block[i];
            pui_Value *v = malloc(sizeof(pui_Value));

            if (!v) break;

            pui_ValueInit(v);

            if (item->kind == PUI_AST_ATOM)
            {
                if (!ResolveText(r, item->text, v))
                {
                    pui_ValueFree(v);
                    free(v);

                    continue;
                }
            }
            else if (
                item->kind == PUI_AST_CALL &&
                item->argCount == 0 &&
                item->blockCount == 0 &&
                !item->parenthesized
            ){
                if (!ResolveText(r, item->text, v))
                {
                    pui_ValueFree(v);
                    free(v);

                    continue;
                }
            }
            else if (!pui_ValueResolve(r, item, v))
            {
                pui_ValueFree(v);
                free(v);

                continue;
            }

            if (!ValueAdd(out, v))
            {
                pui_ValueFree(v);
                free(v);

                break;
            }
        }

        r->nameCount--;

        return 1;
    }

    if (def->exprCount == 1)
    {
        int ok = pui_ValueResolve(r, def->exprs[0], out);

        r->nameCount--;

        return ok;
    }

    if (def->exprCount > 0)
    {
        out->kind = PUI_VALUE_ARRAY;

        for (int i = 0; i < def->exprCount; i++)
        {
            pui_Value *v = malloc(sizeof(pui_Value));

            if (!v) break;

            pui_ValueInit(v);

            if (!pui_ValueResolve(r, def->exprs[i], v))
            {
                pui_ValueFree(v);
                free(v);

                continue;
            }

            if (!ValueAdd(out, v))
            {
                pui_ValueFree(v);
                free(v);

                break;
            }
        }

        r->nameCount--;

        return 1;
    }

    r->nameCount--;

    return 0;
}

static const char *ContextProperty(
    const pui_Resolve *r,
    const char *name
){
    pui_Context *c;
    const char *context;
    size_t len;

    if (!r || !name) return NULL;

    context = r->context;

    if (!context || !context[0]) return NULL;

    len = strlen(context);

    if (strncmp(name, context, len) != 0) return NULL;
    if (name[len] != '.') return NULL;
    if (!name[len + 1]) return NULL;

    //instances read their own runtime arguments
    c = r->owner ? r->owner : pui_ContextDefinition(context);
    if (!c) return NULL;

    return pui_ContextPropertyGet(c, name + len + 1);
}

static int ResolveText(pui_Resolve *r, const char *text, pui_Value *out)
{
    if (!text) return 0;

    if (NumberText(text, out)) return 1;

    if (!strcmp(text, "true") || !strcmp(text, "false"))
    {
        out->kind = PUI_VALUE_BOOL;
        out->boolean = !strcmp(text, "true");

        return 1;
    }

    //runtime properties over global defines
    if (r && r->context)
    {
        const char *prop = ContextProperty(r, text);

        if (prop)
        {
            out->kind = PUI_VALUE_STRING;

            return ValueTextDup(out, prop);
        }
    }

    pui_DefineEntry *def = DefineFind(text);

    if (def)
    {
        if (ResolveDefine(r, def, out)) return 1;

        pui_ValueFree(out);
    }

    //unknown name is text
    out->kind = PUI_VALUE_STRING;

    return ValueTextDup(out, text);
}

void pui_ResolveInit(pui_Resolve *r, const char *context)
{
    if (!r) return;

    memset(r, 0, sizeof(pui_Resolve));
    r->context = context;
}

void pui_ResolveInitContext(pui_Resolve *r, pui_Context *context)
{
    if (!r) return;

    memset(r, 0, sizeof(pui_Resolve));
    r->context = context ? context->scope : NULL;
    r->owner = context;
}

int pui_ValueResolve(pui_Resolve *r, const pui_Ast *ast, pui_Value *out)
{
    if (!ast || !out) return 0;

    if (ast->kind == PUI_AST_STRING)
    {
        out->kind = PUI_VALUE_STRING;

        return ValueTextDup(out, ast->text);
    }
    if (ast->kind == PUI_AST_ATOM)
    {
        return ResolveText(r, ast->text, out);
    }
    if (ast->kind != PUI_AST_CALL) return 0;

    if (!strcmp(ast->text, "Array"))
    {
        out->kind = PUI_VALUE_ARRAY;

        for (int i = 0; i < ast->argCount; i++)
        {
            pui_Value *v = malloc(sizeof(pui_Value));

            if (!v) break;

            pui_ValueInit(v);

            if (!pui_ValueResolve(r, ast->args[i], v))
            {
                pui_ValueFree(v);
                free(v);

                continue;
            }
            if (!ValueAdd(out, v))
            {
                pui_ValueFree(v);
                free(v);

                break;
            }
        }

        return 1;
    }

    //GetArg/Bind read the live context value
    if (
        (!strcmp(ast->text, "GetArg")  ||
        !strcmp(ast->text, "Bind")) &&
        ast->argCount == 1
    ){
        const pui_Ast *arg = ast->args[0];
        const char *name = NULL;
        char trimmed[PUI_NAME_MAX];

        if (arg->kind == PUI_AST_ATOM || arg->kind == PUI_AST_STRING)
        {
            name = arg->text;
        }

        if (!name) return 0;
        if (!pui_IsNameText(name)) return 0;
        if (strlen(name) >= sizeof(trimmed)) return 0;

        strcpy(trimmed, name);

        return ResolveText(r, trimmed, out);
    }

    out->kind = PUI_VALUE_CALL;

    if (!ValueTextDup(out, ast->text)) return 0;

    for (int i = 0; i < ast->argCount; i++)
    {
        pui_Value *v = malloc(sizeof(pui_Value));

        if (!v) break;

        pui_ValueInit(v);

        if (!pui_ValueResolve(r, ast->args[i], v))
        {
            pui_ValueFree(v);
            free(v);

            continue;
        }

        if (!ValueAdd(out, v))
        {
            pui_ValueFree(v);
            free(v);

            break;
        }
    }

    return 1;
}

int pui_ValueResolveName(const char *context, const char *name, pui_Value *out)
{
    pui_Resolve r;
    char trimmed[PUI_NAME_MAX];

    if (!name || !out) return 0;
    if (!pui_IsNameText(name)) return 0;
    if (strlen(name) >= sizeof(trimmed)) return 0;

    strcpy(trimmed, name);

    pui_ValueInit(out);
    pui_ResolveInit(&r, context);

    return ResolveText(&r, trimmed, out);
}

int pui_ValueParseText(const char *text, pui_Value *out)
{
    pui_Ast *ast;
    pui_Resolve r;
    int ok;

    if (!text || !out) return 0;

    pui_ValueInit(out);

    ast = pui_ParseValueText("<property>", text);
    if (!ast) return 0;

    pui_ResolveInit(&r, NULL);
    ok = pui_ValueResolve(&r, ast, out);

    pui_AstFree(ast);

    return ok;
}

static int TextAdd(char *out, int max, int *used, const char *text)
{
    if (!text) text = "";

    int len = (int)strlen(text);

    if (*used + len >= max) return 0;

    memcpy(out + *used, text, (size_t)len);
    *used += len;
    out[*used] = '\0';

    return 1;
}

static int TextQuote(const char *text, char *out, int max, int *used)
{
    if (!TextAdd(out, max, used, "\"")) return 0;

    if (text)
    {
        for (const char *p = text; *p; p++)
        {
            const char *esc = NULL;

            if (*p == '\\') esc = "\\\\";
            else if (*p == '"') esc = "\\\"";
            else if (*p == '\n') esc = "\\n";
            else if (*p == '\r') esc = "\\r";
            else if (*p == '\t') esc = "\\t";

            if (esc)
            {
                if (!TextAdd(out, max, used, esc)) return 0;
            }
            else
            {
                char one[2] = { *p, '\0' };

                if (!TextAdd(out, max, used, one)) return 0;
            }
        }
    }

    return TextAdd(out, max, used, "\"");
}

static int TextWrite(
    const pui_Value *v,
    char *out,
    int max,
    int *used,
    int nested
){
    char tmp[64];

    if (!v) return TextAdd(out, max, used, "");

    switch (v->kind)
    {
        case PUI_VALUE_STRING:
        case PUI_VALUE_IDENT:
            if (nested) return TextQuote(v->text, out, max, used);

            return TextAdd(out, max, used, v->text);

        case PUI_VALUE_BOOL:
            return TextAdd(out, max, used, v->boolean ? "true" : "false");

        case PUI_VALUE_NUMBER:
            if (v->isHex && v->text)
            {
                return TextAdd(out, max, used, v->text);
            }

            snprintf(
                tmp,
                sizeof(tmp),
                "%ld%s",
                v->number,
                v->unit ? v->unit : ""
            );

            return TextAdd(out, max, used, tmp);

        case PUI_VALUE_ARRAY:
            if (!TextAdd(out, max, used, "Array(")) return 0;

            for (int i = 0; i < v->count; i++)
            {
                if (i > 0 && !TextAdd(out, max, used, ", ")) return 0;
                if (!TextWrite(v->items[i], out, max, used, 1)) return 0;
            }

            return TextAdd(out, max, used, ")");

        case PUI_VALUE_CALL:
            if (!TextAdd(out, max, used, v->text ? v->text : "")) return 0;
            if (!TextAdd(out, max, used, "(")) return 0;

            for (int i = 0; i < v->count; i++)
            {
                if (i > 0 && !TextAdd(out, max, used, ", ")) return 0;
                if (!TextWrite(v->items[i], out, max, used, 1)) return 0;
            }

            return TextAdd(out, max, used, ")");

        default:
            return TextAdd(out, max, used, "");
    }
}

int pui_ValueText(const pui_Value *v, char *out, int max)
{
    int used = 0;

    if (!out || max <= 0) return 0;

    out[0] = '\0';

    if (!TextWrite(v, out, max, &used, 0)) return 0;

    return 1;
}

int pui_ValueString(const pui_Value *v, char *out, int max)
{
    if (!v || !out || max <= 0) return 0;

    if (
        v->kind == PUI_VALUE_STRING ||
        v->kind == PUI_VALUE_IDENT
    ){
        if (!v->text) return 0;
        if ((int)strlen(v->text) >= max) return 0;

        strcpy(out, v->text);

        return 1;
    }

    return pui_ValueText(v, out, max);
}

int pui_ValueNumber(const pui_Value *v, long *out)
{
    if (!v || !out) return 0;

    if (v->kind == PUI_VALUE_NUMBER)
    {
        *out = v->number;

        return 1;
    }

    if (v->kind == PUI_VALUE_STRING || v->kind == PUI_VALUE_IDENT)
    {
        pui_Value tmp;

        pui_ValueInit(&tmp);

        if (!NumberText(v->text, &tmp))
        {
            pui_ValueFree(&tmp);

            return 0;
        }

        *out = tmp.number;
        pui_ValueFree(&tmp);

        return 1;
    }

    return 0;
}

int pui_ValueBool(const pui_Value *v, int *out)
{
    if (!v || !out) return 0;

    if (v->kind == PUI_VALUE_BOOL)
    {
        *out = v->boolean;

        return 1;
    }
    if (v->kind == PUI_VALUE_NUMBER)
    {
        *out = v->number != 0;

        return 1;
    }

    return 0;
}

int pui_ValueSize(const pui_Value *v, pui_Size *out)
{
    if (!v || !out) return 0;

    if (v->kind == PUI_VALUE_STRING || v->kind == PUI_VALUE_IDENT)
    {
        if (v->text && !strcmp(v->text, "fill"))
        {
            out->unit = PUI_SIZE_FILL;
            out->value = 0;

            return 1;
        }

        pui_Value tmp;

        pui_ValueInit(&tmp);

        if (!NumberText(v->text, &tmp))
        {
            pui_ValueFree(&tmp);

            return 0;
        }

        int ok = pui_ValueSize(&tmp, out);

        pui_ValueFree(&tmp);

        return ok;
    }

    if (v->kind != PUI_VALUE_NUMBER) return 0;

    if (v->unit && !strcmp(v->unit, "%"))
    {
        out->unit = PUI_SIZE_PERCENT;
    }
    else if (!v->unit || !v->unit[0] || !strcmp(v->unit, "px"))
    {
        out->unit = PUI_SIZE_PX;
    }
    else
    {
        return 0;
    }

    out->value = (int)v->number;

    return 1;
}

static int ColorNumber(const pui_Value *v, unsigned int *out)
{
    if (!v || v->kind != PUI_VALUE_NUMBER) return 0;

    if (v->isHex)
    {
        unsigned long raw = (unsigned long)v->number;
        int digits = v->text ? (int)strlen(v->text) - 2 : 0;

        if (digits == 6)
        {
            *out = 0xFF000000u | ((unsigned int)raw & 0xFFFFFFu);

            return 1;
        }
        if (digits == 8)
        {
            *out = (unsigned int)raw;

            return 1;
        }

        return 0;
    }

    if (v->unit && v->unit[0]) return 0;
    if (v->number < 0 || v->number > 255) return 0;

    *out =
        255u << 24 |
        (unsigned int)v->number << 16 |
        (unsigned int)v->number << 8 |
        (unsigned int)v->number
    ;

    return 1;
}

int pui_ValueColor(const pui_Value *v, unsigned int *out)
{
    if (!v || !out) return 0;

    if (v->kind == PUI_VALUE_CALL)
    {
        int want = 0;

        if (v->text && !strcmp(v->text, "argb")) want = 4;
        else if (v->text && !strcmp(v->text, "rgb")) want = 3;
        else return 0;

        if (v->count != want) return 0;

        unsigned int slots[4];
        long n;

        for (int i = 0; i < want; i++)
        {
            if (!pui_ValueNumber(v->items[i], &n)) return 0;
            if (n < 0 || n > 255) return 0;

            slots[i] = (unsigned int)n;
        }

        unsigned int a = 255;
        unsigned int r = slots[0];
        unsigned int g = slots[1];
        unsigned int b = slots[2];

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

    if (v->kind == PUI_VALUE_STRING || v->kind == PUI_VALUE_IDENT)
    {
        pui_Value tmp;

        pui_ValueInit(&tmp);

        if (NumberText(v->text, &tmp))
        {
            int ok = ColorNumber(&tmp, out);

            pui_ValueFree(&tmp);

            return ok;
        }

        pui_ValueFree(&tmp);
    }

    return ColorNumber(v, out);
}

int pui_ValueIsArray(const pui_Value *v)
{
    return v && v->kind == PUI_VALUE_ARRAY;
}

int pui_ValueArray(const pui_Value *v, pui_Array *out)
{
    if (!v || !out) return 0;

    out->count = 0;

    if (v->kind != PUI_VALUE_ARRAY) return 0;

    for (int i = 0; i < v->count && i < PUI_ARRAY_MAX; i++)
    {
        out->items[out->count++] = v->items[i];
    }

    return 1;
}

int pui_ValueIsWord(const pui_Value *v, const char *word)
{
    if (!v || !word) return 0;

    if (v->kind != PUI_VALUE_STRING && v->kind != PUI_VALUE_IDENT) return 0;
    if (!v->text) return 0;

    return strcmp(v->text, word) == 0;
}

int pui_DefineSet(
    const char *name,
    pui_Ast **exprs,
    int exprCount,
    pui_Ast **block,
    int blockCount
){
    pui_DefineEntry *d;

    if (!name || !name[0]) return 0;
    if (strlen(name) >= PUI_NAME_MAX) return 0;
    if (DefineFind(name)) return 1; //redefines r ignored
    if (defineCount >= PUI_DEFINES_MAX) return 0;
    if ((!exprs || exprCount <= 0) && (!block || blockCount <= 0)) return 0;

    d = &defines[defineCount];

    memset(d, 0, sizeof(pui_DefineEntry));
    snprintf(d->name, sizeof(d->name), "%s", name);

    d->exprs = exprs;
    d->exprCount = exprCount;
    d->block = block;
    d->blockCount = blockCount;

    defineCount++;

    return 1;
}

int pui_DefineExists(const char *name)
{
    return DefineFind(name) != NULL;
}

int pui_DefineString(const char *name, char *out, int max)
{
    pui_Value v;

    if (!out || max <= 0) return 0;

    out[0] = '\0';

    if (!pui_DefineExists(name)) return 0;
    if (!pui_ValueResolveName(NULL, name, &v)) return 0;

    int ok = pui_ValueString(&v, out, max);

    pui_ValueFree(&v);

    return ok;
}

void pui_DefineClear(void)
{
    //only clearing the table cuz the ast nodes r owned by document
    memset(defines, 0, sizeof(defines));
    defineCount = 0;
}

void pui_DefineSave(pui_DefineSnapshot *snapshot)
{
    if (!snapshot) return;

    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->count = defineCount;

    for (int i = 0; i < defineCount; i++)
    {
        snprintf(
            snapshot->names[i],
            sizeof(snapshot->names[i]),
            "%s",
            defines[i].name
        );

        snapshot->exprs[i] = defines[i].exprs;
        snapshot->exprCount[i] = defines[i].exprCount;
        snapshot->block[i] = defines[i].block;
        snapshot->blockCount[i] = defines[i].blockCount;
    }
}

void pui_DefineRestore(const pui_DefineSnapshot *snapshot)
{
    if (!snapshot) return;

    memset(defines, 0, sizeof(defines));
    defineCount = 0;

    for (
        int i = 0;
        i < snapshot->count && i < PUI_DEFINES_MAX;
        i++
    ) {
        snprintf(
            defines[i].name,
            sizeof(defines[i].name),
            "%s",
            snapshot->names[i]
        );

        defines[i].exprs = snapshot->exprs[i];
        defines[i].exprCount = snapshot->exprCount[i];
        defines[i].block = snapshot->block[i];
        defines[i].blockCount = snapshot->blockCount[i];
    }

    defineCount = snapshot->count;

    if (defineCount > PUI_DEFINES_MAX) defineCount = PUI_DEFINES_MAX;
}

void pui_DefineDiag(void)
{
    printf("pui: %d defines\n", defineCount);

    for (int i = 0; i < defineCount; i++)
    {
        pui_Value v;
        char text[PUI_ARGS_MAX];

        if (!pui_ValueResolveName(NULL, defines[i].name, &v))
        {
            printf("pui: define %s = <broken>\n", defines[i].name);

            continue;
        }
        if (pui_ValueText(&v, text, sizeof(text)))
        {
            printf("pui: define %s = %s\n", defines[i].name, text);
        }

        pui_ValueFree(&v);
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

static int LookupLabel(
    pui_Context *context,
    const char *name,
    char *out,
    int max
) {
    pui_Resolve r;
    const char *prop;

    pui_ResolveInitContext(&r, context);
    prop = ContextProperty(&r, name);

    if (prop)
    {
        if ((int)strlen(prop) >= max) return 0;

        strcpy(out, prop);

        return 1;
    }

    //e.g missing GetArg target doesnt draw
    if (!pui_DefineExists(name)) return 0;

    return pui_DefineString(name, out, max);
}

int pui_ResolveLabel(
    const pui_Ast *expr,
    pui_Context *context,
    char *out,
    int max
){
    if (!expr || !out || max <= 0) return 0;

    out[0] = '\0';

    //GetArg/Bind stay live till render time
    if (
        expr->kind == PUI_AST_CALL &&
        (!strcmp(expr->text, "GetArg")  ||
        !strcmp(expr->text, "Bind")) &&
        expr->argCount == 1
    ){
        const pui_Ast *arg = expr->args[0];

        if (!arg->text || !pui_IsNameText(arg->text)) return 0;
        if (strlen(arg->text) >= PUI_NAME_MAX) return 0;

        return LookupLabel(context, arg->text, out, max);
    }

    pui_Resolve r;
    pui_Value v;

    pui_ValueInit(&v);
    pui_ResolveInitContext(&r, context);

    if (!pui_ValueResolve(&r, expr, &v)) return 0;

    int ok = pui_ValueString(&v, out, max);

    pui_ValueFree(&v);

    return ok;
}
