//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: image.c
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <pui.h>
#include <bmp.h>

#include "../gen.h"
#include "../parser/source.h"

#define PUI_IMAGE_BMP 0

typedef struct pui_ImageDecoder
{
    const char *extension;
    int (*Load)(const char *path, pui_Image *image);
} pui_ImageDecoder_t;

static int LoadBmp(const char *path, pui_Image *image);

//other formats will follow
static const pui_ImageDecoder_t ImageDecoders[] =
{
    [PUI_IMAGE_BMP] =
    {
        .extension = ".bmp",
        .Load      = LoadBmp,
    },
};

static int ExtensionMatch(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
    {
        char ca = *a;
        char cb = *b;

        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
        if (ca != cb) return 0;
    }

    return *a == '\0' && *b == '\0';
}

static const pui_ImageDecoder_t *DecoderFind(const char *path)
{
    const char *base = path;
    const char *ext = NULL;

    for (const char *p = path; *p; p++)
    {
        if (*p == '/' || *p == '\\')
        {
            base = p + 1;
            ext = NULL;
        }
        else if (*p == '.')
        {
            ext = p;
        }
    }

    if (!ext || ext == base || !ext[1]) return NULL;

    for (
        size_t i = 0;
        i < sizeof(ImageDecoders) / sizeof(ImageDecoders[0]);
        i++
    ){
        if (ExtensionMatch(ext, ImageDecoders[i].extension))
        {
            return &ImageDecoders[i];
        }
    }

    return NULL;
}

static int LoadBmp(const char *path, pui_Image *image)
{
    bmp_image_t bmp;

    memset(&bmp, 0, sizeof(bmp));
    if (
        bmp_load(path, &bmp) != 0 ||
        bmp.width <= 0 ||
        bmp.height <= 0 ||
        !bmp.pixels
    ) {
        bmp_free(&bmp);

        return 0;
    }

    //libbmp gives top-down 0xAARRGGBB
    image->width = bmp.width;
    image->height = bmp.height;
    image->pixels = (uint32_t *)bmp.pixels;
    bmp.pixels = NULL;

    return 1;
}

pui_Image *pui_ImageLoad(const char *spec)
{
    pui_Image *image;
    const pui_ImageDecoder_t *decoder;
    char resolved[PUI_PATH_MAX];

    if (!spec || !spec[0]) return NULL;

    if (pui_ResolveResourcePath(spec, resolved, sizeof(resolved)) <= 0)
    {
        printf("pui: invalid image path '%s'\n", spec);

        return NULL;
    }

    decoder = DecoderFind(resolved);
    if (!decoder)
    {
        printf("pui: unsupported image '%s'\n", resolved);

        return NULL;
    }

    image = calloc(1, sizeof(pui_Image));
    if (!image)
    {
        printf("pui: no memory for image '%s'\n", resolved);

        return NULL;
    }

    if (!decoder->Load(resolved, image))
    {
        pui_ImageFree(image);
        printf("pui: could not load image '%s'\n", resolved);

        return NULL;
    }

    return image;
}

void pui_ImageFree(pui_Image *image)
{
    if (!image) return;

    free(image->pixels);
    free(image);
}

void pui_ImageDraw(
    const pui_Image *image,
    pui_Target *target,
    int stride,
    pui_Rect dst,
    pui_Rect clip
){
    long long x1 = dst.x;
    long long y1 = dst.y;
    long long x2 = (long long)dst.x + dst.w;
    long long y2 = (long long)dst.y + dst.h;

    if (!image || !image->pixels || !target || !target->fp) return;
    if (image->width <= 0 || image->height <= 0) return;
    if (dst.w <= 0 || dst.h <= 0 || stride < target->w) return;

    if (x1 < clip.x) x1 = clip.x;
    if (y1 < clip.y) y1 = clip.y;
    if (x2 > (long long)clip.x + clip.w) x2 = (long long)clip.x + clip.w;
    if (y2 > (long long)clip.y + clip.h) y2 = (long long)clip.y + clip.h;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > target->w) x2 = target->w;
    if (y2 > target->h) y2 = target->h;
    if (x1 >= x2 || y1 >= y2) return;

    for (int py = (int)y1; py < (int)y2; py++)
    {
        int sy = (int)(((long long)py - dst.y) * image->height / dst.h);
        const uint32_t *src = image->pixels + (size_t)sy * image->width;
        uint32_t *row = target->fp + (size_t)py * stride;

        for (int px = (int)x1; px < (int)x2; px++)
        {
            int sx = (int)(((long long)px - dst.x) * image->width / dst.w);
            uint32_t pix = src[sx];

            if (!(pix >> 24)) continue;

            row[px] = 0xFF000000u | (pix & 0xFFFFFFu);
        }
    }
}
