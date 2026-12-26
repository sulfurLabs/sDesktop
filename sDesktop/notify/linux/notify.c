//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: notify.c
//

#include <stdint.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include "../layer.h"

//one eventfd per process
static int NotifyFd = -1;

int NotifyInit(void)
{
    long fd;

    if (NotifyFd >= 0) return 1;

    fd = eventfd(0, 0);
    if (fd < 0) return 0;

    NotifyFd = (int)fd;
    return 1;
}

void NotifyUnInit(void)
{
    if (NotifyFd < 0) return;

    close(NotifyFd);
    NotifyFd = -1;
}

int NotifyWait(void)
{
    uint64_t value;
    long got;

    if (NotifyFd < 0) return 0;

    got = read(NotifyFd, &value, sizeof(value));
    if (got != (long)sizeof(value)) return 0;

    return 1;
}

int NotifyWake(void)
{
    uint64_t value = 1;
    long wrote;

    if (NotifyFd < 0) return 0;

    wrote = write(NotifyFd, &value, sizeof(value));
    if (wrote != (long)sizeof(value)) return 0;

    return 1;
}

int LinuxNotifyFd(void)
{
    return NotifyFd;
}
