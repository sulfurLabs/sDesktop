//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: pui.h
//

#ifndef PYRITUI_H
#define PYRITUI_H 1

#include <stddef.h>
#include <stdint.h>

#ifndef PUI_ARGS_MAX
#define PUI_ARGS_MAX 1024
#endif

#ifndef PUI_DAMAGE_MAX
    #define PUI_DAMAGE_MAX 16
#endif

//typedef int (*pui_Function)(const char *args, void *user);

typedef struct
{
    uint32_t *fp;
    int w, h;
    int stride;

    //damage region in target pixels
    // set it to the target size for a full redraw
    int dx, dy, dw, dh;
} pui_Target;

//input comes from the app
#define PUI_INPUT_POINTER_MOVE 1
#define PUI_INPUT_POINTER_BUTTON 2

#define PUI_INPUT_BUTTON_LEFT 1

//what HandleInput did
#define PUI_INPUT_IGNORED 0
#define PUI_INPUT_HANDLED 1
#define PUI_INPUT_REDRAW  2
#define PUI_INPUT_CAPTURED 3 //a button held the press

typedef struct
{
    int type;
    int x;
    int y;
    int button;
    int pressed;
} pui_InputEvent;

typedef struct
{
    void (*OnClick)(const char *id, void *user);
    void (*OnHover)(const char *id, int entered, void *user);

    void *user;
} pui_Input;

//all pyritUI operations go through pui_Event
#define PUI_EVENT_INIT             1
#define PUI_EVENT_LOAD             2
#define PUI_EVENT_RENDER           3
#define PUI_EVENT_INPUT            4
#define PUI_EVENT_SET_PROPERTY     5
#define PUI_EVENT_GET_PROPERTY     6
#define PUI_EVENT_REMOVE_PROPERTY  7
#define PUI_EVENT_SET_INPUT        8
#define PUI_EVENT_RELEASE          9
#define PUI_EVENT_DIAGNOSTICS     10
#define PUI_EVENT_SHUTDOWN        11

//what an event changed
#define PUI_CHANGE_NONE                 0
#define PUI_CHANGE_PAINT        (1u << 0)
#define PUI_CHANGE_LAYOUT       (1u << 1)
#define PUI_CHANGE_FULL_DAMAGE  (1u << 2)

typedef struct
{
    int x;
    int y;
    int width;
    int height;
} pui_Damage;

typedef union
{
    struct
    {
        const char *path;
    } load;

    struct
    {
        pui_Target *target;
    } render;

    struct
    {
        const pui_InputEvent *event;
    } input;

    struct
    {
        const char *name;
        const char *value;
    } set_property;

    struct
    {
        const char *name;
        char *value;
        size_t size;
    } get_property;

    struct
    {
        const char *name;
    } remove_property;

    struct
    {
        const pui_Input *input;
    } set_input;
} pui_EventRequest;

typedef struct
{
    unsigned int change;

    //damage
    int full;
    int count;
    pui_Damage damage[PUI_DAMAGE_MAX];
} pui_EventResult;

typedef struct pui_Event
{
    int type;
    const char *context;
    const void *owner;

    pui_EventRequest request;
    pui_EventResult result;
} pui_Event;

/*
//per-render args
typedef struct
{
    const char *name;
    const char *value;
} pui_Arg;
typedef struct
{
    const pui_Arg *items;
    size_t count;
} pui_Args;
*/
struct pyrit
{
    int (*Event)(pui_Event *event);
};

//pyrit. prefix
extern const struct pyrit pyrit;

#endif /*pui.h */
