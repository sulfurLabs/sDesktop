//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: keyboard.h
//

#ifndef KEYBOARD_H
#define KEYBOARD_H 1

#include "event.h"

int OpenKeyboard(void);
void CloseKeyboard(void);
int PollKeyboard(event_queue_t *q);

#endif
