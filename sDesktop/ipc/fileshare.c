//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: fileshare.c
//

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "ipc.h"

#if defined(__linux__) && !defined(__sulfur__)
    #include "linux/fileshare_wait.h"
#endif

static char FileSharePath[IPC_PATH_MAX];
static char FileShareName[IPC_NAME_MAX];
static unsigned int FileShareSeq; //keeps every msg file name unique

//makes the transport dir
// if already there its fine
static int FileShareMakeDir(const char *path)
{
    char buf[IPC_PATH_MAX];
    size_t len;
    size_t i;

    len = strlen(path);
    if (len == 0 || len >= sizeof(buf)) return 0;

    memcpy(buf, path, len + 1);

    while (len > 1 && buf[len - 1] == '/')
    {
        buf[--len] = '\0';
    }
    for (i = 1; i < len; i++)
    {
        if (buf[i] != '/') continue;

        buf[i] = '\0';
        mkdir(buf, 0777);
        buf[i] = '/';
    }

    mkdir(buf, 0777);
    return 1;
}

static int FileShareCreate(const char *path)
{
    #ifdef __sulfur__
        //sulfurOS doesnt have mode support
        return (int)open(path, O_WRONLY | O_CREAT | O_TRUNC);
    #else
        return open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    #endif
}

int FileShareInit(const char *path, const char *name)
{
    DIR *dir;

    if (!path || !name) return 0;

    if (strlen(path) == 0 || strlen(path) >= sizeof(FileSharePath)) return 0;
    if (strlen(name) == 0 || strlen(name) >= sizeof(FileShareName)) return 0;

    snprintf(FileSharePath, sizeof(FileSharePath), "%s", path);
    snprintf(FileShareName, sizeof(FileShareName), "%s", name);

    FileShareMakeDir(FileSharePath);

    dir = opendir(FileSharePath);
    if (!dir) return 0;

    closedir(dir);
    FileShareSeq = 0;

    return 1;
}

#if defined(__linux__) && !defined(__sulfur__)
    const char *LinuxFileSharePath(void)
    {
        return FileSharePath;
    }
#endif

int FileShareUnInit(void)
{
    FileSharePath[0] = '\0';
    FileShareName[0] = '\0';
    FileShareSeq = 0;

    return 1;
}

int FileShareSend(const ipc_msg_t *msg)
{
    char tmp[IPC_PATH_MAX + 64];
    char path[IPC_PATH_MAX + 64];
    unsigned int id;
    int fd;
    long wrote;

    if (!msg) return 0;
    if (msg->size < 0 || msg->size > IPC_MAX_PAYLOAD) return 0;
    if (msg->to[0] == '\0') return 0;

    id = ++FileShareSeq;

    snprintf(tmp, sizeof(tmp), "%s/tmp-%d-%u", FileSharePath, (int)getpid(), id);
    snprintf(path, sizeof(path), "%s/msg-%d-%u", FileSharePath, (int)getpid(), id);

    fd = FileShareCreate(tmp);
    if (fd < 0) return 0;

    wrote = (long)write(fd, msg, sizeof(*msg));
    close(fd);

    if (wrote != (long)sizeof(*msg))
    {
        remove(tmp);
        return 0;
    }

    //only shows the message after it is complete
    if (rename(tmp, path) != 0)
    {
        remove(tmp);
        return 0;
    }

    return 1;
}

int FileShareRecv(ipc_msg_t *msg)
{
    DIR *dir;
    struct dirent *ent;

    if (!msg) return -1;

    dir = opendir(FileSharePath);
    if (!dir) return -1;

    while ((ent = readdir(dir)) != NULL)
    {
        char path[IPC_PATH_MAX + 512];
        ipc_msg_t tmp;
        long got;
        int fd;

        //tmp files are still written, skips them
        if (strncmp(ent->d_name, "msg-", 4) != 0) continue;

        snprintf(path, sizeof(path), "%s/%s", FileSharePath, ent->d_name);

        fd = open(path, O_RDONLY);
        if (fd < 0) continue;

        got = (long)read(fd, &tmp, sizeof(tmp));
        close(fd);

        if (got != (long)sizeof(tmp))
        {
            remove(path);
            continue;
        }

        tmp.from[IPC_NAME_MAX - 1] = '\0';
        tmp.to[IPC_NAME_MAX - 1] = '\0';

        if (tmp.size < 0 || tmp.size > IPC_MAX_PAYLOAD)
        {
            remove(path);
            continue;
        }

        //leaves it for the specific process
        if (strcmp(tmp.to, FileShareName) != 0) continue;

        remove(path);
        *msg = tmp;
        closedir(dir);

        return 1;
    }

    closedir(dir);

    return 0;
}
