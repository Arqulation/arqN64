/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Licensed under the GNU General Public License, version 2 or (at your option) any later version: see LICENSE. */
#ifndef RSP_JIT_INTERNAL_H
#define RSP_JIT_INTERNAL_H

// What the RSP's recompiler shares between its front end (rsp_jit.c) and its backends
// (rsp_jit/<arch>/backend.c).
#include "n64.h"

// A block's wait for a DMA it started, and the time skipped to its end.
uint32_t rspDmaWait(const uint8_t* ops, uint32_t count);
void rspDmaWaitSkip(struct N64*, uint32_t wait, uint64_t limit);

// The backend's part: a block's code, and the code memory freed.
void* rspCompile(struct N64*, const uint8_t* ops, uint32_t count, uint32_t start);
void rspArenaFree(struct N64*);

#endif
