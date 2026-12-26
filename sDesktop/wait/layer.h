//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: layer.h
//

#ifndef WAIT_LAYER_H
#define WAIT_LAYER_H 1

#include <stdint.h>

#define WAIT_TIMEOUT          0
#define WAIT_MOUSE     (1 << 0)
#define WAIT_KEYBOARD  (1 << 1)
#define WAIT_NOTIFY    (1 << 2)
#define WAIT_IPC       (1 << 3)
#define WAIT_ERROR         (-1)

int WaitInit(void);
void WaitUnInit(void);
int WaitEvents(uint32_t timeout_ms);

#endif
