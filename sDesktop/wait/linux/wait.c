//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: wait.c
//

#include <limits.h>
#include <poll.h>
#include <stdint.h>

#include "../layer.h"
#include "../../ipc/linux/fileshare_wait.h"

int LinuxMouseFd(void);
int LinuxKeyboardFd(void);
int LinuxNotifyFd(void);

//remembers input devices which reported an error/hangup
// unclosed descriptor doesnt spin the wait
static int FailedMouseFd = -1;
static int FailedKeyboardFd = -1;
static int FailedIpcFd = -1;

int WaitInit(void)
{
    FailedMouseFd = -1;
    FailedKeyboardFd = -1;
    FailedIpcFd = -1;
    return 1;
}

void WaitUnInit(void)
{
    FailedMouseFd = -1;
    FailedKeyboardFd = -1;
    FailedIpcFd = -1;
}

int WaitEvents(uint32_t timeout_ms)
{
    struct pollfd fds[4];
    int sources[4];
    int count = 0;
    int timeout;
    int mousefd;
    int kbdfd;
    int notifyfd;
    int ipcfd;
    int ready;
    int result = 0;
    int ipcError = 0;

    if (timeout_ms > (uint32_t)INT_MAX) timeout = INT_MAX;
    else timeout = (int)timeout_ms;

    mousefd = LinuxMouseFd();
    if (mousefd < 0 || mousefd != FailedMouseFd) FailedMouseFd = -1;
    if (mousefd >= 0 && mousefd != FailedMouseFd)
    {
        fds[count].fd = mousefd;
        fds[count].events = POLLIN;
        fds[count].revents = 0;
        sources[count] = WAIT_MOUSE;
        count++;
    }

    kbdfd = LinuxKeyboardFd();
    if (kbdfd < 0 || kbdfd != FailedKeyboardFd) FailedKeyboardFd = -1;
    if (kbdfd >= 0 && kbdfd != FailedKeyboardFd)
    {
        fds[count].fd = kbdfd;
        fds[count].events = POLLIN;
        fds[count].revents = 0;
        sources[count] = WAIT_KEYBOARD;
        count++;
    }

    notifyfd = LinuxNotifyFd();
    if (notifyfd >= 0)
    {
        fds[count].fd = notifyfd;
        fds[count].events = POLLIN;
        fds[count].revents = 0;
        sources[count] = WAIT_NOTIFY;
        count++;
    }

    ipcfd = LinuxFileShareWaitFd();
    if (ipcfd < 0 || ipcfd != FailedIpcFd) FailedIpcFd = -1;
    if (ipcfd >= 0 && ipcfd != FailedIpcFd)
    {
        fds[count].fd = ipcfd;
        fds[count].events = POLLIN;
        fds[count].revents = 0;
        sources[count] = WAIT_IPC;
        count++;
    }

    ready = poll(fds, (nfds_t)count, timeout);
    if (ready < 0) return WAIT_ERROR;
    if (ready == 0) return WAIT_TIMEOUT;

    for (int i = 0; i < count; i++)
    {
        short revents = fds[i].revents;

        if (revents == 0) continue;

        if (sources[i] == WAIT_NOTIFY)
        {
            if (revents & (POLLERR | POLLHUP | POLLNVAL)) return WAIT_ERROR;
            if (revents & POLLIN) result |= WAIT_NOTIFY;
            continue;
        }
        if (sources[i] == WAIT_IPC)
        {
            if (revents & (POLLERR | POLLHUP | POLLNVAL))
            {
                FailedIpcFd = ipcfd;
                ipcError = 1;
                continue;
            }
            if (revents & POLLIN)
            {
                if (LinuxFileShareWaitDrain() < 0)
                {
                    FailedIpcFd = ipcfd;
                    ipcError = 1;
                    continue;
                }

                result |= WAIT_IPC;
            }

            continue;
        }

        if (revents & POLLNVAL) return WAIT_ERROR;

        if (revents & (POLLIN | POLLERR | POLLHUP))
        {
            result |= sources[i];

            //report a failure once
            if (sources[i] == WAIT_MOUSE) FailedMouseFd = mousefd;
            else if (sources[i] == WAIT_KEYBOARD) FailedKeyboardFd = kbdfd;
        }
    }

    if (ipcError && result == 0) return WAIT_ERROR;

    return result;
}
