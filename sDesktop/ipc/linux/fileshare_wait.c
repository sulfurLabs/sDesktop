//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: fileshare_wait.c
//

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stddef.h>
#include <sys/inotify.h>
#include <unistd.h>

#include "fileshare_wait.h"

static int FileShareWaitFd = -1;

void LinuxFileShareWaitInit(const char *path)
{
    int flags = 0;
    int fd;

    LinuxFileShareWaitUnInit();

    if (!path || path[0] == '\0') return;

    #ifdef IN_NONBLOCK
        flags |= IN_NONBLOCK;
    #endif
    #ifdef IN_CLOEXEC
        flags |= IN_CLOEXEC;
    #endif

    fd = inotify_init1(flags); //gnu c lib ext
    if (fd < 0) return;

    if (inotify_add_watch(fd, path, IN_MOVED_TO) < 0)
    {
        close(fd);
        return;
    }

    FileShareWaitFd = fd;
}

void LinuxFileShareWaitUnInit(void)
{
    if (FileShareWaitFd >= 0) close(FileShareWaitFd);

    FileShareWaitFd = -1;
}

int LinuxFileShareWaitFd(void)
{
    return FileShareWaitFd;
}

int LinuxFileShareWaitDrain(void)
{
    union
    {
        struct inotify_event event;
        char buf[4096];
    } buffer;

    int drained = 0;

    if (FileShareWaitFd < 0) return 0;

    for (;;)
    {
        ssize_t got;
        ssize_t offset = 0;

        got = read(FileShareWaitFd, buffer.buf, sizeof(buffer.buf));
        if (got < 0)
        {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            return -1;
        }
        if (got == 0)
        {
            break;
        }

        drained = 1;

        while (offset + (ssize_t)sizeof(struct inotify_event) <= got)
        {
            struct inotify_event *ev = (struct inotify_event *)(buffer.buf + offset);
            size_t size = sizeof(struct inotify_event) + ev->len;

            //report for rescan
            if (ev->mask & IN_Q_OVERFLOW) drained = 1;

            if (size > (size_t)(got - offset)) break;

            offset += (ssize_t)size;
        }
    }

    return drained;
}
