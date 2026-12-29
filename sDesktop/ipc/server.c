//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: server.c
//

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libs5/s5_0.1.h>
#include <libs5/win.h>

#include "server.h"
#include "ipc.h"
#include "../window/window.h"
#include "../shm/layer.h"

#if defined(__linux__) && !defined(__sulfur__)
    #include "linux/fileshare_wait.h"
#endif

static int DesktopTitleOk(const char *title)
{
    for (int i = 0; i < IPC_TITLE_MAX; i++)
    {
        if (title[i] == '\0') return 1;
    }

    return 0;
}

static int DesktopWindowValid(const ipc_create_window_t *req)
{
    if (!req) return 0;
    if (!DesktopTitleOk(req->title)) return 0;
    if (req->x < -IPC_COORD_MAX || req->x > IPC_COORD_MAX) return 0;
    if (req->y < -IPC_COORD_MAX || req->y > IPC_COORD_MAX) return 0;
    if (req->width <= 0 || req->width > IPC_WINDOW_MAX) return 0;
    if (req->height <= 0 || req->height > IPC_WINDOW_MAX) return 0;
    if (req->style != WIN) return 0;
    if (req->shm_id == 0) return 0;

    return 1;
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

static int DesktopWindowPoolSizes(
    uint32_t width,
    uint32_t height,
    size_t *buffer_size,
    size_t *pool_size
){
    size_t pixels;
    size_t one;
    size_t total;

    if (!buffer_size || !pool_size) return 0;
    if (width == 0 || height == 0) return 0;
    if (width > (uint32_t)INT_MAX || height > (uint32_t)INT_MAX) return 0;

    if ((size_t)width > ((size_t)-1) / (size_t)height) return 0;
    pixels = (size_t)width * (size_t)height;

    if (pixels > ((size_t)-1) / sizeof(uint32_t)) return 0;
    one = pixels * sizeof(uint32_t);

    if (one > ((size_t)-1) / (size_t)IPC_WINDOW_BUFFER_COUNT) return 0;
    total = one * (size_t)IPC_WINDOW_BUFFER_COUNT;

    if (total == 0) return 0;
    if ((uint64_t)total > (uint64_t)INT64_MAX) return 0;

    *buffer_size = one;
    *pool_size = total;

    return 1;
}

static int DesktopWindowSetupPool(
    window_t *win,
    size_t buffer_size
){
    uint8_t *base;
    window_pool_t *pool;

    if (!win) return 0;

    pool = &win->active_pool;

    if (!pool->shm.mapping) return 0;
    if (buffer_size == 0) return 0;
    if (buffer_size > ((size_t)-1) / (size_t)IPC_WINDOW_BUFFER_COUNT) return 0;
    if (pool->shm.size != buffer_size * (size_t)IPC_WINDOW_BUFFER_COUNT) return 0;

    base = (uint8_t *)pool->shm.mapping;

    for (int i = 0; i < IPC_WINDOW_BUFFER_COUNT; i++)
    {
        pool->buffers[i] = (uint32_t *)(
            base + buffer_size * (size_t)i
        );
    }

    memset(&win->pending_pool, 0, sizeof(win->pending_pool));
    memset(&win->retired_pool, 0, sizeof(win->retired_pool));

    pool->valid = 1;
    pool->mapped = 1;
    pool->rendered = 0;
    pool->generation = 1;
    pool->width = win->client_width;
    pool->height = win->client_height;
    pool->stride = win->client_width;
    pool->buffer_size = buffer_size;

    win->front_buffer = 0;
    win->front_width = win->client_width;
    win->front_height = win->client_height;
    win->release_pending = 0;
    win->release_buffer = -1;
    win->release_serial = 0;
    win->commit_serial = 0;
    win->commit_buffer = -1;
    win->commit_generation = 0;

    //shm pool = client render source
    if (win->buffer)
    {
        free(win->buffer);
        win->buffer = NULL;
    }

    return 1;
}

static int DesktopDamageRectValid(
    int width,
    int height,
    const ipc_damage_rect_t *rect
){
    int64_t x2;
    int64_t y2;

    if (width <= 0 || height <= 0) return 0;
    if (!rect) return 0;
    if (rect->x < 0 || rect->y < 0) return 0;
    if (rect->width <= 0 || rect->height <= 0) return 0;

    x2 = (int64_t)rect->x + (int64_t)rect->width;
    y2 = (int64_t)rect->y + (int64_t)rect->height;

    if (x2 > (int64_t)width) return 0;
    if (y2 > (int64_t)height) return 0;

    return 1;
}

static int DesktopIpcReply(
    const ipc_msg_t *req,
    int type,
    const void *data,
    int size
){
    ipc_msg_t reply;

    if (!req) return 0;
    if (size < 0 || size > IPC_MAX_PAYLOAD) return 0;

    memset(&reply, 0, sizeof(reply));
    reply.type = type;
    reply.size = size;
    reply.id = req->id; //sends the original id back so the client can match
    snprintf(reply.to, sizeof(reply.to), "%s", req->from);

    if (data && size) memcpy(reply.payload, data, size);

    return IpcSend(&reply);
}

static int DesktopSendBufferRelease(window_t *win)
{
    ipc_msg_t msg;
    ipc_buffer_release_t release;

    if (!win) return 0;
    if (!win->release_pending) return 0;
    if (!win->owner[0]) return 0;
    if (!win->active_pool.valid || win->active_pool.generation == 0) return 0;
    if (
        win->release_buffer < 0 ||
        win->release_buffer >= IPC_WINDOW_BUFFER_COUNT
    ) return 0;

    memset(&release, 0, sizeof(release));
    release.id = win->id;
    release.buffer = (uint32_t)win->release_buffer;
    release.serial = win->release_serial;
    release.pool_generation = win->active_pool.generation;
    release.whole_pool = 0;

    memset(&msg, 0, sizeof(msg));
    msg.type = IM_BUFFERRELEASE;
    msg.size = sizeof(release);
    msg.id = 0;

    snprintf(msg.to, sizeof(msg.to), "%s", win->owner);
    memcpy(msg.payload, &release, sizeof(release));

    if (!IpcSend(&msg)) return 0;

    win->release_pending = 0;
    win->release_buffer = -1;
    win->release_serial = 0;

    return 1;
}

static int DesktopSendRetiredRelease(window_t *win)
{
    ipc_msg_t msg;
    ipc_buffer_release_t release;

    if (!win) return 0;
    if (!win->retired_pool.valid) return 0;
    if (win->retired_pool.mapped) return 0;
    if (!win->owner[0]) return 0;
    if (win->retired_pool.generation == 0) return 0;

    memset(&release, 0, sizeof(release));
    release.id = win->id;
    release.pool_generation = win->retired_pool.generation;
    release.whole_pool = 1;

    memset(&msg, 0, sizeof(msg));
    msg.type = IM_BUFFERRELEASE;
    msg.size = sizeof(release);
    msg.id = 0;

    snprintf(msg.to, sizeof(msg.to), "%s", win->owner);
    memcpy(msg.payload, &release, sizeof(release));

    if (!IpcSend(&msg)) return 0;

    memset(&win->retired_pool, 0, sizeof(win->retired_pool));

    return 1;
}

static int DesktopRetirePool(window_t *win)
{
    if (!win) return 0;
    if (!win->retired_pool.valid) return 0;
    if (!win->retired_pool.rendered) return 0;

    if (win->retired_pool.mapped)
    {
        if (!ShmUnmap(&win->retired_pool.shm)) return 0;
        win->retired_pool.mapped = 0;
    }

    return DesktopSendRetiredRelease(win);
}

void DesktopIpcReleaseBuffers(wm_t *wm)
{
    if (!wm) return;

    for (int i = 0; i < wm->count; i++)
    {
        window_t *win = wm->windows[i];

        if (!win) continue;
        //if (!win->release_pending) continue;

        if (win->release_pending) DesktopSendBufferRelease(win);
        if (win->retired_pool.valid) DesktopRetirePool(win);
    }
}

static int DesktopSendWindowResize(window_t *win)
{
    ipc_msg_t msg;
    ipc_window_resize_t resize_event;

    if (!win) return 0;
    if (!win->resize_pending) return 0;
    if (!win->owner[0]) return 0;
    if (win->id <= 0) return 0;
    if (win->resize_width <= 0 || win->resize_height <= 0) return 0;
    if (win->resize_serial == 0) return 0;

    memset(&resize_event, 0, sizeof(resize_event));
    resize_event.id = win->id;
    resize_event.width = (uint32_t)win->resize_width;
    resize_event.height = (uint32_t)win->resize_height;
    resize_event.serial = win->resize_serial;

    memset(&msg, 0, sizeof(msg));
    msg.type = IM_WINDOWRESIZE;
    msg.size = sizeof(resize_event);
    msg.id = 0;

    snprintf(msg.to, sizeof(msg.to), "%s", win->owner);
    memcpy(msg.payload, &resize_event, sizeof(resize_event));

    if (!IpcSend(&msg)) return 0;

    win->resize_pending = 0;
    win->resize_width = 0;
    win->resize_height = 0;
    win->resize_serial = 0;

    return 1;
}

void DesktopIpcResizeWindows(wm_t *wm)
{
    if (!wm) return;

    for (int i = 0; i < wm->count; i++)
    {
        window_t *win = wm->windows[i];

        if (!win) continue;
        if (!win->resize_pending) continue;

        DesktopSendWindowResize(win);
    }
}

int DesktopIpcInit(void)
{
    if (!IpcInit(NULL, IPC_DESKTOP_NAME)) return 0;

    #if defined(__linux__) && !defined(__sulfur__)
        LinuxFileShareWaitInit(LinuxFileSharePath());
    #endif

    return 1;
}

//literally just alias
void DesktopIpcUnInit(void)
{
    #if defined(__linux__) && !defined(__sulfur__)
        LinuxFileShareWaitUnInit();
    #endif

    IpcUnInit();
}

static void DesktopIpcHandleMessage(wm_t *wm, ipc_msg_t msg)
{
    //ipc_msg_t msg;
    ipc_abi_req_t abi_req;
    ipc_abi_reply_t abi_reply;
    ipc_create_window_t win_req;
    ipc_create_window_reply_t win_reply;
    ipc_destroy_window_t destroy_req;
    ipc_destroy_window_reply_t destroy_reply;
    ipc_commit_window_t commit_req;
    ipc_commit_window_reply_t commit_reply;
    ipc_register_pool_t register_req;
    ipc_register_pool_reply_t register_reply;
    ipc_damage_rect_t damage_rect;
    window_pool_t new_pool;
    window_pool_t *commit_pool;
    int commit_pending;
    window_t *created = NULL;
    window_t *target = NULL;
    size_t buffer_size;
    size_t shm_size;
    size_t damage_msg_size;
    int valid;
    uint32_t i;
    int scaled;

    //if (IpcRecv(&msg) <= 0) return;

    if (msg.type == IPC_MSG_PING)
    {
        DesktopIpcReply(&msg, IPC_MSG_PONG, NULL, 0);
        return;
    }

    if (msg.type == IPC_MSG_ABI)
    {
        memset(&abi_reply, 0, sizeof(abi_reply));
        abi_reply.version = S5_ABI_VERSION;

        if (msg.size == sizeof(abi_req))
        {
            memcpy(&abi_req, msg.payload, sizeof(abi_req));
            abi_reply.ok = abi_req.version == S5_ABI_VERSION;
        }

        DesktopIpcReply(
            &msg,
            IPC_MSG_ABI_REPLY,
            &abi_reply,
            sizeof(abi_reply)
        );

        return;
    }

    if (msg.type == IPC_MSG_CREATE_WINDOW)
    {
        memset(&win_reply, 0, sizeof(win_reply));
        win_reply.id = -1;

        if (msg.size == sizeof(win_req) && wm)
        {
            memcpy(&win_req, msg.payload, sizeof(win_req));

            if (
                DesktopWindowValid(&win_req) &&
                DesktopWindowPoolSize(
                    win_req.width,
                    win_req.height,
                    &buffer_size,
                    &shm_size
                )
            )
            {
                //shm_size = (size_t)win_req.width * (size_t)win_req.height * sizeof(uint32_t);

                created = WMCreateWindow(
                    wm,
                    win_req.x,
                    win_req.y,
                    win_req.width,
                    win_req.height
                );

                if (created)
                {
                    snprintf(created->owner, sizeof(created->owner), "%s", msg.from);

                    if (!ShmMap(
                        (shm_id_t)win_req.shm_id,
                        shm_size,
                        &created->active_pool.shm
                    ))
                    {
                        WMDestroyWindow(wm, created);
                        created = NULL;
                    }
                    else
                    {
                        created->active_pool.mapped = 1;

                        if (!DesktopWindowSetupPool(created, buffer_size))
                        {
                            WMDestroyWindow(wm, created);
                            created = NULL;
                        }
                        else if (WindowSetTitle(created, win_req.title))
                        {
                            win_reply.ok = 1;
                            win_reply.id = created->id;
                        }
                        else
                        {
                            //dont keep a window which never got its title
                            WMDestroyWindow(wm, created);
                            created = NULL;
                        }
                    }
                }
            }
        }

        if (!DesktopIpcReply(
            &msg,
            IPC_MSG_CREATE_WINDOW_REPLY,
            &win_reply,
            sizeof(win_reply)
        )){
            //client never got the id so the window is useless
            if (created) WMDestroyWindow(wm, created);
        }

        return;
    }

    if (msg.type == IM_REGISTERPOOL)
    {
        memset(&register_reply, 0, sizeof(register_reply));

        if (msg.size == (int)sizeof(register_req) && wm)
        {
            memcpy(&register_req, msg.payload, sizeof(register_req));

            if (
                register_req.id > 0 &&
                register_req.shm_id != 0 &&
                register_req.pool_generation != 0 &&
                register_req.width > 0 &&
                register_req.height > 0
            ){
                target = WMWindowById(wm, register_req.id);

                if (
                    target &&
                    target->comp &&
                    target->owner[0] &&
                    strcmp(target->owner, msg.from) == 0 &&
                    target->active_pool.valid &&
                    target->active_pool.generation != 0
                ){
                    if (target->pending_pool.valid)
                    {
                        if (
                            register_req.pool_generation == target->pending_pool.generation &&
                            (shm_id_t)register_req.shm_id == target->pending_pool.shm.id &&
                            register_req.width == (uint32_t)target->pending_pool.width &&
                            register_req.height == (uint32_t)target->pending_pool.height
                        ){
                            register_reply.ok = 1;
                        }
                    }
                    else
                    {
                        valid = 1;

                        if (
                            register_req.pool_generation <=
                            target->active_pool.generation
                        ){
                            valid = 0;
                        }

                        if (
                            valid &&
                            target->retired_pool.valid &&
                            register_req.pool_generation <= target->retired_pool.generation
                        ){
                            valid = 0;
                        }

                        if (
                            valid &&
                            !DesktopWindowPoolSizes(
                                register_req.width,
                                register_req.height,
                                &buffer_size,
                                &shm_size
                            )
                        ){
                            valid = 0;
                        }

                        if (valid)
                        {
                            memset(&new_pool, 0, sizeof(new_pool));

                            if (!ShmMap(
                                (shm_id_t)register_req.shm_id,
                                shm_size,
                                &new_pool.shm
                            )){
                                valid = 0;
                            }
                            else if (
                                new_pool.shm.id != (shm_id_t)register_req.shm_id ||
                                new_pool.shm.size != shm_size ||
                                !new_pool.shm.mapping
                            ){
                                ShmUnmap(&new_pool.shm);
                                valid = 0;
                            }

                            if (valid)
                            {
                                uint8_t *base = (uint8_t *)new_pool.shm.mapping;

                                new_pool.valid = 1;
                                new_pool.mapped = 1;
                                new_pool.rendered = 0;
                                new_pool.generation = register_req.pool_generation;
                                new_pool.buffer_size = buffer_size;
                                new_pool.width = (int)register_req.width;
                                new_pool.height = (int)register_req.height;
                                new_pool.stride = (int)register_req.width;

                                for (
                                    i = 0;
                                    i < (uint32_t)IPC_WINDOW_BUFFER_COUNT;
                                    i++
                                ){
                                    new_pool.buffers[i] = (uint32_t *)(
                                        base + buffer_size * (size_t)i
                                    );
                                }

                                target->pending_pool = new_pool;
                                register_reply.ok = 1;
                            }
                        }
                    }
                }
            }
        }

        DesktopIpcReply(
            &msg,
            IM_REGISTERPOOLREPLY,
            &register_reply,
            sizeof(register_reply)
        );

        return;
    }

    if (msg.type == IPC_MSG_COMMIT_WINDOW)
    {
        memset(&commit_reply, 0, sizeof(commit_reply));

        if (msg.size >= (int)sizeof(commit_req) && wm)
        {
            memcpy(&commit_req, msg.payload, sizeof(commit_req));

            if (commit_req.count <= IPC_DAMAGE_MAX_RECTS)
            {
                damage_msg_size = sizeof(commit_req) + (size_t)commit_req.count * sizeof(ipc_damage_rect_t);

                if ((size_t)msg.size == damage_msg_size && commit_req.id > 0)
                {
                    target = WMWindowById(wm, commit_req.id);

                    if (
                        target &&
                        target->comp &&
                        target->owner[0] &&
                        strcmp(target->owner, msg.from) == 0 &&
                        target->active_pool.valid &&
                        target->active_pool.mapped &&
                        target->active_pool.generation != 0 &&
                        target->active_pool.width > 0 &&
                        target->active_pool.height > 0 &&
                        target->active_pool.stride >= target->active_pool.width &&
                        target->front_buffer >= 0 &&
                        target->front_buffer < IPC_WINDOW_BUFFER_COUNT
                    ){
                        commit_pool = NULL;
                        commit_pending = 0;

                        if (
                            commit_req.pool_generation != 0 &&
                            commit_req.pool_generation == target->active_pool.generation
                        ){
                            commit_pool = &target->active_pool;
                        }
                        else if (
                            commit_req.pool_generation != 0 &&
                            target->pending_pool.valid &&
                            target->pending_pool.mapped &&
                            commit_req.pool_generation == target->pending_pool.generation
                        ){
                            commit_pool = &target->pending_pool;
                            commit_pending = 1;
                        }

                        valid = commit_pool != NULL;

                        if (
                            valid &&
                            (
                                !commit_pool->buffers[0] ||
                                !commit_pool->buffers[
                                    IPC_WINDOW_BUFFER_COUNT - 1
                                ]
                            )
                        ){
                            valid = 0;
                        }

                        if (
                            valid &&
                            (
                                commit_req.width == 0 ||
                                commit_req.height == 0 ||
                                commit_req.width > (uint32_t)commit_pool->width ||
                                commit_req.height > (uint32_t)commit_pool->height ||
                                commit_pool->width <= 0 ||
                                commit_pool->height <= 0 ||
                                commit_pool->stride < (int)commit_req.width
                            )
                        ){
                            valid = 0;
                        }

                        if (
                            valid &&
                            commit_req.configure_serial >
                            target->configure_serial
                        ){
                            valid = 0;
                        }

                        for (i = 0; valid && i < commit_req.count; i++)
                        {
                            memcpy(
                                &damage_rect,
                                msg.payload + sizeof(commit_req) + (size_t)i * sizeof(damage_rect),
                                sizeof(damage_rect)
                            );

                            if (!DesktopDamageRectValid(
                                (int)commit_req.width,
                                (int)commit_req.height,
                                &damage_rect
                            )){
                                valid = 0;
                                break;
                            }
                        }

                        if (
                            valid &&
                            (
                                commit_req.buffer >=
                                (uint32_t)IPC_WINDOW_BUFFER_COUNT ||
                                !commit_pool->buffers[commit_req.buffer]
                            )
                        ){
                            valid = 0;
                        }

                        if (valid && commit_req.serial == 0)
                        {
                            valid = 0;
                        }

                        if (
                            valid &&
                            commit_req.serial == target->commit_serial &&
                            commit_req.buffer == (uint32_t)target->commit_buffer &&
                            commit_req.pool_generation == target->commit_generation
                        ){
                            //duplicate retry of accepted commit
                            commit_reply.ok = 1;
                        }
                        else if (valid)
                        {
                            if (commit_pending)
                            {
                                if (target->release_pending)
                                {
                                    valid = 0;
                                }
                                else if (target->retired_pool.valid)
                                {
                                    valid = 0;
                                }
                            }
                            else if (
                                commit_req.buffer ==
                                (uint32_t)target->front_buffer
                            ){
                                valid = 0;
                            }
                            else if (target->release_pending)
                            {
                                valid = 0;
                            }

                            if (
                                valid &&
                                (
                                    target->commit_serial == (uint64_t)-1 ||
                                    commit_req.serial != target->commit_serial + 1
                                )
                            ){
                                valid = 0;
                            }

                            if (valid && commit_req.count == 0)
                            {
                                //empty damage list is a no-op
                                commit_reply.ok = 1;
                            }
                            else if (valid && commit_pending)
                            {
                                target->retired_pool = target->active_pool;
                                target->retired_pool.valid = 1;
                                target->retired_pool.mapped = 1;
                                target->retired_pool.rendered = 0;

                                target->active_pool = target->pending_pool;
                                target->active_pool.rendered = 0;

                                memset(
                                    &target->pending_pool,
                                    0,
                                    sizeof(target->pending_pool)
                                );

                                target->front_buffer = (int)commit_req.buffer;
                                target->front_width = (int)commit_req.width;
                                target->front_height = (int)commit_req.height;
                                target->release_pending = 0;
                                target->release_buffer = -1;
                                target->release_serial = 0;
                                target->commit_serial = commit_req.serial;
                                target->commit_buffer = (int)commit_req.buffer;
                                target->commit_generation = commit_req.pool_generation;

                                //generation switch always needs a full redraw
                                CompDamage(
                                    target->comp,
                                    target->x + target->client_x,
                                    target->y + target->client_y,
                                    target->client_width,
                                    target->client_height
                                );

                                commit_reply.ok = 1;
                            }
                            else if (valid)
                            {
                                int old_front = target->front_buffer;

                                target->front_buffer = (int)commit_req.buffer;
                                target->front_width = (int)commit_req.width;
                                target->front_height = (int)commit_req.height;
                                target->release_pending = 1;
                                target->release_buffer = old_front;
                                target->release_serial = commit_req.serial;
                                target->commit_serial = commit_req.serial;
                                target->commit_buffer = (int)commit_req.buffer;
                                target->commit_generation = commit_req.pool_generation;

                                scaled = 0;
                                if (
                                    target->front_width != target->client_width ||
                                    target->front_height != target->client_height ||
                                    commit_pool->stride < target->front_width
                                ) scaled = 1;

                                if (scaled)
                                {
                                    //scaled shm content cannot be mapped exactly
                                    CompDamage(
                                        target->comp,
                                        target->x + target->client_x,
                                        target->y + target->client_y,
                                        target->client_width,
                                        target->client_height
                                    );
                                }
                                else
                                {
                                    for (i = 0; i < commit_req.count; i++)
                                    {
                                        memcpy(
                                            &damage_rect,
                                            msg.payload + sizeof(commit_req) + (size_t)i * sizeof(damage_rect),
                                            sizeof(damage_rect)
                                        );

                                        CompDamage(
                                            target->comp,
                                            target->x + target->client_x + damage_rect.x,
                                            target->y + target->client_y + damage_rect.y,
                                            damage_rect.width,
                                            damage_rect.height
                                        );
                                    }
                                }

                                commit_reply.ok = 1;
                            }
                        }
                    }
                }
            }
        }

        DesktopIpcReply(
            &msg,
            IPC_MSG_COMMIT_WINDOW_REPLY,
            &commit_reply,
            sizeof(commit_reply)
        );

        return;
    }

    if (msg.type == IPC_MSG_DESTROY_WINDOW)
    {
        memset(&destroy_reply, 0, sizeof(destroy_reply));

        if (msg.size == sizeof(destroy_req) && wm)
        {
            memcpy(&destroy_req, msg.payload, sizeof(destroy_req));

            if (destroy_req.id > 0)
            {
                target = WMWindowById(wm, destroy_req.id);

                if (
                    target &&
                    target->owner[0] &&
                    strcmp(target->owner, msg.from) == 0
                ){
                    destroy_reply.ok = WMDestroyWindow(wm, target);
                }
            }
        }

        DesktopIpcReply(
            &msg,
            IPC_MSG_DESTROY_WINDOW_REPLY,
            &destroy_reply,
            sizeof(destroy_reply)
        );
    }
}

void DesktopIpcProcess(wm_t *wm)
{
    ipc_msg_t msg;

    for (;;)
    {
        int got = IpcRecv(&msg);

        if (got == 0) return; //no message available
        if (got < 0) return; //receive failed

        DesktopIpcHandleMessage(wm, msg);
    }
}
