//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: main.c
//

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../libdesktop/src/internal/winshm.h"

int main(void)
{
    const size_t size = 4096;
    const uint64_t value1 = 0x1122334455667788ULL;
    const uint64_t value2 = 0xCAFEBABE12345678ULL;
    uint64_t seen = 0;
    s5_shm_t first;
    s5_shm_t second;

    if (!s5ShmCreate(size, &first))
    {
        printf("shmtest: error 1\n");
        return 1;
    }

    if (!s5ShmAttach(first.id, size, &second))
    {
        printf("shmtest: error 2 \n");
        s5ShmDetach(&first);
        return 1;
    }

    memcpy(first.address, &value1, sizeof(value1));

    memcpy(&seen, second.address, sizeof(seen));
    if (seen != value1)
    {
        printf("shmtest: error 3\n");
        s5ShmDetach(&second);
        s5ShmDetach(&first);
        return 1;
    }

    memcpy(second.address, &value2, sizeof(value2));

    memcpy(&seen, first.address, sizeof(seen));
    if (seen != value2)
    {
        printf("shmtest: error 4\n");
        s5ShmDetach(&second);
        s5ShmDetach(&first);
        return 1;
    }

    if (!s5ShmDetach(&second))
    {
        printf("shmtest: error 5\n");
        s5ShmDetach(&first);
        return 1;
    }

    if (!s5ShmDetach(&first))
    {
        printf("shmtest: error 6\n");
        return 1;
    }

    printf("s5Shm: WORKING!!\n");

    return 0;
}
