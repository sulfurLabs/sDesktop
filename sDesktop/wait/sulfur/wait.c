//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: wait.c
//

#include <time.h>
#include <stddef.h>

#include "../layer.h"

int WaitInit(void)
{
    return 1;
}

void WaitUnInit(void)
{
    //nothing
}

int WaitEvents(uint32_t timeout_ms)
{
    struct timespec req;

    if (timeout_ms == 0) return WAIT_TIMEOUT;

    req.tv_sec = (time_t)(timeout_ms / 1000);
    req.tv_nsec = (long)(timeout_ms % 1000) * 1000000L;
    nanosleep(&req, NULL);

    return WAIT_TIMEOUT;
}
