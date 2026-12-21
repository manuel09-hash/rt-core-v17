# Appended/called by patch_dxvk.py to inject Arkham Post-FX + SGSR 1.0 + FSR 1.0 + Fake HDR into DXVK
import os

NL = chr(10)

# 1. Patch src/dxvk/dxvk_swapchain_blitter.h (extend PushConstants from 48 -> 92 bytes)
hp = "src/dxvk/dxvk_swapchain_blitter.h"
hs = open(hp).read()
old_pc = "      uint32_t   samplerGamma;" + NL + "      uint32_t   samplerCursor;" + NL + "    };"
new_pc = (
    "      uint32_t   samplerGamma;" + NL +
    "      uint32_t   samplerCursor;" + NL +
    "      uint32_t   akUpscaler;" + NL +
    "      uint32_t   akZerofg;" + NL +
    "      float      akBrightness;" + NL +
    "      float      akContrast;" + NL +
    "      float      akSaturation;" + NL +
    "      float      akGamma;" + NL +
    "      float      akVibrance;" + NL +
    "      float      akColorTemp;" + NL +
    "      float      akShadowLift;" + NL +
    "      float      akSharpness;" + NL +
    "      float      akFakeHdr;" + NL +
    "    };"
)
assert old_pc in hs, "PushConstants anchor not found in dxvk_swapchain_blitter.h"
if "akUpscaler" not in hs:
    open(hp, "w").write(hs.replace(old_pc, new_pc, 1))
    print("Patched", hp)

# 2. Patch src/dxvk/dxvk_swapchain_blitter.cpp (live config reader + force shader when FX active)
cp = "src/dxvk/dxvk_swapchain_blitter.cpp"
cs = open(cp).read()

reader_code = """
#include <cstdio>
#include <cstdlib>
#include <cmath>
namespace {
struct AkPostFxCfg {
  uint32_t upscaler = 0, zerofg = 0;
  float br = 0.f, co = 1.f, sa = 1.f, ga = 1.f, vi = 0.f, ct = 0.f, sl = 0.f, sh = 0.f, hdr = 0.f;
};
static AkPostFxCfg g_ak_fx;
static uint32_t g_ak_fx_tick = 0;
static const AkPostFxCfg& ak_get_postfx() {
  if ((g_ak_fx_tick++ % 8u) == 0u) {
    const char* path = std::getenv("ARKHAM_POSTFX_CFG");
    if (path && path[0]) {
      if (FILE* f = std::fopen(path, "r")) {
        AkPostFxCfg tmp = g_ak_fx;
        if (std::fscanf(f, "%u %u %f %f %f %f %f %f %f %f %f",
            &tmp.upscaler, &tmp.zerofg, &tmp.br, &tmp.co, &tmp.sa, &tmp.ga,
            &tmp.vi, &tmp.ct, &tmp.sl, &tmp.sh, &tmp.hdr) >= 10) {
          g_ak_fx = tmp;
        }
        std::fclose(f);
      }
    }
  }
  return g_ak_fx;
}
static bool ak_postfx_active() {
  const auto& c = ak_get_postfx();
  return c.upscaler != 0 || std::fabs(c.br) > 0.002f || std::fabs(c.co - 1.f) > 0.002f ||
         std::fabs(c.sa - 1.f) > 0.002f || std::fabs(c.ga - 1.f) > 0.002f ||
         std::fabs(c.vi) > 0.002f || std::fabs(c.ct) > 0.002f ||
         c.sl > 0.002f || c.sh > 0.002f || c.hdr > 0.002f;
}
}
"""

inc_anchor = '#include "dxvk_swapchain_blitter.h"'
assert inc_anchor in cs, "blitter include anchor missing"
if "ak_get_postfx" not in cs:
    cs = cs.replace(inc_anchor, inc_anchor + NL + reader_code, 1)

fill_anchor = "    args.samplerCursor = cursorSampler;"
fill_new = (
    "    args.samplerCursor = cursorSampler;" + NL +
    "    const auto& akfx = ak_get_postfx();" + NL +
    "    args.akUpscaler = akfx.upscaler;" + NL +
    "    args.akZerofg = akfx.zerofg;" + NL +
    "    args.akBrightness = akfx.br;" + NL +
    "    args.akContrast = akfx.co;" + NL +
    "    args.akSaturation = akfx.sa;" + NL +
    "    args.akGamma = akfx.ga;" + NL +
    "    args.akVibrance = akfx.vi;" + NL +
    "    args.akColorTemp = akfx.ct;" + NL +
    "    args.akShadowLift = akfx.sl;" + NL +
    "    args.akSharpness = akfx.sh;" + NL +
    "    args.akFakeHdr = akfx.hdr;"
)
assert fill_anchor in cs, "samplerCursor anchor missing in dxvk_swapchain_blitter.cpp"
if "args.akUpscaler" not in cs:
    cs = cs.replace(fill_anchor, fill_new, 1)

# Force fragment shader path when Post-FX is active even if src == dst
for cond in ["bool needsBlit = ", "bool useShader = "]:
    if cond in cs and "ak_postfx_active()" not in cs:
        idx = cs.index(cond)
        semi = cs.index(";", idx)
        cs = cs[:semi] + " || ak_postfx_active()" + cs[semi:]
        break

open(cp, "w").write(cs)
print("Patched", cp)

# 3. Patch src/dxvk/shaders/dxvk_present_common.glsl (push constants + TV Color / Fake HDR / CAS / SGSR 1.0 / FSR 1.0)
gp = "src/dxvk/shaders/dxvk_present_common.glsl"
gs = open(gp).read()

old_u = "  uint sampler_gamma;" + NL + "  uint sampler_cursor;" + NL + "};"
new_u = (
    "  uint sampler_gamma;" + NL +
    "  uint sampler_cursor;" + NL +
    "  uint ak_upscaler;" + NL +
    "  uint ak_zerofg;" + NL +
    "  float ak_brightness;" + NL +
    "  float ak_contrast;" + NL +
    "  float ak_saturation;" + NL +
    "  float ak_gamma;" + NL +
    "  float ak_vibrance;" + NL +
    "  float ak_color_temp;" + NL +
    "  float ak_shadow_lift;" + NL +
    "  float ak_sharpness;" + NL +
    "  float ak_fake_hdr;" + NL +
    "};"
)
assert old_u in gs, "present_info_t anchor missing"
if "ak_upscaler" not in gs:
    gs = gs.replace(old_u, new_u, 1)

fx_glsl = """
vec3 ak_fetch(ivec2 p) {
  ivec2 lo = src_offset;
  ivec2 hi = src_offset + src_extent - ivec2(1);
  return input_to_sc_rgb(texelFetch(s_image, clamp(p, lo, hi), 0)).rgb;
}

float ak_luma(vec3 c) {
  return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

// Contrast-Adaptive Sharpening + Qualcomm SGSR 1.0 / AMD FSR 1.0 edge-aware kernel
vec4 ak_sample_enhanced(vec2 coord, vec4 baseColor) {
  float sharp = ak_sharpness;
  if (ak_upscaler == 1u) sharp = max(sharp, 0.45);      // SGSR 1.0 default crispness
  else if (ak_upscaler == 2u) sharp = max(sharp, 0.55); // FSR 1.0 RCAS crispness
  if (sharp <= 0.002 && ak_upscaler == 0u) return baseColor;

  ivec2 ic = ivec2(floor(coord));
  vec3 c  = baseColor.rgb;
  vec3 n  = ak_fetch(ic + ivec2( 0, -1));
  vec3 s  = ak_fetch(ic + ivec2( 0,  1));
  vec3 w  = ak_fetch(ic + ivec2(-1,  0));
  vec3 e  = ak_fetch(ic + ivec2( 1,  0));

  if (ak_upscaler == 1u) {
    // Qualcomm SGSR 1.0 inspired directional edge-adaptive reconstruction
    float ln = ak_luma(n), ls = ak_luma(s), lw = ak_luma(w), le = ak_luma(e);
    float edgeH = abs(lw - le);
    float edgeV = abs(ln - ls);
    vec3 dir = (edgeH < edgeV) ? 0.5 * (w + e) : 0.5 * (n + s);
    float edgeStr = clamp(abs(edgeH - edgeV) * 2.5, 0.0, 0.45);
    c = mix(c, dir, edgeStr * 0.35);
  }

  // AMD CAS / FSR 1.0 RCAS anti-ringing sharpening
  vec3 mn = min(c, min(min(n, s), min(w, e)));
  vec3 mx = max(c, max(max(n, s), max(w, e)));
  vec3 amp = clamp(min(mn, 1.0 - mx) / max(mx, vec3(0.001)), 0.0, 1.0);
  amp = sqrt(amp);
  float peak = (ak_upscaler == 2u) ? -0.18 : -0.15;
  vec3 weight = amp * (peak * sharp);
  vec3 outC = (c + (n + s + w + e) * weight) / (1.0 + 4.0 * weight);
  return vec4(max(outC, vec3(0.0)), baseColor.a);
}

// 9 TV Color Filters + Fake HDR
vec4 ak_apply_postfx(vec4 color) {
  vec3 c = max(color.rgb, vec3(0.0));
  // Work in perceptual 0..1 sRGB-like space for natural TV grading
  c = linear_to_srgb(clamp(c, 0.0, 4.0));

  // 1. Shadow Lift
  if (ak_shadow_lift > 0.001) {
    vec3 inv = max(vec3(1.0) - c, vec3(0.0));
    c += ak_shadow_lift * 0.45 * inv * inv;
  }

  // 2. Fake HDR (S-curve local tone pop + specular highlight bloom boost)
  if (ak_fake_hdr > 0.001) {
    float l = ak_luma(c);
    vec3 sCurve = c * c * (3.0 - 2.0 * c);
    vec3 hdr = mix(c, sCurve, ak_fake_hdr * 0.55);
    float hi = smoothstep(0.55, 1.0, l);
    hdr += c * hi * ak_fake_hdr * 0.28;
    float hl = ak_luma(hdr);
    hdr = mix(vec3(hl), hdr, 1.0 + ak_fake_hdr * 0.18);
    c = hdr;
  }

  // 3. Contrast & Brightness
  c = (c - 0.5) * ak_contrast + 0.5 + ak_brightness;
  c = max(c, vec3(0.0));

  // 4. Gamma
  if (abs(ak_gamma - 1.0) > 0.002) {
    c = pow(c, vec3(1.0 / max(ak_gamma, 0.15)));
  }

  // 5. Color Temperature (Cool <-> Warm)
  if (abs(ak_color_temp) > 0.002) {
    c.r *= (1.0 + ak_color_temp * 0.22);
    c.g *= (1.0 + ak_color_temp * 0.04);
    c.b *= (1.0 - ak_color_temp * 0.22);
  }

  // 6. Saturation
  float lum = ak_luma(c);
  if (abs(ak_saturation - 1.0) > 0.002) {
    c = mix(vec3(lum), c, ak_saturation);
  }

  // 7. Vibrance (smart saturation that protects already-vivid colors)
  if (abs(ak_vibrance) > 0.002) {
    float mx = max(c.r, max(c.g, c.b));
    float mn = min(c.r, min(c.g, c.b));
    float sat = mx - mn;
    float boost = ak_vibrance * (1.0 - sat);
    c = mix(vec3(ak_luma(c)), c, 1.0 + boost);
  }

  c = srgb_to_linear(clamp(c, 0.0, 1.0));
  return vec4(c, color.a);
}
"""

if "ak_apply_postfx" not in gs:
    gs = gs + NL + fx_glsl + NL
open(gp, "w").write(gs)
print("Patched", gp)

# 4. Patch dxvk_present_frag.frag & dxvk_present_frag_blit.frag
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
    assert target in fs, "composite_image anchor missing in " + fp
    if "ak_apply_postfx" not in fs:
        open(fp, "w").write(fs.replace(target, repl, 1))
        print("Patched", fp)
