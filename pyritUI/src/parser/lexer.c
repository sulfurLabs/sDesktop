//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: lexer.c
//

#include <stdlib.h>
#include <string.h>

#include "lexer.h"

int pui_IsNameChar(int c)
{
    return
        (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '_' || c == '.'
    ;
}

int pui_IsSpace(int c)
{
    return
        c == ' '  ||
        c == '\t' ||
        c == '\n' ||
        c == '\r'
    ;
}

void pui_LexerInit(pui_Lexer *lx, const char *src, int len)
{
    memset(lx, 0, sizeof(pui_Lexer));

    lx->src = src;
    lx->len = len > 0 ? len : 0;
    lx->line = 1;
    lx->column = 1;
}

void pui_LexerFree(pui_Lexer *lx)
{
    if (!lx) return;

    free(lx->strbuf);

    lx->strbuf = NULL;
    lx->strcap = 0;
}

static int At(const pui_Lexer *lx, int off)
{
    int at = lx->pos + off;

    if (at < 0 || at >= lx->len) return -1;

    return (unsigned char)lx->src[at];
}

//only newlines move the line counter
// (everything else is a column)
static void Advance(pui_Lexer *lx)
{
    if (lx->pos >= lx->len) return;

    if (lx->src[lx->pos] == '\n')
    {
        lx->line++;
        lx->column = 1;
    }
    else
    {
        lx->column++;
    }

    lx->pos++;
}

static int GrowStr(pui_Lexer *lx, int used)
{
    if (used + 1 < lx->strcap) return 1;

    int next = lx->strcap ? lx->strcap * 2 : 64;
    char *grown = realloc(lx->strbuf, (size_t)next);

    if (!grown) return 0;

    lx->strbuf = grown;
    lx->strcap = next;

    return 1;
}

static void TokenAt(pui_Token *tok, int type, int line, int column)
{
    tok->type = type;
    tok->text = NULL;
    tok->len = 0;
    tok->line = line;
    tok->column = column;
}

static int BareChar(int c)
{
    if (c < 0) return 0;
    if (pui_IsSpace(c)) return 0;

    if (
        c == '(' || c == ')' ||
        c == '{' || c == '}' ||
        c == ',' || c == ';' ||
        c == '"'
    ) return 0;

    return 1;
}

static int ScanString(pui_Lexer *lx, pui_Token *tok, int line, int column)
{
    int used = 0;

    Advance(lx); //opening quote

    for (;;)
    {
        int c = At(lx, 0);

        if (c < 0 || c == '\n')
        {
            tok->type = PUI_TOK_ERROR;
            tok->text = "string not ended";
            tok->len = 0;
            tok->line = line;
            tok->column = column;

            return 0;
        }

        if (c == '"')
        {
            Advance(lx);
            break;
        }

        if (c == '\\')
        {
            int next = At(lx, 1);

            if (next < 0) c = '\\';
            else if (next == 'n') { c = '\n'; Advance(lx); }
            else if (next == 'r') { c = '\r'; Advance(lx); }
            else if (next == 't') { c = '\t'; Advance(lx); }
            else { c = next; Advance(lx); }
        }

        if (!GrowStr(lx, used))
        {
            tok->type = PUI_TOK_ERROR;
            tok->text = "no memory for a string";
            tok->len = 0;
            tok->line = line;
            tok->column = column;
            lx->failed = 1;

            return 0;
        }

        lx->strbuf[used++] = (char)c;
        Advance(lx);
    }

    if (!GrowStr(lx, used)) return 0;

    lx->strbuf[used] = '\0';

    tok->type = PUI_TOK_STRING;
    tok->text = lx->strbuf;
    tok->len = used;
    tok->line = line;
    tok->column = column;

    return 1;
}

static int ScanAnglePath(pui_Lexer *lx, pui_Token *tok, int line, int column)
{
    int used = 0;

    Advance(lx); //opening <

    for (;;)
    {
        int c = At(lx, 0);

        if (c < 0 || c == '\n')
        {
            tok->type = PUI_TOK_ERROR;
            tok->text = "include path not ended";
            tok->len = 0;
            tok->line = line;
            tok->column = column;

            return 0;
        }

        if (c == '>')
        {
            Advance(lx);
            break;
        }

        if (!GrowStr(lx, used))
        {
            tok->type = PUI_TOK_ERROR;
            tok->text = "no memory for an include path";
            tok->len = 0;
            tok->line = line;
            tok->column = column;
            lx->failed = 1;

            return 0;
        }

        lx->strbuf[used++] = (char)c;
        Advance(lx);
    }

    if (!GrowStr(lx, used))
    {
        tok->type = PUI_TOK_ERROR;
        tok->text = "no memory for an include path";
        tok->len = 0;
        tok->line = line;
        tok->column = column;
        lx->failed = 1;

        return 0;
    }

    lx->strbuf[used] = '\0';

    tok->type = PUI_TOK_ANGLE;
    tok->text = lx->strbuf;
    tok->len = used;
    tok->line = line;
    tok->column = column;

    return 1;
}

static int IsCommentStart(const pui_Lexer *lx)
{
    int a = At(lx, 0);
    int b = At(lx, 1);

    return a == '/' && (b == '/' || b == '*');
}

int pui_LexerNext(pui_Lexer *lx, pui_Token *tok)
{
    for (;;)
    {
        int c = At(lx, 0);

        if (c < 0)
        {
            TokenAt(tok, PUI_TOK_EOF, lx->line, lx->column);

            return 1;
        }
        if (c == ' ' || c == '\t' || c == '\r')
        {
            Advance(lx);

            continue;
        }
        if (c == '\n')
        {
            lx->directivePending = 0;
            TokenAt(tok, PUI_TOK_NEWLINE, lx->line, lx->column);
            Advance(lx);

            return 1;
        }

        if (c == '/' && At(lx, 1) == '/')
        {
            while (At(lx, 0) >= 0 && At(lx, 0) != '\n') Advance(lx);

            continue;
        }
        if (c == '/' && At(lx, 1) == '*')
        {
            Advance(lx);
            Advance(lx);

            while (At(lx, 0) >= 0)
            {
                if (At(lx, 0) == '*' && At(lx, 1) == '/')
                {
                    Advance(lx);
                    Advance(lx);

                    break;
                }

                Advance(lx);
            }

            continue;
        }

        int line = lx->line;
        int column = lx->column;

        if (lx->directivePending)
        {
            if (c == '<')
            {
                lx->directivePending = 0;
                ScanAnglePath(lx, tok, line, column);

                return 1;
            }
            if (c != '(') lx->directivePending = 0;
        }

        if (c == '(')
        {
            Advance(lx);
            TokenAt(tok, PUI_TOK_LPAREN, line, column);

            return 1;
        }
        if (c == ')')
        {
            Advance(lx);
            TokenAt(tok, PUI_TOK_RPAREN, line, column);

            return 1;
        }
        if (c == '{')
        {
            Advance(lx);
            TokenAt(tok, PUI_TOK_LBRACE, line, column);

            return 1;
        }
        if (c == '}')
        {
            Advance(lx);
            TokenAt(tok, PUI_TOK_RBRACE, line, column);

            return 1;
        }
        if (c == ',')
        {
            Advance(lx);
            TokenAt(tok, PUI_TOK_COMMA, line, column);

            return 1;
        }
        if (c == ';')
        {
            Advance(lx);
            TokenAt(tok, PUI_TOK_SEMI, line, column);

            return 1;
        }
        if (c == '"')
        {
            ScanString(lx, tok, line, column);

            return 1;
        }
        if (c == '@')
        {
            Advance(lx);

            int start = lx->pos;

            while (
                At(lx, 0) >= 0 &&
                pui_IsNameChar(At(lx, 0))
            ) Advance(lx);

            if (lx->pos == start)
            {
                tok->type = PUI_TOK_ERROR;
                tok->text = "directive needs a name";
                tok->len = 0;
                tok->line = line;
                tok->column = column;

                return 0;
            }

            tok->type = PUI_TOK_DIRECTIVE;
            tok->text = lx->src + start;
            tok->len = lx->pos - start;
            tok->line = line;
            tok->column = column;
            lx->directivePending = 1;

            return 1;
        }

        //runs till ; or comment or whatever
        int start = lx->pos;

        while (BareChar(At(lx, 0)) && !IsCommentStart(lx)) Advance(lx);

        if (lx->pos == start)
        {
            //unknown byte should be erased
            Advance(lx);
            tok->type = PUI_TOK_VALUE;
            tok->text = lx->src + start;
            tok->len = 1;
            tok->line = line;
            tok->column = column;

            return 1;
        }

        int len = lx->pos - start;
        int name = 1;

        if (lx->src[start] >= '0' && lx->src[start] <= '9') name = 0;

        for (int i = 0; i < len && name; i++)
        {
            if (!pui_IsNameChar((unsigned char)lx->src[start + i])) name = 0;
        }

        tok->type = name ? PUI_TOK_NAME : PUI_TOK_VALUE;
        tok->text = lx->src + start;
        tok->len = len;
        tok->line = line;
        tok->column = column;

        return 1;
    }
}
