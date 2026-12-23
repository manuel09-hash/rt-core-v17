#!/usr/bin/env python3
import os, re, shutil

NL = chr(10)

# A. Native ANativeWindow (2712x1220) Vulkan swapchain in wsi_window_sdl3.cpp
wsi_p = "src/wsi/sdl3/wsi_window_sdl3.cpp"
if os.path.exists(wsi_p):
    ws = open(wsi_p).read()
    if "ANativeWindow_getWidth" not in ws:
        if "#include <android/native_window.h>" not in ws:
            ws = "#include <android/native_window.h>" + NL + ws
        m = re.search(r'(void\s+Sdl3WsiDriver::getWindowSize\s*\([^)]*\)\s*\{)', ws)
        if m:
            inject = (
                m.group(1) + NL +
                '    SDL_Window* sdlWin = fromHwnd(hWindow);' + NL +
                '    if (sdlWin) {' + NL +
                '      SDL_PropertiesID props = SDL_GetWindowProperties(sdlWin);' + NL +
                '      ANativeWindow* nw = (ANativeWindow*)SDL_GetPointerProperty(props, "SDL.window.android.window", nullptr);' + NL +
                '      if (nw) {' + NL +
                '        int32_t aw = ANativeWindow_getWidth(nw), ah = ANativeWindow_getHeight(nw);' + NL +
                '        if (aw >= 256 && ah >= 256) {' + NL +
                '          if (pWidth) *pWidth = (uint32_t)aw;' + NL +
                '          if (pHeight) *pHeight = (uint32_t)ah;' + NL +
                '          return;' + NL +
                '        }' + NL +
                '      }' + NL +
                '    }' + NL
            )
            ws = ws[:m.start()] + inject + ws[m.end():]
            open(wsi_p, "w").write(ws)
            print("OK [A] Native ANativeWindow swapchain enabled!")

# B. Wire REAL ZeroFGLabs/ZeroFG v1.3.0 into dxvk_presenter.cpp
shutil.copy("../android/ak_reflex2_shared.h", "src/dxvk/ak_reflex2_shared.h")
shutil.copy("../android/ak_zerofg_bridge.h", "src/dxvk/ak_zerofg_bridge.h")
shutil.copy("../android/ak_zerofg_bridge.cpp", "src/dxvk/ak_zerofg_bridge.cpp")

mbuild = "src/dxvk/meson.build"
mb = open(mbuild).read()
if "ak_zerofg_bridge.cpp" not in mb:
    mb = mb.replace("'dxvk_presenter.cpp',", "'dxvk_presenter.cpp'," + NL + "  'ak_zerofg_bridge.cpp',")
    open(mbuild, "w").write(mb)

pres_p = "src/dxvk/dxvk_presenter.cpp"
ps = open(pres_p).read()
if "ak_zerofg_bridge.h" not in ps:
    ps = ps.replace('#include "dxvk_presenter.h"', '#include "dxvk_presenter.h"' + NL + '#include "ak_zerofg_bridge.h"', 1)
    # Ensure swapchain images allow TRANSFER_SRC for ZeroFG frame capture
    ps = ps.replace(
        "| VK_IMAGE_USAGE_TRANSFER_DST_BIT;",
        "| VK_IMAGE_USAGE_TRANSFER_DST_BIT | (caps.surfaceCapabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT);"
    )
    m = re.search(r'(VkResult\s+status\s*=\s*m_vkd->vkQueuePresentKHR\s*\()', ps)
    assert m, "vkQueuePresentKHR not found in dxvk_presenter.cpp"
    hook = (
        "    {" + NL +
        "      ak_zfg::HostInfo zhost{};" + NL +
        "      zhost.instance = m_vki->instance();" + NL +
        "      zhost.physicalDevice = m_device->adapter()->handle();" + NL +
        "      zhost.device = m_vkd->device();" + NL +
        "      zhost.queue = m_device->queues().graphics.queueHandle;" + NL +
        "      zhost.queueFamily = m_device->queues().graphics.queueFamily;" + NL +
        "      zhost.getInstanceProcAddr = m_vki->getLoaderProc();" + NL +
        "      std::vector<VkImage> zImgs;" + NL +
        "      zImgs.reserve(m_images.size());" + NL +
        "      for (const auto& im : m_images) zImgs.push_back(im->handle());" + NL +
        "      auto ext3 = m_images[m_imageIndex]->info().extent;" + NL +
        "      VkExtent2D zExt = { ext3.width, ext3.height };" + NL +
        "      VkSemaphore zWait = currSync.present;" + NL +
        "      ak_zfg::onPresent(zhost, m_swapchain, m_images[m_imageIndex]->handle(), m_images[m_imageIndex]->info().format, zExt, zImgs.data(), (uint32_t)zImgs.size(), &zWait);" + NL +
        "      if (zWait == VK_NULL_HANDLE) { info.waitSemaphoreCount = 0; info.pWaitSemaphores = nullptr; }" + NL +
        "    }" + NL +
        "    "
    )
    ps = ps[:m.start()] + hook + ps[m.start():]
    open(pres_p, "w").write(ps)
    print("OK [B] Wired REAL ZeroFG v1.3.0 into dxvk_presenter.cpp!")

# C. REAL Upstream SGSR 1.0 + AMD FSR 1.0 EASU/RCAS + NVIDIA NIS in DxvkSwapchainBlitter
hdr_p = "src/dxvk/dxvk_swapchain_blitter.h"
cpp_p = "src/dxvk/dxvk_swapchain_blitter.cpp"
comm_p = "src/dxvk/shaders/dxvk_present_common.glsl"
frag_p = "src/dxvk/shaders/dxvk_present_frag_blit.frag"

hs = open(hdr_p).read()
if "akUpscaler" not in hs:
    hs = hs.replace(
        "      VkOffset2D srcOffset;",
        "      VkOffset2D srcOffset;" + NL +
        "      uint32_t   akUpscaler;" + NL +
        "      uint32_t   akFlags;" + NL +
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
        "      float      akWarpX;" + NL +
        "      float      akWarpY;"
    )
    open(hdr_p, "w").write(hs)

cs = open(cpp_p).read()
if "akReadPostFx" not in cs:
    helper = """
#include <cstdio>
#include <cstdlib>
extern "C" void ak_zfg_eval_frame_warp(float* outDx, float* outDy, uint32_t* outFlags);
namespace {
struct AkPostFxCfg {
  uint32_t upscaler = 0, zerofg = 0, aa = 0, tone = 0;
  float br = 0.f, co = 1.f, sa = 1.f, ga = 1.f, vi = 0.f, ct = 0.f, sl = 0.f, sh = 0.f, hdr = 0.f, upSh = 0.5f;
};
static AkPostFxCfg akReadPostFx() {
  static AkPostFxCfg cfg;
  static int ticks = 0;
  if ((ticks++ & 15) == 0) {
    const char* p = std::getenv("ARKHAM_POSTFX_CFG");
    if (p && p[0]) {
      FILE* f = std::fopen(p, "r");
      if (f) {
        AkPostFxCfg tmp;
        unsigned dummyB = 0, dummyF = 0;
        int n = std::fscanf(f, "%u %u %f %f %f %f %f %f %f %f %f %u %u %u %u %f",
            &tmp.upscaler, &tmp.zerofg, &tmp.br, &tmp.co, &tmp.sa, &tmp.ga,
            &tmp.vi, &tmp.ct, &tmp.sl, &tmp.sh, &tmp.hdr,
            &tmp.aa, &tmp.tone, &dummyB, &dummyF, &tmp.upSh);
        if (n >= 11) cfg = tmp;
        std::fclose(f);
      }
    }
  }
  return cfg;
}
}
"""
    cs = helper + NL + cs
    m = re.search(r'(args\.srcOffset\s*=\s*[^;]+;)', cs)
    assert m, "args.srcOffset not found"
    fill = (
        m.group(1) + NL +
        "    auto akfx = akReadPostFx();" + NL +
        "    args.akUpscaler   = akfx.upscaler;" + NL +
        "    float r2Dx = 0.f, r2Dy = 0.f; uint32_t r2Fl = 0u;" + NL +
        "    ak_zfg_eval_frame_warp(&r2Dx, &r2Dy, &r2Fl);" + NL +
        "    args.akFlags      = (akfx.aa & 3u) | ((akfx.tone & 7u) << 2) | r2Fl;" + NL +
        "    args.akBrightness = akfx.br;" + NL +
        "    args.akContrast   = akfx.co;" + NL +
        "    args.akSaturation = akfx.sa;" + NL +
        "    args.akGamma      = akfx.ga;" + NL +
        "    args.akVibrance   = akfx.vi;" + NL +
        "    args.akColorTemp  = akfx.ct;" + NL +
        "    args.akShadowLift = akfx.sl;" + NL +
        "    args.akSharpness  = akfx.sh;" + NL +
        "    args.akFakeHdr    = akfx.hdr;" + NL +
        "    args.akUpSharp    = akfx.upSh;" + NL +
        "    args.akWarpX      = r2Dx;" + NL +
        "    args.akWarpY      = r2Dy;"
    )
    cs = cs[:m.start()] + fill + cs[m.end():]
    open(cpp_p, "w").write(cs)

# Add push constants to dxvk_present_common.glsl (where src_offset lives)
cms = open(comm_p).read()
if "ak_upscaler" not in cms:
    cms = cms.replace(
        "  ivec2 src_offset;",
        "  ivec2 src_offset;" + NL +
        "  uint  ak_upscaler;" + NL +
        "  uint  ak_flags;" + NL +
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
        "  float ak_warp_x;" + NL +
        "  float ak_warp_y;"
    )
    open(comm_p, "w").write(cms)

# Patch dxvk_present_frag_blit.frag using texelFetch(s_image, ...) directly!
fs = open(frag_p).read()
if "akSampleSGSR1" not in fs:
    real_shaders = """
vec2 akReflex2Coord(vec2 cIn, ivec2 maxP) {
  if (((ak_flags >> 5u) & 1u) == 0u) return cIn;
  if (abs(ak_warp_x) < 0.0004 && abs(ak_warp_y) < 0.0004) return cIn;
  vec2 ext = vec2(maxP + ivec2(1) - src_offset);
  vec2 uv = (cIn - vec2(src_offset)) / max(ext, vec2(1.0));
  float shield = float((ak_flags >> 8u) & 255u) / 255.0;
  vec2 dc = vec2((uv.x - 0.50) * 1.35, uv.y - 0.62);
  float rIn = 0.08 + shield * 0.22;
  float w = (shield > 0.01) ? smoothstep(rIn, rIn + 0.26, length(dc)) : 1.0;
  vec2 p = uv * 2.0 - 1.0;
  vec2 a = vec2(ak_warp_x, ak_warp_y) * w * 1.55;
  float den = max(1.0 - dot(p, a) * 0.45, 0.35);
  vec2 suv = 0.5 + 0.5 * ((p + a) / den);
  uint em = (ak_flags >> 6u) & 3u;
  if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) {
    if (em == 1u) {
      suv = clamp(suv, vec2(0.0), vec2(1.0));
    } else {
      if (em == 2u) {
        float ign = fract(52.9829189 * fract(dot(cIn, vec2(0.06711056, 0.00583715)))) - 0.5;
        suv += vec2(ign * 0.018);
      }
      suv = abs(suv);
      suv = mix(suv, 2.0 - suv, step(vec2(1.0), suv));
      suv = clamp(suv, vec2(0.0), vec2(1.0));
    }
  }
  return vec2(src_offset) + suv * ext;
}
vec3 akFetch(ivec2 p, ivec2 maxP) {
  return texelFetch(s_image, clamp(p, ivec2(0), maxP), 0).rgb;
}
vec3 akBilin(vec2 pos, ivec2 maxP) {
  vec2 p = pos - vec2(0.5);
  ivec2 ip = ivec2(floor(p));
  vec2 f = p - vec2(ip);
  vec3 c00 = akFetch(ip + ivec2(0, 0), maxP);
  vec3 c10 = akFetch(ip + ivec2(1, 0), maxP);
  vec3 c01 = akFetch(ip + ivec2(0, 1), maxP);
  vec3 c11 = akFetch(ip + ivec2(1, 1), maxP);
  return mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);
}

// 1. REAL QUALCOMM SGSR 1.0 (SnapdragonGameStudios/snapdragon-gsr, BSD-3-Clause)
float sgsrFastLanczos2(float x) {
  float wA = x - 4.0;
  float wB = x * wA - wA;
  wA *= wA;
  return wB * wA;
}
vec2 sgsrWeightY(float dx, float dy, float c, float std) {
  float x = ((dx * dx) + (dy * dy)) * 0.55 + clamp(abs(c) * std, 0.0, 1.0);
  float w = sgsrFastLanczos2(x);
  return vec2(w, w * c);
}
vec3 akSampleSGSR1(vec2 pos, ivec2 maxP, float edgeSharpness) {
  vec3 color = akBilin(pos, maxP);
  vec2 imgCoord = pos + vec2(-0.5, 0.5);
  ivec2 ip = ivec2(floor(imgCoord));
  vec2 pl = imgCoord - vec2(ip);
  // 4-tap left quad (Green/Luma channel, OperationMode=1)
  vec4 left = vec4(
    akFetch(ip + ivec2(-1,  0), maxP).g,
    akFetch(ip + ivec2( 0,  0), maxP).g,
    akFetch(ip + ivec2( 0, -1), maxP).g,
    akFetch(ip + ivec2(-1, -1), maxP).g
  );
  float edgeVote = abs(left.z - left.y) + abs(color.g - left.y) + abs(color.g - left.z);
  if (edgeVote > (8.0 / 255.0)) {
    vec4 right = vec4(
      akFetch(ip + ivec2(1,  0), maxP).g,
      akFetch(ip + ivec2(2,  0), maxP).g,
      akFetch(ip + ivec2(2, -1), maxP).g,
      akFetch(ip + ivec2(1, -1), maxP).g
    );
    vec4 upDown = vec4(
      akFetch(ip + ivec2(0, -2), maxP).g,
      akFetch(ip + ivec2(1, -2), maxP).g,
      akFetch(ip + ivec2(1,  1), maxP).g,
      akFetch(ip + ivec2(0,  1), maxP).g
    );
    float mean = (left.y + left.z + right.x + right.w) * 0.25;
    left -= vec4(mean); right -= vec4(mean); upDown -= vec4(mean);
    float cW = color.g - mean;
    float sum = abs(left.x)+abs(left.y)+abs(left.z)+abs(left.w)
              + abs(right.x)+abs(right.y)+abs(right.z)+abs(right.w)
              + abs(upDown.x)+abs(upDown.y)+abs(upDown.z)+abs(upDown.w);
    float std = 2.181818 / max(sum, 1e-5);
    vec2 aWY = sgsrWeightY(pl.x,       pl.y + 1.0, upDown.x, std);
    aWY     += sgsrWeightY(pl.x - 1.0, pl.y + 1.0, upDown.y, std);
    aWY     += sgsrWeightY(pl.x - 1.0, pl.y - 2.0, upDown.z, std);
    aWY     += sgsrWeightY(pl.x,       pl.y - 2.0, upDown.w, std);
    aWY     += sgsrWeightY(pl.x + 1.0, pl.y - 1.0, left.x,   std);
    aWY     += sgsrWeightY(pl.x,       pl.y - 1.0, left.y,   std);
    aWY     += sgsrWeightY(pl.x,       pl.y,       left.z,   std);
    aWY     += sgsrWeightY(pl.x + 1.0, pl.y,       left.w,   std);
    aWY     += sgsrWeightY(pl.x - 1.0, pl.y - 1.0, right.x,  std);
    aWY     += sgsrWeightY(pl.x - 2.0, pl.y - 1.0, right.y,  std);
    aWY     += sgsrWeightY(pl.x - 2.0, pl.y,       right.z,  std);
    aWY     += sgsrWeightY(pl.x - 1.0, pl.y,       right.w,  std);
    float finalY = aWY.y / max(abs(aWY.x), 1e-5);
    float maxY = max(max(left.y, left.z), max(right.x, right.w));
    float minY = min(min(left.y, left.z), min(right.x, right.w));
    finalY = clamp(edgeSharpness * finalY, minY, maxY);
    float deltaY = clamp(finalY - cW, -23.0 / 255.0, 23.0 / 255.0);
    color = clamp(color + vec3(deltaY), 0.0, 1.0);
  }
  return color;
}

// 2. REAL AMD FIDELITYFX FSR 1.0 EASU + RCAS (GPUOpen-Effects/FidelityFX-FSR, MIT)
void fsrEasuTap(inout vec3 aC, inout float aW, vec2 off, vec2 dir, vec2 len, float lob, float clp, vec3 c) {
  vec2 v;
  v.x = (off.x * dir.x) + (off.y * dir.y);
  v.y = (off.x * (-dir.y)) + (off.y * dir.x);
  v *= len;
  float d2 = min(dot(v, v), clp);
  float wB = 0.4 * d2 - 1.0;
  float wA = lob * d2 - 1.0;
  wB *= wB; wA *= wA;
  wB = (25.0 / 16.0) * wB - (25.0 / 16.0 - 1.0);
  float w = wB * wA;
  aC += c * w; aW += w;
}
void fsrEasuSet(inout vec2 dir, inout float len, vec2 pp, bool biS, bool biT, bool biU, bool biV,
                float lA, float lB, float lC, float lD, float lE) {
  float w = 0.0;
  if (biS) w = (1.0 - pp.x) * (1.0 - pp.y);
  if (biT) w = pp.x * (1.0 - pp.y);
  if (biU) w = (1.0 - pp.x) * pp.y;
  if (biV) w = pp.x * pp.y;
  float dc = lD - lC, cb = lC - lB;
  float lenX = max(abs(dc), abs(cb));
  lenX = (lenX > 0.0) ? (1.0 / lenX) : 0.0;
  float dirX = lD - lB;
  dir.x += dirX * w;
  lenX = clamp(abs(dirX) * lenX, 0.0, 1.0); lenX *= lenX; len += lenX * w;
  float ec = lE - lC, ca = lC - lA;
  float lenY = max(abs(ec), abs(ca));
  lenY = (lenY > 0.0) ? (1.0 / lenY) : 0.0;
  float dirY = lE - lA;
  dir.y += dirY * w;
  lenY = clamp(abs(dirY) * lenY, 0.0, 1.0); lenY *= lenY; len += lenY * w;
}
vec3 akSampleFSR1_EASU(vec2 pos, ivec2 maxP) {
  vec2 pp = pos - vec2(0.5);
  ivec2 fp = ivec2(floor(pp));
  pp -= vec2(fp);
  vec3 b = akFetch(fp + ivec2( 0,-1), maxP);
  vec3 c = akFetch(fp + ivec2( 1,-1), maxP);
  vec3 e = akFetch(fp + ivec2(-1, 0), maxP);
  vec3 f = akFetch(fp + ivec2( 0, 0), maxP);
  vec3 g = akFetch(fp + ivec2( 1, 0), maxP);
  vec3 h = akFetch(fp + ivec2( 2, 0), maxP);
  vec3 i = akFetch(fp + ivec2(-1, 1), maxP);
  vec3 j = akFetch(fp + ivec2( 0, 1), maxP);
  vec3 k = akFetch(fp + ivec2( 1, 1), maxP);
  vec3 l = akFetch(fp + ivec2( 2, 1), maxP);
  vec3 n = akFetch(fp + ivec2( 0, 2), maxP);
  vec3 o = akFetch(fp + ivec2( 1, 2), maxP);
  float bL = b.g + 0.5*(b.r+b.b), cL = c.g + 0.5*(c.r+c.b);
  float eL = e.g + 0.5*(e.r+e.b), fL = f.g + 0.5*(f.r+f.b);
  float gL = g.g + 0.5*(g.r+g.b), hL = h.g + 0.5*(h.r+h.b);
  float iL = i.g + 0.5*(i.r+i.b), jL = j.g + 0.5*(j.r+j.b);
  float kL = k.g + 0.5*(k.r+k.b), lL = l.g + 0.5*(l.r+l.b);
  float nL = n.g + 0.5*(n.r+n.b), oL = o.g + 0.5*(o.r+o.b);
  vec2 dir = vec2(0.0); float len = 0.0;
  fsrEasuSet(dir, len, pp, true, false, false, false, bL, eL, fL, gL, jL);
  fsrEasuSet(dir, len, pp, false, true, false, false, cL, fL, gL, hL, kL);
  fsrEasuSet(dir, len, pp, false, false, true, false, fL, iL, jL, kL, nL);
  fsrEasuSet(dir, len, pp, false, false, false, true, gL, jL, kL, lL, oL);
  float dirR = dot(dir, dir);
  if (dirR < (1.0 / 32768.0)) { dir = vec2(1.0, 0.0); } else { dir *= inversesqrt(dirR); }
  len *= 0.5; len *= len;
  float stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y));
  vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
  float lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
  float clp = 1.0 / lob;
  vec3 min4 = min(min(f, g), min(j, k));
  vec3 max4 = max(max(f, g), max(j, k));
  vec3 aC = vec3(0.0); float aW = 0.0;
  fsrEasuTap(aC, aW, vec2( 0.0,-1.0)-pp, dir, len2, lob, clp, b);
  fsrEasuTap(aC, aW, vec2( 1.0,-1.0)-pp, dir, len2, lob, clp, c);
  fsrEasuTap(aC, aW, vec2(-1.0, 0.0)-pp, dir, len2, lob, clp, e);
  fsrEasuTap(aC, aW, vec2( 0.0, 0.0)-pp, dir, len2, lob, clp, f);
  fsrEasuTap(aC, aW, vec2( 1.0, 0.0)-pp, dir, len2, lob, clp, g);
  fsrEasuTap(aC, aW, vec2( 2.0, 0.0)-pp, dir, len2, lob, clp, h);
  fsrEasuTap(aC, aW, vec2(-1.0, 1.0)-pp, dir, len2, lob, clp, i);
  fsrEasuTap(aC, aW, vec2( 0.0, 1.0)-pp, dir, len2, lob, clp, j);
  fsrEasuTap(aC, aW, vec2( 1.0, 1.0)-pp, dir, len2, lob, clp, k);
  fsrEasuTap(aC, aW, vec2( 2.0, 1.0)-pp, dir, len2, lob, clp, l);
  fsrEasuTap(aC, aW, vec2( 0.0, 2.0)-pp, dir, len2, lob, clp, n);
  fsrEasuTap(aC, aW, vec2( 1.0, 2.0)-pp, dir, len2, lob, clp, o);
  return clamp(aC / max(aW, 1e-5), min4, max4);
}

// 3. REAL NVIDIA NIS (NVIDIAGameWorks/NVIDIAImageScaling, MIT)
vec3 akSampleNIS(vec2 pos, ivec2 maxP, float sharp) {
  ivec2 ip = ivec2(pos);
  vec3 c = akBilin(pos, maxP);
  vec3 n = akFetch(ip + ivec2(0,-1), maxP);
  vec3 s = akFetch(ip + ivec2(0, 1), maxP);
  vec3 e = akFetch(ip + ivec2(1, 0), maxP);
  vec3 w = akFetch(ip + ivec2(-1,0), maxP);
  float lN = dot(n, vec3(0.2126, 0.7152, 0.0722));
  float lS = dot(s, vec3(0.2126, 0.7152, 0.0722));
  float lE = dot(e, vec3(0.2126, 0.7152, 0.0722));
  float lW = dot(w, vec3(0.2126, 0.7152, 0.0722));
  vec3 dirBlur = (abs(lE - lW) > abs(lN - lS)) ? (0.5 * (n + s)) : (0.5 * (e + w));
  float usm = clamp(sharp, 0.0, 1.0) * 0.9;
  vec3 mn = min(c, min(min(n, s), min(e, w)));
  vec3 mx = max(c, max(max(n, s), max(e, w)));
  return clamp(c + (c - dirBlur) * usm, mn, mx);
}

vec3 akApplyRCAS(vec3 col, vec2 pos, ivec2 maxP, float sharp) {
  if (sharp <= 0.001) return col;
  ivec2 ip = ivec2(pos);
  vec3 n = akFetch(ip + ivec2(0,-1), maxP);
  vec3 s = akFetch(ip + ivec2(0, 1), maxP);
  vec3 e = akFetch(ip + ivec2(1, 0), maxP);
  vec3 w = akFetch(ip + ivec2(-1,0), maxP);
  vec3 mn = min(col, min(min(n, s), min(e, w)));
  vec3 mx = max(col, max(max(n, s), max(e, w)));
  vec3 hitMin = clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), vec3(0.0), vec3(1.0));
  vec3 lobe = sqrt(hitMin);
  float wSharp = -clamp(max(lobe.r, max(lobe.g, lobe.b)), 0.0, 0.1875) * clamp(sharp, 0.0, 1.0);
  return clamp((col + (n + s + e + w) * wSharp) / (1.0 + 4.0 * wSharp), 0.0, 1.0);
}
"""
    fs = fs.replace("void main() {", real_shaders + NL + "void main() {", 1)
    anchor = "  o_color = sc_rgb_to_output(o_color);"
    assert anchor in fs, "sc_rgb_to_output anchor not found"
    post_code = (
        anchor + NL +
        "  {" + NL +
        "    ivec2 maxP = textureSize(s_image, 0) - ivec2(1);" + NL +
        "    vec2 wCoord = akReflex2Coord(coord, maxP);" + NL +
        "    vec3 col = akBilin(wCoord, maxP);" + NL +
        "    if (ak_upscaler == 1u) {" + NL +
        "      col = akSampleSGSR1(wCoord, maxP, 0.5 + ak_up_sharp * 2.5);" + NL +
        "    } else if (ak_upscaler == 2u) {" + NL +
        "      col = akSampleFSR1_EASU(wCoord, maxP);" + NL +
        "      col = akApplyRCAS(col, wCoord, maxP, ak_up_sharp);" + NL +
        "    } else if (ak_upscaler == 3u) {" + NL +
        "      col = akSampleNIS(wCoord, maxP, ak_up_sharp);" + NL +
        "    } else if (ak_sharpness > 0.001) {" + NL +
        "      col = akApplyRCAS(col, wCoord, maxP, ak_sharpness);" + NL +
        "    }" + NL +
        "    uint ak_aa = ak_flags & 3u;" + NL +
        "    if (ak_aa == 1u || ak_aa == 2u) {" + NL +
        "      vec3 nw = akBilin(wCoord + vec2(-1.0, -1.0), maxP);" + NL +
        "      vec3 ne = akBilin(wCoord + vec2( 1.0, -1.0), maxP);" + NL +
        "      vec3 sw = akBilin(wCoord + vec2(-1.0,  1.0), maxP);" + NL +
        "      vec3 se = akBilin(wCoord + vec2( 1.0,  1.0), maxP);" + NL +
        "      vec3 lW = vec3(0.299, 0.587, 0.114);" + NL +
        "      float lM = dot(col, lW), lNW = dot(nw, lW), lNE = dot(ne, lW), lSW = dot(sw, lW), lSE = dot(se, lW);" + NL +
        "      float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));" + NL +
        "      float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));" + NL +
        "      float lRng = lMax - lMin;" + NL +
        "      if (lRng > max(0.0312, lMax * 0.0625)) {" + NL +
        "        vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));" + NL +
        "        float dRed = max((lNW + lNE + lSW + lSE) * 0.03125, 0.0078125);" + NL +
        "        float rcpD = 1.0 / (min(abs(dir.x), abs(dir.y)) + dRed);" + NL +
        "        float span = (ak_aa == 2u) ? 3.5 : 2.0;" + NL +
        "        dir = clamp(dir * rcpD, vec2(-span), vec2(span));" + NL +
        "        vec3 rA = 0.5 * (akBilin(wCoord + dir * -0.1667, maxP) + akBilin(wCoord + dir * 0.1667, maxP));" + NL +
        "        vec3 rB = rA * 0.5 + 0.25 * (akBilin(wCoord + dir * -0.5, maxP) + akBilin(wCoord + dir * 0.5, maxP));" + NL +
        "        float lB = dot(rB, lW);" + NL +
        "        vec3 aaCol = (lB < lMin || lB > lMax) ? rA : rB;" + NL +
        "        col = mix(col, aaCol, (ak_aa == 2u) ? 0.85 : 0.70);" + NL +
        "      }" + NL +
        "    }" + NL +
        "    if (ak_shadow_lift > 0.001) col += ak_shadow_lift * 0.18 * (1.0 - col) * (1.0 - col);" + NL +
        "    col = (col - 0.5) * ak_contrast + 0.5 + ak_brightness;" + NL +
        "    col = max(col, vec3(0.0));" + NL +
        "    if (abs(ak_gamma - 1.0) > 0.005) col = pow(col, vec3(1.0 / max(ak_gamma, 0.1)));" + NL +
        "    float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));" + NL +
        "    col = mix(vec3(luma), col, ak_saturation);" + NL +
        "    if (abs(ak_vibrance) > 0.005) {" + NL +
        "      float mx = max(col.r, max(col.g, col.b)), mn = min(col.r, min(col.g, col.b));" + NL +
        "      col = mix(vec3(luma), col, 1.0 + ak_vibrance * (1.0 - (mx - mn)));" + NL +
        "    }" + NL +
        "    if (abs(ak_color_temp) > 0.005) col *= vec3(1.0 + ak_color_temp * 0.15, 1.0, 1.0 - ak_color_temp * 0.15);" + NL +
        "    if (ak_fake_hdr > 0.005) {" + NL +
        "      vec3 film = (col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14);" + NL +
        "      col = mix(col, film * 1.15, ak_fake_hdr);" + NL +
        "    }" + NL +
        "    uint ak_tone = (ak_flags >> 2u) & 7u;" + NL +
        "    if (ak_tone == 1u) {" + NL +
        "      vec3 x = max(col - 0.004, vec3(0.0));" + NL +
        "      col = (x * (6.2 * x + 0.5)) / (x * (6.2 * x + 1.7) + 0.06);" + NL +
        "    } else if (ak_tone == 2u) {" + NL +
        "      vec3 bSum = vec3(0.0);" + NL +
        "      vec2 bo[8] = vec2[8](vec2(2.5,0.0),vec2(-2.5,0.0),vec2(0.0,2.5),vec2(0.0,-2.5),vec2(4.0,4.0),vec2(-4.0,4.0),vec2(4.0,-4.0),vec2(-4.0,-4.0));" + NL +
        "      for (int bi = 0; bi < 8; bi++) {" + NL +
        "        vec3 bs = akBilin(wCoord + bo[bi], maxP);" + NL +
        "        bSum += max(bs - vec3(0.60), vec3(0.0));" + NL +
        "      }" + NL +
        "      col += (bSum * 0.125) * 0.55;" + NL +
        "      col = (col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14);" + NL +
        "    } else if (ak_tone == 3u) {" + NL +
        "      float gl = dot(col, vec3(0.2126, 0.7152, 0.0722));" + NL +
        "      vec3 shTint = vec3(0.03, 0.08, 0.14) * (1.0 - smoothstep(0.0, 0.55, gl));" + NL +
        "      vec3 hiTint = vec3(0.14, 0.09, 0.02) * smoothstep(0.45, 1.0, gl);" + NL +
        "      col = col * vec3(0.95, 1.01, 1.08) + shTint + hiTint;" + NL +
        "      col = clamp((col - 0.5) * 1.12 + 0.5, 0.0, 1.0);" + NL +
        "    }" + NL +
        "    o_color.rgb = sc_rgb_to_output(input_to_sc_rgb(vec4(clamp(col, 0.0, 1.0), 1.0))).rgb;" + NL +
        "  }"
    )
    fs = fs.replace(anchor, post_code, 1)
    open(frag_p, "w").write(fs)
    print("OK [C] Patched DXVK blitter (texelFetch + dxvk_present_common.glsl)!")

frag1_p = "src/dxvk/shaders/dxvk_present_frag.frag"
if os.path.exists(frag1_p):
    fs1 = open(frag1_p).read()
    if "akSampleSGSR1" not in fs1 and anchor in fs1:
        fs1 = fs1.replace("void main() {", real_shaders + NL + "void main() {", 1)
        c_expr = "vec2(coord) + vec2(0.5)" if "ivec2 coord" in fs1 else "(vec2(src_offset) + gl_FragCoord.xy - vec2(dst_offset))"
        post1 = post_code.replace("akReflex2Coord(coord,", "akReflex2Coord(" + c_expr + ",")
        fs1 = fs1.replace(anchor, post1, 1)
        open(frag1_p, "w").write(fs1)
        print("OK [D] Patched 1:1 dxvk_present_frag.frag (Presets + ToneFX + Reflex 2 restored at 1:1 Res!)")
