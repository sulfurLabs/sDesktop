#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Copyright (c) 2026 sulfurLabs
#
# PROJECT: sDesktop
# FILE: Makefile
#

CC  := x86_64-elf-gcc
AR  := x86_64-elf-ar

DESKTOP := ..
LIBC    := $(DESKTOP)/third_party/libc

CFLAGS := -ffreestanding -nostdlib -fno-builtin -fno-stack-protector         \
          -fno-PIE -fno-pic -m64 -march=x86-64                               \
          -mno-mmx -mno-red-zone -Wall -Wextra -std=gnu11 -D__sulfur__ -O2   \
          -I$(LIBC)/include                                                  \
          -Iinclude                                                          \
          -I$(DESKTOP)/sDesktop

BUILD := build
LIB   := $(BUILD)/libdesktop.a

OBJS := $(BUILD)/libdesktop.o \
        $(BUILD)/winshm.o     \
        $(BUILD)/ipc.o        \
        $(BUILD)/layer.o      \
        $(BUILD)/fileshare.o

all: $(LIB)

$(LIB): $(OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $(OBJS)
	@echo "libdesktop built for sulfurOS: $@"

$(BUILD)/libdesktop.o: src/libdesktop.c include/libs5/s5_0.1.h include/libs5/win.h include/libs5/winshm.h $(DESKTOP)/sDesktop/ipc/ipc.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/winshm.o: src/winshm.c include/libs5/winshm.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/ipc.o: $(DESKTOP)/sDesktop/ipc/ipc.c $(DESKTOP)/sDesktop/ipc/ipc.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/layer.o: $(DESKTOP)/sDesktop/ipc/layer.c $(DESKTOP)/sDesktop/ipc/ipc.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/fileshare.o: $(DESKTOP)/sDesktop/ipc/fileshare.c $(DESKTOP)/sDesktop/ipc/ipc.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
