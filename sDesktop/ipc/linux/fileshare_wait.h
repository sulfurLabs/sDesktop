//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: fileshare_wait.h
//

#ifndef FILESHARE_WAIT_H
#define FILESHARE_WAIT_H 1

const char *LinuxFileSharePath(void);

void LinuxFileShareWaitInit(const char *path);
void LinuxFileShareWaitUnInit(void);

int LinuxFileShareWaitFd(void);
int LinuxFileShareWaitDrain(void);

#endif
