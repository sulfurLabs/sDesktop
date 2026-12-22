//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: event.c
//

#include <stdio.h>
#include <string.h>

#include <pui.h>

#include "cfg.h"
#include "commands.h"
#include "gen.h"
#include "parser/context.h"
#include "parser/parse.h"

static int initialized;

static int EventInit(pui_Event *event)
{
    (void)event;

    if (initialized) return 1;
    if (!pui_Init()) return 0;

    initialized = 1;

    return 1;
}

static int EventLoad(pui_Event *event)
{
    const char *path = event->request.load.path;

    if (!initialized) return 0;
    if (!path || !path[0]) return 0;

    return pui_LoadFile(path);
}

static int EventRender(pui_Event *event)
{
    pui_Context *c;

    if (!initialized) return 0;
    if (!event->request.render.target) return 0;

    c = pui_ContextRuntimeUse(event->context, event->owner);
    if (!c) return 0;

    return RenderContext(c, event->request.render.target, &event->result);
}

static int EventInput(pui_Event *event)
{
    pui_Context *c;

    if (!initialized) return PUI_INPUT_IGNORED;
    if (!event->request.input.event) return PUI_INPUT_IGNORED;

    c = pui_ContextRuntimeUse(event->context, event->owner);
    if (!c) return PUI_INPUT_IGNORED;

    return HandleInputContext(c, event->request.input.event, &event->result);
}

static int EventSetProperty(pui_Event *event)
{
    const char *name = event->request.set_property.name;
    const char *value = event->request.set_property.value;
    const char *old;
    pui_Context *c;
    int same;

    if (!initialized) return 0;
    if (!name || !value) return 0;

    c = pui_ContextRuntimeUse(event->context, event->owner);
    if (!c) return 0;

    old = pui_ContextPropertyGet(c, name);
    same = old && strcmp(old, value) == 0;

    //even if it matches now it hsould still store the ovveride
    if (!pui_ContextPropertySet(c, name, value)) return 0;
    if (same) return 1;

    event->result.change = PUI_CHANGE_PAINT;

    if (PropertyAffectsLayout(name))
    {
        c->laidOut = 0;
        event->result.change |= PUI_CHANGE_LAYOUT;
    }

    //the exact affected nodes arent tracked for arguments
    DamageFull(&event->result);

    return 1;
}

static int EventGetProperty(pui_Event *event)
{
    const char *name = event->request.get_property.name;
    const char *property;
    size_t value_size = event->request.get_property.size;
    size_t index;
    size_t len;
    char *value = event->request.get_property.value;
    char base[PUI_NAME_MAX];
    pui_Context *c;
    int has_index;

    if (!initialized) return 0;
    if (!value || !value_size) return 0;

    if (
        !SplitPropertyName(
            name,
            base,
            sizeof(base),
            &index,
            &has_index
        )
    ) return 0;

    c = pui_ContextRuntimeUse(event->context, event->owner);
    if (!c) return 0;

    property = pui_ContextPropertyGet(c, base);

    if (!property)
    {
        //global definitions r the last default level
        if (!pui_DefineExists(base)) return 0;

        return DefinePropertyGet(
            base,
            index,
            has_index,
            value,
            value_size
        );
    }

    if (has_index)
    {
        return GetArrayItem(
            event->context,
            property,
            index,
            value,
            value_size
        );
    }

    len = strlen(property);
    if (len >= value_size) return 0;

    memcpy(value, property, len + 1);

    return 1;
}

static int EventRemoveProperty(pui_Event *event)
{
    const char *name = event->request.remove_property.name;
    const char *fallback;
    const char *old;
    pui_Context *c;
    int same;

    if (!initialized) return 0;
    if (!name) return 0;

    c = pui_ContextRuntimeUse(event->context, event->owner);
    if (!c) return 0;

    old = pui_ContextPropertyGet(c, name);
    fallback = pui_ContextPropertyFallbackGet(c, name);
    same =
        old == fallback ||
        (old && fallback && strcmp(old, fallback) == 0)
    ;

    //isnt a failure
    if (!pui_ContextPropertyRemove(c, name)) return 0;
    if (same) return 1;

    event->result.change = PUI_CHANGE_PAINT;

    if (PropertyAffectsLayout(name))
    {
        c->laidOut = 0;
        event->result.change |= PUI_CHANGE_LAYOUT;
    }

    DamageFull(&event->result);

    return 1;
}

static int EventSetInput(pui_Event *event)
{
    const pui_Input *input = event->request.set_input.input;
    pui_Context *c;
    int activity;
    int geometry;
    int unknown;

    if (!initialized) return 0;

    c = pui_ContextRuntimeUse(event->context, event->owner);
    if (!c) return 0;

    if (input)
    {
        if (
            c->input.OnClick == input->OnClick &&
            c->input.OnHover == input->OnHover &&
            c->input.user == input->user
        ) {
            return 1;
        }

        c->input = *input;

        return 1;
    }

    //means no hover or press
    activity = 0;
    geometry = 0;
    unknown = 0;

    ClearHoverDamage(
        c->root,
        &event->result,
        c->laidOut,
        &activity,
        &geometry,
        &unknown
    );

    memset(&c->input, 0, sizeof(c->input));
    c->hovered = NULL;
    c->pressed = NULL;

    if (!activity) return 1;

    if (geometry)
    {
        c->laidOut = 0;
        event->result.change |= PUI_CHANGE_LAYOUT;
    }
    if (geometry || unknown)
    {
        DamageFull(&event->result);
    }

    return 1;
}

static int EventRelease(pui_Event *event)
{
    if (!initialized) return 0;

    return pui_ContextRuntimeRelease(event->context, event->owner);
}

static int EventDiagnostics(pui_Event *event)
{
    (void)event;

    DrawDiag();

    return 1;
}

static int EventShutdown(pui_Event *event)
{
    (void)event;

    if (!initialized) return 1;

    Shutdown();
    initialized = 0;

    return 1;
}

typedef int (*pui_EventFn)(pui_Event *event);

typedef struct
{
    int type;
    int context;
    int owner;
    pui_EventFn fn;
} pui_EventInfo;

//what every event needs and who handles it
static const pui_EventInfo eventInfo[] =
{
    { PUI_EVENT_INIT,             0, 0, EventInit            },
    { PUI_EVENT_LOAD,             0, 0, EventLoad            },
    { PUI_EVENT_RENDER,           1, 1, EventRender          },
    { PUI_EVENT_INPUT,            1, 1, EventInput           },
    { PUI_EVENT_SET_PROPERTY,     1, 1, EventSetProperty     },
    { PUI_EVENT_GET_PROPERTY,     1, 1, EventGetProperty     },
    { PUI_EVENT_REMOVE_PROPERTY,  1, 1, EventRemoveProperty  },
    { PUI_EVENT_SET_INPUT,        1, 1, EventSetInput        },
    { PUI_EVENT_RELEASE,          1, 1, EventRelease         },
    { PUI_EVENT_DIAGNOSTICS,      0, 0, EventDiagnostics     },
    { PUI_EVENT_SHUTDOWN,         0, 0, EventShutdown        },
};

static const pui_EventInfo *EventInfoFind(
    int type
){
    for (size_t i = 0; i < sizeof(eventInfo) / sizeof(eventInfo[0]); i++)
    {
        if (eventInfo[i].type == type) return &eventInfo[i];
    }

    return NULL;
}

static int pui_EventDispatch(
    pui_Event *event
){
    const pui_EventInfo *info;
    size_t len;

    if (!event) return 0;

    memset(&event->result, 0, sizeof(event->result));

    info = EventInfoFind(event->type);
    if (!info)
    {
        printf("pui: unknown event type %d\n", event->type);

        return 0;
    }

    if (info->context)
    {
        if (!event->context || !event->context[0])
        {
            printf("pui: event %d needs a context\n", event->type);

            return 0;
        }

        len = strlen(event->context);
        if (len >= PUI_NAME_MAX)
        {
            printf("pui: context name is too long\n");

            return 0;
        }
    }

    if (info->owner && !event->owner)
    {
        printf("pui: event %d needs an owner\n", event->type);

        return 0;
    }

    return info->fn(event);
}

const struct pyrit pyrit =
{
    .Event = pui_EventDispatch
};
