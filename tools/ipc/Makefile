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
          -I$(DESKTOP)/libdesktop/include                                    \
          -I$(DESKTOP)/pyritUI/libinclude                                    \
          -I$(DESKTOP)/sDesktop

LDFLAGS := -nostdlib -static -no-pie -T $(DESKTOP)/user.ld

LIBDESKTOP     := $(DESKTOP)/libdesktop
LIBDESKTOP_LIB := $(LIBDESKTOP)/build/libdesktop.a

PUI_PARSER     := $(DESKTOP)/pyritUI
PUI_PARSER_LIB := $(PUI_PARSER)/build/libpui-parser.a
PUI_SRCS       := $(shell find $(PUI_PARSER)/src $(PUI_PARSER)/libinclude -type f \( -name '*.c' -o -name '*.h' \))

PSF_DIR  := $(DESKTOP)/libpsf
PSF_LIB  := $(PSF_DIR)/build/psf.a
PSF_SRCS := $(wildcard $(PSF_DIR)/*.c $(PSF_DIR)/*.h)

BMP_DIR  := $(DESKTOP)/libbmp
BMP_LIB  := $(BMP_DIR)/build/libbmp.a
BMP_SRCS := $(wildcard $(BMP_DIR)/*.c $(BMP_DIR)/*.h)

BUILD := build
OUT   := $(BUILD)/ipctest.elf

all: $(OUT) install

$(OUT): $(BUILD)/main.o $(LIBDESKTOP_LIB) $(PUI_PARSER_LIB) $(PSF_LIB) $(BMP_LIB) $(LIBC)/build/crt0.o $(LIBC)/build/libc.a
	@echo "Building ipctest for sulfurOS..."
	$(LD) $(LDFLAGS) $(LIBC)/build/crt0.o $(BUILD)/main.o $(LIBDESKTOP_LIB) $(PUI_PARSER_LIB) $(PSF_LIB) $(BMP_LIB) $(LIBC)/build/libc.a -o $@
	@echo "ipctest was successfully built!"

$(BUILD)/main.o: main.c $(PUI_PARSER)/libinclude/pui.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIBDESKTOP_LIB): $(LIBDESKTOP)/src/libdesktop.c $(LIBDESKTOP)/Makefile \
                   $(LIBDESKTOP)/include/libs5/s5_0.1.h                \
                   $(LIBDESKTOP)/include/libs5/win.h                   \
                   $(DESKTOP)/sDesktop/ipc/ipc.c                       \
                   $(DESKTOP)/sDesktop/ipc/layer.c                     \
                   $(DESKTOP)/sDesktop/ipc/fileshare.c                 \
                   $(DESKTOP)/sDesktop/ipc/ipc.h
	$(MAKE) -C $(LIBDESKTOP)

$(LIBC)/build/crt0.o $(LIBC)/build/libc.a:
	$(MAKE) -C $(LIBC)

$(PUI_PARSER_LIB): $(PUI_SRCS) $(PUI_PARSER)/Makefile $(PSF_DIR)/psf.h
	$(MAKE) -C $(PUI_PARSER)

$(PSF_LIB): $(PSF_SRCS) $(PSF_DIR)/Makefile
	$(MAKE) -C $(PSF_DIR)

$(BMP_LIB): $(BMP_SRCS) $(BMP_DIR)/Makefile
	$(MAKE) -C $(BMP_DIR)

install: $(OUT)
	@mkdir -p $(ROOTFS_PATH)
	@cp $(OUT) $(ROOTFS_PATH)ipctest.elf
	@echo "ipctest copied to $(ROOTFS_PATH)ipctest.elf"

clean:
	rm -rf $(BUILD)

.PHONY: all install clean
