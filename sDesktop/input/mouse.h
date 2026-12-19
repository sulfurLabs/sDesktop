//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: mouse.h
//

#ifndef MOUSE_H
#define MOUSE_H 1

#include "../display/comp.h"
#include "cursor.h"
#include "event.h"

typedef struct
{
    compositor_t *compositor;
} mouse;

typedef struct
{
    int x;
    int y;
    int type; //which cursor texture is used
    int w;
    int h;
} cursor_t;

int PollMouse(event_queue_t *q);
int OpenMouse();
void CloseMouse();
void CursorMove(cursor_t *c, int MoveX, int MoveY, int Width, int Height);
void DrawMouse(compositor_t *comp, const cursor_t *c);
const unsigned int *CursorGetTexture(const cursor_t *c, int *w, int *h);
void CursorGetHotspot(const cursor_t *c, int *x, int *y);
void MouseSetCursor(cursor_t *c, int type);

#endif
