//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: source.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "source.h"
#include "parse.h"
#include "../commands.h"

#define PUI_SOURCE_RELATIVE 0
#define PUI_SOURCE_SYSTEM   1
#define PUI_SOURCE_PACKAGE  2

static pui_Document *current;
static char rootFile[PUI_PATH_MAX];

static int NormalizePath(const char *in, char *out, int max)
{
    const char *comp[PUI_PATH_MAX];
    int compLen[PUI_PATH_MAX];
    int count;
    int absolute;
    int pos;
    const char *p;
    size_t n;

    if (!in || !out || max < 2) return 0;

    out[0] = '\0';

    if (!in[0]) return 0;

    n = strlen(in);
    if (n >= PUI_PATH_MAX || n >= (size_t)max) return -1;

    absolute = in[0] == '/';
    count = 0;
    p = in;

    while (*p)
    {
        const char *start;
        int len;

        while (*p == '/') p++;
        if (!*p) break;

        start = p;
        while (*p && *p != '/') p++;

        len = (int)(p - start);

        if (len == 1 && start[0] == '.') continue;

        if (len == 2 && start[0] == '.' && start[1] == '.')
        {
            if (count > 0)
            {
                const char *top = comp[count - 1];
                int topLen = compLen[count - 1];

                if (!(topLen == 2 && top[0] == '.' && top[1] == '.'))
                {
                    count--;
                    continue;
                }
            }

            if (absolute) continue;
        }

        if (count >= PUI_PATH_MAX) return -1;

        comp[count] = start;
        compLen[count] = len;
        count++;
    }

    if (count == 0)
    {
        if (!absolute) return 0;

        out[0] = '/';
        out[1] = '\0';

        return 1;
    }

    pos = 0;

    if (absolute)
    {
        if (pos + 1 >= max) return -1;

        out[pos++] = '/';
    }

    for (int i = 0; i < count; i++)
    {
        if (i > 0)
        {
            if (pos + 1 >= max) return -1;

            out[pos++] = '/';
        }

        if (compLen[i] < 0 || pos + compLen[i] >= max) return -1;

        memcpy(out + pos, comp[i], (size_t)compLen[i]);
        pos += compLen[i];
    }

    out[pos] = '\0';

    return 1;
}

static int ResolvePath(const char *baseFile, const char *spec, char *out, int max)
{
    char joined[PUI_PATH_MAX];
    const char *slash;
    size_t speclen;
    size_t dirlen;

    if (!out || max < 2) return 0;

    out[0] = '\0';

    if (!spec || !spec[0]) return 0;

    speclen = strlen(spec);
    if (speclen >= PUI_PATH_MAX || speclen >= (size_t)max) return -1;

    if (spec[0] == '/' || !baseFile || !baseFile[0])
    {
        return NormalizePath(spec, out, max);
    }

    slash = strrchr(baseFile, '/');
    if (!slash) return NormalizePath(spec, out, max);

    if (slash == baseFile)
    {
        if (1 + speclen >= PUI_PATH_MAX) return -1;

        joined[0] = '/';
        memcpy(joined + 1, spec, speclen + 1);

        return NormalizePath(joined, out, max);
    }

    dirlen = (size_t)(slash - baseFile);
    if (dirlen >= PUI_PATH_MAX) return -1;
    if (dirlen + 1 + speclen >= PUI_PATH_MAX) return -1;

    memcpy(joined, baseFile, dirlen);
    joined[dirlen] = '/';
    memcpy(joined + dirlen + 1, spec, speclen + 1);

    return NormalizePath(joined, out, max);
}

static int ResolveSystemPath(const char *spec, char *out, int max)
{
    char joined[PUI_PATH_MAX];
    const char *root = PUI_SYSTEM_RESOURCE_DIR;
    size_t rootLen;
    size_t specLen;
    size_t pos;

    if (!out || max < 2) return 0;

    out[0] = '\0';

    if (!spec || !spec[0]) return 0;
    if (!root || !root[0]) return 0;

    rootLen = strlen(root);
    specLen = strlen(spec);

    if (rootLen >= PUI_PATH_MAX) return -1;
    if (specLen >= PUI_PATH_MAX) return -1;
    if (specLen >= (size_t)max) return -1;

    memcpy(joined, root, rootLen);
    pos = rootLen;

    if (joined[pos - 1] != '/')
    {
        if (pos + 1 >= PUI_PATH_MAX) return -1;

        joined[pos++] = '/';
    }

    if (pos + specLen >= PUI_PATH_MAX) return -1;

    memcpy(joined + pos, spec, specLen + 1);

    return NormalizePath(joined, out, max);
}

static int ValidPackageName(const char *name)
{
    size_t len;

    if (!name || !name[0]) return 0;

    len = strlen(name);
    if (len >= PUI_NAME_MAX) return 0;
    if (name[0] >= '0' && name[0] <= '9') return 0;
    if (!pui_IsNameText(name)) return 0;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return 0;

    return 1;
}

static int ResolvePackagePath(const char *name, char *out, int max)
{
    char spec[PUI_PATH_MAX];
    int n;

    if (!ValidPackageName(name)) return 0;

    n = snprintf(spec, sizeof(spec), "libp/%s.px", name);
    if (n < 0 || n >= (int)sizeof(spec)) return -1;

    return ResolveSystemPath(spec, out, max);
}

static int DirectiveRole(const pui_Ast *ast)
{
    pui_Cmd *cmd;

    if (!ast || ast->kind != PUI_AST_CALL) return PUI_CMD_ROLE_NONE;
    if (!ast->directive) return PUI_CMD_ROLE_NONE;

    cmd = pui_Find(ast->text);
    if (!cmd) return PUI_CMD_ROLE_NONE;

    return cmd->role;
}

static int LoadText(const char *path, char **out)
{
    FILE *f = fopen(path, "rb");
    long size;
    char *text;
    size_t got;

    if (!f) return 0;

    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size < 0)
    {
        fclose(f);

        return 0;
    }

    text = malloc((size_t)size + 1);
    if (!text)
    {
        printf("pui: no memory for '%s'\n", path);

        fclose(f);

        return 0;
    }

    got = fread(text, 1, (size_t)size, f);

    fclose(f);

    text[got] = '\0';
    *out = text;

    return 1;
}

static pui_Source *SourceFind(pui_Document *doc, const char *path)
{
    if (!doc || !path) return NULL;

    for (pui_Source *s = doc->sources; s; s = s->next)
    {
        if (strcmp(s->path, path) == 0) return s;
    }

    return NULL;
}

static pui_Source *SourceLoad(
    pui_Document *doc,
    const char *baseFile,
    const char *spec,
    int system,
    int *isNew
){
    char target[PUI_PATH_MAX];
    pui_Source *s;
    char *text;
    int ok;

    if (isNew) *isNew = 0;

    if (!doc || !spec || !spec[0]) return NULL;

    if (system == PUI_SOURCE_PACKAGE) ok = ResolvePackagePath(spec, target, PUI_PATH_MAX);
    else if (system == PUI_SOURCE_SYSTEM) ok = ResolveSystemPath(spec, target, PUI_PATH_MAX);
    else ok = ResolvePath(baseFile, spec, target, PUI_PATH_MAX);

    if (ok <= 0)
    {
        printf(
            "pui: %s '%s'\n",
            ok < 0 ? "path too long" : "bad path",
            spec
        );

        return NULL;
    }

    s = SourceFind(doc, target);
    if (s) return s;

    if (doc->sourceCount >= PUI_INCLUDES_MAX)
    {
        printf(
            "pui: too many includes, '%s' not loaded (max %d)\n",
            target,
            PUI_INCLUDES_MAX
        );

        return NULL;
    }

    if (!LoadText(target, &text))
    {
        printf("pui: cannot open '%s'\n", target);

        return NULL;
    }

    s = calloc(1, sizeof(pui_Source));
    if (!s)
    {
        printf("pui: no memory for '%s'\n", target);

        free(text);

        return NULL;
    }

    s->path = strdup(target);
    s->text = text;

    if (!s->path)
    {
        free(s->path);
        free(s->text);
        free(s);

        return NULL;
    }

    if (
        !pui_ParseSourceText(
            s->path,
            s->text,
            &s->statements,
            &s->statementCount
        )
    ) {
        printf("pui: failed to parse '%s'\n", s->path);

        free(s->path);
        free(s->text);
        free(s);

        return NULL;
    }

    if (doc->sources)
    {
        pui_Source *last = doc->sources;

        while (last->next) last = last->next;

        last->next = s;
    }
    else
    {
        doc->sources = s;
    }

    doc->sourceCount++;

    if (isNew) *isNew = 1;

    return s;
}

static int ListAdd(pui_Ast ***list, int *count, pui_Ast *ast)
{
    pui_Ast **grown = realloc(
        *list,
        (size_t)(*count + 1) * sizeof(pui_Ast *)
    );

    if (!grown) return 0;

    *list = grown;
    (*list)[*count] = ast;
    (*count)++;

    return 1;
}

static int ImportSpec(const pui_Ast *ast, const char **spec, int *system)
{
    const pui_Ast *arg;

    *spec = NULL;
    *system = 0;

    if (!ast || ast->argCount < 1) return 0;

    arg = ast->args[0];

    if (arg->kind == PUI_AST_STRING)
    {
        *spec = arg->text;

        return 1;
    }
    if (arg->kind == PUI_AST_ANGLE)
    {
        *spec = arg->text;
        *system = PUI_SOURCE_SYSTEM;

        return 1;
    }

    return 0;
}

static int PackageSpec(const pui_Ast *ast, const char **spec)
{
    const pui_Ast *arg;

    *spec = NULL;

    if (!ast || ast->argCount != 1 || ast->blockCount > 0) return 0;

    arg = ast->args[0];

    if (arg->kind != PUI_AST_ATOM || !arg->text || !arg->text[0]) return 0;

    *spec = arg->text;

    return 1;
}

static int ExpandList(
    pui_Document *doc,
    pui_Ast **list,
    int count,
    int depth,
    pui_Source **chain,
    int chainCount,
    pui_Ast ***out,
    int *outCount
);

static int ExpandImports(
    pui_Document *doc,
    pui_Ast *ast,
    int role,
    int depth,
    pui_Source **chain,
    int chainCount,
    pui_Ast ***out,
    int *outCount
){
    const char *spec;
    int system;
    int package;
    pui_Source *source;
    int isNew;
    int childDepth;

    package = role == PUI_CMD_ROLE_IMPORT;

    if (package)
    {
        if (!PackageSpec(ast, &spec) || !ValidPackageName(spec))
        {
            printf(
                "pui: %s:%d: Import needs a valid unquoted package name\n",
                ast->file ? ast->file : "",
                ast->line
            );

            return 0;
        }

        system = PUI_SOURCE_PACKAGE;
    }
    else if (!ImportSpec(ast, &spec, &system) || !spec || !spec[0])
    {
        printf(
            "pui: %s:%d: Include needs a quoted or <...> file\n",
            ast->file ? ast->file : "",
            ast->line
        );

        return 0;
    }

    childDepth = depth + 1;

    if (childDepth >= PUI_DEPTH_MAX)
    {
        printf(
            "pui: %s:%d: include '%s' nested too deep (max %d)\n",
            ast->file ? ast->file : "",
            ast->line,
            spec,
            PUI_DEPTH_MAX
        );

        return 0;
    }

    source = SourceLoad(doc, ast->file, spec, system, &isNew);

    if (!source) return 0;

    if (source->active)
    {
        printf(
            "pui: %s:%d: circular dependency '%s'\n",
            ast->file ? ast->file : "",
            ast->line,
            source->path
        );

        printf("pui: dependency chain:");

        for (int i = 0; i < chainCount; i++)
        {
            printf(" %s ->", chain[i] ? chain[i]->path : "?");
        }

        printf(" %s\n", source->path);

        return 0;
    }

    if (isNew)
    {
        if (chainCount >= PUI_INCLUDES_MAX + 1)
        {
            printf(
                "pui: %s:%d: include '%s' nested too deep (max %d)\n",
                ast->file ? ast->file : "",
                ast->line,
                spec,
                PUI_INCLUDES_MAX
            );

            return 0;
        }

        source->active = 1;
        chain[chainCount] = source;

        if (
            !ExpandList(
                doc,
                source->statements,
                source->statementCount,
                childDepth,
                chain,
                chainCount + 1,
                out,
                outCount
            )
        ){
            source->active = 0;

            return 0;
        }

        source->active = 0;

        free(source->statements);
        source->statements = NULL;
        source->statementCount = 0;
    }

    return 1;
}

static int ExpandList(
    pui_Document *doc,
    pui_Ast **list,
    int count,
    int depth,
    pui_Source **chain,
    int chainCount,
    pui_Ast ***out,
    int *outCount
){
    for (int i = 0; i < count; i++)
    {
        pui_Ast *ast = list[i];
        int role;

        if (!ast) continue;

        //takes ownership fro mthe source list
        list[i] = NULL;

        role = DirectiveRole(ast);

        if (role == PUI_CMD_ROLE_INCLUDE || role == PUI_CMD_ROLE_IMPORT)
        {
            int ok = ExpandImports(
                doc,
                ast,
                role,
                depth,
                chain,
                chainCount,
                out,
                outCount
            );

            pui_AstFree(ast);

            if (!ok) return 0;

            continue;
        }

        if (ast->blockCount > 0)
        {
            pui_Ast **block = ast->block;
            int blockCount = ast->blockCount;
            pui_Ast **expanded = NULL;
            int expandedCount = 0;

            ast->block = NULL;
            ast->blockCount = 0;

            if (
                !ExpandList(
                    doc,
                    block,
                    blockCount,
                    depth,
                    chain,
                    chainCount,
                    &expanded,
                    &expandedCount
                )
            ){
                pui_AstListFree(block, blockCount);
                pui_AstListFree(expanded, expandedCount);
                pui_AstFree(ast);

                return 0;
            }

            free(block);

            ast->block = expanded;
            ast->blockCount = expandedCount;
        }

        if (!ListAdd(out, outCount, ast))
        {
            pui_AstFree(ast);

            return 0;
        }
    }

    return 1;
}

pui_Document *pui_DocumentLoadFile(const char *path)
{
    pui_Document *doc;
    pui_Source *root;
    pui_Source *chain[PUI_INCLUDES_MAX + 1];
    int isNew;

    if (!path) return NULL;

    doc = calloc(1, sizeof(pui_Document));
    if (!doc) return NULL;

    root = SourceLoad(doc, NULL, path, PUI_SOURCE_RELATIVE, &isNew);

    if (!root)
    {
        pui_DocumentFree(doc);

        return NULL;
    }

    root->active = 1;
    chain[0] = root;

    if (
        !ExpandList(
            doc,
            root->statements,
            root->statementCount,
            0,
            chain,
            1,
            &doc->statements,
            &doc->statementCount
        )
    ) {
        pui_DocumentFree(doc);

        return NULL;
    }

    root->active = 0;

    free(root->statements);
    root->statements = NULL;
    root->statementCount = 0;

    return doc;
}

void pui_DocumentFree(pui_Document *doc)
{
    //pui_Document *doc = current;

    if (!doc) return;

    pui_AstListFree(doc->statements, doc->statementCount);

    pui_Source *s = doc->sources;

    while (s)
    {
        pui_Source *next = s->next;

        if (s->statements) pui_AstListFree(s->statements, s->statementCount);

        free(s->path);
        free(s->text);
        free(s);

        s = next;
    }

    if (current == doc) current = NULL;

    free(doc);
}

void pui_DocumentRelease(void)
{
    pui_Document *doc = current;

    if (!doc) return;

    pui_DocumentFree(doc);
}

pui_Document *pui_DocumentCurrent(void)
{
    return current;
}

void pui_DocumentSetCurrent(pui_Document *doc)
{
    current = doc;
}

int pui_DocumentRootFile(char *out, int max)
{
    size_t len;

    if (!out || max <= 0) return 0;

    out[0] = '\0';

    len = strlen(rootFile);
    if (len >= (size_t)max) return 0;

    memcpy(out, rootFile, len + 1);

    return 1;
}
void pui_DocumentSetRootFile(const char *path)
{
    rootFile[0] = '\0';

    if (!path) return;

    if (NormalizePath(path, rootFile, PUI_PATH_MAX) <= 0)
    {
        rootFile[0] = '\0';
    }
}

pui_Ast **pui_DocumentStatements(pui_Document *doc, int *count)
{
    if (count) *count = doc ? doc->statementCount : 0;

    return doc ? doc->statements : NULL;
}

int pui_ResolveResourcePath(const char *spec, char *out, int max)
{
    return ResolvePath(rootFile, spec, out, max);
}

void pui_ResetResourceRoot(void)
{
    rootFile[0] = '\0';
}
