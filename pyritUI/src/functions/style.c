//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: style.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "style.h"
#include "../commands.h"
#include "../parser/node.h"
#include "../parser/value.h"

static pui_Value *Arg(pui_Call *call, int index)
{
    if (!call || index < 0 || index >= call->argCount) return NULL;

    return &call->args[index];
}
static int ArgString(pui_Call *call, int index, char *out, int max)
{
    pui_Value *v = Arg(call, index);

    if (!v) return 0;

    return pui_ValueString(v, out, max);
}
static int ArgSize(pui_Call *call, int index, pui_Size *out)
{
    pui_Value *v = Arg(call, index);

    if (!v) return 0;

    return pui_ValueSize(v, out);
}

//well its the container nameID
int pui_Name(pui_Call *call)
{
    if (!call || !call->element) return 0;

    return ArgString(
        call,
        0,
        call->element->name,
        sizeof(call->element->name)
    );
}

int pui_Width(pui_Call *call)
{
    pui_Size size;

    if (!call || !call->element) return 0;
    if (!ArgSize(call, 0, &size)) return 0;

    call->element->w = size;
    call->element->wFill = size.unit == PUI_SIZE_FILL;
    call->element->styleSet |= PUI_STYLE_WIDTH;

    return 1;
}

int pui_Height(pui_Call *call)
{
    pui_Size size;

    if (!call || !call->element) return 0;
    if (!ArgSize(call, 0, &size)) return 0;

    call->element->h = size;
    call->element->styleSet |= PUI_STYLE_HEIGHT;

    return 1;
}

//layout(column) and layout(row)
int pui_Layout(pui_Call *call)
{
    char value[PUI_NAME_MAX];

    if (!call || !call->element) return 0;
    if (!ArgString(call, 0, value, sizeof(value))) return 0;

    if (!strcmp(value, "column"))
    {
        call->element->layout = PUI_LAYOUT_COLUMN;
    }
    else if (!strcmp(value, "row"))
    {
        call->element->layout = PUI_LAYOUT_ROW;
    }
    else
    {
        printf("pui: (layout) unknown '%s'\n", value);

        return 0;
    }

    call->element->styleSet |= PUI_STYLE_LAYOUT;

    return 1;
}

//padding(top, right, bottom, left)
int pui_Padding(pui_Call *call)
{
    pui_Size values[4];

    if (!call || !call->element) return 0;
    if (call->argCount != 4) return 0;

    for (int i = 0; i < 4; i++)
    {
        if (!ArgSize(call, i, &values[i])) return 0;
    }

    call->element->paddingTop = values[0];
    call->element->paddingRight = values[1];
    call->element->paddingBottom = values[2];
    call->element->paddingLeft = values[3];
    call->element->styleSet |= PUI_STYLE_PADDING;

    return 1;
}

static int ParseColor(
    pui_Call *call,
    int index,
    const char *who,
    unsigned int *out,
    int *has
){
    pui_Value *v = Arg(call, index);

    if (!v) return 0;

    if (!pui_ValueColor(v, out))
    {
        char text[PUI_ARGS_MAX];

        if (pui_ValueText(v, text, sizeof(text)))
        {
            printf("pui: (%s) cant draw '%s'\n", who, text);
        }

        return 0;
    }

    *has = 1;

    return 1;
}

int pui_Bg(pui_Call *call)
{
    int ok;

    if (!call || !call->element) return 0;

    ok = ParseColor(
        call,
        0,
        "bg",
        &call->element->color,
        &call->element->hasColor
    );

    if (ok) call->element->styleSet |= PUI_STYLE_BG;

    return ok;
}

int pui_Fg(pui_Call *call)
{
    int ok;

    if (!call || !call->element) return 0;

    ok = ParseColor(
        call,
        0,
        "fg",
        &call->element->fgColor,
        &call->element->hasFg
    );

    if (ok) call->element->styleSet |= PUI_STYLE_FG;

    return ok;
}

int pui_Font(pui_Call *call)
{
    char value[PUI_PATH_MAX];

    if (!call || !call->element) return 0;
    if (!ArgString(call, 0, value, sizeof(value))) return 0;
    if (!value[0]) return 0;

    snprintf(
        call->element->font,
        sizeof(call->element->font),
        "%s",
        value
    );

    call->element->hasFont = 1;
    call->element->styleSet |= PUI_STYLE_FONT;

    return 1;
}

int pui_Anchor(pui_Call *call)
{
    char value[PUI_NAME_MAX];

    if (!call || !call->element) return 0;
    if (!ArgString(call, 0, value, sizeof(value))) return 0;

    call->element->anchorBottom = !strcmp(value, "bottom");
    call->element->styleSet |= PUI_STYLE_ANCHOR;

    return 1;
}

//align(left/center/right) or align(horizontal, vertical)
// a single center means center on both axes
int pui_Align(pui_Call *call)
{
    int alignH = PUI_ALIGN_START;
    int alignV = PUI_ALIGN_START;
    char value[PUI_NAME_MAX];
    int count;

    if (!call || !call->element) return 0;

    count = call->argCount;

    if (count < 1 || count > 2) return 0;
    if (!ArgString(call, 0, value, sizeof(value))) return 0;

    if (!strcmp(value, "left"))
    {
        alignH = PUI_ALIGN_START;
    }
    else if (!strcmp(value, "center"))
    {
        alignH = PUI_ALIGN_CENTER;
    }
    else if (!strcmp(value, "right"))
    {
        alignH = PUI_ALIGN_END;
    }
    else
    {
        return 0;
    }

    if (count == 2)
    {
        if (!ArgString(call, 1, value, sizeof(value))) return 0;

        if (!strcmp(value, "top"))
        {
            alignV = PUI_ALIGN_START;
        }
        else if (!strcmp(value, "center"))
        {
            alignV = PUI_ALIGN_CENTER;
        }
        else if (!strcmp(value, "bottom"))
        {
            alignV = PUI_ALIGN_END;
        }
        else
        {
            return 0;
        }
    }

    //if (count == 0) return 0;

    //align(center) is both axes
    if (count == 1 && alignH == PUI_ALIGN_CENTER)
    {
        alignV = PUI_ALIGN_CENTER;
    }

    call->element->alignH = alignH;
    call->element->alignV = alignV;
    call->element->styleSet |= PUI_STYLE_ALIGN;

    return 1;
}

//top(10px), bottom(5%), left(0px), right(12px)
// x then y
static int PosSide(const pui_Value *v, pui_Pos *out, int *axis)
{
    pui_Size size;

    if (!v || v->kind != PUI_VALUE_CALL) return 0;
    if (!v->text) return 0;

    if (
        strcmp(v->text, "top") != 0 &&
        strcmp(v->text, "bottom") != 0 &&
        strcmp(v->text, "left") != 0 &&
        strcmp(v->text, "right") != 0
    ) return 0;

    if (v->count != 1) return -1;
    if (!pui_ValueSize(v->items[0], &size)) return -1;

    //fill means nothing for an offset
    if (size.unit == PUI_SIZE_FILL) return -1;

    if (!strcmp(v->text, "top"))
    {
        out->mode = PUI_POS_COORD;
        *axis = 1;
    }
    else if (!strcmp(v->text, "bottom"))
    {
        out->mode = PUI_POS_END_OFFSET;
        *axis = 1;
    }
    else if (!strcmp(v->text, "left"))
    {
        out->mode = PUI_POS_COORD;
        *axis = 0;
    }
    else
    {
        out->mode = PUI_POS_END_OFFSET;
        *axis = 0;
    }

    out->value = size.value;
    out->percent = size.unit == PUI_SIZE_PERCENT;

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
// and the offset sides like
//   position(bottom(40px), left(0px))
int pui_Position(pui_Call *call)
{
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
    int xBare = 0;
    int yBare = 0;
    int center = 0;
    int axis = 0;
    char word[PUI_NAME_MAX];

    if (!call || !call->element) return 0;
    if (call->argCount < 1 || call->argCount > 2) return 0;

    for (int i = 0; i < call->argCount; i++)
    {
        pui_Value *v = &call->args[i];
        pui_Pos offset = { PUI_POS_START, 0, 0 };
        int side = PosSide(v, &offset, &axis);

        if (side < 0) return 0;
        // x then y
        if (side > 0)
        {
            //only one side per axis
            if (axis == 0)
            {
                if (xSet) return 0;

                x = offset;
                xSet = 1;
            }
            else
            {
                if (ySet) return 0;

                y = offset;
                ySet = 1;
            }

            continue;
        }

        if (!pui_ValueString(v, word, sizeof(word))) return 0;

        if (!strcmp(word, "center"))
        {
            center = 1;
        }
        else if (!strcmp(word, "top"))
        {
            if (ySet) return 0;

            y.mode = PUI_POS_START;
            ySet = 1;
            yBare = 1;
        }
        else if (!strcmp(word, "bottom"))
        {
            if (ySet) return 0;

            y.mode = PUI_POS_END;
            ySet = 1;
            yBare = 1;
        }
        else if (!strcmp(word, "left"))
        {
            if (xSet) return 0;

            x.mode = PUI_POS_START;
            xSet = 1;
            xBare = 1;
        }
        else if (!strcmp(word, "right"))
        {
            if (xSet) return 0;

            x.mode = PUI_POS_END;
            xSet = 1;
            xBare = 1;
        }

        else
        {
            pui_Size size;

            if (!pui_ValueSize(v, &size)) return 0;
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

    //if (count == 0) return 0;

    //center just fills the axes
    if (center)
    {
        if (!xSet)
        {
            x.mode = PUI_POS_CENTER;
            /*x.value = 0;
            x.percent = 0;*/

            xSet = 1;
        }
        if (!ySet)
        {
            y.mode = PUI_POS_CENTER;
            /*y.value = 0;
            y.percent = 0;*/

            ySet = 1;
        }
    }

    if (xSet && !ySet && xBare)
    {
        y.mode = PUI_POS_CENTER;
        /*y.value = 0;
        y.percent = 0;*/

        ySet = 1;
    }
    if (ySet && !xSet && yBare)
    {
        x.mode = PUI_POS_CENTER;
        /*x.value = 0;
        x.percent = 0;*/

        xSet = 1;
    }

    call->element->positioned = 1;
    call->element->posX = x;
    call->element->posY = y;
    call->element->styleSet |= PUI_STYLE_POSITION;

    return 1;
}

//Style(...) runs the property call on the element
int pui_Style(pui_Call *call)
{
    if (!call || !call->ast || !call->element) return 0;

    for (int i = 0; i < call->ast->argCount; i++)
    {
        if (!pui_Dispatch(call->exec, call->ast->args[i], call->element))
        {
            return 0;
        }
    }

    call->element->hasStyle = 1;

    return 1;
}

//stores only the props that were in StyleHover
int pui_StyleHover(pui_Call *call)
{
    pui_Element *hover;

    if (!call || !call->ast || !call->element) return 0;

    hover = calloc(1, sizeof(pui_Element));
    if (!hover) return 0;

    pui_ElementInit(hover);
    hover->styles = call->element->styles;
    hover->caps = call->element->caps;

    for (int i = 0; i < call->ast->argCount; i++)
    {
        if (!pui_Dispatch(call->exec, call->ast->args[i], hover))
        {
            pui_ElementFree(hover);
            free(hover);

            return 0;
        }
    }

    if (call->element->hover)
    {
        pui_ElementFree(call->element->hover);
        free(call->element->hover);
    }

    call->element->hover = hover;

    return 1;
}
