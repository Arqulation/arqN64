// 128-bit arithmetic, also for 32-bit compilers, which don't have __int128.
#pragma once
#include <stdint.h>

// wideMulU and wideMulS give the high 64 bits of a * b, and the low ones in *lo. wideMulDiv gives
// a * b / c, rounded down, for b < c.
#if defined(__SIZEOF_INT128__) && !defined(ARQ_N64_WIDE_PORTABLE)
static inline uint64_t wideMulU(uint64_t a, uint64_t b, uint64_t* lo) {
	unsigned __int128 const p = (unsigned __int128) a * b;
	*lo = (uint64_t) p;
	return (uint64_t) (p >> 64);
}

static inline uint64_t wideMulS(int64_t a, int64_t b, uint64_t* lo) {
	__int128 const p = (__int128) a * b;
	*lo = (uint64_t) p;
	return (uint64_t) (p >> 64);
}

static inline uint64_t wideMulDiv(uint64_t a, uint64_t b, uint64_t c) {
	return (uint64_t) ((unsigned __int128) a * b / c);
}
#else
static inline uint64_t wideMulU(uint64_t a, uint64_t b, uint64_t* lo) {
	uint64_t const al = (uint32_t) a, ah = a >> 32, bl = (uint32_t) b, bh = b >> 32;
	uint64_t const ll = al * bl, lh = al * bh, hl = ah * bl;
	uint64_t const mid = (ll >> 32) + (uint32_t) lh + (uint32_t) hl;
	*lo = mid << 32 | (uint32_t) ll;
	return ah * bh + (lh >> 32) + (hl >> 32) + (mid >> 32);
}

static inline uint64_t wideMulS(int64_t a, int64_t b, uint64_t* lo) {
	uint64_t const hi = wideMulU((uint64_t) a, (uint64_t) b, lo);
	return hi - (a < 0 ? (uint64_t) b : 0) - (b < 0 ? (uint64_t) a : 0);
}

static inline uint64_t wideMulDiv(uint64_t a, uint64_t b, uint64_t c) {
	uint64_t lo, rest = wideMulU(a, b, &lo), q = 0;
	for (int bit = 63; bit >= 0; --bit) {
		uint64_t const out = rest >> 63;
		rest = rest << 1 | (lo >> bit & 1);
		q <<= 1;
		if (out || rest >= c) {
			rest -= c;
			q |= 1;
		}
	}
	return q;
}
#endif

// The quotient bits of DIV by a wide divisor: see divideWide in cpu.c. 67-bit numbers, the top 3 bits
// (and the carry, in bit 3) apart.
static inline uint32_t wideDivideSteps(uint32_t a, uint64_t d) {
	uint32_t const dh = d >> 63 ? 7 : 0;
	uint64_t const nl = ~d + 1;
	uint32_t const nh = (~dh & 7) + (nl == 0);
	uint64_t lo = 0;
	uint32_t hi = 0, q = 0, subtract = 1;
	for (int bit = 31; bit >= 0; --bit) {
		hi = (hi << 1 | (uint32_t) (lo >> 63)) & 7;
		lo = lo << 1 | (a >> bit & 1);
		uint64_t const add = subtract ? nl : d;
		lo += add;
		hi += (subtract ? nh : dh) + (lo < add);
		subtract = hi >> 3 & 1;
		hi &= 7;
		q = q << 1 | subtract;
	}
	return q;
}
