//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: cfg.h
//

#ifndef PUI_CFG_H
#define PUI_CFG_H 1

#define PUI_NAME_MAX          64 //names defines and local ids
#define PUI_ID_MAX           128 //full id
//#ifndef PUI_ARGS_MAX
#define PUI_ARGS_MAX        1024 //nested calls r many args
//#endif
#define PUI_PATH_MAX         256
#define PUI_DEPTH_MAX          8 //nesting limit (define + include files)

#ifndef PUI_SYSTEM_RESOURCE_DIR
    #ifdef __sulfur__
        #define PUI_SYSTEM_RESOURCE_DIR "/system"
    #else
        #define PUI_SYSTEM_RESOURCE_DIR "/usr/share/sdesktop"
    #endif
#endif

#define PUI_NEST_MAX          32
#define PUI_ARRAY_MAX         32
#define PUI_NODES_MAX        512
#define PUI_INCLUDES_MAX      16
#define PUI_SCAN_MAX           8 //nested args text depth
#define PUI_FUNCTIONS_MAX     64 //the stylesheet should still be simple ig
#define PUI_DEFINES_MAX       32

//default styles
#define PUI_BUTTON_W 64 //otherwise the button wouldnt be visible

#endif
