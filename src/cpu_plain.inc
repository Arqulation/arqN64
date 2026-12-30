// A block's straight line, for a host that gives no memory for code: what cpuStepOp does an
// instruction at a time, with the timer and the interrupts looked at once for the block
// (cpuJitReady), as compiled code has them. An instruction that could change either, or raise an
// exception, goes through execute with the CPU's state as it wants it.
#define PLAIN_KINDS(X) \
	X(SLOW) X(NOP) X(ADDIU) X(LUI) X(ORI) X(ANDI) X(XORI) X(SLTI) X(SLTIU) X(ADDI) X(DADDIU) X(SLL) \
	X(SRL) X(SRA) X(SLLV) X(SRLV) X(SRAV) X(ADDU) X(SUBU) X(ADD) X(AND) X(OR) X(XOR) X(NOR) X(SLT) \
	X(SLTU) X(DADDU) X(DSLL32) X(DSRL32) X(DSRA32) X(MFLO) X(MFHI) X(MULT) X(MULTU) X(LB) X(LBU) X(LH) \
	X(LHU) X(LW) X(LWU) X(LD) X(LWC1) X(LDC1) X(SB) X(SH) X(SW) X(SD) X(SWC1) X(SDC1) X(FPU) X(BC1) \
	X(J) X(JAL) X(JR) X(JALR) X(BEQ) X(BNE) X(BLEZ) X(BGTZ) X(BLTZ) X(BGEZ) X(BEQL) X(BNEL) X(BLEZL) \
	X(BGTZL) X(END)
enum {
#define X(kind) P_##kind,
	PLAIN_KINDS(X)
#undef X
};

uint8_t cpuPlainKind(uint32_t op) {
	uint8_t kind = P_SLOW;
	int into = -1;
	switch (op >> 26) {
	case 0x00:
		into = RD;
		switch (op & 0x3F) {
		case 0x00: kind = P_SLL; break;
		case 0x02: kind = P_SRL; break;
		case 0x03: kind = P_SRA; break;
		case 0x04: kind = P_SLLV; break;
		case 0x06: kind = P_SRLV; break;
		case 0x07: kind = P_SRAV; break;
		case 0x08: return P_JR;
		case 0x09: return RD ? P_JALR : P_SLOW;
		case 0x10: kind = P_MFHI; break;
		case 0x12: kind = P_MFLO; break;
		case 0x18: return P_MULT;
		case 0x19: return P_MULTU;
		case 0x20: return RD ? P_ADD : P_SLOW;
		case 0x21: kind = P_ADDU; break;
		case 0x23: kind = P_SUBU; break;
		case 0x24: kind = P_AND; break;
		case 0x25: kind = P_OR; break;
		case 0x26: kind = P_XOR; break;
		case 0x27: kind = P_NOR; break;
		case 0x2A: kind = P_SLT; break;
		case 0x2B: kind = P_SLTU; break;
		case 0x2D: kind = P_DADDU; break;
		case 0x3C: kind = P_DSLL32; break;
		case 0x3E: kind = P_DSRL32; break;
		case 0x3F: kind = P_DSRA32; break;
		default: return P_SLOW;
		}
		break;
	case 0x01: return RT == 0 ? P_BLTZ : RT == 1 ? P_BGEZ : P_SLOW;
	case 0x02: return P_J;
	case 0x03: return P_JAL;
	case 0x04: return P_BEQ;
	case 0x05: return P_BNE;
	case 0x06: return P_BLEZ;
	case 0x07: return P_BGTZ;
	case 0x08: return RT ? P_ADDI : P_SLOW;
	case 0x09: kind = P_ADDIU; into = RT; break;
	case 0x0A: kind = P_SLTI; into = RT; break;
	case 0x0B: kind = P_SLTIU; into = RT; break;
	case 0x0C: kind = P_ANDI; into = RT; break;
	case 0x0D: kind = P_ORI; into = RT; break;
	case 0x0E: kind = P_XORI; into = RT; break;
	case 0x0F: kind = P_LUI; into = RT; break;
	case 0x11:
		if (RS == 0x08) {
			return RT < 4 ? P_BC1 : P_SLOW;
		}
		if (RS == 0 || RS == 2) {
			return RT ? P_FPU : P_SLOW;
		}
		// The arithmetic but for the reserved functions, which raise an exception.
		if (RS == 16 || RS == 17 || RS == 20 || RS == 21) {
			uint32_t const func = op & 0x3F;
			return func < 0x10 || func >= 0x30 || func == 0x20 || func == 0x21 || func == 0x24 || func == 0x25 ? P_FPU : P_SLOW;
		}
		return RS == 4 ? P_FPU : P_SLOW;
	case 0x14: return P_BEQL;
	case 0x15: return P_BNEL;
	case 0x16: return P_BLEZL;
	case 0x17: return P_BGTZL;
	case 0x19: kind = P_DADDIU; into = RT; break;
	case 0x20: return RT ? P_LB : P_SLOW;
	case 0x21: return RT ? P_LH : P_SLOW;
	case 0x23: return RT ? P_LW : P_SLOW;
	case 0x24: return RT ? P_LBU : P_SLOW;
	case 0x25: return RT ? P_LHU : P_SLOW;
	case 0x27: return RT ? P_LWU : P_SLOW;
	case 0x37: return RT ? P_LD : P_SLOW;
	case 0x28: return P_SB;
	case 0x29: return P_SH;
	case 0x2B: return P_SW;
	case 0x3F: return P_SD;
	case 0x31: return P_LWC1;
	case 0x35: return P_LDC1;
	case 0x39: return P_SWC1;
	case 0x3D: return P_SDC1;
	}
	return kind != P_SLOW && !into ? P_NOP : kind;
}

// The jumps and branches whose delay slot this loop runs too.
static bool plainBranch(uint8_t kind) {
	return kind == P_BC1 || (kind >= P_J && kind <= P_BGTZL);
}

// What cpuPlainRun wants to know of a block beforehand: each instruction's kind and the cycles from
// the block's start to it (all fixed but for what goes through execute), and the marks its first
// instruction waits for. A block it can't take whole (a branch without its delay slot, or with
// another branch there) has no length.
void cpuPlainPrepare(const struct N64* n, struct Block* b) {
	uint32_t cycles = 0;
	bool whole = true;
	for (uint32_t i = 0; i < b->count; ++i) {
		uint32_t const op = b->ops[i];
		uint8_t const kind = b->kind[i] = cpuPlainKind(op);
		b->before[i] = (uint16_t) cycles;
		cycles += n->opCycles + (i && cpuLoadStall(op, cpuLoadMark(b->ops[i - 1])));
		cycles += kind == P_MULT || kind == P_MULTU ? 4 : kind == P_FPU && cpuFpuOp(op) ? fpuCycles((op >> 21) & 31, op & 0x3F) : 0;
		if (plainBranch(kind)) {
			whole = whole && i + 2 == b->count && !plainBranch(cpuPlainKind(b->ops[i + 1]));
		}
	}
	b->kind[b->count] = P_END;
	b->ops[b->count] = 0;
	b->before[b->count] = (uint16_t) cycles;
	b->cycles = whole ? cycles + 2 : 0;
	b->mark = cpuLoadMark(b->ops[b->count - 1]);
	b->waits[0] = b->waits[1] = 0;
	cpuStallMarks(b->ops[0], b->waits);
}

// RDRAM for a load of size bytes at vaddr, or NULL for the way through the bus.
static inline __attribute__((always_inline)) uint8_t* plainRead(struct N64* n, uint64_t vaddr, uint32_t size) {
	uint32_t const v = (uint32_t) vaddr, p = v + n->vpages[v >> 12];
	if (__builtin_expect((uint64_t) (int64_t) (int32_t) v != vaddr || (v & (size - 1)) || p >= n->ramSize, 0) ||
	    __builtin_expect(n->pageFlags[p >> 12] & PAGE_RDP_WRITES, 0)) {
		return NULL;
	}
	return &n->rdram[p];
}

// The same for a store, in a page nothing else watches; what a write to RDRAM does beside is done. As in
// store(), a cached one writes the bytes and leaves their 9th bits as they were.
static inline __attribute__((always_inline)) uint8_t* plainWrite(struct N64* n, uint64_t vaddr, uint32_t size) {
	uint32_t const v = (uint32_t) vaddr, p = v + n->vpages[VPAGES + (v >> 12)];
	if (__builtin_expect((uint64_t) (int64_t) (int32_t) v != vaddr || (v & (size - 1)) || p >= n->ramSize, 0) ||
	    __builtin_expect(n->pageFlags[p >> 12], 0)) {
		return NULL;
	}
	n->dirtyPages[p >> 12] = 0;
	return &n->rdram[p];
}

static inline __attribute__((always_inline)) void plainWord(uint8_t* to, uint32_t v) {
	uint32_t const swapped = __builtin_bswap32(v);
	memcpy(to, &swapped, 4);
}

// Runs from the block at the pc into the ones it goes to, as long as they are known and end before
// limit. False when cpuJitReady must look again: something out of the straight line happened.
bool cpuPlainRun(struct N64* n, const struct Block* b) {
#define X(kind) &&on##kind,
	static const void* const labels[] = { PLAIN_KINDS(X) };
#undef X
	struct CPU* c = &n->cpu;
	uint64_t* const r = c->gpr;
	uint64_t const limit = n->jitLimit;
	bool const fpu = c->cop0[CP0_STATUS] & ST_CU1, fr = c->cop0[CP0_STATUS] & ST_FR;
	// Where it goes from the block: on, but for a branch.
	uint64_t base = c->pc, after = base + 4 * (uint64_t) b->count;
	uint8_t mark = c->loadMark;
	// The cycle the block's instructions count theirs from; the first one's wait for the instruction before.
	bool waits = mark && (mark == b->waits[0] || mark == b->waits[1]);
	uint64_t cycles = n->cycles + waits;
	const uint32_t* ops = b->ops;
	const uint8_t* kinds = b->kind;
	uint32_t i = 0, op = ops[0];
	uint8_t* at;
#define ON(kind) on##kind:
#define DONE { ++i; op = ops[i]; goto *labels[kinds[i]]; }
#define NEXT (base + 4 * (uint64_t) i + 4)
#define JUMP(taken, to) { after = (taken) ? (to) : NEXT + 4; DONE }
#define LIKELY(taken) { if (taken) { after = NEXT + (IMM << 2); DONE } \
	cycles += b->before[i + 1] + 1; mark = 0; after = NEXT + 4; goto leave; }
	goto *labels[kinds[0]];
	ON(NOP) DONE
	ON(ADDIU) r[RT] = sext32((uint32_t) (r[RS] + IMM)); DONE
	ON(LUI) r[RT] = sext32((uint32_t) UIMM << 16); DONE
	ON(ORI) r[RT] = r[RS] | UIMM; DONE
	ON(ANDI) r[RT] = r[RS] & UIMM; DONE
	ON(XORI) r[RT] = r[RS] ^ UIMM; DONE
	ON(SLTI) r[RT] = (int64_t) r[RS] < (int64_t) IMM; DONE
	ON(SLTIU) r[RT] = r[RS] < IMM; DONE
	ON(ADDI) {
		int32_t v;
		if (__builtin_add_overflow((int32_t) r[RS], (int32_t) IMM, &v)) goto slow;
		r[RT] = sext32((uint32_t) v);
		DONE
	}
	ON(ADD) {
		int32_t v;
		if (__builtin_add_overflow((int32_t) r[RS], (int32_t) r[RT], &v)) goto slow;
		r[RD] = sext32((uint32_t) v);
		DONE
	}
	ON(DADDIU) r[RT] = r[RS] + IMM; DONE
	ON(SLL) r[RD] = sext32((uint32_t) r[RT] << SA); DONE
	ON(SRL) r[RD] = sext32((uint32_t) r[RT] >> SA); DONE
	ON(SRA) r[RD] = sext32((uint32_t) ((int64_t) r[RT] >> SA)); DONE
	ON(SLLV) r[RD] = sext32((uint32_t) r[RT] << (r[RS] & 31)); DONE
	ON(SRLV) r[RD] = sext32((uint32_t) r[RT] >> (r[RS] & 31)); DONE
	ON(SRAV) r[RD] = sext32((uint32_t) ((int64_t) r[RT] >> (r[RS] & 31))); DONE
	ON(ADDU) r[RD] = sext32((uint32_t) (r[RS] + r[RT])); DONE
	ON(SUBU) r[RD] = sext32((uint32_t) (r[RS] - r[RT])); DONE
	ON(AND) r[RD] = r[RS] & r[RT]; DONE
	ON(OR) r[RD] = r[RS] | r[RT]; DONE
	ON(XOR) r[RD] = r[RS] ^ r[RT]; DONE
	ON(NOR) r[RD] = ~(r[RS] | r[RT]); DONE
	ON(SLT) r[RD] = (int64_t) r[RS] < (int64_t) r[RT]; DONE
	ON(SLTU) r[RD] = r[RS] < r[RT]; DONE
	ON(DADDU) r[RD] = r[RS] + r[RT]; DONE
	ON(DSLL32) r[RD] = r[RT] << (SA + 32); DONE
	ON(DSRL32) r[RD] = r[RT] >> (SA + 32); DONE
	ON(DSRA32) r[RD] = (uint64_t) ((int64_t) r[RT] >> (SA + 32)); DONE
	ON(MFLO) r[RD] = c->lo; DONE
	ON(MFHI) r[RD] = c->hi; DONE
	ON(MULT) {
		int64_t const v = (int64_t) (r[RS] * (uint64_t) ((int64_t) (r[RT] << 29) >> 29));
		c->lo = sext32((uint32_t) v), c->hi = sext32((uint32_t) ((uint64_t) v >> 32));
		DONE
	}
	ON(MULTU) {
		uint64_t const v = (uint64_t) (uint32_t) r[RS] * (uint32_t) r[RT];
		c->lo = sext32((uint32_t) v), c->hi = sext32((uint32_t) (v >> 32));
		DONE
	}
	ON(LB) if (!(at = plainRead(n, r[RS] + IMM, 1))) goto slow; r[RT] = (uint64_t) (int64_t) (int8_t) *at; DONE
	ON(LBU) if (!(at = plainRead(n, r[RS] + IMM, 1))) goto slow; r[RT] = *at; DONE
	ON(LH) if (!(at = plainRead(n, r[RS] + IMM, 2))) goto slow; r[RT] = (uint64_t) (int64_t) (int16_t) (at[0] << 8 | at[1]); DONE
	ON(LHU) if (!(at = plainRead(n, r[RS] + IMM, 2))) goto slow; r[RT] = (uint16_t) (at[0] << 8 | at[1]); DONE
	ON(LW) if (!(at = plainRead(n, r[RS] + IMM, 4))) goto slow; r[RT] = sext32(be32(at)); DONE
	ON(LWU) if (!(at = plainRead(n, r[RS] + IMM, 4))) goto slow; r[RT] = be32(at); DONE
	ON(LD) if (!(at = plainRead(n, r[RS] + IMM, 8))) goto slow; r[RT] = (uint64_t) be32(at) << 32 | be32(at + 4); DONE
	ON(LWC1) {
		if (!fpu || !(at = plainRead(n, r[RS] + IMM, 4))) goto slow;
		int const ft = RT;
		if (fr || !(ft & 1)) c->fpr[ft] = (c->fpr[ft] & ~0xFFFFFFFFull) | be32(at);
		else c->fpr[ft & ~1] = (c->fpr[ft & ~1] & 0xFFFFFFFFull) | (uint64_t) be32(at) << 32;
		DONE
	}
	ON(LDC1) if (!fpu || !(at = plainRead(n, r[RS] + IMM, 8))) goto slow; c->fpr[fr ? RT : RT & ~1u] = (uint64_t) be32(at) << 32 | be32(at + 4); DONE
	ON(SW) if (!(at = plainWrite(n, r[RS] + IMM, 4))) goto slow; plainWord(at, (uint32_t) r[RT]); DONE
	ON(SWC1) {
		if (!fpu || !(at = plainWrite(n, r[RS] + IMM, 4))) goto slow;
		plainWord(at, fr || !(RT & 1) ? (uint32_t) c->fpr[RT] : (uint32_t) (c->fpr[RT & ~1u] >> 32));
		DONE
	}
	ON(SD) if (!(at = plainWrite(n, r[RS] + IMM, 8))) goto slow; plainWord(at, (uint32_t) (r[RT] >> 32)); plainWord(at + 4, (uint32_t) r[RT]); DONE
	ON(SDC1) {
		if (!fpu || !(at = plainWrite(n, r[RS] + IMM, 8))) goto slow;
		uint64_t const v = c->fpr[fr ? RT : RT & ~1u];
		plainWord(at, (uint32_t) (v >> 32)); plainWord(at + 4, (uint32_t) v);
		DONE
	}
	ON(SB) if (!(at = plainWrite(n, r[RS] + IMM, 1))) goto slow; *at = (uint8_t) r[RT]; DONE
	ON(SH) if (!(at = plainWrite(n, r[RS] + IMM, 2))) goto slow; at[0] = (uint8_t) (r[RT] >> 8), at[1] = (uint8_t) r[RT]; DONE
	ON(FPU)
		if (!fpu) goto slow;
		fpuExecuteFast(n, op);
		c->stall = 0;
		DONE
	ON(BC1) {
		if (!fpu) goto slow;
		fpuClearCauses(n);
		bool const taken = ((c->fcr31 >> 23) & 1) == (RT & 1);
		if (RT & 2) LIKELY(taken)
		JUMP(taken, NEXT + (IMM << 2))
	}
	ON(J) JUMP(true, (NEXT & ~0x0FFFFFFFull) | (uint64_t) (op & 0x03FFFFFF) << 2)
	ON(JAL) r[31] = NEXT + 4; JUMP(true, (NEXT & ~0x0FFFFFFFull) | (uint64_t) (op & 0x03FFFFFF) << 2)
	ON(JR) JUMP(true, r[RS])
	ON(JALR) {
		uint64_t const to = r[RS];
		r[RD] = NEXT + 4;
		JUMP(true, to)
	}
	ON(BEQ) JUMP(r[RS] == r[RT], NEXT + (IMM << 2))
	ON(BNE) JUMP(r[RS] != r[RT], NEXT + (IMM << 2))
	ON(BLEZ) JUMP((int64_t) r[RS] <= 0, NEXT + (IMM << 2))
	ON(BGTZ) JUMP((int64_t) r[RS] > 0, NEXT + (IMM << 2))
	ON(BLTZ) JUMP((int64_t) r[RS] < 0, NEXT + (IMM << 2))
	ON(BGEZ) JUMP((int64_t) r[RS] >= 0, NEXT + (IMM << 2))
	ON(BEQL) LIKELY(r[RS] == r[RT])
	ON(BNEL) LIKELY(r[RS] != r[RT])
	ON(BLEZL) LIKELY((int64_t) r[RS] <= 0)
	ON(BGTZL) LIKELY((int64_t) r[RS] > 0)
	ON(SLOW)
	slow: {
		// The state as cpuStepOp leaves it for execute, which times the instruction itself.
		bool const delay = i + 1 == b->count && i && plainBranch(kinds[i - 1]);
		uint64_t const pc = base + 4 * (uint64_t) i, status = c->cop0[CP0_STATUS];
		uint32_t const gen = n->blockGen, code = n->codeGen;
		n->cycles = cycles + b->before[i] - (!i && waits);
		c->curPc = pc;
		c->inDelay = delay;
		c->nextInDelay = false;
		uint64_t const went = c->pc = delay ? after : pc + 4;
		c->nextPc = went + 4;
		c->cachedAccess = true;
		c->loadMark = i ? cpuLoadMark(ops[i - 1]) : mark;
		execute(n, op);
		r[0] = 0;
		n->cycles += n->opCycles + c->stall;
		c->stall = 0;
		// Anything out of the straight line, anything an interrupt or the timer may hang on, and a load
		// the next instruction doesn't wait for after all.
		if (delay || c->pc != went || c->nextInDelay || c->intHold || n->blockGen != gen || n->codeGen != code || c->cop0[CP0_STATUS] != status ||
		    op >> 26 == 0x10 || interruptPending(n) || i + 1 >= b->count || c->loadMark != cpuLoadMark(op) ||
		    n->eventAt < limit || n->cycles + b->cycles - b->before[i + 1] >= limit) {
			return false;
		}
		cycles = n->cycles - b->before[i + 1];
		DONE
	}
	ON(END)
	cycles += b->before[i];
	mark = b->mark;
leave:;
	uint32_t const v = (uint32_t) after;
	const struct JitEntry* je = &n->jitTable[(v >> 2) & (JIT_TABLE_SIZE - 1)];
	if (je->vaddr == v && je->gen == jitTag(n, v) && after == (uint64_t) (int64_t) (int32_t) v) {
		b = je->code;
		if (b->cycles && cycles + b->cycles < limit) {
			waits = mark && (mark == b->waits[0] || mark == b->waits[1]);
			cycles += waits;
			base = after, after = base + 4 * (uint64_t) b->count;
			ops = b->ops, kinds = b->kind;
			i = 0, op = ops[0];
			goto *labels[kinds[0]];
		}
	}
	n->cycles = cycles;
	c->pc = after;
	c->nextPc = after + 4;
	c->nextInDelay = false;
	c->loadMark = mark;
	return true;
#undef ON
#undef DONE
#undef NEXT
#undef JUMP
#undef LIKELY
}
