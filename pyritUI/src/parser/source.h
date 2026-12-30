//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: source.h
//

#ifndef SOURCE_H
#define SOURCE_H 1

#include "../cfg.h"
#include "ast.h"

//one loaded file
// (owned by the document)
typedef struct pui_Source
{
    char *path;
    char *text;

    pui_Ast **statements;
    int statementCount;
    int active;

    struct pui_Source *next;
} pui_Source;

//a document owns every source/ast node
typedef struct pui_Document
{
    pui_Source *sources;
    int sourceCount;

    pui_Ast **statements;
    int statementCount;
} pui_Document;

pui_Document *pui_DocumentLoadFile(const char *path);
void pui_DocumentFree(pui_Document *doc);
void pui_DocumentRelease(void);
pui_Document *pui_DocumentCurrent(void);
void pui_DocumentSetCurrent(pui_Document *doc);
int pui_DocumentRootFile(char *out, int max);
void pui_DocumentSetRootFile(const char *path);

pui_Ast **pui_DocumentStatements(pui_Document *doc, int *count);

int pui_ResolveResourcePath(const char *spec, char *out, int max);
void pui_ResetResourceRoot(void);

#endif
