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
#include "source.h"
#include "context.h"
#include "value.h"
#include "commands.h"
#include "../text/font.h"

typedef struct
{
    const char *file;
    pui_Lexer lx;
    pui_Token tok;
    int failed;
} pui_Parser;

static pui_Ast *ParseStatement(pui_Parser *p, int depth);

static void PNext(pui_Parser *p)
{
    pui_LexerNext(&p->lx, &p->tok);
}

static void PError(pui_Parser *p, const char *what)
{
    printf(
        "pui: %s:%d:%d: %s\n",
        p->file ? p->file : "",
        p->tok.line,
        p->tok.column,
        what
    );
}

static char *TokText(const pui_Token *tok)
{
    char *text;

    if (!tok) return NULL;

    text = malloc((size_t)tok->len + 1);
    if (!text) return NULL;

    if (tok->text && tok->len > 0)
    {
        memcpy(text, tok->text, (size_t)tok->len);
    }

    text[tok->len] = '\0';

    return text;
}

static int SkipToken(pui_Parser *p)
{
    return
        p->tok.type == PUI_TOK_NEWLINE ||
        p->tok.type == PUI_TOK_COMMA ||
        p->tok.type == PUI_TOK_SEMI
    ;
}

static void SkipSeparators(pui_Parser *p)
{
    while (SkipToken(p)) PNext(p);
}

static pui_Ast *ParseExpr(pui_Parser *p, int depth)
{
    int line = p->tok.line;
    int column = p->tok.column;

    if (depth >= PUI_SCAN_MAX)
    {
        PError(p, "nested too deep");

        return NULL;
    }
    if (p->tok.type == PUI_TOK_STRING)
    {
        pui_Ast *ast = pui_AstNew(
            PUI_AST_STRING,
            p->tok.text,
            p->file,
            line,
            column
        );

        PNext(p);

        return ast;
    }
    if (p->tok.type == PUI_TOK_VALUE)
    {
        char *text = TokText(&p->tok);
        pui_Ast *ast;

        if (!text) return NULL;

        ast = pui_AstNew(PUI_AST_ATOM, text, p->file, line, column);

        free(text);
        PNext(p);

        return ast;
    }

    if (p->tok.type != PUI_TOK_NAME) return NULL;

    {
        char *name = TokText(&p->tok);
        pui_Ast *ast;

        if (!name) return NULL;

        PNext(p);

        if (p->tok.type != PUI_TOK_LPAREN)
        {
            ast = pui_AstNew(PUI_AST_ATOM, name, p->file, line, column);
            free(name);

            return ast;
        }

        ast = pui_AstNew(PUI_AST_CALL, name, p->file, line, column);

        free(name);

        if (!ast) return NULL;

        ast->parenthesized = 1;

        //the ( is eaten by the caller loop below
        PNext(p);

        while (1)
        {
            SkipSeparators(p);

            if (p->tok.type == PUI_TOK_RPAREN)
            {
                PNext(p);

                break;
            }
            if (p->tok.type == PUI_TOK_EOF)
            {
                PError(p, "missing ')'");

                break;
            }

            pui_Ast *arg = ParseExpr(p, depth + 1);

            if (!arg)
            {
                PError(p, "broken argument");
                PNext(p);

                continue;
            }

            if (!pui_AstAddArg(ast, arg)) pui_AstFree(arg);
        }

        //the nested call needs to carry blocks in the e.g. OnClick
        if (p->tok.type == PUI_TOK_LBRACE)
        {
            PNext(p);

            while (1)
            {
                SkipSeparators(p);

                if (p->tok.type == PUI_TOK_RBRACE)
                {
                    PNext(p);

                    break;
                }
                if (p->tok.type == PUI_TOK_EOF)
                {
                    PError(p, "missing '}'");

                    break;
                }

                pui_Ast *stmt = ParseStatement(p, depth + 1);

                if (!stmt)
                {
                    PNext(p);

                    continue;
                }

                if (!pui_AstAddBlock(ast, stmt)) pui_AstFree(stmt);
            }
        }

        return ast;
    }
}

static pui_Ast *ParseStatement(pui_Parser *p, int depth)
{
    int line = p->tok.line;
    int column = p->tok.column;

    if (p->tok.type == PUI_TOK_STRING)
    {
        pui_Ast *ast = pui_AstNew(
            PUI_AST_STRING,
            p->tok.text,
            p->file,
            line,
            column
        );

        PNext(p);

        return ast;
    }
    if (p->tok.type == PUI_TOK_VALUE)
    {
        char *text = TokText(&p->tok);
        pui_Ast *ast;

        if (!text) return NULL;

        ast = pui_AstNew(PUI_AST_ATOM, text, p->file, line, column);

        free(text);
        PNext(p);

        return ast;
    }
    if (p->tok.type != PUI_TOK_NAME) return NULL;

    T: {
        char *name = TokText(&p->tok);
        pui_Ast *call;
        int argCount = 0;

        if (!name) return NULL;

        PNext(p);

        call = pui_AstNew(PUI_AST_CALL, name, p->file, line, column);

        free(name);

        if (!call) return NULL;

        if (p->tok.type == PUI_TOK_LPAREN)
        {
            call->parenthesized = 1;
            PNext(p);

            while (1)
            {
                SkipSeparators(p);

                if (p->tok.type == PUI_TOK_RPAREN)
                {
                    PNext(p);

                    break;
                }
                if (p->tok.type == PUI_TOK_EOF)
                {
                    PError(p, "missing ')'");

                    break;
                }

                pui_Ast *arg = ParseExpr(p, depth + 1);

                if (!arg)
                {
                    PError(p, "broken argument");
                    PNext(p);

                    continue;
                }

                if (!pui_AstAddArg(call, arg)) pui_AstFree(arg);
                argCount++;
            }
        }
        else
        {
            //bare args
            // like Define name value or Import "file"
            while (
                p->tok.type != PUI_TOK_NEWLINE &&
                p->tok.type != PUI_TOK_LBRACE &&
                p->tok.type != PUI_TOK_RBRACE &&
                p->tok.type != PUI_TOK_EOF &&
                p->tok.type != PUI_TOK_RPAREN &&
                p->tok.type != PUI_TOK_COMMA &&
                p->tok.type != PUI_TOK_SEMI
            ){
                pui_Ast *arg = ParseExpr(p, depth + 1);

                if (!arg)
                {
                    PError(p, "broken argument");
                    PNext(p);

                    break;
                }

                if (!pui_AstAddArg(call, arg)) pui_AstFree(arg);
                argCount++;
            }
        }

        SkipSeparators(p);

        if (p->tok.type == PUI_TOK_LBRACE)
        {
            PNext(p);

            while (1)
            {
                SkipSeparators(p);

                if (p->tok.type == PUI_TOK_RBRACE)
                {
                    PNext(p);

                    break;
                }

                if (p->tok.type == PUI_TOK_EOF)
                {
                    PError(p, "missing '}'");

                    break;
                }

                pui_Ast *stmt = ParseStatement(p, depth + 1);

                if (!stmt)
                {
                    PNext(p);

                    continue;
                }

                if (!pui_AstAddBlock(call, stmt)) pui_AstFree(stmt);
            }

            // root /
            //if (absolute) continue;
        }

        //a bare name with nothing around it is just an "atom"
        if (
            !call->parenthesized &&
            argCount == 0 &&
            call->blockCount == 0
        ){
            pui_Ast *atom = pui_AstNew(
                PUI_AST_ATOM,
                call->text,
                call->file,
                call->line,
                call->column
            );

            pui_AstFree(call);

            return atom;
        }

        return call;
    }
}

pui_Ast **pui_ParseSource(const char *file, const char *text, int *count)
{
    pui_Parser p;
    pui_Ast **list = NULL;
    int used = 0;

    if (count) *count = 0;
    if (!text) return NULL;

    p.file = file;
    p.failed = 0;

    pui_LexerInit(&p.lx, text, (int)strlen(text));
    PNext(&p);

    while (1)
    {
        SkipSeparators(&p);

        if (p.tok.type == PUI_TOK_EOF) break;

        pui_Ast *stmt = ParseStatement(&p, 0);

        if (!stmt)
        {
            PError(&p, "unexpected token");
            PNext(&p);

            continue;
        }

        pui_Ast **grown = realloc(
            list,
            (size_t)(used + 1) * sizeof(pui_Ast *)
        );

        if (!grown)
        {
            pui_AstFree(stmt);

            break;
        }

        list = grown;
        list[used++] = stmt;
    }

    pui_LexerFree(&p.lx);

    if (count) *count = used;

    return list;
}

pui_Ast *pui_ParseValueText(const char *file, const char *text)
{
    pui_Parser p;
    pui_Ast *ast;

    if (!text) return NULL;

    p.file = file;
    p.failed = 0;

    pui_LexerInit(&p.lx, text, (int)strlen(text));
    PNext(&p);

    SkipSeparators(&p);

    ast = ParseExpr(&p, 0);

    pui_LexerFree(&p.lx);

    return ast;
}

int pui_LoadFile(const char *path)
{
    pui_Document *doc;
    pui_Ast **statements;
    pui_ExecContext exec;
    int count;

    if (!path) return 0;

    pui_FontClear();
    pui_ContextClear();
    pui_DefineClear();
    pui_DocumentRelease();
    pui_ResetResourceRoot();

    doc = pui_DocumentLoadFile(path);

    if (!doc) return 0;

    statements = pui_DocumentStatements(doc, &count);

    pui_ExecContextInit(&exec);

    exec.document = doc;

    for (int i = 0; i < count; i++)
    {
        pui_Dispatch(&exec, statements[i], NULL);
    }

    return 1;
}
