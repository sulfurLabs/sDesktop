#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Copyright (c) 2026 sulfurLabs
#
# PROJECT: sDesktop
# FILE: Makefile
#

CC     := x86_64-elf-gcc
AR     := x86_64-elf-ar
RANLIB := x86_64-elf-ranlib
LD     := x86_64-elf-ld

LIBC   ?= ../third_party/libc

S5_MAKE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
include $(S5_MAKE_DIR)../sdesktop.conf

PUI_SYSTEM_RESOURCE_DIR ?= $(S5_SYSTEM_RESOURCE_SULFUROS)

CFLAGS := -ffreestanding -nostdlib -fno-builtin -fno-stack-protector \
          -fno-PIE -fno-pic -m64 -march=x86-64 -mno-sse -mno-sse2    \
          -mno-mmx -mno-red-zone -Wall -Wextra -std=gnu11            \
          -DPUI_SYSTEM_RESOURCE_DIR=\"$(PUI_SYSTEM_RESOURCE_DIR)\"   \
          -I$(LIBC)/include -Ilibinclude -Isrc -I../libpsf -I../libbmp

PARSER_SRCS := src/parser/parse.c       \
        src/parser/lexer.c              \
        src/parser/ast.c                \
        src/parser/source.c             \
        src/parser/exec.c               \
        src/parser/node.c               \
        src/parser/context.c            \
        src/parser/value.c              \
        src/parser/render.c             \
        src/commands.c                  \
        src/functions/container.c       \
        src/functions/button.c          \
        src/functions/label.c           \
        src/functions/text.c            \
        src/functions/image.c           \
        src/functions/style.c           \
        src/functions/misc.c            \
        src/text/utf8.c                 \
        src/text/font.c                 \
        src/text/render.c               \
        src/image/image.c               \
        src/pui.c                       \
        src/event.c                     \
        src/damage.c

HDRS := $(shell find src libinclude -type f -name '*.h') ../libpsf/psf.h ../libbmp/bmp.h

OBJS := $(PARSER_SRCS:%.c=build/%.o)

all: build/libpui-parser.a

build/%.o: %.c $(HDRS) | build
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

build/libpui-parser.a: $(OBJS) | build
	$(AR) rc $@ $(OBJS)
	$(RANLIB) $@

build:
	mkdir -p build

clean:
	rm -rf build

.PHONY: all clean
