//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: ipc.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ipc.h"

static char IpcName[IPC_NAME_MAX];
static int IpcReady;

int IpcInit(const char *path, const char *name)
{
    char buf[IPC_PATH_MAX];

    if (!name) return 0;
    if (strlen(name) == 0 || strlen(name) >= sizeof(IpcName)) return 0;

    snprintf(IpcName, sizeof(IpcName), "%s", name);

    if (!path)
    {
        #ifdef __sulfur__
            //sulfurOS doesnt have home, it has /users/
            snprintf(buf, sizeof(buf), "/users/pc/.config/desktop/ipc");
        #else
            const char *home = getenv("HOME");

            //the kernel normally gives init HOME=/
            if (!home || !home[0]) home = "/";

            snprintf(buf, sizeof(buf), "%s/.config/desktop/ipc", home);
        #endif

        path = buf;
    }

    if (!IpcLayerInit(path, name)) return 0;

    IpcReady = 1;
    return 1;
}

int IpcUnInit(void)
{
    IpcReady = 0;
    return IpcLayerUnInit();
}

int IpcSend(const ipc_msg_t *msg)
{
    ipc_msg_t wire;

    if (!IpcReady || !msg) return 0;
    if (msg->size < 0 || msg->size > IPC_MAX_PAYLOAD) return 0;
    if (msg->to[0] == '\0') return 0;

    memset(&wire, 0, sizeof(wire));

    wire.type = msg->type;
    wire.size = msg->size;
    wire.id = msg->id; //same id goes back in the reply

    snprintf(wire.from, sizeof(wire.from), "%s", IpcName);
    memcpy(wire.to, msg->to, sizeof(wire.to));
    wire.to[sizeof(wire.to) - 1] = '\0';
    memcpy(wire.payload, msg->payload, msg->size);

    return IpcLayerSend(&wire);
}

int IpcRecv(ipc_msg_t *msg)
{
    if (!IpcReady || !msg) return 0;
    return IpcLayerRecv(msg);
}
