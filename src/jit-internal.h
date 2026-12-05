/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Licensed under the GNU General Public License, version 2 or (at your option) any later version: see LICENSE. */
#ifndef JIT_INTERNAL_H
#define JIT_INTERNAL_H

// What the CPU's recompiler shares between its front end (blocks.c) and its backends
// (jit/<arch>/backend.c, or jit/nojit.c).
#include "n64.h"

// The shapes of block blocks.c and the backends both look for.
bool blockIsIdleLoop(const uint32_t* ops, uint32_t count, uint32_t vaddr);
uint32_t blockIdlePair(const uint32_t* ops, uint32_t count, uint32_t vaddr);
int blockCountLoop(const uint32_t* ops, uint32_t count, uint32_t vaddr, int32_t* imm, bool* dword);
// The cycles one pass of a poll loop takes with its cache lines in, or 0 if the block isn't one: a
// loop back to its start through loads and ALU instructions whose every pass reads the same. For a
// branch on what its delay slot loads, reload is that register, plus 32 when the branch is taken
// on zero (else on non-zero); the passes are the same while it is taken on the register.
uint32_t blockPollPass(const uint32_t* ops, uint32_t count, uint32_t vaddr, int* reload);

// The backend's part.
// Whether compiled blocks may go on past conditional branches (blocks.c's throughBranch).
extern const bool jitBranchesInside;
void* jitCompile(struct N64*, const uint32_t* ops, uint32_t count, uint32_t vaddr, uint32_t paddr);
void jitReset(struct N64*);
void jitUnlink(struct N64*);
void jitKill(struct N64*, void* code);

#endif
