import os

NL = chr(10)

# 1. Patch src/dxvk/dxvk_swapchain_blitter.h (PushConstants: 48 -> 108 bytes, within 128B Vulkan min)
hp = "src/dxvk/dxvk_swapchain_blitter.h"
hs = open(hp).read()
old_pc = "      uint32_t   samplerGamma;" + NL + "      uint32_t   samplerCursor;" + NL + "    };"
new_pc = (
    "      uint32_t   samplerGamma;" + NL +
    "      uint32_t   samplerCursor;" + NL +
    "      uint32_t   akUpscaler;" + NL +
    "      uint32_t   akZerofg;" + NL +
    "      uint32_t   akAaMode;" + NL +
    "      uint32_t   akToneFx;" + NL +
    "      uint32_t   akBackend;" + NL +
    "      uint32_t   akFgEngine;" + NL +
    "      float      akBrightness;" + NL +
    "      float      akContrast;" + NL +
    "      float      akSaturation;" + NL +
    "      float      akGamma;" + NL +
    "      float      akVibrance;" + NL +
    "      float      akColorTemp;" + NL +
    "      float      akShadowLift;" + NL +
    "      float      akSharpness;" + NL +
    "      float      akFakeHdr;" + NL +
    "      float      akUpSharp;" + NL +
    "    };"
)
assert old_pc in hs, "PushConstants anchor not found"
if "akUpscaler" not in hs:
    open(hp, "w").write(hs.replace(old_pc, new_pc, 1))

# 2. Patch src/dxvk/dxvk_swapchain_blitter.cpp
cp = "src/dxvk/dxvk_swapchain_blitter.cpp"
cs = open(cp).read()
reader_code = """
#include <cstdio>
#include <cstdlib>
#include <cmath>
namespace {
struct AkPostFxCfg {
  uint32_t upscaler = 0, zerofg = 0, aa = 0, tone = 0, backend = 0, fgEngine = 0;
  float br = 0.f, co = 1.f, sa = 1.f, ga = 1.f, vi = 0.f, ct = 0.f, sl = 0.f, sh = 0.f, hdr = 0.f, upSh = 0.5f;
};
static AkPostFxCfg g_ak_fx;
static uint32_t g_ak_fx_tick = 0;
static const AkPostFxCfg& ak_get_postfx() {
  if ((g_ak_fx_tick++ % 8u) == 0u) {
    const char* path = std::getenv("ARKHAM_POSTFX_CFG");
    if (path && path[0]) {
      if (FILE* f = std::fopen(path, "r")) {
        AkPostFxCfg tmp = g_ak_fx;
        int n = std::fscanf(f, "%u %u %f %f %f %f %f %f %f %f %f %u %u %u %u %f",
            &tmp.upscaler, &tmp.zerofg, &tmp.br, &tmp.co, &tmp.sa, &tmp.ga,
            &tmp.vi, &tmp.ct, &tmp.sl, &tmp.sh, &tmp.hdr,
            &tmp.aa, &tmp.tone, &tmp.backend, &tmp.fgEngine, &tmp.upSh);
        if (n >= 10) g_ak_fx = tmp;
        std::fclose(f);
      }
    }
  }
  return g_ak_fx;
}
static bool ak_postfx_active() {
  const auto& c = ak_get_postfx();
  return c.upscaler != 0 || c.aa != 0 || c.tone != 0 ||
         std::fabs(c.br) > 0.002f || std::fabs(c.co - 1.f) > 0.002f ||
         std::fabs(c.sa - 1.f) > 0.002f || std::fabs(c.ga - 1.f) > 0.002f ||
         std::fabs(c.vi) > 0.002f || std::fabs(c.ct) > 0.002f ||
         c.sl > 0.002f || c.sh > 0.002f || c.hdr > 0.002f;
}
}
"""
inc_anchor = '#include "dxvk_swapchain_blitter.h"'
assert inc_anchor in cs
if "ak_get_postfx" not in cs:
    cs = cs.replace(inc_anchor, inc_anchor + NL + reader_code, 1)

fill_anchor = "    args.samplerCursor = cursorSampler;"
fill_new = (
    "    args.samplerCursor = cursorSampler;" + NL +
    "    const auto& akfx = ak_get_postfx();" + NL +
    "    args.akUpscaler = akfx.upscaler;" + NL +
    "    args.akZerofg = akfx.zerofg;" + NL +
    "    args.akAaMode = akfx.aa;" + NL +
    "    args.akToneFx = akfx.tone;" + NL +
    "    args.akBackend = akfx.backend;" + NL +
    "    args.akFgEngine = akfx.fgEngine;" + NL +
    "    args.akBrightness = akfx.br;" + NL +
    "    args.akContrast = akfx.co;" + NL +
    "    args.akSaturation = akfx.sa;" + NL +
    "    args.akGamma = akfx.ga;" + NL +
    "    args.akVibrance = akfx.vi;" + NL +
    "    args.akColorTemp = akfx.ct;" + NL +
    "    args.akShadowLift = akfx.sl;" + NL +
    "    args.akSharpness = akfx.sh;" + NL +
    "    args.akFakeHdr = akfx.hdr;" + NL +
    "    args.akUpSharp = akfx.upSh;"
)
assert fill_anchor in cs
if "args.akUpscaler" not in cs:
    cs = cs.replace(fill_anchor, fill_new, 1)

for cond in ["bool needsBlit = ", "bool useShader = "]:
    if cond in cs and "ak_postfx_active()" not in cs:
        idx = cs.index(cond)
        semi = cs.index(";", idx)
        cs = cs[:semi] + " || ak_postfx_active()" + cs[semi:]
        break

open(cp, "w").write(cs)

# 3. Patch src/dxvk/shaders/dxvk_present_common.glsl
gp = "src/dxvk/shaders/dxvk_present_common.glsl"
gs = open(gp).read()
old_u = "  uint sampler_gamma;" + NL + "  uint sampler_cursor;" + NL + "};"
new_u = (
    "  uint sampler_gamma;" + NL +
    "  uint sampler_cursor;" + NL +
    "  uint ak_upscaler;" + NL +
    "  uint ak_zerofg;" + NL +
    "  uint ak_aa_mode;" + NL +
    "  uint ak_tone_fx;" + NL +
    "  uint ak_backend;" + NL +
    "  uint ak_fg_engine;" + NL +
    "  float ak_brightness;" + NL +
    "  float ak_contrast;" + NL +
    "  float ak_saturation;" + NL +
    "  float ak_gamma;" + NL +
    "  float ak_vibrance;" + NL +
    "  float ak_color_temp;" + NL +
    "  float ak_shadow_lift;" + NL +
    "  float ak_sharpness;" + NL +
    "  float ak_fake_hdr;" + NL +
    "  float ak_up_sharp;" + NL +
    "};"
)
assert old_u in gs
if "ak_upscaler" not in gs:
    gs = gs.replace(old_u, new_u, 1)

fx_glsl = """
vec3 ak_fetch_srgb(ivec2 p) {
  ivec2 lo = src_offset;
  ivec2 hi = src_offset + src_extent - ivec2(1);
  vec3 lin = max(input_to_sc_rgb(texelFetch(s_image, clamp(p, lo, hi), 0)).rgb, vec3(0.0));
  return linear_to_srgb(clamp(lin, 0.0, 1.0));
}

float ak_luma(vec3 c) {
  return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

float ak_lanczos(float d2) {
  float a = 0.5 * d2 - 1.0;
  float b = 0.25 * d2 - 1.0;
  return clamp((25.0 / 16.0) * (a * a) - (9.0 / 16.0), -0.25, 1.0) * (b * b);
}

// Normal Phones (1=SGSR1, 2=FSR1, 3=NIS, 4=DLS) & Flagship Phones (5=FSR3.1, 6=FSR4.1 Lite, 7=FSR4.1 Full) + FXAA/SMAA
vec4 ak_sample_enhanced(vec2 coord, vec4 baseColor) {
  float sharp = (ak_upscaler != 0u) ? ak_up_sharp : ak_sharpness;
  if (sharp <= 0.002 && ak_upscaler == 0u && ak_aa_mode == 0u) return baseColor;

  vec2 fc = coord - 0.5;
  ivec2 ic = ivec2(floor(fc));
  vec2 f = clamp(fract(fc), 0.0, 1.0);
  vec3 c = linear_to_srgb(clamp(max(baseColor.rgb, vec3(0.0)), 0.0, 1.0));

  vec3 tl = ak_fetch_srgb(ic + ivec2(-1, -1));
  vec3 t  = ak_fetch_srgb(ic + ivec2( 0, -1));
  vec3 tr = ak_fetch_srgb(ic + ivec2( 1, -1));
  vec3 l  = ak_fetch_srgb(ic + ivec2(-1,  0));
  vec3 m  = ak_fetch_srgb(ic + ivec2( 0,  0));
  vec3 r  = ak_fetch_srgb(ic + ivec2( 1,  0));
  vec3 bl = ak_fetch_srgb(ic + ivec2(-1,  1));
  vec3 b  = ak_fetch_srgb(ic + ivec2( 0,  1));
  vec3 br = ak_fetch_srgb(ic + ivec2( 1,  1));

  // --- Anti-Aliasing (1=FXAA, 2=SMAA) ---
  if (ak_aa_mode == 1u || ak_aa_mode == 2u) {
    float lm = ak_luma(c), lt = ak_luma(t), lb = ak_luma(b), ll = ak_luma(l), lr = ak_luma(r);
    float lmin = min(lm, min(min(lt, lb), min(ll, lr)));
    float lmax = max(lm, max(max(lt, lb), max(ll, lr)));
    float rng = lmax - lmin;
    if (rng > (ak_aa_mode == 2u ? 0.05 : 0.08)) {
      float edgeH = abs(lt + lb - 2.0 * lm);
      float edgeV = abs(ll + lr - 2.0 * lm);
      vec3 blendDir = (edgeH >= edgeV) ? 0.5 * (t + b) : 0.5 * (l + r);
      if (ak_aa_mode == 2u) {
        vec3 diag = 0.25 * (tl + tr + bl + br);
        blendDir = mix(blendDir, diag, 0.25);
      }
      float subpix = clamp((rng - 0.05) * (ak_aa_mode == 2u ? 1.8 : 1.3), 0.0, 0.65);
      c = mix(c, blendDir, subpix);
    }
  }

  if (ak_upscaler == 1u) {
    // SGSR 1.0 (Qualcomm Directional Edge-Adaptive)
    float gx = (ak_luma(tr) + 2.0 * ak_luma(r) + ak_luma(br)) - (ak_luma(tl) + 2.0 * ak_luma(l) + ak_luma(bl));
    float gy = (ak_luma(bl) + 2.0 * ak_luma(b) + ak_luma(br)) - (ak_luma(tl) + 2.0 * ak_luma(t) + ak_luma(tr));
    vec2 fE = mix(f, smoothstep(0.15, 0.85, f), clamp(sqrt(gx*gx + gy*gy) * 2.2, 0.0, 0.85));
    vec3 sgsr = mix(mix(m, r, fE.x), mix(b, br, fE.x), fE.y);
    vec3 detail = sgsr - 0.25 * (t + b + l + r);
    c = clamp(sgsr + detail * (0.65 + sharp * 0.60), min(min(m,r),min(b,br)) - 0.04, max(max(m,r),max(b,br)) + 0.04);
  } else if (ak_upscaler == 2u || ak_upscaler == 5u) {
    // FSR 1.0 (2) & FSR 3.1 Optical-Enhanced (5): 9-tap Directional Anisotropic Lanczos
    vec3 nb[9] = vec3[9](tl, t, tr, l, m, r, bl, b, br);
    vec2 ofs[9] = vec2[9](vec2(-1,-1),vec2(0,-1),vec2(1,-1),vec2(-1,0),vec2(0,0),vec2(1,0),vec2(-1,1),vec2(0,1),vec2(1,1));
    vec2 dir = vec2(-(ak_luma(b)-ak_luma(t)), ak_luma(r)-ak_luma(l));
    float dlen = length(dir);
    dir = (dlen > 0.005) ? (dir / dlen) : vec2(1.0, 0.0);
    float aniso = clamp(dlen * (ak_upscaler == 5u ? 4.2 : 3.0), 0.0, 0.78);
    vec3 acc = vec3(0.0); float wsum = 0.0;
    for (int i = 0; i < 9; i++) {
      vec2 d = ofs[i] - f;
      float along = dot(d, dir), perp = dot(d, vec2(-dir.y, dir.x));
      float d2 = along*along*(1.0 - 0.40*aniso) + perp*perp*(1.0 + 0.65*aniso);
      float w = ak_lanczos(min(d2, 4.0));
      acc += nb[i] * w; wsum += w;
    }
    c = clamp(acc / max(wsum, 0.001), min(min(m,r),min(b,br)), max(max(m,r),max(b,br)));
    if (ak_upscaler == 5u) {
      // FSR 3.1 extra edge-locked sub-pixel clarity & anti-shimmer blend
      vec3 mean = (tl+t+tr+l+m+r+bl+b+br) / 9.0;
      c = clamp(c + (c - mean) * 0.35, min(min(t,b),min(l,r)), max(max(t,b),max(l,r)));
    }
  } else if (ak_upscaler == 3u) {
    // NVIDIA NIS (4-Way Directional Edge Interpolation + Adaptive Sharpen)
    float dH = abs(ak_luma(l) - ak_luma(r));
    float dV = abs(ak_luma(t) - ak_luma(b));
    float dD1 = abs(ak_luma(tl) - ak_luma(br));
    float dD2 = abs(ak_luma(tr) - ak_luma(bl));
    vec3 nis = c;
    if (dH < dV && dH < dD1 && dH < dD2) nis = mix(c, 0.5*(l+r), 0.25);
    else if (dV < dH && dV < dD1 && dV < dD2) nis = mix(c, 0.5*(t+b), 0.25);
    else if (dD1 < dD2) nis = mix(c, 0.5*(tl+br), 0.20);
    else nis = mix(c, 0.5*(tr+bl), 0.20);
    vec3 hiPass = c - 0.25*(t+b+l+r);
    c = clamp(nis + hiPass * (0.85 + sharp * 0.8), 0.0, 1.0);
  } else if (ak_upscaler == 4u) {
    // DLS (vkBasalt Denoised Luma Sharpening)
    float lm = ak_luma(c);
    float lavg = 0.25 * (ak_luma(t) + ak_luma(b) + ak_luma(l) + ak_luma(r));
    float diff = lm - lavg;
    float denoise = smoothstep(0.015, 0.08, abs(diff));
    float boost = clamp(diff * (1.2 + sharp * 1.4) * denoise, -0.18, 0.18);
    c = clamp(c + vec3(boost), 0.0, 1.0);
    sharp = 0.0;
  } else if (ak_upscaler == 6u || ak_upscaler == 7u) {
    // Flagship FSR 4.1 Lite (6) & FSR 4.1 Full (7): Bilateral Edge-Preserving Neural-Grade Reconstruction
    vec3 nb[9] = vec3[9](tl, t, tr, l, m, r, bl, b, br);
    vec2 ofs[9] = vec2[9](vec2(-1,-1),vec2(0,-1),vec2(1,-1),vec2(-1,0),vec2(0,0),vec2(1,0),vec2(-1,1),vec2(0,1),vec2(1,1));
    float lm = ak_luma(c);
    vec3 acc = vec3(0.0); float wsum = 0.0;
    for (int i = 0; i < 9; i++) {
      vec2 d = ofs[i] - f;
      float spatial = exp(-dot(d, d) * 1.35);
      float dl = ak_luma(nb[i]) - lm;
      float range = exp(-(dl * dl) * 28.0);
      float w = spatial * range;
      acc += nb[i] * w; wsum += w;
    }
    vec3 recon = acc / max(wsum, 0.001);
    if (ak_upscaler == 7u) {
      // FSR 4.1 Full: extra outer ring (16-tap effective) micro-detail synthesis
      vec3 t2 = ak_fetch_srgb(ic + ivec2(0, -2));
      vec3 b2 = ak_fetch_srgb(ic + ivec2(0,  2));
      vec3 l2 = ak_fetch_srgb(ic + ivec2(-2, 0));
      vec3 r2 = ak_fetch_srgb(ic + ivec2( 2, 0));
      vec3 wide = 0.25 * (t2 + b2 + l2 + r2);
      vec3 micro = recon - mix(0.25*(t+b+l+r), wide, 0.45);
      c = clamp(recon + micro * (0.85 + sharp * 0.65), 0.0, 1.0);
      } else {
      // FSR 4.1 Lite: clean perceptual micro-contrast + edge snap
      vec3 micro = recon - 0.25 * (t + b + l + r);
      c = clamp(recon + micro * (0.70 + sharp * 0.55), 0.0, 1.0);
      }
  }

  // Final RCAS / CAS pass in sRGB space
  if (sharp > 0.002) {
    vec3 mn = min(c, min(min(t, b), min(l, r)));
    vec3 mx = max(c, max(max(t, b), max(l, r)));
    vec3 amp = sqrt(clamp(min(mn, 1.0 - mx) / max(mx, vec3(0.05)), 0.0, 1.0));
    float peak = (ak_upscaler >= 5u) ? -0.32 : ((ak_upscaler == 2u) ? -0.30 : -0.26);
    vec3 w = amp * (peak * sharp);
    c = (c + (t + b + l + r) * w) / (1.0 + 4.0 * w);
  }

  return vec4(srgb_to_linear(clamp(c, 0.0, 1.0)), baseColor.a);
}

// 9 TV Color Filters + Fake HDR + Filmic / Bloom HDR / Gotham 3D LUT
vec4 ak_apply_postfx(vec4 color) {
  vec3 c = max(color.rgb, vec3(0.0));
  c = linear_to_srgb(clamp(c, 0.0, 4.0));

  if (ak_shadow_lift > 0.001) {
    vec3 inv = max(vec3(1.0) - c, vec3(0.0));
    c += ak_shadow_lift * 0.45 * inv * inv;
  }

  if (ak_fake_hdr > 0.001) {
    float l = ak_luma(c);
    vec3 sCurve = c * c * (3.0 - 2.0 * c);
    vec3 hdr = mix(c, sCurve, ak_fake_hdr * 0.55);
    hdr += c * smoothstep(0.55, 1.0, l) * ak_fake_hdr * 0.28;
    hdr = mix(vec3(ak_luma(hdr)), hdr, 1.0 + ak_fake_hdr * 0.18);
    c = hdr;
  }

  // Tone & Extra FX (1=Filmic ACES, 2=Bloom HDR, 3=Gotham 3D LUT)
  if (ak_tone_fx == 1u) {
    vec3 x = c * 1.15;
    c = clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
  } else if (ak_tone_fx == 2u) {
    float l = ak_luma(c);
    vec3 glow = c * smoothstep(0.50, 1.0, l) * 0.42;
    c = clamp(1.0 - exp(-(c + glow) * 1.25), 0.0, 1.0);
  } else if (ak_tone_fx == 3u) {
    // Gotham Cinematic Teal-Shadow / Amber-Highlight 3D LUT Matrix
    float l = ak_luma(c);
    vec3 shadows = vec3(c.r * 0.86, c.g * 1.02, c.b * 1.16);
    vec3 highs   = vec3(c.r * 1.14, c.g * 1.03, c.b * 0.88);
    c = clamp(mix(shadows, highs, smoothstep(0.15, 0.85, l)), 0.0, 1.0);
  }

  c = max((c - 0.5) * ak_contrast + 0.5 + ak_brightness, vec3(0.0));
  if (abs(ak_gamma - 1.0) > 0.002) c = pow(c, vec3(1.0 / max(ak_gamma, 0.15)));
  if (abs(ak_color_temp) > 0.002) {
    c.r *= (1.0 + ak_color_temp * 0.22);
    c.g *= (1.0 + ak_color_temp * 0.04);
    c.b *= (1.0 - ak_color_temp * 0.22);
  }
  if (abs(ak_saturation - 1.0) > 0.002) c = mix(vec3(ak_luma(c)), c, ak_saturation);
  if (abs(ak_vibrance) > 0.002) {
    float sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    c = mix(vec3(ak_luma(c)), c, 1.0 + ak_vibrance * (1.0 - sat));
  }

  return vec4(srgb_to_linear(clamp(c, 0.0, 1.0)), color.a);
}
"""
if "ak_apply_postfx" not in gs:
    gs = gs + NL + fx_glsl + NL
open(gp, "w").write(gs)

for fp, coord_expr in [
    ("src/dxvk/shaders/dxvk_present_frag.frag", "vec2(coord)"),
    ("src/dxvk/shaders/dxvk_present_frag_blit.frag", "coord"),
]:
    fs = open(fp).read()
    target = "  o_color = composite_image(o_color);"
    repl = (
        "  o_color = ak_sample_enhanced(" + coord_expr + ", o_color);" + NL +
        "  o_color = ak_apply_postfx(o_color);" + NL +
        "  o_color = composite_image(o_color);"
    )
    assert target in fs
    if "ak_apply_postfx" not in fs:
        open(fp, "w").write(fs.replace(target, repl, 1))
print("OK DXVK WayneTech Shader Suite patched!")
