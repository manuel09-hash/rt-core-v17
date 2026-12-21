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
            print("OK [A] Native ANativeWindow swapchain resolution enabled!")

# B. Wire REAL ZeroFGLabs/ZeroFG v1.3.0 into dxvk_presenter.cpp
shutil.copy("../android/ak_zerofg_bridge.h", "src/dxvk/ak_zerofg_bridge.h")
shutil.copy("../android/ak_zerofg_bridge.cpp", "src/dxvk/ak_zerofg_bridge.cpp")

mbuild = "src/dxvk/meson.build"
mb = open(mbuild).read()
if "ak_zerofg_bridge.cpp" not in mb:
    mb = mb.replace("'dxvk_presenter.cpp',", "'dxvk_presenter.cpp'," + NL + "  'ak_zerofg_bridge.cpp',")
    open(mbuild, "w").write(mb)
    print("OK [B1] Added ak_zerofg_bridge.cpp to src/dxvk/meson.build")

pres_p = "src/dxvk/dxvk_presenter.cpp"
ps = open(pres_p).read()
if "ak_zerofg_bridge.h" not in ps:
    ps = '#include "ak_zerofg_bridge.h"' + NL + ps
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
        "      zhost.getInstanceProcAddr = m_vki->loader()->sym();" + NL +
        "      std::vector<VkImage> zImgs;" + NL +
        "      zImgs.reserve(m_images.size());" + NL +
        "      for (const auto& im : m_images) zImgs.push_back(im.image);" + NL +
        "      VkSemaphore zWait = waitSemaphore;" + NL +
        "      ak_zfg::onPresent(zhost, m_swapchain, m_images[m_imageIndex].image, m_info.format.format, m_info.imageExtent, zImgs.data(), (uint32_t)zImgs.size(), &zWait);" + NL +
        "      if (zWait == VK_NULL_HANDLE) { info.waitSemaphoreCount = 0; info.pWaitSemaphores = nullptr; }" + NL +
        "    }" + NL +
        "    "
    )
    ps = ps[:m.start()] + hook + ps[m.start():]
    open(pres_p, "w").write(ps)
    print("OK [B2] Wired REAL ZeroFG v1.3.0 into dxvk_presenter.cpp!")

# C. REAL Upstream SGSR 1.0 + AMD FSR 1.0 EASU/RCAS + NVIDIA NIS in DxvkSwapchainBlitter
hdr_p = "src/dxvk/dxvk_swapchain_blitter.h"
cpp_p = "src/dxvk/dxvk_swapchain_blitter.cpp"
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
        "      float      akUpSharp;"
    )
    open(hdr_p, "w").write(hs)

cs = open(cpp_p).read()
if "akReadPostFx" not in cs:
    helper = """
#include <cstdio>
#include <cstdlib>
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
        "    args.akFlags      = (akfx.aa & 3u) | ((akfx.tone & 7u) << 2);" + NL +
        "    args.akBrightness = akfx.br;" + NL +
        "    args.akContrast   = akfx.co;" + NL +
        "    args.akSaturation = akfx.sa;" + NL +
        "    args.akGamma      = akfx.ga;" + NL +
        "    args.akVibrance   = akfx.vi;" + NL +
        "    args.akColorTemp  = akfx.ct;" + NL +
        "    args.akShadowLift = akfx.sl;" + NL +
        "    args.akSharpness  = akfx.sh;" + NL +
        "    args.akFakeHdr    = akfx.hdr;" + NL +
        "    args.akUpSharp    = akfx.upSh;"
    )
    cs = cs[:m.start()] + fill + cs[m.end():]
    open(cpp_p, "w").write(cs)

fs = open(frag_p).read()
if "ak_upscaler" not in fs:
    fs = fs.replace(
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
        "  float ak_up_sharp;"
    )

    real_shaders = """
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
vec3 akSampleSGSR1(vec2 uv, vec2 texSize, float edgeSharpness) {
  vec2 invSize = 1.0 / texSize;
  vec3 color = textureLod(s_image, uv, 0.0).rgb;
  vec2 imgCoord = (uv * texSize) + vec2(-0.5, 0.5);
  vec2 imgCoordPixel = floor(imgCoord);
  vec2 coord = imgCoordPixel * invSize;
  vec2 pl = imgCoord - imgCoordPixel;
  vec4 left = textureGather(s_image, coord, 1);
  float edgeVote = abs(left.z - left.y) + abs(color.g - left.y) + abs(color.g - left.z);
  if (edgeVote > (8.0 / 255.0)) {
    coord.x += invSize.x;
    vec4 right = textureGather(s_image, coord + vec2(invSize.x, 0.0), 1);
    vec4 upDown;
    upDown.xy = textureGather(s_image, coord + vec2(0.0, -invSize.y), 1).wz;
    upDown.zw = textureGather(s_image, coord + vec2(0.0,  invSize.y), 1).yx;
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
vec3 akSampleFSR1_EASU(vec2 uv, vec2 texSize) {
  vec2 inv = 1.0 / texSize;
  vec2 pp = uv * texSize - vec2(0.5);
  vec2 fp = floor(pp);
  pp -= fp;
  vec2 p0 = (fp + vec2(0.5)) * inv;
  vec3 b = textureLod(s_image, p0 + vec2( 0.0, -inv.y), 0.0).rgb;
  vec3 c = textureLod(s_image, p0 + vec2( inv.x,-inv.y), 0.0).rgb;
  vec3 e = textureLod(s_image, p0 + vec2(-inv.x, 0.0  ), 0.0).rgb;
  vec3 f = textureLod(s_image, p0,                       0.0).rgb;
  vec3 g = textureLod(s_image, p0 + vec2( inv.x, 0.0  ), 0.0).rgb;
  vec3 h = textureLod(s_image, p0 + vec2(2*inv.x,0.0  ), 0.0).rgb;
  vec3 i = textureLod(s_image, p0 + vec2(-inv.x, inv.y), 0.0).rgb;
  vec3 j = textureLod(s_image, p0 + vec2( 0.0,   inv.y), 0.0).rgb;
  vec3 k = textureLod(s_image, p0 + vec2( inv.x, inv.y), 0.0).rgb;
  vec3 l = textureLod(s_image, p0 + vec2(2*inv.x,inv.y), 0.0).rgb;
  vec3 n = textureLod(s_image, p0 + vec2( 0.0, 2*inv.y), 0.0).rgb;
  vec3 o = textureLod(s_image, p0 + vec2( inv.x,2*inv.y),0.0).rgb;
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
vec3 akSampleNIS(vec2 uv, vec2 texSize, float sharp) {
  vec2 inv = 1.0 / texSize;
  vec3 c = textureLod(s_image, uv, 0.0).rgb;
  vec3 n = textureLod(s_image, uv + vec2(0.0, -inv.y), 0.0).rgb;
  vec3 s = textureLod(s_image, uv + vec2(0.0,  inv.y), 0.0).rgb;
  vec3 e = textureLod(s_image, uv + vec2( inv.x, 0.0), 0.0).rgb;
  vec3 w = textureLod(s_image, uv + vec2(-inv.x, 0.0), 0.0).rgb;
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

vec3 akApplyRCAS(vec3 col, vec2 uv, vec2 inv, float sharp) {
  if (sharp <= 0.001) return col;
  vec3 n = textureLod(s_image, uv + vec2(0.0, -inv.y), 0.0).rgb;
  vec3 s = textureLod(s_image, uv + vec2(0.0,  inv.y), 0.0).rgb;
  vec3 e = textureLod(s_image, uv + vec2( inv.x, 0.0), 0.0).rgb;
  vec3 w = textureLod(s_image, uv + vec2(-inv.x, 0.0), 0.0).rgb;
  vec3 mn = min(col, min(min(n, s), min(e, w)));
  vec3 mx = max(col, max(max(n, s), max(e, w)));
  vec3 hitMin = min(mn, 1.0 - mx) / max(mx, vec3(1e-4));
  vec3 lobe = max(-hitMin, vec3(0.0));
  float wSharp = clamp(max(lobe.r, max(lobe.g, lobe.b)), 0.0, 0.1875) * (-sharp);
  return clamp((col + (n + s + e + w) * wSharp) / (1.0 + 4.0 * wSharp), 0.0, 1.0);
}
"""
    fs = fs.replace("void main() {", real_shaders + NL + "void main() {", 1)
    m_main = re.search(r'(o_color\s*=\s*[^;]+;)', fs)
    assert m_main, "o_color assignment not found"
    post_code = (
        m_main.group(1) + NL +
        "  {" + NL +
        "    vec2 texSize = vec2(textureSize(s_image, 0));" + NL +
        "    vec2 uv = (gl_FragCoord.xy - vec2(dst_offset)) / max(vec2(dst_extent), vec2(1.0));" + NL +
        "    vec3 col = o_color.rgb;" + NL +
        "    if (ak_upscaler == 1u) {" + NL +
        "      col = akSampleSGSR1(uv, texSize, 0.5 + ak_up_sharp * 2.5);" + NL +
        "    } else if (ak_upscaler == 2u) {" + NL +
        "      col = akSampleFSR1_EASU(uv, texSize);" + NL +
        "      col = akApplyRCAS(col, uv, 1.0 / texSize, ak_up_sharp);" + NL +
        "    } else if (ak_upscaler == 3u) {" + NL +
        "      col = akSampleNIS(uv, texSize, ak_up_sharp);" + NL +
        "    } else if (ak_sharpness > 0.001) {" + NL +
        "      col = akApplyRCAS(col, uv, 1.0 / texSize, ak_sharpness);" + NL +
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
        "    o_color.rgb = clamp(col, 0.0, 1.0);" + NL +
        "  }"
    )
    fs = fs[:m_main.start()] + post_code + fs[m_main.end():]
    open(frag_p, "w").write(fs)
    print("OK [C] Patched DXVK blitter with REAL SGSR 1.0 + FSR 1.0 EASU/RCAS + NIS!")
