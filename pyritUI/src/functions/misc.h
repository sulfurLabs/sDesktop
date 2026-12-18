//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copyright (c) 2026 sulfurLabs
//
// PROJECT: sDesktop
// FILE: misc.h
//

#ifndef MISC_H
#define MISC_H 1

struct pui_Call;

int pui_Define(struct pui_Call *call);
int pui_Bind(struct pui_Call *call);
int pui_SetArg(struct pui_Call *call);
int pui_Toggle(struct pui_Call *call);
int pui_OnHover(struct pui_Call *call);
int pui_OnClick(struct pui_Call *call);
int pui_Noop(struct pui_Call *call);
int pui_Quiet(struct pui_Call *call);

#endif
