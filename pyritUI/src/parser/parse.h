//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: parse.h
//

#ifndef PARSE_H
#define PARSE_H 1

#include "ast.h"

//main file + includes
int pui_LoadFile(const char *path);
//one file
pui_Ast **pui_ParseSource(const char *file, const char *text, int *count);
int pui_ParseSourceText(
    const char *file,
    const char *text,
    pui_Ast ***out,
    int *count
);
pui_Ast *pui_ParseValueText(const char *file, const char *text);

#endif
