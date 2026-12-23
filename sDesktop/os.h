//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: os.h
//

#ifndef OS_H
#define OS_H 1

//oss/OSS/Oss (operating system specific)
//
#ifdef __sulfur__
    #include <sys/fb.h>
    #include <sys/input.h>
    #include <fcntl.h>
    #include <unistd.h>
    #include <time.h>

    #define GREETER "sulfurOS" //the greeting message

    #define FB_DEV "/dev/fb0"
    #define MS_DEV "/dev/mouse"
    #define KB_DEV "/dev/kbd0"
#elif __avory__
    #include <fcntl.h>
    #include <sys/mount.h>
    #include <sys/stat.h>
    #include <unistd.h>

    #define GREETER "AvoryOS"

    #define FB_DEV "/dev/dri/card0" //gpu
    #define MS_DEV "/dev/input/event0"
    #define KB_DEV "/dev/input/event1"
#elif defined(__linux__)
    //linux specific code
    #include <linux/fb.h>
    #include <fcntl.h>
    #include <sys/mount.h>
    #include <sys/stat.h>
    #include <unistd.h>

    #define GREETER "Linux"

    #define FB_DEV "/dev/fb0"
    #define MS_DEV "/dev/input/mice" //event
    #define KB_DEV ""//also event
/*
    static inline int OssOpenKeyboard(void)
    {
        //input is uhh.. a bit different on linux... ._.
        return 0;
    }
*/
#endif

#endif
