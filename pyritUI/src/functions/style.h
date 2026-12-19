//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: style.h
//

#ifndef STYLE_H
#define STYLE_H 1

struct pui_Call;

int pui_Name(struct pui_Call *call);
int pui_Width(struct pui_Call *call);
int pui_Height(struct pui_Call *call);
int pui_Layout(struct pui_Call *call);
int pui_Padding(struct pui_Call *call);
int pui_Bg(struct pui_Call *call);
int pui_Fg(struct pui_Call *call);
int pui_Font(struct pui_Call *call);
int pui_Anchor(struct pui_Call *call);
int pui_Align(struct pui_Call *call);
int pui_Position(struct pui_Call *call);
int pui_Style(struct pui_Call *call);
int pui_StyleHover(struct pui_Call *call);

#endif
