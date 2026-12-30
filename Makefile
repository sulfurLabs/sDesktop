#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Copyright (c) 2026 sulfurLabs
#
# PROJECT: sDesktop
# FILE: Makefile
#

CC   := x86_64-elf-gcc
LD   := x86_64-elf-ld
LIBC ?= third_party/libc

S5_MAKE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
include $(S5_MAKE_DIR)sdesktop.conf

OS_PATH     ?= ~/dev/osdev/sulfurLabs/sulfurOS/
OS_DSK_PATH ?= $(OS_PATH)dsk/
ROOTFS_PATH ?= $(OS_DSK_PATH)rdh/user_id/applications/
OS_LIBS     ?= $(OS_PATH)user/libs/

CFLAGS := -ffreestanding -nostdlib -fno-builtin -fno-stack-protector         \
          -fno-PIE -fno-pic -m64 -march=x86-64                               \
          -mno-mmx -mno-red-zone -Wall -Wextra -std=gnu11 -D__sulfur__ -O2   \
          -I$(LIBC)/include -Ilibdesktop/include

LDFLAGS := -nostdlib -static -no-pie -T user.ld

LIBC_DIR := third_party/libc

OBJS := build/main.o \
        build/log.o \
        build/pui.o \
        build/ids.o \
        build/display/comp.o \
        build/display/layers.o \
        build/display/fb_sulfur.o \
        build/display/compositor/multi/damage.o \
        build/input/mouse.o \
        build/input/cursor.o \
        build/input/keyboard.o \
        build/window/window.o \
        build/wm/wm.o \
        build/shortcuts.o \
        build/shortcuts/refresh.o \
        build/shortcuts/winfresh.o \
        build/ipc/ipc.o \
        build/ipc/layer.o \
        build/ipc/fileshare.o \
        build/ipc/server.o \
        build/notify/sulfur/notify.o \
        build/wait/sulfur/wait.o \
        build/shm/sulfur/shm.o

PUI_PARSER := pyritUI
PUI_PARSER_LIB := $(PUI_PARSER)/build/libpui-parser.a
PUI_SRCS := $(shell find $(PUI_PARSER)/src $(PUI_PARSER)/libinclude -type f \( -name '*.c' -o -name '*.h' \))
PUI_SYSTEM_RESOURCE_DIR ?= $(S5_SYSTEM_RESOURCE_SULFUROS)

PSF_DIR := libpsf
PSF_LIB := $(PSF_DIR)/build/psf.a
PSF_SRCS := $(wildcard $(PSF_DIR)/*.c $(PSF_DIR)/*.h)

BMP_DIR := libbmp
BMP_LIB := $(BMP_DIR)/build/libbmp.a
BMP_SRCS := $(wildcard $(BMP_DIR)/*.c $(BMP_DIR)/*.h)

all: clean $(LIBC)/build/crt0.o dirs build/sDesktop.elf run

fetchDeps:
	mkdir -p third_party
	if [ ! -d "$(LIBC_DIR)" ]; then \
		git clone --depth=1 https://github.com/sulfurLabs/sulfurOS.git third_party/sulfurOS; \
		mv third_party/sulfurOS/user/libc $(LIBC_DIR); \
		rm -rf third_party/sulfurOS; \
	fi

	if [ ! -d "resources" ]; then \
		git clone --depth=1 https://github.com/emexthecat/sDesktop-exampletheme.git resources; \
	fi

dirs:
	mkdir -p build
	mkdir -p build/display
	mkdir -p build/display/compositor/multi
	mkdir -p build/input
	mkdir -p build/window
	mkdir -p build/wm
	mkdir -p build/shortcuts
	mkdir -p build/ipc
	mkdir -p build/notify/sulfur
	mkdir -p build/wait/sulfur
	mkdir -p build/shm/sulfur

run: build/sDesktop.elf
	@echo "running OS..."
	cd $(OS_PATH) && make run

build/sDesktop.elf: dirs $(OBJS) $(LIBC)/build/crt0.o $(LIBC)/build/libc.a $(PUI_PARSER_LIB) $(PSF_LIB) $(BMP_LIB)
	@echo "Building sDesktop now..."
	$(LD) $(LDFLAGS) $(LIBC)/build/crt0.o $(OBJS)         \
		$(PUI_PARSER_LIB) $(PSF_LIB) $(BMP_LIB) $(LIBC)/build/libc.a \
		-o $@

	@echo "sDesktop was succesfully built!"

	@chmod +x tools/build_num.sh
	./tools/build_num.sh

	@echo "building sDesktop resources now..."
	@chmod +x tools/buildimage.sh
	@./tools/buildimage.sh

	@rm -f $(ROOTFS_PATH)/sDesktop.elf
	@cp build/sDesktop.elf $(ROOTFS_PATH)sDesktop.elf
	@cp build/$(S5_ARCHIVE_DCONFIG) $(OS_DSK_PATH)rdh/user_id/extend/$(S5_ARCHIVE_DCONFIG)
	@cp build/$(S5_ARCHIVE_PCHECK) $(OS_DSK_PATH)rdh/user_id/extend/$(S5_ARCHIVE_PCHECK)


build/main.o:                     sDesktop/main.c                 ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/pui.o:                      sDesktop/pui.c                  ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/log.o:                      sDesktop/log.c                  ; $(CC) $(CFLAGS) -c $< -o $@
build/ids.o:                      sDesktop/ids.c                  ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/display/comp.o:             sDesktop/display/comp.c         ; $(CC) $(CFLAGS) -c $< -o $@
build/display/layers.o:           sDesktop/display/layers.c       ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/display/fb_sulfur.o:        sDesktop/display/fb_sulfur.c    ; $(CC) $(CFLAGS) -c $< -o $@
build/display/compositor/multi/damage.o: sDesktop/display/compositor/multi/damage.c ; $(CC) $(CFLAGS) -c $< -o $@
build/input/mouse.o:              sDesktop/input/mouse.c          ; $(CC) $(CFLAGS) -c $< -o $@
build/input/cursor.o:             sDesktop/input/cursor.c         ; $(CC) $(CFLAGS) -c $< -o $@
build/input/keyboard.o:           sDesktop/input/keyboard.c       ; $(CC) $(CFLAGS) -c $< -o $@
build/window/window.o:            sDesktop/window/window.c        ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/wm/wm.o:                    sDesktop/wm/wm.c                ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/shortcuts.o:                sDesktop/shortcuts.c            ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/shortcuts/refresh.o:        sDesktop/shortcuts/refresh.c    ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/shortcuts/winfresh.o:       sDesktop/shortcuts/winfresh.c   ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/ipc/ipc.o:                  sDesktop/ipc/ipc.c              ; $(CC) $(CFLAGS) -c $< -o $@
build/ipc/layer.o:                sDesktop/ipc/layer.c            ; $(CC) $(CFLAGS) -c $< -o $@
build/ipc/fileshare.o:            sDesktop/ipc/fileshare.c        ; $(CC) $(CFLAGS) -c $< -o $@
build/ipc/server.o:               sDesktop/ipc/server.c           ; $(CC) $(CFLAGS) -I$(PUI_PARSER)/libinclude -c $< -o $@
build/notify/sulfur/notify.o:     sDesktop/notify/sulfur/notify.c ; $(CC) $(CFLAGS) -c $< -o $@
build/wait/sulfur/wait.o:         sDesktop/wait/sulfur/wait.c     ; $(CC) $(CFLAGS) -c $< -o $@
build/shm/sulfur/shm.o:           sDesktop/shm/sulfur/shm.c       ; $(CC) $(CFLAGS) -c $< -o $@

$(PUI_PARSER_LIB): $(PUI_SRCS) $(PUI_PARSER)/Makefile $(PSF_DIR)/psf.h
	$(MAKE) -C $(PUI_PARSER) PUI_SYSTEM_RESOURCE_DIR="$(PUI_SYSTEM_RESOURCE_DIR)"

$(PSF_LIB): $(PSF_SRCS) $(PSF_DIR)/Makefile
	$(MAKE) -C $(PSF_DIR)

$(BMP_LIB): $(BMP_SRCS) $(BMP_DIR)/Makefile
	$(MAKE) -C $(BMP_DIR)

$(LIBC)/build/crt0.o $(LIBC)/build/libc.a:
	$(MAKE) -C $(LIBC)

clean:
	rm -f \
	    build/*.o \
		build/display/*.o \
		build/display/compositor/multi/*.o \
		build/input/*.o \
		build/window/*.o \
		build/wm/*.o \
		build/shortcuts/*.o \
		build/ipc/*.o \
		build/notify/sulfur/*.o \
		build/wait/sulfur/*.o \
		build/shm/sulfur/*.o \
		build/sDesktop.elf \
		build/$(S5_ARCHIVE_DCONFIG) \
		build/$(S5_ARCHIVE_PCHECK)
	rm -f \
		$(OS_DSK_PATH)rdh/user_id/extend/$(S5_ARCHIVE_DCONFIG) \
		$(OS_DSK_PATH)rdh/user_id/extend/$(S5_ARCHIVE_PCHECK) \
		$(ROOTFS_PATH)sDesktop.elf

	@if [ -d "$(LIBC)" ]; then $(MAKE) -C $(LIBC) clean; fi
	@if [ -f libdesktop/Makefile ]; then $(MAKE) -C libdesktop clean; fi
	@if [ -f libbmp/Makefile ]; then $(MAKE) -C libbmp clean; fi

libdesktop:
	$(MAKE) -C libdesktop

installthemeloc:
	@chmod +x tools/installthemeloc.sh
	./tools/installthemeloc.sh

.PHONY: all clean install run libdesktop installthemeloc
