#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Copyright (c) 2026 sulfurLabs
#
# PROJECT: sDesktop
# FILE: Makefile
#

CC := x86_64-elf-gcc
LD := x86_64-elf-ld

DESKTOP := ../..
LIBC    := $(DESKTOP)/third_party/libc

OS_PATH     ?= ~/dev/osdev/sulfurLabs/sulfurOS/
OS_DSK_PATH ?= $(OS_PATH)dsk/
ROOTFS_PATH ?= $(OS_DSK_PATH)rdh/user_id/applications/

CFLAGS := -ffreestanding -nostdlib -fno-builtin -fno-stack-protector         \
          -fno-PIE -fno-pic -m64 -march=x86-64                               \
          -mno-mmx -mno-red-zone -Wall -Wextra -std=gnu11 -D__sulfur__ -O2   \
          -I$(LIBC)/include                                                  \
          -I$(DESKTOP)/libdesktop/include

LDFLAGS := -nostdlib -static -no-pie -T $(DESKTOP)/user.ld

LIBDESKTOP     := $(DESKTOP)/libdesktop
LIBDESKTOP_LIB := $(LIBDESKTOP)/build/libdesktop.a

BUILD := build
OUT   := $(BUILD)/shmtest.elf

all: $(OUT) install

$(OUT): $(BUILD)/main.o $(LIBDESKTOP_LIB) $(LIBC)/build/crt0.o $(LIBC)/build/libc.a
	@echo "Building shmtest for sulfurOS..."
	$(LD) $(LDFLAGS) $(LIBC)/build/crt0.o $(BUILD)/main.o $(LIBDESKTOP_LIB) $(LIBC)/build/libc.a -o $@
	@echo "shmtest was successfully built!"

$(BUILD)/main.o: main.c $(LIBDESKTOP)/include/libs5/winshm.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIBDESKTOP_LIB): $(LIBDESKTOP)/src/libdesktop.c $(LIBDESKTOP)/src/winshm.c \
                   $(LIBDESKTOP)/Makefile                                    \
                   $(LIBDESKTOP)/include/libs5/s5_0.1.h                      \
                   $(LIBDESKTOP)/include/libs5/win.h                         \
                   $(LIBDESKTOP)/include/libs5/winshm.h                      \
                   $(DESKTOP)/sDesktop/ipc/ipc.c                             \
                   $(DESKTOP)/sDesktop/ipc/layer.c                           \
                   $(DESKTOP)/sDesktop/ipc/fileshare.c                       \
                   $(DESKTOP)/sDesktop/ipc/ipc.h
	$(MAKE) -C $(LIBDESKTOP)

$(LIBC)/build/crt0.o $(LIBC)/build/libc.a:
	$(MAKE) -C $(LIBC)

install: $(OUT)
	@mkdir -p $(ROOTFS_PATH)
	@cp $(OUT) $(ROOTFS_PATH)shmtest.elf
	@echo "shmtest copied to $(ROOTFS_PATH)shmtest.elf"

clean:
	rm -rf $(BUILD)

.PHONY: all install clean
