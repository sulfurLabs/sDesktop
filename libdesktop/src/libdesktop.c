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
#include <stdint.h>
#include <limits.h>

#include <libs5/s5_0.1.h>
#include <libs5/win.h>
#include "internal/winshm.h"

#include "ipc/ipc.h"

#define DESKTOP_IPC_TRIES 512
#define DESKTOP_CLIENT_WINDOW_MAX 64
#define DESKTOP_CLIENT_DAMAGE_MAX IPC_DAMAGE_MAX_RECTS

typedef struct
{
    int valid;
    int registered;
    uint64_t generation;
    s5_shm_t shm;
    int capacity_width;
    int capacity_height;
    uint32_t stride;
    size_t buffer_size;
    uint32_t *buffers[IPC_WINDOW_BUFFER_COUNT];
    uint64_t release_serial[IPC_WINDOW_BUFFER_COUNT];
    int front_buffer;
    int buffer_available[IPC_WINDOW_BUFFER_COUNT];
    int release_pending[IPC_WINDOW_BUFFER_COUNT];
} DesktopClientPool;

typedef struct
{
    int used;
    int id;
    DesktopClientPool active_pool;
    DesktopClientPool pending_pool;
    DesktopClientPool retired_pool;
    uint32_t surface_width;
    uint32_t surface_height;
    uint32_t configure_width;
    uint32_t configure_height;
    uint64_t configure_serial;
    uint32_t acquired_width;
    uint32_t acquired_height;
    uint64_t acquired_configure_serial;
    uint64_t acquired_generation;
    uint64_t early_release_serial;
    uint64_t early_release_generation;
    uint64_t commit_serial;
    int acquired_buffer;
    int early_release_valid;
    int early_release_buffer;
    int committed_damage_valid;
    int server_destroyed;
    int rollback;
    int close_pending;
    int close_seen;
    int resize_pending;
    uint32_t resize_width;
    uint32_t resize_height;
    uint64_t resize_serial;
    s5_rect_t damage[DESKTOP_CLIENT_DAMAGE_MAX];
    s5_rect_t committed_damage[DESKTOP_CLIENT_DAMAGE_MAX];
    uint32_t committed_damage_count;
    uint32_t damage_count;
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

static DesktopClientWindow *DesktopWindowReserve(void)
{
    for (int i = 0; i < DESKTOP_CLIENT_WINDOW_MAX; i++)
    {
        if (DesktopWindows[i].used) continue;

        memset(&DesktopWindows[i], 0, sizeof(DesktopWindows[i]));
        DesktopWindows[i].used = 1;
        /*DesktopWindows[i].id = id;
        DesktopWindows[i].shm = *shm;
        DesktopWindows[i].width = width;
        DesktopWindows[i].height = height;
        DesktopWindows[i].damage_count = 0;*/
        DesktopWindows[i].acquired_buffer = -1;
        DesktopWindows[i].early_release_buffer = -1;
        DesktopWindows[i].active_pool.front_buffer = -1;
        DesktopWindows[i].pending_pool.front_buffer = -1;
        DesktopWindows[i].retired_pool.front_buffer = -1;

        return &DesktopWindows[i];
    }

    return NULL;
}

static int DesktopWindowAdd(
    DesktopClientWindow *win,
    int id,
    const s5_shm_t *shm,
    int width,
    int height,
    size_t buffer_size
){
    if (!win) return 0;
    if (!win->used) return 0;
    if (!shm) return 0;
    if (!shm->address) return 0;
    if (id <= 0) return 0;
    if (width <= 0 || height <= 0) return 0;
    if (buffer_size == 0) return 0;
    if (buffer_size > ((size_t)-1) / (size_t)IPC_WINDOW_BUFFER_COUNT) return 0;
    if (shm->size != buffer_size * (size_t)IPC_WINDOW_BUFFER_COUNT) return 0;

    win->id = id;
    win->surface_width = (uint32_t)width;
    win->surface_height = (uint32_t)height;
    win->configure_width = (uint32_t)width;
    win->configure_height = (uint32_t)height;
    win->configure_serial = 0;
    win->acquired_width = 0;
    win->acquired_height = 0;
    win->acquired_configure_serial = 0;
    win->acquired_generation = 0;
    win->acquired_buffer = -1;
    win->commit_serial = 0;
    win->early_release_valid = 0;
    win->early_release_buffer = -1;
    win->early_release_serial = 0;
    win->early_release_generation = 0;
    win->committed_damage_valid = 0;
    win->committed_damage_count = 0;

    memset(win->committed_damage, 0, sizeof(win->committed_damage));
    memset(&win->active_pool, 0, sizeof(win->active_pool));
    memset(&win->pending_pool, 0, sizeof(win->pending_pool));
    memset(&win->retired_pool, 0, sizeof(win->retired_pool));

    win->pending_pool.front_buffer = -1;
    win->retired_pool.front_buffer = -1;

    win->active_pool.valid = 1;
    win->active_pool.registered = 1;
    win->active_pool.generation = 1;
    win->active_pool.shm = *shm;
    win->active_pool.capacity_width = width;
    win->active_pool.capacity_height = height;
    win->active_pool.stride = (uint32_t)width;
    win->active_pool.buffer_size = buffer_size;
    win->active_pool.front_buffer = 0;

    for (int i = 0; i < IPC_WINDOW_BUFFER_COUNT; i++)
    {
        win->active_pool.buffers[i] = (uint32_t *)(
            (uint8_t *)win->active_pool.shm.address +
            buffer_size * (size_t)i
        );

        win->active_pool.buffer_available[i] = i != win->active_pool.front_buffer;
        win->active_pool.release_pending[i] = 0;
        win->active_pool.release_serial[i] = 0;
    }

    win->server_destroyed = 0;
    win->rollback = 0;
    win->close_pending = 0;
    win->close_seen = 0;
    win->resize_pending = 0;
    win->resize_width = 0;
    win->resize_height = 0;
    win->resize_serial = 0;
    win->damage_count = 0;

    return 1;
}

static void DesktopWindowRemove(DesktopClientWindow *win)
{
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

static int DesktopWindowEventClose(int window)
{
    DesktopClientWindow *win;

    win = DesktopWindowFind(window);
    if (!win) return 0;
    if (win->server_destroyed || win->rollback) return 0;
    if (win->close_seen) return 0;

    //one close event per window possible
    win->close_seen = 1;
    win->close_pending = 1;

    return 1;
}

static int DesktopWindowEventResize(const ipc_msg_t *msg)
{
    ipc_window_resize_t resize;
    DesktopClientWindow *win;

    if (!msg) return 0;
    if (msg->size != (int)sizeof(resize)) return 0;

    memcpy(&resize, msg->payload, sizeof(resize));

    if (resize.id <= 0) return 0;
    if (resize.width == 0 || resize.height == 0) return 0;
    if (resize.serial == 0) return 0;

    win = DesktopWindowFind(resize.id);
    if (!win) return 0;
    if (win->server_destroyed || win->rollback) return 0;

    if (resize.serial > win->configure_serial)
    {
        win->configure_width = resize.width;
        win->configure_height = resize.height;
        win->configure_serial = resize.serial;

        win->resize_pending = 1;
        win->resize_width = resize.width;
        win->resize_height = resize.height;
        win->resize_serial = resize.serial;
    }

    return 1;
}

static int DesktopWindowEventBufferRelease(const ipc_msg_t *msg)
{
    ipc_buffer_release_t release;
    DesktopClientWindow *win;
    DesktopClientPool *pool;

    if (!msg) return 0;
    if (msg->size != (int)sizeof(release)) return 0;

    memcpy(&release, msg->payload, sizeof(release));

    if (release.id <= 0) return 0;
    if (release.pool_generation == 0) return 0;

    win = DesktopWindowFind(release.id);
    if (!win) return 0;
    if (win->server_destroyed || win->rollback) return 0;

    if (release.whole_pool)
    {
        if (
            win->retired_pool.valid &&
            release.pool_generation == win->retired_pool.generation
        ){
            if (!s5ShmDestroy(&win->retired_pool.shm)) return 0;

            memset(&win->retired_pool, 0, sizeof(win->retired_pool));
            win->retired_pool.front_buffer = -1;

            return 1;
        }

        return 0;
    }

    if (release.buffer >= (uint32_t)IPC_WINDOW_BUFFER_COUNT) return 0;
    if (release.serial == 0) return 0;
    if (
        !win->active_pool.valid ||
        release.pool_generation != win->active_pool.generation
    ) return 0;

    pool = &win->active_pool;

    if (
        pool->release_pending[release.buffer] &&
        pool->release_serial[release.buffer] == release.serial
    ){
        pool->release_pending[release.buffer] = 0;
        pool->release_serial[release.buffer] = 0;

        if (release.buffer != (uint32_t)pool->front_buffer)
        {
            pool->buffer_available[release.buffer] = 1;
        }

        return 1;
    }

    if (
        win->acquired_buffer >= 0 &&
        win->acquired_buffer < IPC_WINDOW_BUFFER_COUNT &&
        win->acquired_generation == pool->generation &&
        win->commit_serial != (uint64_t)-1 &&
        release.serial == win->commit_serial + 1 &&
        release.buffer == (uint32_t)pool->front_buffer &&
        release.buffer != (uint32_t)win->acquired_buffer
    ){
        win->early_release_valid = 1;
        win->early_release_buffer = (int)release.buffer;
        win->early_release_serial = release.serial;
        win->early_release_generation = release.pool_generation;

        return 1;
    }

    return 0;
}

static int DesktopHandleAsyncMessage(const ipc_msg_t *msg)
{
    ipc_window_close_t close_event;

    if (!msg) return 0;
    if (strcmp(msg->from, IPC_DESKTOP_NAME) != 0) return 0;

    if (msg->type == IM_WINDOWCLOSE)
    {
        if (msg->size != (int)sizeof(close_event)) return 0;

        memcpy(&close_event, msg->payload, sizeof(close_event));
        if (close_event.id <= 0) return 0;

        return DesktopWindowEventClose(close_event.id);
    }

    if (msg->type == IM_WINDOWRESIZE)
    {
        return DesktopWindowEventResize(msg);
    }

    if (msg->type == IM_BUFFERRELEASE)
    {
        return DesktopWindowEventBufferRelease(msg);
    }

    return 0;
}

static int DesktopPopEvent(s5_event_t *event)
{
    if (!event) return 0;

    for (int i = 0; i < DESKTOP_CLIENT_WINDOW_MAX; i++)
    {
        DesktopClientWindow *win = &DesktopWindows[i];

        if (!win->used) continue;
        if (!win->close_pending) continue;

        win->close_pending = 0;

        if (win->server_destroyed || win->rollback) continue;

        event->type = S5ER_WINDOWCLOSE;
        event->window = win->id;

        return 1;
    }

    for (int i = 0; i < DESKTOP_CLIENT_WINDOW_MAX; i++)
    {
        DesktopClientWindow *win = &DesktopWindows[i];
        uint32_t width;
        uint32_t height;
        uint64_t serial;

        if (!win->used) continue;
        if (!win->resize_pending) continue;

        width = win->resize_width;
        height = win->resize_height;
        serial = win->resize_serial;

        win->resize_pending = 0;
        win->resize_width = 0;
        win->resize_height = 0;
        win->resize_serial = 0;

        if (win->server_destroyed || win->rollback) continue;

        event->type = S5ER_WINDOWRESIZE;
        event->window = win->id;
        event->width = width;
        event->height = height;
        event->serial = serial;

        return 1;
    }

    return 0;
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

        if (got > 0)
        {
            if (
                reply->type == reply_type &&
                reply->id == msg.id &&
                strcmp(reply->from, IPC_DESKTOP_NAME) == 0
            ) return 1;

            DesktopHandleAsyncMessage(reply);
        }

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

static int DesktopPoolDestroyShm(DesktopClientPool *pool)
{
    if (!pool) return 0;
    if (!pool->valid) return 1;
    if (pool->shm.id == 0 && !pool->shm.address)
    {
        pool->valid = 0;
        return 1;
    }

    if (!s5ShmDestroy(&pool->shm)) return 0;

    pool->valid = 0;

    return 1;
}

static int DesktopWindowCleanup(DesktopClientWindow *win)
{
    if (!win) return 0;
    if (!win->used) return 0;

    if (!win->server_destroyed)
    {
        if (win->id <= 0) return 0;
        if (!DesktopDestroyRequest(win->id)) return 0;

        win->server_destroyed = 1;
    }

    if (!DesktopPoolDestroyShm(&win->active_pool)) return 0;
    if (!DesktopPoolDestroyShm(&win->pending_pool)) return 0;
    if (!DesktopPoolDestroyShm(&win->retired_pool)) return 0;

    DesktopWindowRemove(win);

    return 1;
}

static void DesktopRetryRollback(void)
{
    for (int i = 0; i < DESKTOP_CLIENT_WINDOW_MAX; i++)
    {
        if (!DesktopWindows[i].used) continue;
        if (!DesktopWindows[i].rollback) continue;

        DesktopWindowCleanup(&DesktopWindows[i]);
    }
}

static void DesktopShmRollback(
    DesktopClientWindow *win,
    s5_shm_t *shm,
    int server_destroyed
){
    if (!win || !shm) return;

    if (!s5ShmDestroy(shm))
    {
        memset(&win->active_pool, 0, sizeof(win->active_pool));
        win->active_pool.valid = 1;
        win->active_pool.registered = 1;
        win->active_pool.generation = 1;
        win->active_pool.shm = *shm;
        win->active_pool.front_buffer = -1;
        win->server_destroyed = server_destroyed;
        win->rollback = 1;
        return;
    }

    DesktopWindowRemove(win);
}

static int DesktopWindowPoolSize(
    int width,
    int height,
    size_t *buffer_size,
    size_t *pool_size
){
    size_t pixels;
    size_t one;
    size_t total;

    if (!buffer_size || !pool_size) return 0;
    if (width <= 0 || height <= 0) return 0;

    if ((size_t)width > ((size_t)-1) / (size_t)height) return 0;
    pixels = (size_t)width * (size_t)height;

    if (pixels > ((size_t)-1) / sizeof(uint32_t)) return 0;
    one = pixels * sizeof(uint32_t);

    if (one > ((size_t)-1) / (size_t)IPC_WINDOW_BUFFER_COUNT) return 0;
    total = one * (size_t)IPC_WINDOW_BUFFER_COUNT;

    if (total == 0) return 0;

    *buffer_size = one;
    *pool_size = total;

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
    size_t buffer_size;
    size_t shm_size;
    DesktopClientWindow *win;

    //looks for title, sizes and if its a window/popup or whatever else
    if (!title) return -1;
    if (strlen(title) >= sizeof(req.title)) return -1;
    if (width <= 0 || height <= 0) return -1;
    if (width > IPC_WINDOW_MAX || height > IPC_WINDOW_MAX) return -1;
    if (x < -IPC_COORD_MAX || x > IPC_COORD_MAX) return -1;
    if (y < -IPC_COORD_MAX || y > IPC_COORD_MAX) return -1;
    if (style != WIN) return -1;

    DesktopRetryRollback();

    win = DesktopWindowReserve();
    if (!win) return -1;

    if (!DesktopWindowPoolSize(width, height, &buffer_size, &shm_size))
    {
        DesktopWindowRemove(win);
        return -1;
    }

    if (!s5ShmCreate(shm_size, &shm))
    {
        DesktopWindowRemove(win);
        return -1;
    }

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
        DesktopShmRollback(win, &shm, 1);
        return -1;
    }

    if (msg.size != sizeof(reply))
    {
        DesktopShmRollback(win, &shm, 1);
        return -1;
    }

    memcpy(&reply, msg.payload, sizeof(reply));

    if (!reply.ok)
    {
        DesktopShmRollback(win, &shm, 1);
        return -1;
    }
    if (reply.id <= 0)
    {
        DesktopShmRollback(win, &shm, 1);
        return -1;
    }

    if (!DesktopWindowAdd(win, reply.id, &shm, width, height, buffer_size))
    {
        win->id = reply.id;
        memset(&win->active_pool, 0, sizeof(win->active_pool));
        win->active_pool.valid = 1;
        win->active_pool.registered = 1;
        win->active_pool.generation = 1;
        win->active_pool.shm = shm;
        win->active_pool.capacity_width = width;
        win->active_pool.capacity_height = height;
        win->active_pool.stride = (uint32_t)width;
        win->active_pool.buffer_size = buffer_size;
        win->active_pool.front_buffer = -1;
        win->server_destroyed = 0;
        win->rollback = 1;

        DesktopWindowCleanup(win);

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

    return DesktopWindowCleanup(win);
}

static int DesktopSyncBuffer(
    DesktopClientWindow *win,
    int dst_buffer,
    int src_buffer
){
    const uint32_t *src;
    uint32_t *dst;
    uint32_t width;
    uint32_t height;
    uint32_t stride;

    if (!win) return 0;
    if (!win->active_pool.valid) return 0;
    if (dst_buffer < 0 || dst_buffer >= IPC_WINDOW_BUFFER_COUNT) return 0;
    if (src_buffer < 0 || src_buffer >= IPC_WINDOW_BUFFER_COUNT) return 0;
    if (dst_buffer == src_buffer) return 0;
    if (win->surface_width == 0 || win->surface_height == 0) return 0;
    if (
        win->surface_width >
            (uint32_t)win->active_pool.capacity_width ||
        win->surface_height >
            (uint32_t)win->active_pool.capacity_height
    ) return 0;

    src = win->active_pool.buffers[src_buffer];
    dst = win->active_pool.buffers[dst_buffer];
    if (!src || !dst) return 0;

    width = win->surface_width;
    height = win->surface_height;
    stride = win->active_pool.stride;
    if (stride < width) return 0;

    if (
        !win->committed_damage_valid ||
        win->committed_damage_count == 0
    ){
        for (uint32_t y = 0; y < height; y++)
        {
            memcpy(
                dst + (size_t)y * stride,
                src + (size_t)y * stride,
                (size_t)width * sizeof(uint32_t)
            );
        }

        return 1;
    }

    if (win->committed_damage_count > DESKTOP_CLIENT_DAMAGE_MAX) return 0;

    for (uint32_t i = 0; i < win->committed_damage_count; i++)
    {
        const s5_rect_t *rect = &win->committed_damage[i];
        int64_t x1 = rect->x;
        int64_t y1 = rect->y;
        int64_t x2 = x1 + rect->width;
        int64_t y2 = y1 + rect->height;
        int copy_w;
        int copy_h;

        if (x1 < 0) x1 = 0;
        if (y1 < 0) y1 = 0;
        if (x2 > (int64_t)width) x2 = (int64_t)width;
        if (y2 > (int64_t)height) y2 = (int64_t)height;
        if (x2 <= x1 || y2 <= y1) continue;

        copy_w = (int)(x2 - x1);
        copy_h = (int)(y2 - y1);

        for (int row = 0; row < copy_h; row++)
        {
            size_t offset =
                (size_t)((int)y1 + row) * stride + (size_t)x1;

            memcpy(
                dst + offset,
                src + offset,
                (size_t)copy_w * sizeof(uint32_t)
            );
        }
    }

    return 1;
}

static int DesktopPoolGrowCapacity(
    int current,
    uint32_t required,
    int *out
){
    size_t capacity;

    if (!out) return 0;
    if (current <= 0) return 0;
    if (required == 0 || required > (uint32_t)INT_MAX) return 0;

    capacity = (size_t)current;

    while (capacity < (size_t)required)
    {
        if (capacity > (size_t)INT_MAX / 2)
        {
            capacity = (size_t)required;
            break;
        }

        capacity *= 2;
    }

    if (capacity < (size_t)required) return 0;
    if (capacity > (size_t)INT_MAX) return 0;

    *out = (int)capacity;

    return 1;
}

static int DesktopPoolInitFromShm(
    DesktopClientPool *pool,
    const s5_shm_t *shm,
    uint64_t generation,
    int width,
    int height,
    size_t buffer_size
){
    uint8_t *base;

    if (!pool || !shm) return 0;
    if (shm->id == 0 || !shm->address) return 0;
    if (generation == 0) return 0;
    if (width <= 0 || height <= 0) return 0;
    if (buffer_size == 0) return 0;
    if (buffer_size > ((size_t)-1) / (size_t)IPC_WINDOW_BUFFER_COUNT) return 0;
    if (shm->size != buffer_size * (size_t)IPC_WINDOW_BUFFER_COUNT) return 0;

    memset(pool, 0, sizeof(*pool));

    base = (uint8_t *)shm->address;

    pool->valid = 1;
    pool->registered = 0;
    pool->generation = generation;
    pool->shm = *shm;
    pool->capacity_width = width;
    pool->capacity_height = height;
    pool->stride = (uint32_t)width;
    pool->buffer_size = buffer_size;
    pool->front_buffer = -1;

    for (int i = 0; i < IPC_WINDOW_BUFFER_COUNT; i++)
    {
        pool->buffers[i] = (uint32_t *)(base + buffer_size * (size_t)i);
        pool->buffer_available[i] = 1;
        pool->release_pending[i] = 0;
        pool->release_serial[i] = 0;
    }

    return 1;
}

static int DesktopPoolFillScaled(
    DesktopClientWindow *win,
    DesktopClientPool *pool,
    uint32_t width,
    uint32_t height
){
    DesktopClientPool *source_pool;
    const uint32_t *source;
    uint32_t source_width;
    uint32_t source_height;

    if (!win || !pool) return 0;
    if (!pool->valid || !pool->buffers[0]) return 0;
    if (!pool->buffers[IPC_WINDOW_BUFFER_COUNT - 1]) return 0;
    if (width == 0 || height == 0) return 0;
    if (width > (uint32_t)pool->capacity_width) return 0;
    if (height > (uint32_t)pool->capacity_height) return 0;
    if (pool->stride < width) return 0;

    source_pool = &win->active_pool;

    if (!source_pool->valid) return 0;
    if (
        source_pool->front_buffer < 0 ||
        source_pool->front_buffer >= IPC_WINDOW_BUFFER_COUNT
    ) return 0;

    source = source_pool->buffers[source_pool->front_buffer];
    if (!source) return 0;

    source_width = win->surface_width;
    source_height = win->surface_height;

    if (source_width == 0 || source_height == 0) return 0;
    if (source_width > (uint32_t)source_pool->capacity_width) return 0;
    if (source_height > (uint32_t)source_pool->capacity_height) return 0;
    if (source_pool->stride < source_width) return 0;

    for (int i = 0; i < IPC_WINDOW_BUFFER_COUNT; i++)
    {
        uint32_t *dst = pool->buffers[i];

        if (!dst) return 0;

        //no pixels should start uninit so it clears all the stride/row
        memset(dst, 0, pool->buffer_size);

        for (uint32_t y = 0; y < height; y++)
        {
            uint32_t sy = (uint32_t)(
                ((uint64_t)y * (uint64_t)source_height) /
                (uint64_t)height
            );
            const uint32_t *src_row;
            uint32_t *dst_row;

            if (sy >= source_height) sy = source_height - 1;

            src_row = source + (size_t)sy * source_pool->stride;
            dst_row = dst + (size_t)y * pool->stride;

            for (uint32_t x = 0; x < width; x++)
            {
                uint32_t sx = (uint32_t)(
                    ((uint64_t)x * (uint64_t)source_width) /
                    (uint64_t)width
                );

                if (sx >= source_width) sx = source_width - 1;

                dst_row[x] = src_row[sx];
            }
        }
    }

    return 1;
}

static int DesktopPoolRegister(
    DesktopClientWindow *win,
    DesktopClientPool *pool
){
    ipc_register_pool_t req;
    ipc_register_pool_reply_t reply;
    ipc_msg_t msg;

    if (!win || !pool) return 0;
    if (!pool->valid || pool->generation == 0) return 0;
    if (pool->shm.id == 0) return 0;
    if (pool->capacity_width <= 0 || pool->capacity_height <= 0) return 0;

    memset(&req, 0, sizeof(req));
    req.id = win->id;
    req.shm_id = pool->shm.id;
    req.pool_generation = pool->generation;
    req.width = (uint32_t)pool->capacity_width;
    req.height = (uint32_t)pool->capacity_height;

    if (!DesktopRequest(
        IM_REGISTERPOOL,
        &req,
        sizeof(req),
        IM_REGISTERPOOLREPLY,
        &msg
    )) return 0;

    if (msg.size != sizeof(reply)) return 0;

    memcpy(&reply, msg.payload, sizeof(reply));

    return reply.ok != 0;
}

static int DesktopAcquireSurface(int window, s5_surface_t *surface)
{
    DesktopClientWindow *win;
    DesktopClientPool *pool;
    int buffer;
    uint32_t width;
    uint32_t height;
    uint64_t configure_serial;

    if (!surface) return -1;
    memset(surface, 0, sizeof(*surface));

    win = DesktopWindowFind(window);
    if (!win) return -1;
    if (win->server_destroyed || win->rollback) return -1;
    if (
        win->acquired_buffer != -1 ||
        win->acquired_generation != 0
    ) return -1;
    if (win->retired_pool.valid) return 0;
    if (!win->active_pool.valid || win->active_pool.generation == 0)
    {
        return -1;
    }
    if (
        win->active_pool.capacity_width <= 0 ||
        win->active_pool.capacity_height <= 0
    ) return -1;
    if (
        win->active_pool.stride <
        (uint32_t)win->active_pool.capacity_width
    ) return -1;
    if (
        win->active_pool.front_buffer < 0 ||
        win->active_pool.front_buffer >= IPC_WINDOW_BUFFER_COUNT
    ) return -1;

    width = win->configure_width;
    height = win->configure_height;
    configure_serial = win->configure_serial;

    if (width == 0 || height == 0) return -1;

    pool = NULL;

    if (win->pending_pool.valid)
    {
        pool = &win->pending_pool;

        if (
            pool->shm.id == 0 ||
            !pool->shm.address ||
            !pool->buffers[0] ||
            !pool->buffers[IPC_WINDOW_BUFFER_COUNT - 1]
        ) return -1;

        if (
            width > (uint32_t)pool->capacity_width ||
            height > (uint32_t)pool->capacity_height
        ) return 0;

        if (!DesktopPoolFillScaled(win, pool, width, height)) return -1;

        if (!pool->registered)
        {
            if (!DesktopPoolRegister(win, pool)) return 0;

            pool->registered = 1;
        }
    }
    else if (
        width > (uint32_t)win->active_pool.capacity_width ||
        height > (uint32_t)win->active_pool.capacity_height
    ){
        s5_shm_t new_shm;
        DesktopClientPool new_pool;
        size_t new_buffer_size;
        size_t new_shm_size;
        int new_capacity_width;
        int new_capacity_height;
        uint64_t next_generation;

        if (win->active_pool.generation == (uint64_t)-1) return 0;

        next_generation = win->active_pool.generation + 1;
        if (next_generation == 0) return 0;

        if (!DesktopPoolGrowCapacity(
            win->active_pool.capacity_width,
            width,
            &new_capacity_width
        )) return 0;

        if (!DesktopPoolGrowCapacity(
            win->active_pool.capacity_height,
            height,
            &new_capacity_height
        )) return 0;

        if (!DesktopWindowPoolSize(
            new_capacity_width,
            new_capacity_height,
            &new_buffer_size,
            &new_shm_size
        )) return 0;

        memset(&new_shm, 0, sizeof(new_shm));

        if (!s5ShmCreate(new_shm_size, &new_shm)) return 0;

        if (!DesktopPoolInitFromShm(
            &new_pool,
            &new_shm,
            next_generation,
            new_capacity_width,
            new_capacity_height,
            new_buffer_size
        )){
            s5ShmDestroy(&new_shm);
            return -1;
        }

        if (
            !DesktopPoolFillScaled(
                win,
                &new_pool,
                width,
                height
            )
        ){
            s5ShmDestroy(&new_shm);
            return 0;
        }

        win->pending_pool = new_pool;
        pool = &win->pending_pool;

        if (!DesktopPoolRegister(win, pool)) return 0;

        pool->registered = 1;
    }
    else
    {
        pool = &win->active_pool;
    }

    if (!pool) return -1;
    if (width > (uint32_t)pool->capacity_width) return 0;
    if (height > (uint32_t)pool->capacity_height) return 0;
    if (pool->stride < width) return 0;

    buffer = -1;
    for (int i = 0; i < IPC_WINDOW_BUFFER_COUNT; i++)
    {
        if (pool == &win->active_pool && i == pool->front_buffer)
        {
            continue;
        }
        if (!pool->buffer_available[i]) continue;
        if (pool->release_pending[i]) continue;
        if (!pool->buffers[i]) continue;

        buffer = i;
        break;
    }

    if (buffer < 0) return 0;

    if (pool == &win->active_pool)
    {
        if (
            !pool->buffers[pool->front_buffer] ||
            !DesktopSyncBuffer(win, buffer, pool->front_buffer)
        ){
            return -1;
        }
    }

    pool->buffer_available[buffer] = 0;
    win->acquired_buffer = buffer;
    win->acquired_width = width;
    win->acquired_height = height;
    win->acquired_configure_serial = configure_serial;
    win->acquired_generation = pool->generation;
    win->damage_count = 0;

    memset(win->damage, 0, sizeof(win->damage));

    surface->pixels = pool->buffers[buffer];
    surface->width = width;
    surface->height = height;
    surface->stride = pool->stride;

    return 1;
}

static int DesktopDamageRectTouches(
    const s5_rect_t *a,
    const s5_rect_t *b
){
    int64_t ax1 = a->x;
    int64_t ay1 = a->y;
    int64_t ax2 = ax1 + a->width;
    int64_t ay2 = ay1 + a->height;
    int64_t bx1 = b->x;
    int64_t by1 = b->y;
    int64_t bx2 = bx1 + b->width;
    int64_t by2 = by1 + b->height;

    return ax1 <= bx2 && bx1 <= ax2 && ay1 <= by2 && by1 <= ay2;
}

static s5_rect_t DesktopDamageRectUnion(
    const s5_rect_t *a,
    const s5_rect_t *b
){
    s5_rect_t out;
    int64_t ax1 = a->x;
    int64_t ay1 = a->y;
    int64_t ax2 = ax1 + a->width;
    int64_t ay2 = ay1 + a->height;
    int64_t bx1 = b->x;
    int64_t by1 = b->y;
    int64_t bx2 = bx1 + b->width;
    int64_t by2 = by1 + b->height;
    int64_t nx = ax1 < bx1 ? ax1 : bx1;
    int64_t ny = ay1 < by1 ? ay1 : by1;
    int64_t ex = ax2 > bx2 ? ax2 : bx2;
    int64_t ey = ay2 > by2 ? ay2 : by2;

    out.x = (int)nx;
    out.y = (int)ny;
    out.width = (int)(ex - nx);
    out.height = (int)(ey - ny);

    return out;
}

static int DesktopDamageRectValid(
    const DesktopClientWindow *win,
    const s5_rect_t *rect
){
    int64_t x2;
    int64_t y2;

    if (!win || !rect) return 0;
    if (win->acquired_width == 0 || win->acquired_height == 0) return 0;
    if (rect->x < 0 || rect->y < 0) return 0;
    if (rect->width <= 0 || rect->height <= 0) return 0;

    x2 = (int64_t)rect->x + (int64_t)rect->width;
    y2 = (int64_t)rect->y + (int64_t)rect->height;

    if (x2 > (int64_t)win->acquired_width) return 0;
    if (y2 > (int64_t)win->acquired_height) return 0;

    return 1;
}

static void DesktopDamageAddRect(
    DesktopClientWindow *win,
    const s5_rect_t *rect
){
    s5_rect_t merged;
    int any;

    merged = *rect;

    do {
        any = 0;

        for (uint32_t i = 0; i < win->damage_count; )
        {
            if (!DesktopDamageRectTouches(&win->damage[i], &merged))
            {
                i++;
                continue;
            }

            //expands the box
            merged = DesktopDamageRectUnion(&win->damage[i], &merged);
            win->damage[i] = win->damage[win->damage_count - 1 ];
            win->damage_count--;
            any = 1;
        }
    } while (any);

    if (win->damage_count >= DESKTOP_CLIENT_DAMAGE_MAX)
    {
        win->damage_count = 1;
        win->damage[0].x = 0;
        win->damage[0].y = 0;
        win->damage[0].width = (int)win->acquired_width;
        win->damage[0].height = (int)win->acquired_height;

        return;
    }

    win->damage[win->damage_count] = merged;
    win->damage_count++;
}

static int DesktopDamageWindow(
    int window,
    const s5_rect_t *rects,
    uint32_t count
) {
    DesktopClientWindow *win;
    uint32_t i;

    win = DesktopWindowFind(window);
    if (!win) return 0;
    if (win->server_destroyed || win->rollback) return 0;
    if (
        win->acquired_buffer < 0 ||
        win->acquired_buffer >= IPC_WINDOW_BUFFER_COUNT
    ) return 0;
    if (win->acquired_width == 0 || win->acquired_height == 0) return 0;

    if (count == 0) return 1;
    if (!rects) return 0;

    for (i = 0; i < count; i++)
    {
        if (!DesktopDamageRectValid(win, &rects[i])) return 0;
    }
    for (i = 0; i < count; i++)
    {
        DesktopDamageAddRect(win, &rects[i]);
    }

    return 1;
}

static int DesktopCommitWindow(int window)
{
    DesktopClientWindow *win;
    DesktopClientPool *pool;
    ipc_commit_window_t req;
    ipc_commit_window_reply_t reply;
    ipc_msg_t msg;
    ipc_damage_rect_t rect;
    uint8_t payload[IPC_MAX_PAYLOAD];
    size_t payload_size;
    uint64_t serial;
    uint32_t i;
    uint32_t acquired_width;
    uint32_t acquired_height;
    uint64_t acquired_configure_serial;
    uint64_t acquired_generation;
    uint32_t commit_count;
    int dimensions_changed;
    int generation_switch;
    int force_full;
    int acquired;
    int old_front;

    win = DesktopWindowFind(window);
    if (!win) return 0;
    if (win->server_destroyed || win->rollback) return 0;

    acquired = win->acquired_buffer;
    if (acquired < 0 || acquired >= IPC_WINDOW_BUFFER_COUNT) return 0;

    acquired_width = win->acquired_width;
    acquired_height = win->acquired_height;
    acquired_configure_serial = win->acquired_configure_serial;
    acquired_generation = win->acquired_generation;

    if (acquired_width == 0 || acquired_height == 0) return 0;
    if (acquired_generation == 0) return 0;

    pool = NULL;

    if (
        win->active_pool.valid &&
        acquired_generation == win->active_pool.generation
    ){
        if (
            win->active_pool.front_buffer < 0 ||
            win->active_pool.front_buffer >= IPC_WINDOW_BUFFER_COUNT ||
            win->active_pool.front_buffer == acquired
        ) return 0;

        pool = &win->active_pool;
    }
    else if (
        win->pending_pool.valid &&
        win->pending_pool.registered &&
        acquired_generation == win->pending_pool.generation
    ){
        if (win->retired_pool.valid) return 0;

        pool = &win->pending_pool;
    }

    if (!pool || !pool->valid) return 0;
    if (!pool->buffers[acquired]) return 0;
    if (
        acquired_width > (uint32_t)pool->capacity_width ||
        acquired_height > (uint32_t)pool->capacity_height
    ) return 0;
    if (pool->stride < acquired_width) return 0;

    generation_switch = pool != &win->active_pool;
    dimensions_changed =
        acquired_width != win->surface_width ||
        acquired_height != win->surface_height
    ;

    force_full = generation_switch || dimensions_changed;

    commit_count = force_full ? 1 : win->damage_count;

    if (commit_count == 0) return 1;
    if (commit_count > DESKTOP_CLIENT_DAMAGE_MAX) return 0;
    if (win->commit_serial == (uint64_t)-1) return 0;
    if (sizeof(req) > (size_t)IPC_MAX_PAYLOAD) return 0;
    if (
        commit_count >
        (size_t)((IPC_MAX_PAYLOAD - sizeof(req)) / sizeof(ipc_damage_rect_t))
    ) return 0;

    payload_size = sizeof(req) + (size_t)commit_count * sizeof(ipc_damage_rect_t);
    if (payload_size > IPC_MAX_PAYLOAD) return 0;

    serial = win->commit_serial + 1;

    memset(&req, 0, sizeof(req));
    req.id = window;
    req.buffer = (uint32_t)acquired;
    req.serial = serial;
    req.count = commit_count;
    req.width = acquired_width;
    req.height = acquired_height;
    req.configure_serial = acquired_configure_serial;
    req.pool_generation = acquired_generation;

    memset(payload, 0, sizeof(payload));
    memcpy(payload, &req, sizeof(req));

    for (i = 0; i < commit_count; i++)
    {
        memset(&rect, 0, sizeof(rect));

        if (force_full)
        {
            rect.x = 0;
            rect.y = 0;
            rect.width = (int)acquired_width;
            rect.height = (int)acquired_height;
        }
        else
        {
            rect.x = win->damage[i].x;
            rect.y = win->damage[i].y;
            rect.width = win->damage[i].width;
            rect.height = win->damage[i].height;
        }

        memcpy(
            payload + sizeof(req) + (size_t)i * sizeof(rect),
            &rect,
            sizeof(rect)
        );
    }

    if (!DesktopRequest(
        IPC_MSG_COMMIT_WINDOW,
        payload,
        (int)payload_size,
        IPC_MSG_COMMIT_WINDOW_REPLY,
        &msg
    )) return 0;

    if (msg.size != sizeof(reply)) return 0;

    memcpy(&reply, msg.payload, sizeof(reply));

    if (!reply.ok) return 0;

    if (generation_switch)
    {
        if (
            !win->active_pool.valid ||
            !win->pending_pool.valid ||
            win->pending_pool.generation != acquired_generation ||
            win->retired_pool.valid
        ) return 0;

        win->retired_pool = win->active_pool;
        win->active_pool = win->pending_pool;
        memset(&win->pending_pool, 0, sizeof(win->pending_pool));
        win->pending_pool.front_buffer = -1;

        win->active_pool.registered = 1;
        win->active_pool.front_buffer = acquired;
        win->active_pool.buffer_available[acquired] = 0;
        win->active_pool.release_pending[acquired] = 0;
        win->active_pool.release_serial[acquired] = 0;

        win->early_release_valid = 0;
        win->early_release_buffer = -1;
        win->early_release_serial = 0;
        win->early_release_generation = 0;
    }
    else
    {
        old_front = win->active_pool.front_buffer;

        win->active_pool.front_buffer = acquired;
        win->active_pool.buffer_available[acquired] = 0;
        win->active_pool.release_pending[acquired] = 0;
        win->active_pool.release_serial[acquired] = 0;

        if (
            win->early_release_valid &&
            win->early_release_generation == win->active_pool.generation &&
            win->early_release_buffer == old_front &&
            win->early_release_serial == serial
        ){
            win->active_pool.buffer_available[old_front] = 1;
            win->active_pool.release_pending[old_front] = 0;
            win->active_pool.release_serial[old_front] = 0;
        }
        else
        {
            win->active_pool.buffer_available[old_front] = 0;
            win->active_pool.release_pending[old_front] = 1;
            win->active_pool.release_serial[old_front] = serial;
        }

        win->early_release_valid = 0;
        win->early_release_buffer = -1;
        win->early_release_serial = 0;
        win->early_release_generation = 0;
    }

    win->commit_serial = serial;
    win->acquired_buffer = -1;
    win->acquired_width = 0;
    win->acquired_height = 0;
    win->acquired_configure_serial = 0;
    win->acquired_generation = 0;
    win->surface_width = acquired_width;
    win->surface_height = acquired_height;

    win->committed_damage_count = commit_count;
    if (force_full)
    {
        win->committed_damage[0].x = 0;
        win->committed_damage[0].y = 0;
        win->committed_damage[0].width = (int)acquired_width;
        win->committed_damage[0].height = (int)acquired_height;
    }
    else
    {
        for (i = 0; i < commit_count; i++)
        {
            win->committed_damage[i] = win->damage[i];
        }
    }
    win->committed_damage_valid = 1;

    win->damage_count = 0;
    memset(win->damage, 0, sizeof(win->damage));

    return 1;
}

static int DesktopPollEvent(s5_event_t *event)
{
    ipc_msg_t msg;
    int got;

    if (!event) return -1;

    memset(event, 0, sizeof(*event));

    if (DesktopPopEvent(event)) return 1;

    for (;;)
    {
        memset(&msg, 0, sizeof(msg));
        got = IpcRecv(&msg);

        if (got < 0) return -1;
        if (got == 0) return 0;

        DesktopHandleAsyncMessage(&msg);

        if (DesktopPopEvent(event)) return 1;
    }
}

//all libdesktop/libs5 implementations here
desktop_api_t desktop =
{
    DesktopCreateWindow,
    DesktopDestroyWindow,
    DesktopDamageWindow,
    DesktopCommitWindow,
    DesktopPollEvent,
    DesktopAcquireSurface
};
