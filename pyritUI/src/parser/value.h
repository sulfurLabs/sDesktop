//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: value.h
//

#ifndef VALUE_H
#define VALUE_H 1

#include <pui.h>

#include "../cfg.h"
#include "ast.h"
#include "node.h"

//everything a pui argument can be resolved to
#define PUI_VALUE_NONE   0
#define PUI_VALUE_STRING 1
#define PUI_VALUE_IDENT  2
#define PUI_VALUE_NUMBER 3
#define PUI_VALUE_BOOL   4
#define PUI_VALUE_CALL   5
#define PUI_VALUE_ARRAY  6

typedef struct pui_Value
{
    int kind;

    char *text;
    char *unit; //numeric units ("px", "%")
    long number;
    int isHex;
    int boolean;

    struct pui_Value **items; //call args or array elements
    int count;
} pui_Value;

typedef struct
{
    int count;
    const pui_Value *items[PUI_ARRAY_MAX];
} pui_Array;

typedef struct pui_Resolve
{
    const char *context;
    int depth;
    const char *names[PUI_DEPTH_MAX];
    int nameCount;
} pui_Resolve;

void pui_ValueInit(pui_Value *v);
void pui_ValueFree(pui_Value *v);

void pui_ResolveInit(pui_Resolve *r, const char *context);
int pui_ValueResolve(pui_Resolve *r, const pui_Ast *ast, pui_Value *out);
int pui_ValueResolveName(const char *context, const char *name, pui_Value *out);
int pui_ValueParseText(const char *text, pui_Value *out);

int pui_ValueString(const pui_Value *v, char *out, int max);
int pui_ValueText(const pui_Value *v, char *out, int max);
int pui_ValueNumber(const pui_Value *v, long *out);
int pui_ValueBool(const pui_Value *v, int *out);
int pui_ValueSize(const pui_Value *v, pui_Size *out);
int pui_ValueColor(const pui_Value *v, unsigned int *out);
int pui_ValueIsArray(const pui_Value *v);
int pui_ValueArray(const pui_Value *v, pui_Array *out);
int pui_ValueIsWord(const pui_Value *v, const char *word);

int pui_DefineSet(
    const char *name,
    pui_Ast **exprs,
    int exprCount,
    pui_Ast **block,
    int blockCount
);
int pui_DefineExists(const char *name);
int pui_DefineString(const char *name, char *out, int max);

void pui_DefineClear(void);
void pui_DefineDiag(void);
int pui_DefineCount(void);
const char *pui_DefineName(int index);

int pui_ResolveLabel(
    const pui_Ast *expr,
    const char *context,
    char *out,
    int max
);

#endif
