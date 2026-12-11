//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: layer.c
//

#include "ipc.h"

//which transport is active (picked in IpcLayerInit)
static int IpcLayerBackend = IPC_LAYER_NONE;

int IpcLayerInit(const char *path, const char *name)
{
    IpcLayerBackend = IPC_LAYER_NONE;

    //we only have fileshare for now
    if (!FileShareInit(path, name)) return 0;

    IpcLayerBackend = IPC_LAYER_FILESHARE;
    return 1;
}

int IpcLayerUnInit(void)
{
    if (IpcLayerBackend == IPC_LAYER_FILESHARE) FileShareUnInit();

    IpcLayerBackend = IPC_LAYER_NONE;
    return 1;
}

int IpcLayerSend(const ipc_msg_t *msg)
{
    if (IpcLayerBackend == IPC_LAYER_FILESHARE) return FileShareSend(msg);
    return 0;
}

int IpcLayerRecv(ipc_msg_t *msg)
{
    if (IpcLayerBackend == IPC_LAYER_FILESHARE) return FileShareRecv(msg);
    return 0;
}
