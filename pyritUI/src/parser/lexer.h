//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: lexer.h
//

#ifndef LEXER_H
#define LEXER_H 1

//the token stream doesnt know any comments
#define PUI_TOK_EOF        0
#define PUI_TOK_NAME       1 //command/bare identifier
#define PUI_TOK_STRING     2 //decoded quoted string
#define PUI_TOK_VALUE      3 //bare literal like 80px or 0xFF
#define PUI_TOK_LPAREN     4
#define PUI_TOK_RPAREN     5
#define PUI_TOK_LBRACE     6
#define PUI_TOK_RBRACE     7
#define PUI_TOK_COMMA      8
#define PUI_TOK_SEMI       9
#define PUI_TOK_NEWLINE   10
#define PUI_TOK_ERROR     11
#define PUI_TOK_DIRECTIVE 12 //@directive
#define PUI_TOK_ANGLE     13 //<include path>

typedef struct
{
    int type;
    const char *text;
    int len;
    int line;
    int column;
} pui_Token;

typedef struct
{
    const char *src;
    int len;
    int pos;
    int line;
    int column;

    //decoded strings point to this
    // until new token
    char *strbuf;
    int strcap;
    int failed;
    int directivePending;
} pui_Lexer;

void pui_LexerInit(pui_Lexer *lx, const char *src, int len);
void pui_LexerFree(pui_Lexer *lx);

int pui_LexerNext(pui_Lexer *lx, pui_Token *tok);

int pui_IsNameChar(int c);
int pui_IsSpace(int c);

#endif
