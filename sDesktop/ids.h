//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: ids.h
//

#ifndef IDS_H
#define IDS_H 1

//reserved ID endings
#define WINCLOSE          "Close16"
#define WINFILL            "Fill16"
#define WINMIN              "min16"
#define TASKBARMENU       "Start16"

int DesktopIdMatch(
    const char *full_id,
    const char *suffix
);

#endif
