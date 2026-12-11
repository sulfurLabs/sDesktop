//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: libdesktop.c
//

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <libs5/s5_0.1.h>
#include <libs5/win.h>

#include "ipc/ipc.h"

#define DESKTOP_IPC_TRIES 512

static int DesktopConnected;
static unsigned int DesktopRequestId;
static char DesktopName[IPC_NAME_MAX];

static int DesktopConnect(void)
{
    if (DesktopConnected) return 1;

    snprintf(DesktopName, sizeof(DesktopName), "libs5-%d", (int)getpid());

    if (!IpcInit(NULL, DesktopName)) return 0;

    DesktopConnected = 1;
    return 1;
}

static int DesktopRequest(
    int type,
    const void *data,
    int size,
    int reply_type,
    ipc_msg_t *reply
){
    ipc_msg_t msg;
    int tries;

    if (!reply) return 0;
    if (size < 0 || size > IPC_MAX_PAYLOAD) return 0;
    if (!DesktopConnect()) return 0;

    memset(&msg, 0, sizeof(msg));
    msg.type = type;
    msg.size = size;
    msg.id = ++DesktopRequestId; //new id for every request
    snprintf(msg.to, sizeof(msg.to), "%s", IPC_DESKTOP_NAME);

    if (data && size) memcpy(msg.payload, data, size);

    if (!IpcSend(&msg)) return 0;

    //waits for the answer cuz the desktop needs a moment
    for (tries = 0; tries < DESKTOP_IPC_TRIES; tries++)
    {
        int got = IpcRecv(reply);

        if (got < 0) return 0;

        if (
            got > 0 &&
            reply->type == reply_type &&
            reply->id == msg.id &&
            strcmp(reply->from, IPC_DESKTOP_NAME) == 0
        ) return 1;

        usleep(10000); //wait
    }

    return 0;
}

int sdCheckABI(void)
{
    ipc_abi_req_t req;
    ipc_abi_reply_t reply;
    ipc_msg_t msg;

    memset(&req, 0, sizeof(req));
    req.version = S5_ABI_VERSION; // s5 ABI 0x0001

    if (!DesktopRequest(
        IPC_MSG_ABI,
        &req,
        sizeof(req),
        IPC_MSG_ABI_REPLY,
        &msg
    )) return 0;

    if (msg.size != sizeof(reply)) return 0;

    memcpy(&reply, msg.payload, sizeof(reply));

    //ABI version needs to be the s5
    if (reply.version != S5_ABI_VERSION) return 0;
    if (!reply.ok) return 0;

    return 1;
}

static int DesktopCreateWindow(
    const char *title,
    int x,
    int y,
    int width,
    int height,
    int style
){
    ipc_create_window_t req;
    ipc_create_window_reply_t reply;
    ipc_msg_t msg;

    //looks for title, sizes and if its a window/popup or whatever else
    if (!title) return -1;
    if (strlen(title) >= sizeof(req.title)) return -1;
    if (width <= 0 || height <= 0) return -1;
    if (width > IPC_WINDOW_MAX || height > IPC_WINDOW_MAX) return -1;
    if (x < -IPC_COORD_MAX || x > IPC_COORD_MAX) return -1;
    if (y < -IPC_COORD_MAX || y > IPC_COORD_MAX) return -1;
    if (style != WIN) return -1;

    memset(&req, 0, sizeof(req));
    snprintf(req.title, sizeof(req.title), "%s", title);
    req.x = x;
    req.y = y;
    req.width = width;
    req.height = height;
    req.style = style;

    //ipc request for window creation
    if (!DesktopRequest(
        IPC_MSG_CREATE_WINDOW,
        &req,
        sizeof(req),
        IPC_MSG_CREATE_WINDOW_REPLY,
        &msg
    )) return -1;

    if (msg.size != sizeof(reply)) return -1;

    memcpy(&reply, msg.payload, sizeof(reply));

    if (!reply.ok) return -1;
    if (reply.id < 0) return -1;

    return reply.id;
}

//all libdesktop/libs5 implementations here
desktop_api_t desktop =
{
    DesktopCreateWindow
};
