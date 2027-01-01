// The AArch64 NEON intrinsics this core uses, for 32-bit ARM, with the same results.
#pragma once
#if defined(__ARM_NEON) && !defined(__aarch64__)
#include <arm_neon.h>
#define vmulq_laneq_f32(a, v, i) vmulq_n_f32(a, vgetq_lane_f32(v, i))
#define vmull_laneq_s16(a, v, i) vmull_n_s16(a, vgetq_lane_s16(v, i))
#define vmlal_laneq_s16(s, a, v, i) vmlal_n_s16(s, a, vgetq_lane_s16(v, i))
static inline uint8x16_t vqtbl1q_u8(uint8x16_t t, uint8x16_t i) {
	uint8x8x2_t const both = { { vget_low_u8(t), vget_high_u8(t) } };
	return vcombine_u8(vtbl2_u8(both, vget_low_u8(i)), vtbl2_u8(both, vget_high_u8(i)));
}
static inline int32x4_t vpaddq_s32(int32x4_t a, int32x4_t b) {
	return vcombine_s32(vpadd_s32(vget_low_s32(a), vget_high_s32(a)), vpadd_s32(vget_low_s32(b), vget_high_s32(b)));
}
#endif
