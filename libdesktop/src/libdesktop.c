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
#include <libs5/winshm.h>

#include "ipc/ipc.h"

#define DESKTOP_IPC_TRIES 512
#define DESKTOP_CLIENT_WINDOW_MAX 64

typedef struct
{
    int used;
    int id;
    s5_shm_t shm;
} DesktopClientWindow;

static int DesktopConnected;
static unsigned int DesktopRequestId;
static char DesktopName[IPC_NAME_MAX];
static DesktopClientWindow DesktopWindows[DESKTOP_CLIENT_WINDOW_MAX];

static DesktopClientWindow *DesktopWindowFind(int id)
{
    if (id <= 0) return NULL;

    for (int i = 0; i < DESKTOP_CLIENT_WINDOW_MAX; i++)
    {
        if (!DesktopWindows[i].used) continue;
        if (DesktopWindows[i].id != id) continue;

        return &DesktopWindows[i];
    }

    return NULL;
}

static int DesktopWindowAdd(int id, const s5_shm_t *shm)
{
    if (!shm) return 0;

    for (int i = 0; i < DESKTOP_CLIENT_WINDOW_MAX; i++)
    {
        if (DesktopWindows[i].used) continue;

        DesktopWindows[i].used = 1;
        DesktopWindows[i].id = id;
        DesktopWindows[i].shm = *shm;

        return 1;
    }

    return 0;
}

static void DesktopWindowRemove(int id)
{
    DesktopClientWindow *win = DesktopWindowFind(id);

    if (!win) return;

    memset(win, 0, sizeof(*win));
}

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

static int DesktopDestroyRequest(int window)
{
    ipc_destroy_window_t req;
    ipc_destroy_window_reply_t reply;
    ipc_msg_t msg;

    memset(&req, 0, sizeof(req));
    req.id = window;

    if (!DesktopRequest(
        IPC_MSG_DESTROY_WINDOW,
        &req,
        sizeof(req),
        IPC_MSG_DESTROY_WINDOW_REPLY,
        &msg
    )) return 0;

    if (msg.size != sizeof(reply)) return 0;

    memcpy(&reply, msg.payload, sizeof(reply));

    if (!reply.ok) return 0;

    return 1;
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
    s5_shm_t shm;
    size_t shm_size;

    //looks for title, sizes and if its a window/popup or whatever else
    if (!title) return -1;
    if (strlen(title) >= sizeof(req.title)) return -1;
    if (width <= 0 || height <= 0) return -1;
    if (width > IPC_WINDOW_MAX || height > IPC_WINDOW_MAX) return -1;
    if (x < -IPC_COORD_MAX || x > IPC_COORD_MAX) return -1;
    if (y < -IPC_COORD_MAX || y > IPC_COORD_MAX) return -1;
    if (style != WIN) return -1;

    shm_size = (size_t)width * (size_t)height * sizeof(uint32_t);

    if (!s5ShmCreate(shm_size, &shm)) return -1;

    memset(&req, 0, sizeof(req));
    snprintf(req.title, sizeof(req.title), "%s", title);
    req.x = x;
    req.y = y;
    req.width = width;
    req.height = height;
    req.style = style;
    req.shm_id = shm.id;

    //ipc request for window creation
    if (!DesktopRequest(
        IPC_MSG_CREATE_WINDOW,
        &req,
        sizeof(req),
        IPC_MSG_CREATE_WINDOW_REPLY,
        &msg
    )) {
        s5ShmDestroy(&shm);
        return -1;
    }

    if (msg.size != sizeof(reply))
    {
        s5ShmDestroy(&shm);
        return -1;
    }

    memcpy(&reply, msg.payload, sizeof(reply));

    if (!reply.ok)
    {
        s5ShmDestroy(&shm);
        return -1;
    }
    if (reply.id <= 0)
    {
        s5ShmDestroy(&shm);
        return -1;
    }

    if (!DesktopWindowAdd(reply.id, &shm))
    {
        DesktopDestroyRequest(reply.id);
        s5ShmDestroy(&shm);
        return -1;
    }

    return reply.id;
}

static int DesktopDestroyWindow(int window)
{
    DesktopClientWindow *win;

    if (window <= 0) return 0;
    win = DesktopWindowFind(window);
    if (!win) return 0;

    if (!DesktopDestroyRequest(window)) return 0;

    s5ShmDestroy(&win->shm);

    DesktopWindowRemove(window);

    return 1;
}

//all libdesktop/libs5 implementations here
desktop_api_t desktop =
{
    DesktopCreateWindow,
    DesktopDestroyWindow
};
