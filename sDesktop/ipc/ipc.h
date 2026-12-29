//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: ipc.h
//

#ifndef IPC_H
#define IPC_H 1

#include <stdint.h>

#define IPC_DESKTOP_NAME "sdesktop"

#define IPC_MAX_PAYLOAD 256
#define IPC_NAME_MAX     32
#define IPC_PATH_MAX    256

#define IPC_TITLE_MAX          64
#define IPC_COORD_MAX       32768
#define IPC_WINDOW_MAX       8192
#define IPC_WINDOW_BUFFER_COUNT 2
//#define IPC_DAMAGE_MAX_RECTS   15

typedef enum
{
    IPC_MSG_PING = 1,
    IPC_MSG_PONG = 2,

    IPC_MSG_ABI = 3,
    IPC_MSG_ABI_REPLY = 4,

    IPC_MSG_CREATE_WINDOW = 5,
    IPC_MSG_CREATE_WINDOW_REPLY = 6,

    IPC_MSG_DESTROY_WINDOW = 7,
    IPC_MSG_DESTROY_WINDOW_REPLY = 8,

    IPC_MSG_COMMIT_WINDOW = 9,
    IPC_MSG_COMMIT_WINDOW_REPLY = 10,

    IM_WINDOWCLOSE = 11,

    IM_BUFFERRELEASE = 12,

    IM_WINDOWRESIZE = 13,

    IM_REGISTERPOOL = 14,
    IM_REGISTERPOOLREPLY = 15
} ipc_msg_type_t;
typedef struct
{
    int type;
    int size;
    //the id comes back in the reply
    // so old replies cant be mixed up with a new request
    unsigned int id;
    char from[IPC_NAME_MAX];
    char to[IPC_NAME_MAX];
    char payload[IPC_MAX_PAYLOAD];
} ipc_msg_t;

typedef struct
{
    unsigned int version;
} ipc_abi_req_t;
typedef struct
{
    unsigned int version;
    int ok;
} ipc_abi_reply_t;

typedef struct
{
    char title[IPC_TITLE_MAX];
    int x;
    int y;
    int width;
    int height;
    int style;
    uint64_t shm_id;
} ipc_create_window_t;
typedef struct
{
    int ok;
    int id;
} ipc_create_window_reply_t;

typedef struct
{
    int id;
} ipc_destroy_window_t;
typedef struct
{
    int ok;
} ipc_destroy_window_reply_t;

typedef struct
{
    int x;
    int y;
    int width;
    int height;
} ipc_damage_rect_t;

typedef struct
{
    int id;
    uint32_t buffer;
    uint64_t serial;
    uint32_t count;
    uint32_t width;
    uint32_t height;
    uint64_t configure_serial;
    uint64_t pool_generation;
} ipc_commit_window_t;
typedef struct
{
    int ok;
} ipc_commit_window_reply_t;

typedef struct
{
    int id;
    uint32_t buffer;
    uint64_t serial;
    uint64_t pool_generation;
    uint32_t whole_pool;
} ipc_buffer_release_t;

typedef struct
{
    int id;
    uint64_t shm_id;
    uint64_t pool_generation;
    uint32_t width;
    uint32_t height;
} ipc_register_pool_t;

typedef struct
{
    int ok;
} ipc_register_pool_reply_t;

typedef struct
{
    int id;
} ipc_window_close_t;

typedef struct
{
    int id;
    uint32_t width;
    uint32_t height;
    uint64_t serial;
} ipc_window_resize_t;

#define IPC_DAMAGE_MAX_RECTS \
    ((IPC_MAX_PAYLOAD - sizeof(ipc_commit_window_t)) / sizeof(ipc_damage_rect_t))

enum
{
    IPC_LAYER_NONE,
    IPC_LAYER_FILESHARE,
    IPC_LAYER_LIPC,
    IPC_LAYER_PES
};

int IpcInit(const char *path, const char *name);
int IpcUnInit(void);
int IpcSend(const ipc_msg_t *msg);
int IpcRecv(ipc_msg_t *msg);

int IpcLayerInit(const char *path, const char *name);
int IpcLayerUnInit(void);
int IpcLayerSend(const ipc_msg_t *msg);
int IpcLayerRecv(ipc_msg_t *msg);

//fileshare ipc
int FileShareInit(const char *path, const char *name);
int FileShareUnInit(void);
int FileShareSend(const ipc_msg_t *msg);
int FileShareRecv(ipc_msg_t *msg);

//linux ipc
//...

#endif
