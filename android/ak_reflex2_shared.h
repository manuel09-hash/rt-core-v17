#ifndef AK_REFLEX2_SHARED_H
#define AK_REFLEX2_SHARED_H
#include <stdint.h>
typedef struct AkWarpSharedState {
    volatile uint64_t render_ts_ns;
    volatile uint64_t gen_frames;
    volatile uint64_t magic;
    volatile float    stick_rx;
    volatile float    stick_ry;
    volatile float    live_vx;
    volatile float    live_vy;
    volatile float    render_vx;
    volatile float    render_vy;
    volatile uint32_t reflex_mode;
    volatile uint32_t extra_frames;
    volatile float    warp_strength;
    volatile float    draw_ahead;
    volatile float    pivot_shield;
    volatile uint32_t edge_fill;
    volatile uint32_t invert_y;
    volatile float    last_warp_ms;
} AkWarpSharedState;
#endif
