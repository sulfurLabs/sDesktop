//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: shortcuts.h
//

#ifndef KEYS_H
#define KEYS_H 1

//the important $mod key
#define SHORTCUT_MOD KEY_LEFTMETA

#if defined(__linux__) && !defined(__sulfur__)
    //linux input key codes
    #define KEY_LEFTMETA   125
    #define KEY_RIGHTMETA  126
    #define KEY_LEFTSHIFT   42
    #define KEY_RIGHTSHIFT  54
    #define KEY_R           19
    #define KEY_W           17
#elif defined(__sulfur__) && !defined(__linux__)
    //sulfur input key codes
    #define KEY_LEFTMETA   125
    #define KEY_RIGHTMETA  126
    #define KEY_LEFTSHIFT   42
    #define KEY_RIGHTSHIFT  54
    #define KEY_R           19
    #define KEY_W           17
#endif

//modifier flags
#define SHORTCUT_MOD_NONE  0
#define SHORTCUT_MOD_SHIFT (1 << 0)

#endif
