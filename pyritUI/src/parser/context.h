//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: context.h
//

#ifndef CONTEXT_H
#define CONTEXT_H 1

#include <pui.h>

#include "../cfg.h"
#include "node.h"

typedef struct pui_Property
{
    char *name; //local to property
    char *value;

    struct pui_Property *next;
} pui_Property;

typedef struct pui_Context
{
    char name[PUI_NAME_MAX]; //context name
    char scope[PUI_NAME_MAX]; //logical pui namespace

    //shared loaded definition
    // / owner runtime state
    int definition;
    const void *owner;

    pui_Node *root;
    pui_Property *properties;
    pui_Property *runtime;

    //runtime point to definition
    struct pui_Context *template;

    //definition
    int templateDefined;
    struct pui_Ast **templateBlock;
    int templateBlockCount;

    //auto id is fresh per runtime
    int nodes;

    //per runtime input stuff
    pui_Input input;
    pui_Node *hovered;
    pui_Node *pressed;
    int laidOut;

    struct pui_Context *next;
} pui_Context;

struct pui_Call;

pui_Context *pui_ContextFirst(void);
pui_Context *pui_ContextLast(void);
void pui_ContextSetList(pui_Context *first, pui_Context *last);
void pui_ContextFreeList(pui_Context *first);
pui_Context *pui_ContextDefinition(const char *name);
pui_Context *pui_ContextUse(const char *name);
pui_Context *pui_ContextRuntimeUse(const char *name, const void *owner);

int pui_ContextRuntimeRelease(const char *name, const void *owner);

void pui_ContextClear(void);

const char *pui_ContextPropertyGet(pui_Context *c, const char *name);
const char *pui_ContextPropertyFallbackGet(pui_Context *c, const char *name);
int pui_ContextPropertySet(pui_Context *c, const char *name, const char *value);
int pui_ContextPropertySetDefault(pui_Context *c, const char *name, const char *value);
int pui_ContextPropertyRemove(pui_Context *c, const char *name);

int pui_SetContext(struct pui_Call *call);

#endif
