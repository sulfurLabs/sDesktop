//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: style.c
//

#include <stdio.h>
#include <string.h>

#include "style.h"
#include "../parser/lexer.h"
#include "../parser/parse.h"
#include "../parser/value.h"

static int Size(const char *args, pui_Size *out)
{
    char value[PUI_ARGS_MAX];

    if (!args) return 0;
    if (!pui_ExpandArg(args, value, sizeof(value))) return 0;

    return pui_ValueSize(value, out);
}

static int Value(const char *args, char *value, int max)
{
    if (!args) return 0;

    return pui_ExpandArg(args, value, max);
}

//read the next value till a coma comes
// 1 == value found
// 0 == end
// -1 == broken
//
static int PosNext(const char **args, char *value, int max)
{
    const char *p = *args;
    int len = 0;

    while (pui_IsSpace((unsigned char)*p)) p++;
    if (!*p)
    {
        *args = p;

        return 0;
    }

    while (*p && *p != ',')
    {
        if (len >= max - 1) return -1;

        value[len++] = *p++;
    }

    while (len > 0 && pui_IsSpace((unsigned char)value[len - 1])) len--;
    if (len == 0) return -1;

    value[len] = '\0';

    if (*p == ',') p++;

    *args = p;

    return 1;
}

//well its the container nameID
int pui_Name(const char *args, void *user)
{
    (void)user;

    return Value(args, pui_State()->name, sizeof(pui_State()->name));
}

int pui_Width(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();
    pui_Size size;

    if (!Size(args, &size)) return 0;

    s->w = size;
    s->wFill = size.unit == PUI_SIZE_FILL;

    return 1;
}
int pui_Height(const char *args, void *user)
{
    (void)user;

    return Size(args, &pui_State()->h);
}

//layout(column) and layout(row)
int pui_Layout(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();
    char value[PUI_ARGS_MAX];
    char name[PUI_NAME_MAX];

    if (
        !Value(args, value, sizeof(value))
    ) return 0;

    if (
        !pui_LookupName(value, value + strlen(value), name, sizeof(name))
    ) return 0;

    if (!strcmp(name, "column"))
    {
        s->layout = PUI_LAYOUT_COLUMN;
    }
    else if (!strcmp(name, "row"))
    {
        s->layout = PUI_LAYOUT_ROW;
    }
    else
    {
        printf("pui: (layout) unknown '%s'\n", name);

        return 0;
    }

    return 1;
}

//padding(top, right, bottom, left)
int pui_Padding(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();
    pui_Size values[4];
    const char *p = args;

    if (!args) return 0;

    for (int i = 0; i < 4; i++)
    {
        char raw[PUI_ARGS_MAX];
        char value[PUI_ARGS_MAX];
        int r = PosNext(&p, raw, sizeof(raw));

        if (r <= 0) return 0;
        if (!pui_ExpandArg(raw, value, sizeof(value))) return 0;
        if (!pui_ValueSize(value, &values[i])) return 0;
    }

    while (pui_IsSpace((unsigned char)*p)) p++;
    if (*p) return 0;

    s->paddingTop = values[0];
    s->paddingRight = values[1];
    s->paddingBottom = values[2];
    s->paddingLeft = values[3];

    return 1;
}

static int ParseColor(const char *who, const char *args, unsigned int *out, int *has)
{
    char value[PUI_ARGS_MAX];

    if (!Value(args, value, sizeof(value))) return 0;
    if (!pui_ValueColor(value, out))
    {
        printf("pui: (%s) cant draw '%s'\n", who, value);
        return 0;
    }

    *has = 1;

    return 1;
}

int pui_Bg(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();

    return ParseColor("bg", args, &s->color, &s->hasColor);
}

int pui_Fg(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();

    return ParseColor("fg", args, &s->fgColor, &s->hasFg);
}

int pui_Font(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();
    char value[PUI_PATH_MAX];

    if (!Value(args, value, sizeof(value))) return 0;
    if (!value[0]) return 0;

    snprintf(s->font, sizeof(s->font), "%s", value);
    s->hasFont = 1;

    return 1;
}

int pui_Anchor(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();
    char value[PUI_ARGS_MAX];

    if (!Value(args, value, sizeof(value))) return 0;

    s->anchorBottom = !strcmp(value, "bottom");

    return 1;
}

//align(left/center/right) or align(horizontal, vertical)
// a single center means center on both axes
int pui_Align(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();
    const char *p = args;
    char raw[PUI_ARGS_MAX];
    char token[PUI_ARGS_MAX];
    int alignH = PUI_ALIGN_START;
    int alignV = PUI_ALIGN_START;
    int count = 0;

    if (!args) return 0;

    for (;;)
    {
        int r = PosNext(&p, raw, sizeof(raw));

        if (r == 0) break;
        if (r < 0) return 0;
        if (++count > 2) return 0;
        if (!pui_ExpandArg(raw, token, sizeof(token))) return 0;

        //first horizontal then vertical
        if (count == 1)
        {
            if (!strcmp(token, "left"))
            {
                alignH = PUI_ALIGN_START;
            }
            else if (!strcmp(token, "center"))
            {
                alignH = PUI_ALIGN_CENTER;
            }
            else if (!strcmp(token, "right"))
            {
                alignH = PUI_ALIGN_END;
            }
            else
            {
                return 0;
            }
        }
        else
        {
            if (!strcmp(token, "top"))
            {
                alignV = PUI_ALIGN_START;
            }
            else if (!strcmp(token, "center"))
            {
                alignV = PUI_ALIGN_CENTER;
            }
            else if (!strcmp(token, "bottom"))
            {
                alignV = PUI_ALIGN_END;
            }
            else
            {
                return 0;
            }
        }
    }

    if (count == 0) return 0;

    //align(center) is both axes
    if (count == 1 && alignH == PUI_ALIGN_CENTER)
    {
        alignV = PUI_ALIGN_CENTER;
    }

    s->alignH = alignH;
    s->alignV = alignV;

    return 1;
}

//the positions have
//   top
//   bottom
//   left
//   right
//   center
// but can also be combined like
//   position(top, left) so its in the corner
// then we can use
//   position(30px, 30px)
// or
//   position(30%, 30%)
int pui_Position(const char *args, void *user)
{
    (void)user;

    pui_ParseState *s = pui_State();
    const char *p = args;
    pui_Pos x =
    {
        PUI_POS_START,
        0,
        0
    };
    pui_Pos y =
    {
        PUI_POS_START,
        0,
        0
    };

    int xSet = 0;
    int ySet = 0;
    int center = 0;
    int count = 0;
    char raw[PUI_ARGS_MAX];
    char token[PUI_ARGS_MAX];

    if (!args) return 0;

    for (;;)
    {
        int r = PosNext(&p, raw, sizeof(raw));

        if (r == 0) break;
        if (r < 0) return 0;
        if (++count > 2) return 0;
        if (!pui_ExpandArg(raw, token, sizeof(token))) return 0;

        if (!strcmp(token, "center"))
        {
            center = 1;
        }
        else if (!strcmp(token, "top"))
        {
            y.mode = PUI_POS_START;
            ySet = 1;
        }
        else if (!strcmp(token, "bottom"))
        {
            y.mode = PUI_POS_END;
            ySet = 1;
        }
        else if (!strcmp(token, "left"))
        {
            x.mode = PUI_POS_START;
            xSet = 1;
        }
        else if (!strcmp(token, "right"))
        {
            x.mode = PUI_POS_END;
            xSet = 1;
        }

        else
        {
            pui_Size size;

            if (!pui_ValueSize(token, &size)) return 0;
            if (size.unit == PUI_SIZE_FILL) return 0;

            //x is before y
            if (!xSet)
            {
                x.mode = PUI_POS_COORD;
                x.value = size.value;
                x.percent = size.unit == PUI_SIZE_PERCENT;

                xSet = 1;
            }
            else if (!ySet)
            {
                y.mode = PUI_POS_COORD;
                y.value = size.value;
                y.percent = size.unit == PUI_SIZE_PERCENT;

                ySet = 1;
            }

            else
            {
                return 0;
            }
        }
    }

    if (count == 0) return 0;

    //center just fills the axes
    if (center)
    {
        if (!xSet)
        {
            x.mode = PUI_POS_CENTER;
            x.value = 0;
            x.percent = 0;

            xSet = 1;
        }
        if (!ySet)
        {
            y.mode = PUI_POS_CENTER;
            y.value = 0;
            y.percent = 0;

            ySet = 1;
        }
    }

    if (xSet && !ySet && x.mode != PUI_POS_COORD)
    {
        y.mode = PUI_POS_CENTER;
        y.value = 0;
        y.percent = 0;

        ySet = 1;
    }
    if (ySet && !xSet && y.mode != PUI_POS_COORD)
    {
        x.mode = PUI_POS_CENTER;
        x.value = 0;
        x.percent = 0;

        xSet = 1;
    }

    s->positioned = 1;
    s->posX = x;
    s->posY = y;

    return 1;
}

//Style(...) is just args in extra call
// they run like normal pui text
int pui_Style(const char *args, void *user)
{
    (void)user;

    char buf[PUI_ARGS_MAX];

    return pui_DispatchArgs(args, buf, sizeof(buf));
}
