//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: context.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "context.h"
#include "value.h"
#include "source.h"
#include "exec.h"
#include "commands.h"
#include "lexer.h"

static pui_Context *contextsFirst;
static pui_Context *contextsLast;

//property names r local to their context
static int PropertyName(const char *name)
{
    size_t len;

    if (!name || !name[0]) return 0;

    len = strlen(name);
    if (len >= PUI_NAME_MAX) return 0;

    for (size_t i = 0; i < len; i++)
    {
        if (!pui_IsNameChar((unsigned char)name[i])) return 0;

        if (
            name[i] == '.' &&
            (i == 0 || i + 1 == len || name[i - 1] == '.')
        ) return 0;
    }

    return 1;
}

static pui_Property *FindProperty(pui_Property *list, const char *name)
{
    if (!name) return NULL;

    for (pui_Property *p = list; p; p = p->next)
    {
        if (strcmp(p->name, name) == 0) return p;
    }

    return NULL;
}

static void ClearProperties(pui_Property **list)
{
    pui_Property *p = *list;

    while (p)
    {
        pui_Property *next = p->next;

        free(p->name);
        free(p->value);
        free(p);

        p = next;
    }

    *list = NULL;
}

static int SetPropertyInList(
    pui_Property **list,
    const char *name,
    const char *value
){
    pui_Property *p = FindProperty(*list, name);

    //setting an existing property only replaces its value
    if (p)
    {
        if (strcmp(p->value, value) == 0) return 1;
        char *copy = strdup(value);

        if (!copy)
        {
            printf("pui: no memory for property '%s'\n", name);

            return 0;
        }

        free(p->value);
        p->value = copy;

        return 1;
    }

    p = malloc(sizeof(pui_Property));
    if (!p)
    {
        printf("pui: no memory for property '%s'\n", name);

        return 0;
    }

    memset(p, 0, sizeof(pui_Property));

    p->name = strdup(name);
    p->value = strdup(value);

    if (!p->name || !p->value)
    {
        printf("pui: no memory for property '%s'\n", name);

        free(p->name);
        free(p->value);
        free(p);

        return 0;
    }

    pui_Property **link = list;

    while (*link) link = &(*link)->next;

    *link = p;

    return 1;
}

const char *pui_ContextPropertyFallbackGet(pui_Context *c, const char *name);

const char *pui_ContextPropertyGet(pui_Context *c, const char *name)
{
    if (!c || !name) return NULL;

    pui_Property *p = FindProperty(c->runtime, name);
    if (p) return p->value;

    return pui_ContextPropertyFallbackGet(c, name);
}

const char *pui_ContextPropertyFallbackGet(pui_Context *c, const char *name)
{
    pui_Property *p;

    if (!c || !name) return NULL;

    /*p = FindProperty(c->runtime, name);
    if (p) return p->value;*/

    p = FindProperty(c->properties, name);
    if (p) return p->value;

    //runtime falls back to the definition defaults
    if (c->template)
    {
        p = FindProperty(c->template->properties, name);
        if (p) return p->value;
    }

    return NULL;
}

int pui_ContextPropertySet(pui_Context *c, const char *name, const char *value)
{
    if (!c || !value || !PropertyName(name)) return 0;

    return SetPropertyInList(&c->runtime, name, value);
}

int pui_ContextPropertySetDefault(pui_Context *c, const char *name, const char *value)
{
    if (!c || !value || !PropertyName(name)) return 0;

    return SetPropertyInList(&c->properties, name, value);
}

int pui_ContextPropertyRemove(pui_Context *c, const char *name)
{
    if (!c || !PropertyName(name)) return 0;

    pui_Property **link = &c->runtime;

    while (*link)
    {
        pui_Property *p = *link;

        if (strcmp(p->name, name) == 0)
        {
            *link = p->next;

            free(p->name);
            free(p->value);
            free(p);

            return 1;
        }

        link = &p->next;
    }

    return 1;
}

pui_Context *pui_ContextFirst(void)
{
    return contextsFirst;
}

pui_Context *pui_ContextLast(void)
{
    return contextsLast;
}

void pui_ContextSetList(pui_Context *first, pui_Context *last)
{
    contextsFirst = first;
    contextsLast = last;

    if (last) last->next = NULL;
}
void pui_ContextFreeList(pui_Context *first)
{
    pui_Context *c = first;

    while (c)
    {
        pui_Context *next = c->next;

        memset(&c->input, 0, sizeof(c->input));
        c->hovered = NULL;
        c->pressed = NULL;
        c->laidOut = 0;

        ClearProperties(&c->runtime);
        ClearProperties(&c->properties);
        pui_NodeFree(c->root);
        free(c);

        c = next;
    }
}
static void ContextAppend(pui_Context *c)
{
    if (contextsLast) contextsLast->next = c;
    else contextsFirst = c;

    contextsLast = c;
}

pui_Context *pui_ContextDefinition(const char *name)
{
    if (!name) return NULL;

    for (pui_Context *c = contextsFirst; c; c = c->next)
    {
        if (c->definition && strcmp(c->name, name) == 0) return c;
    }

    return NULL;
}

static pui_Context *ContextRuntimeFind(const char *name, const void *owner)
{
    if (!name || !owner) return NULL;

    for (pui_Context *c = contextsFirst; c; c = c->next)
    {
        if (c->definition) continue;
        if (c->owner != owner) continue;
        if (strcmp(c->name, name) == 0) return c;
    }

    return NULL;
}

pui_Context *pui_ContextUse(const char *name)
{
    pui_Context *c = pui_ContextDefinition(name);

    if (c) return c;

    if (!name || !name[0] || strlen(name) >= PUI_NAME_MAX) return NULL;

    c = malloc(sizeof(pui_Context));
    if (!c)
    {
        printf("pui: no memory for context '%s'\n", name);

        return NULL;
    }

    memset(c, 0, sizeof(pui_Context));
    snprintf(c->name, sizeof(c->name), "%s", name);
    snprintf(c->scope, sizeof(c->scope), "%s", name);
    c->definition = 1;

    //the root is just a holder and never rendered
    c->root = pui_NodeRoot();
    if (!c->root)
    {
        printf("pui: no memory for context '%s'\n", name);
        free(c);

        return NULL;
    }

    //the context name is the root of IDpath
    snprintf(c->root->id, sizeof(c->root->id), "%s", c->scope);
    c->root->explicitId = 1;

    ContextAppend(c);

    return c;
}

static int BuildRuntime(pui_Context *c, pui_Context *definition)
{
    pui_ExecContext exec;

    if (!c || !definition) return 0;

    pui_ExecContextInit(&exec);
    exec.context = c;
    exec.document = pui_DocumentCurrent();
    exec.parent = c->root;
    exec.last = c->root;
    exec.mode = PUI_EXEC_DEFERRED;

    //same shared ast as the loaded definition
    for (int i = 0; i < definition->templateBlockCount; i++)
    {
        if (!pui_Dispatch(&exec, definition->templateBlock[i], NULL))
        {
            return 0;
        }
    }

    c->laidOut = 0;

    return 1;
}

pui_Context *pui_ContextRuntimeUse(const char *name, const void *owner)
{
    pui_Context *c;
    pui_Context *definition;

    if (!name || !name[0] || !owner) return NULL;

    c = ContextRuntimeFind(name, owner);
    if (c) return c;

    definition = pui_ContextDefinition(name);
    if (!definition) return NULL;
    if (!definition->templateDefined) return NULL;

    c = calloc(1, sizeof(pui_Context));
    if (!c)
    {
        printf("pui: no memory for context runtime '%s'\n", name);

        return NULL;
    }

    snprintf(c->name, sizeof(c->name), "%s", definition->name);
    snprintf(c->scope, sizeof(c->scope), "%s", definition->scope);
    c->owner = owner;
    c->template = definition;

    c->root = pui_NodeRoot();
    if (!c->root)
    {
        free(c);

        return NULL;
    }

    snprintf(c->root->id, sizeof(c->root->id), "%s", c->scope);
    c->root->explicitId = 1;

    if (!BuildRuntime(c, definition))
    {
        ClearProperties(&c->runtime);
        ClearProperties(&c->properties);
        pui_NodeFree(c->root);
        free(c);

        return NULL;
    }

    ContextAppend(c);

    return c;
}

int pui_ContextRuntimeRelease(const char *name, const void *owner)
{
    pui_Context *c;
    pui_Context *prev = NULL;

    if (!name || !name[0] || !owner) return 0;

    c = ContextRuntimeFind(name, owner);
    if (!c) return pui_ContextDefinition(name) != NULL; //no runtime state

    if (contextsFirst == c)
    {
        contextsFirst = c->next;
        if (contextsLast == c) contextsLast = NULL;
    }
    else
    {
        for (prev = contextsFirst; prev; prev = prev->next)
        {
            if (prev->next == c) break;
        }

        if (!prev) return 0;

        prev->next = c->next;

        if (contextsLast == c) contextsLast = prev;
    }

    //drop all owner specific input states
    memset(&c->input, 0, sizeof(c->input));
    c->hovered = NULL;
    c->pressed = NULL;
    c->laidOut = 0;

    ClearProperties(&c->runtime);
    ClearProperties(&c->properties);
    pui_NodeFree(c->root);
    free(c);

    return 1;
}

void pui_ContextClear(void)
{
    pui_ContextFreeList(contextsFirst);

    contextsFirst = NULL;
    contextsLast = NULL;
}

//the context is the section to where to draw
int pui_SetContext(struct pui_Call *call)
{
    pui_Context *c;
    pui_ExecContext *e;
    char name[PUI_NAME_MAX];

    if (!call || !call->argCount) return 0;
    if (!pui_ValueString(&call->args[0], name, sizeof(name))) return 0;

    c = pui_ContextUse(name);
    if (!c) return 0;

    //keeps the block for owner runtime states
    if (call->ast && c->definition)
    {
        if (call->ast->blockCount > 0 || !c->templateDefined)
        {
            c->templateBlock = call->ast->block;
            c->templateBlockCount = call->ast->blockCount;
            c->templateDefined = 1;
        }
    }

    e = call->exec;
    if (!e) return 0;

    e->context = c;
    e->parent = c->root;
    e->last = c->root;
    c->nodes = 0; //auto id

    return 1;
}
