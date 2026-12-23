#pragma once
// NEON forms of packed SSE ops. Include AFTER the XMM union in cpu.h. *_ref = scalar reference.
#ifdef __aarch64__
#include <arm_neon.h>
#endif
static inline XMM ak_paddsw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.h[k],b=s.h[k];(void)a;r.h[k]=((a+b)>32767?32767:(a+b)<-32768?-32768:(a+b));} return r; }
static inline __attribute__((always_inline)) XMM ak_paddsw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int16x8_t a=vld1q_s16((const int16_t*)&d), b=vld1q_s16((const int16_t*)&s); (void)a; vst1q_s16((int16_t*)&r, vqaddq_s16(a,b)); return r;
#else
  return ak_paddsw_ref(d,s);
#endif
}
static inline XMM ak_psubsw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.h[k],b=s.h[k];(void)a;r.h[k]=((a-b)>32767?32767:(a-b)<-32768?-32768:(a-b));} return r; }
static inline __attribute__((always_inline)) XMM ak_psubsw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int16x8_t a=vld1q_s16((const int16_t*)&d), b=vld1q_s16((const int16_t*)&s); (void)a; vst1q_s16((int16_t*)&r, vqsubq_s16(a,b)); return r;
#else
  return ak_psubsw_ref(d,s);
#endif
}
static inline XMM ak_paddsb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<16;k++){int64_t a=d.c[k],b=s.c[k];(void)a;r.c[k]=((a+b)>127?127:(a+b)<-128?-128:(a+b));} return r; }
static inline __attribute__((always_inline)) XMM ak_paddsb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int8x16_t a=vld1q_s8((const int8_t*)&d), b=vld1q_s8((const int8_t*)&s); (void)a; vst1q_s8((int8_t*)&r, vqaddq_s8(a,b)); return r;
#else
  return ak_paddsb_ref(d,s);
#endif
}
static inline XMM ak_psubsb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<16;k++){int64_t a=d.c[k],b=s.c[k];(void)a;r.c[k]=((a-b)>127?127:(a-b)<-128?-128:(a-b));} return r; }
static inline __attribute__((always_inline)) XMM ak_psubsb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int8x16_t a=vld1q_s8((const int8_t*)&d), b=vld1q_s8((const int8_t*)&s); (void)a; vst1q_s8((int8_t*)&r, vqsubq_s8(a,b)); return r;
#else
  return ak_psubsb_ref(d,s);
#endif
}
static inline XMM ak_paddusb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<16;k++){int64_t a=d.b[k],b=s.b[k];(void)a;r.b[k]=((a+b)>255?255:(a+b)<0?0:(a+b));} return r; }
static inline __attribute__((always_inline)) XMM ak_paddusb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8((const uint8_t*)&d), b=vld1q_u8((const uint8_t*)&s); (void)a; vst1q_u8((uint8_t*)&r, vqaddq_u8(a,b)); return r;
#else
  return ak_paddusb_ref(d,s);
#endif
}
static inline XMM ak_paddusw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.w[k],b=s.w[k];(void)a;r.w[k]=((a+b)>65535?65535:(a+b)<0?0:(a+b));} return r; }
static inline __attribute__((always_inline)) XMM ak_paddusw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint16x8_t a=vld1q_u16((const uint16_t*)&d), b=vld1q_u16((const uint16_t*)&s); (void)a; vst1q_u16((uint16_t*)&r, vqaddq_u16(a,b)); return r;
#else
  return ak_paddusw_ref(d,s);
#endif
}
static inline XMM ak_psubusb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<16;k++){int64_t a=d.b[k],b=s.b[k];(void)a;r.b[k]=((a-b)>255?255:(a-b)<0?0:(a-b));} return r; }
static inline __attribute__((always_inline)) XMM ak_psubusb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8((const uint8_t*)&d), b=vld1q_u8((const uint8_t*)&s); (void)a; vst1q_u8((uint8_t*)&r, vqsubq_u8(a,b)); return r;
#else
  return ak_psubusb_ref(d,s);
#endif
}
static inline XMM ak_psubusw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.w[k],b=s.w[k];(void)a;r.w[k]=((a-b)>65535?65535:(a-b)<0?0:(a-b));} return r; }
static inline __attribute__((always_inline)) XMM ak_psubusw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint16x8_t a=vld1q_u16((const uint16_t*)&d), b=vld1q_u16((const uint16_t*)&s); (void)a; vst1q_u16((uint16_t*)&r, vqsubq_u16(a,b)); return r;
#else
  return ak_psubusw_ref(d,s);
#endif
}
static inline XMM ak_pavgb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<16;k++){int64_t a=d.b[k],b=s.b[k];(void)a;r.b[k]=((a+b+1)>>1);} return r; }
static inline __attribute__((always_inline)) XMM ak_pavgb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8((const uint8_t*)&d), b=vld1q_u8((const uint8_t*)&s); (void)a; vst1q_u8((uint8_t*)&r, vrhaddq_u8(a,b)); return r;
#else
  return ak_pavgb_ref(d,s);
#endif
}
static inline XMM ak_pavgw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.w[k],b=s.w[k];(void)a;r.w[k]=((a+b+1)>>1);} return r; }
static inline __attribute__((always_inline)) XMM ak_pavgw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint16x8_t a=vld1q_u16((const uint16_t*)&d), b=vld1q_u16((const uint16_t*)&s); (void)a; vst1q_u16((uint16_t*)&r, vrhaddq_u16(a,b)); return r;
#else
  return ak_pavgw_ref(d,s);
#endif
}
static inline XMM ak_pabsb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<16;k++){int64_t a=d.c[k],b=s.c[k];(void)a;r.c[k]=(b<0?-b:b);} return r; }
static inline __attribute__((always_inline)) XMM ak_pabsb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int8x16_t a=vld1q_s8((const int8_t*)&d), b=vld1q_s8((const int8_t*)&s); (void)a; vst1q_s8((int8_t*)&r, vabsq_s8(b)); return r;
#else
  return ak_pabsb_ref(d,s);
#endif
}
static inline XMM ak_pabsw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.h[k],b=s.h[k];(void)a;r.h[k]=(b<0?-b:b);} return r; }
static inline __attribute__((always_inline)) XMM ak_pabsw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int16x8_t a=vld1q_s16((const int16_t*)&d), b=vld1q_s16((const int16_t*)&s); (void)a; vst1q_s16((int16_t*)&r, vabsq_s16(b)); return r;
#else
  return ak_pabsw_ref(d,s);
#endif
}
static inline XMM ak_pabsd_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<4;k++){int64_t a=d.i[k],b=s.i[k];(void)a;r.i[k]=(b<0?-b:b);} return r; }
static inline __attribute__((always_inline)) XMM ak_pabsd(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int32x4_t a=vld1q_s32((const int32_t*)&d), b=vld1q_s32((const int32_t*)&s); (void)a; vst1q_s32((int32_t*)&r, vabsq_s32(b)); return r;
#else
  return ak_pabsd_ref(d,s);
#endif
}
static inline XMM ak_pmulhw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.h[k],b=s.h[k];(void)a;r.h[k]=((a*b)>>16);} return r; }
static inline __attribute__((always_inline)) XMM ak_pmulhw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int16x8_t a=vld1q_s16((const int16_t*)&d), b=vld1q_s16((const int16_t*)&s); (void)a; vst1q_s16((int16_t*)&r, vshrn_high_n_s32(vshrn_n_s32(vmull_s16(vget_low_s16(a),vget_low_s16(b)),16),vmull_high_s16(a,b),16)); return r;
#else
  return ak_pmulhw_ref(d,s);
#endif
}
static inline XMM ak_pmulhuw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.w[k],b=s.w[k];(void)a;r.w[k]=(((uint64_t)a*b)>>16);} return r; }
static inline __attribute__((always_inline)) XMM ak_pmulhuw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint16x8_t a=vld1q_u16((const uint16_t*)&d), b=vld1q_u16((const uint16_t*)&s); (void)a; vst1q_u16((uint16_t*)&r, vshrn_high_n_u32(vshrn_n_u32(vmull_u16(vget_low_u16(a),vget_low_u16(b)),16),vmull_high_u16(a,b),16)); return r;
#else
  return ak_pmulhuw_ref(d,s);
#endif
}
static inline XMM ak_pmulhrsw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int64_t a=d.h[k],b=s.h[k];(void)a;r.h[k]=((((a*b)>>14)+1)>>1);} return r; }
static inline __attribute__((always_inline)) XMM ak_pmulhrsw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; int16x8_t a=vld1q_s16((const int16_t*)&d), b=vld1q_s16((const int16_t*)&s); (void)a; vst1q_s16((int16_t*)&r, vrshrn_high_n_s32(vrshrn_n_s32(vmull_s16(vget_low_s16(a),vget_low_s16(b)),15),vmull_high_s16(a,b),15)); return r;
#else
  return ak_pmulhrsw_ref(d,s);
#endif
}
static inline XMM ak_pshufb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<16;k++) r.b[k]=(s.b[k]&0x80)?0:d.b[s.b[k]&15]; return r; }
static inline __attribute__((always_inline)) XMM ak_pshufb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8(d.b), b=vld1q_u8(s.b); (void)a; vst1q_u8(r.b,vqtbl1q_u8(a,vandq_u8(b,vdupq_n_u8(0x8F)))); return r;
#else
  return ak_pshufb_ref(d,s);
#endif
}
static inline XMM ak_packsswb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int a=d.h[k],b=s.h[k]; r.b[k]=a>127?127:a<-128?-128:a; r.b[k+8]=b>127?127:b<-128?-128:b;} return r; }
static inline __attribute__((always_inline)) XMM ak_packsswb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8(d.b), b=vld1q_u8(s.b); (void)a; vst1q_u8(r.b,vreinterpretq_u8_s8(vqmovn_high_s16(vqmovn_s16(vreinterpretq_s16_u8(a)),vreinterpretq_s16_u8(b)))); return r;
#else
  return ak_packsswb_ref(d,s);
#endif
}
static inline XMM ak_packuswb_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int a=d.h[k],b=s.h[k]; r.b[k]=a>255?255:a<0?0:a; r.b[k+8]=b>255?255:b<0?0:b;} return r; }
static inline __attribute__((always_inline)) XMM ak_packuswb(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8(d.b), b=vld1q_u8(s.b); (void)a; vst1q_u8(r.b,(vqmovun_high_s16(vqmovun_s16(vreinterpretq_s16_u8(a)),vreinterpretq_s16_u8(b)))); return r;
#else
  return ak_packuswb_ref(d,s);
#endif
}
static inline XMM ak_packssdw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<4;k++){int a=d.i[k],b=s.i[k]; r.w[k]=a>32767?32767:a<-32768?-32768:a; r.w[k+4]=b>32767?32767:b<-32768?-32768:b;} return r; }
static inline __attribute__((always_inline)) XMM ak_packssdw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8(d.b), b=vld1q_u8(s.b); (void)a; vst1q_u8(r.b,vreinterpretq_u8_s16(vqmovn_high_s32(vqmovn_s32(vreinterpretq_s32_u8(a)),vreinterpretq_s32_u8(b)))); return r;
#else
  return ak_packssdw_ref(d,s);
#endif
}
static inline XMM ak_packusdw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<4;k++){int a=d.i[k],b=s.i[k]; r.w[k]=a>65535?65535:a<0?0:a; r.w[k+4]=b>65535?65535:b<0?0:b;} return r; }
static inline __attribute__((always_inline)) XMM ak_packusdw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8(d.b), b=vld1q_u8(s.b); (void)a; vst1q_u8(r.b,vreinterpretq_u8_u16(vqmovun_high_s32(vqmovun_s32(vreinterpretq_s32_u8(a)),vreinterpretq_s32_u8(b)))); return r;
#else
  return ak_packusdw_ref(d,s);
#endif
}
static inline XMM ak_pmaddwd_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<4;k++) r.u[k]=(uint32_t)(d.h[2*k]*s.h[2*k])+(uint32_t)(d.h[2*k+1]*s.h[2*k+1]); return r; }
static inline __attribute__((always_inline)) XMM ak_pmaddwd(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8(d.b), b=vld1q_u8(s.b); (void)a; int16x8_t x=vreinterpretq_s16_u8(a), y=vreinterpretq_s16_u8(b); vst1q_u8(r.b,vreinterpretq_u8_s32(vpaddq_s32(vmull_s16(vget_low_s16(x),vget_low_s16(y)),vmull_high_s16(x,y)))); return r;
#else
  return ak_pmaddwd_ref(d,s);
#endif
}
static inline XMM ak_pmaddubsw_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<8;k++){int t=d.b[2*k]*s.c[2*k]+d.b[2*k+1]*s.c[2*k+1]; r.h[k]=t>32767?32767:t<-32768?-32768:t;} return r; }
static inline __attribute__((always_inline)) XMM ak_pmaddubsw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8(d.b), b=vld1q_u8(s.b); (void)a; int16x8_t l=vmulq_s16(vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(a))),vmovl_s8(vget_low_s8(vreinterpretq_s8_u8(b)))), h=vmulq_s16(vreinterpretq_s16_u16(vmovl_high_u8(a)),vmovl_high_s8(vreinterpretq_s8_u8(b))); vst1q_u8(r.b,vreinterpretq_u8_s16(vqaddq_s16(vuzp1q_s16(l,h),vuzp2q_s16(l,h)))); return r;
#else
  return ak_pmaddubsw_ref(d,s);
#endif
}
static inline XMM ak_psadbw_ref(XMM d, XMM s){ (void)d; XMM r={0}; for(int k=0;k<16;k++){int x=d.b[k]-s.b[k]; r.q[k/8]+=x<0?-x:x;} return r; }
static inline __attribute__((always_inline)) XMM ak_psadbw(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; uint8x16_t a=vld1q_u8(d.b), b=vld1q_u8(s.b); (void)a; vst1q_u8(r.b,vreinterpretq_u8_u64(vpaddlq_u32(vpaddlq_u16(vpaddlq_u8(vabdq_u8(a,b)))))); return r;
#else
  return ak_psadbw_ref(d,s);
#endif
}
static inline XMM ak_sqrtps_ref(XMM d, XMM s){ (void)d; XMM r; for(int k=0;k<4;k++) r.f[k]=__builtin_sqrtf(s.f[k]); return r; }
static inline __attribute__((always_inline)) XMM ak_sqrtps(XMM d, XMM s){ (void)d;
#ifdef __aarch64__
  XMM r; vst1q_f32(r.f,vsqrtq_f32(vld1q_f32(s.f))); return r;
#else
  return ak_sqrtps_ref(d,s);
#endif
}
// dpps: Intel adds (t0+t1)+(t2+t3); a left-to-right loop is NOT bit exact
static inline __attribute__((always_inline)) XMM ak_dpps(XMM d, XMM s, unsigned imm){
  float t[4]; for(int k=0;k<4;k++) t[k]=(imm>>(4+k)&1)?d.f[k]*s.f[k]:0.0f;
  float sum=(t[0]+t[1])+(t[2]+t[3]); XMM r={0}; for(int k=0;k<4;k++) if(imm>>k&1) r.f[k]=sum; return r; }
static inline __attribute__((always_inline)) uint32_t ak_pmovmskb(XMM s){
#ifdef __aarch64__
  static const uint8_t w[16]={1,2,4,8,16,32,64,128,1,2,4,8,16,32,64,128};
  uint8x16_t m=vandq_u8(vreinterpretq_u8_s8(vshrq_n_s8(vreinterpretq_s8_u8(vld1q_u8(s.b)),7)),vld1q_u8(w));
  return vaddv_u8(vget_low_u8(m))|((uint32_t)vaddv_u8(vget_high_u8(m))<<8);
#else
  uint32_t r=0; for(int k=0;k<16;k++) r|=(uint32_t)(s.b[k]>>7)<<k; return r;
#endif
}
