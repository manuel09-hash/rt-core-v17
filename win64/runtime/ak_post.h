#pragma once
// include after cpu.h; used by files rewritten by ak_post_neon_and_loops.py
#include "ak_neon.h"
#if !defined(RT_TSO) || RT_TSO
#define AK_LOOP_FENCE() __atomic_thread_fence(__ATOMIC_ACQ_REL)
#else
#define AK_LOOP_FENCE() ((void)0)
#endif
static inline XMM ak_rcpps_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<4;k++) r.f[k]=1.0f/s.f[k]; return r; }
static inline __attribute__((always_inline)) XMM ak_rcpps(XMM d, XMM s){
#ifdef __aarch64__
  (void)d; XMM r; vst1q_f32(r.f, vdivq_f32(vdupq_n_f32(1.0f), vld1q_f32(s.f))); return r;
#else
  return ak_rcpps_ref(d,s);
#endif
}
static inline XMM ak_rsqrtps_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<4;k++) r.f[k]=1.0f/__builtin_sqrtf(s.f[k]); return r; }
static inline __attribute__((always_inline)) XMM ak_rsqrtps(XMM d, XMM s){
#ifdef __aarch64__
  (void)d; XMM r; vst1q_f32(r.f, vdivq_f32(vdupq_n_f32(1.0f), vsqrtq_f32(vld1q_f32(s.f)))); return r;
#else
  return ak_rsqrtps_ref(d,s);
#endif
}
static inline XMM ak_psrldq_ref(XMM d, int n){ XMM r={0}; for(int k=0;k+n<16;k++) r.b[k]=d.b[k+n]; return r; }
static inline __attribute__((always_inline)) XMM ak_psrldq(XMM d, int n){
#ifdef __aarch64__
  static const uint8_t i[16]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}; XMM r; vst1q_u8(r.b, vqtbl1q_u8(vld1q_u8(d.b), vaddq_u8(vld1q_u8(i), vdupq_n_u8((uint8_t)n)))); return r;
#else
  return ak_psrldq_ref(d,n);
#endif
}
static inline XMM ak_pslldq_ref(XMM d, int n){ XMM r={0}; for(int k=n;k<16;k++) r.b[k]=d.b[k-n]; return r; }
static inline __attribute__((always_inline)) XMM ak_pslldq(XMM d, int n){
#ifdef __aarch64__
  static const uint8_t i[16]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}; XMM r; vst1q_u8(r.b, vqtbl1q_u8(vld1q_u8(d.b), vsubq_u8(vld1q_u8(i), vdupq_n_u8((uint8_t)n)))); return r;
#else
  return ak_pslldq_ref(d,n);
#endif
}
static inline XMM ak_cvtps2dq_ref(CPU *c, XMM s){ XMM r; for(int k=0;k<4;k++) r.i[k]=cvt_i32(sse_round(c, s.f[k])); return r; }
static inline __attribute__((always_inline)) XMM ak_cvtps2dq(CPU *c, XMM s){
#ifdef __aarch64__
  if (__builtin_expect(!((c->mxcsr >> 13) & 3), 1)) {   // round to nearest; NaN / out of range -> 0x80000000
    float32x4_t f = vld1q_f32(s.f);
    uint32x4_t ok = vandq_u32(vcgeq_f32(f, vdupq_n_f32(-2147483648.0f)), vcltq_f32(f, vdupq_n_f32(2147483648.0f)));
    XMM r; vst1q_s32(r.i, vbslq_s32(ok, vcvtnq_s32_f32(f), vdupq_n_s32(INT32_MIN))); return r;
  }
#endif
  return ak_cvtps2dq_ref(c, s);
}
static inline __attribute__((always_inline)) uint64_t ak_avg8(uint64_t a, uint64_t b){
#ifdef __aarch64__
  return vget_lane_u64(vreinterpret_u64_u8(vrhadd_u8(vcreate_u8(a), vcreate_u8(b))), 0);
#else
  uint64_t r=0; for(int k=0;k<64;k+=8) r |= (uint64_t)((((a>>k)&255)+((b>>k)&255)+1)>>1) << k; return r;
#endif
}
