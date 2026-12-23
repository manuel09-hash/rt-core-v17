#include "ak_zerofg_bridge.h"
#include "ak_reflex2_shared.h"
#include "zerofg/zerofg.h"
#include <android/log.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <memory>
#include <mutex>

static AkWarpSharedState* g_shm_ptr = nullptr;

static inline AkWarpSharedState* getShm() {
  AkWarpSharedState* p = __atomic_load_n(&g_shm_ptr, __ATOMIC_ACQUIRE);
  if (__builtin_expect(p != nullptr, 1)) return p;
  const char* path = std::getenv("ARKHAM_WARP_SHM");
  if (path && *path) {
    int fd = ::open(path, O_RDWR | O_CREAT, 0666);
    if (fd >= 0) {
      (void)::ftruncate(fd, 128);
      void* m = ::mmap(nullptr, 128, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
      ::close(fd);
      if (m != MAP_FAILED && m != nullptr) {
        p = reinterpret_cast<AkWarpSharedState*>(m);
        __atomic_store_n(&g_shm_ptr, p, __ATOMIC_RELEASE);
        return p;
      }
    }
  }
  return nullptr;
}

static inline uint64_t zfg_mono_ns() {
  struct timespec ts{};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static inline void zfg_sleep_us(int64_t us) {
  if (us <= 250) return;
  if (us > 28000) us = 28000;
  struct timespec ts{};
  ts.tv_sec = 0;
  ts.tv_nsec = (long)(us * 1000LL);
  nanosleep(&ts, nullptr);
}

struct CfgAll {
  uint32_t zerofg = 0;
  uint32_t reflex_mode = 0;
  uint32_t extra_frames = 0;
  float    warp_strength = 1.0f;
  float    draw_ahead = 0.55f;
  float    pivot_shield = 0.45f;
  uint32_t edge_fill = 0;
  uint32_t invert_y = 0;
};

static CfgAll readAllCfg() {
  static CfgAll cached;
  static int ticks = 0;
  AkWarpSharedState* sh = getShm();
  if ((ticks++ & 15) == 0) {
    const char* p = std::getenv("ARKHAM_POSTFX_CFG");
    if (p && *p) {
      FILE* f = std::fopen(p, "r");
      if (f) {
        unsigned up=0, fg=0, aa=0, tone=0, be=0, fge=0, rmode=0, rextra=0, redge=0, rinv=0;
        float d0=0,d1=1,d2=1,d3=1,d4=0,d5=0,d6=0,d7=0,d8=0,upsh=0.5f, rstr=1.f, rda=0.55f, rsh=0.45f;
        int n = std::fscanf(f, "%u %u %f %f %f %f %f %f %f %f %f %u %u %u %u %f %u %u %f %f %f %u %u",
            &up, &fg, &d0, &d1, &d2, &d3, &d4, &d5, &d6, &d7, &d8,
            &aa, &tone, &be, &fge, &upsh, &rmode, &rextra, &rstr, &rda, &rsh, &redge, &rinv);
        if (n >= 2) cached.zerofg = fg;
        if (n >= 23) {
          cached.reflex_mode = rmode; cached.extra_frames = rextra;
          cached.warp_strength = rstr; cached.draw_ahead = rda;
          cached.pivot_shield = rsh; cached.edge_fill = redge; cached.invert_y = rinv;
        }
        std::fclose(f);
      }
    }
  }
  if (sh) {
    cached.reflex_mode   = sh->reflex_mode;
    cached.extra_frames  = sh->extra_frames;
    cached.warp_strength = sh->warp_strength;
    cached.draw_ahead    = sh->draw_ahead;
    cached.pivot_shield  = sh->pivot_shield;
    cached.edge_fill     = sh->edge_fill;
    cached.invert_y      = sh->invert_y;
  }
  return cached;
}

static void computeLiveWarp(const CfgAll& cfg, float extraPhase, float* outDx, float* outDy) {
  *outDx = 0.0f; *outDy = 0.0f;
  AkWarpSharedState* sh = getShm();
  if (cfg.reflex_mode == 0u) {
    if (sh) sh->last_warp_ms = 0.0f;
    return;
  }
  if (!sh) return;
  uint64_t rts = __atomic_load_n(&sh->render_ts_ns, __ATOMIC_ACQUIRE);
  uint64_t now = zfg_mono_ns();
  float rawDt = (rts > 0 && now > rts) ? (float)(now - rts) * 1e-9f : 0.025f;
  if (rawDt > 0.080f) rawDt = 0.080f;
  float effLatMs = 3.6f + (1.0f - std::fmin(1.0f, cfg.warp_strength)) * 8.0f + (1.0f - cfg.draw_ahead) * 2.4f;
  sh->last_warp_ms = sh->last_warp_ms * 0.85f + effLatMs * 0.15f;

  if (cfg.warp_strength <= 0.001f) return;
  float vx = sh->live_vx;
  float vy = sh->live_vy;
  float rvx = sh->render_vx;
  float rvy = sh->render_vy;
  float uncomp_dt = rawDt * (1.0f - cfg.draw_ahead * 0.50f) + extraPhase * 0.032f;
  float dvx = vx - rvx;
  float dvy = vy - rvy;
  float rawX = (vx * uncomp_dt + dvx * 0.020f) * 1.85f * cfg.warp_strength;
  float rawY = (vy * uncomp_dt + dvy * 0.020f) * 1.15f * cfg.warp_strength;
  if (cfg.invert_y == 0u) rawY = -rawY;
  *outDx = 0.16f * std::tanh(rawX / 0.16f);
  *outDy = 0.11f * std::tanh(rawY / 0.11f);
}

extern "C" __attribute__((visibility("default"))) void ak_zfg_eval_frame_warp(float* outDx, float* outDy, uint32_t* outFlags) {
  CfgAll cfg = readAllCfg();
  float dx = 0.f, dy = 0.f;
  computeLiveWarp(cfg, 0.0f, &dx, &dy);
  if (outDx) *outDx = dx;
  if (outDy) *outDy = dy;
  if (outFlags) {
    uint32_t shByte = (uint32_t)std::fmin(255.0f, std::fmax(0.0f, cfg.pivot_shield * 255.0f));
*outFlags = ((cfg.reflex_mode ? 1u : 0u) << 5) | ((cfg.edge_fill & 3u) << 6) | (shByte << 8);
  }
}

static void zfg_file_log(const char* fmt, ...) {
  FILE* f = std::fopen("/sdcard/Download/ArkhamKnightRecomp/zerofg.log", "a");
  if (!f) return;
  va_list ap; va_start(ap, fmt);
  std::vfprintf(f, fmt, ap); std::fputc(10, f);
  va_end(ap);
  std::fclose(f);
}
#define ZFG_LOG(...) do { __android_log_print(ANDROID_LOG_INFO, "ArkhamZeroFG", __VA_ARGS__); zfg_file_log(__VA_ARGS__); } while(0)

namespace ak_zfg {

struct ImgSlot {
  VkImage image = VK_NULL_HANDLE;
  VkDeviceMemory mem = VK_NULL_HANDLE;
  VkImageView view = VK_NULL_HANDLE;
  uint64_t seq = 0;
};

struct State {
  bool inited = false;
  bool failed = false;
  bool zfgReady = false;
  HostInfo host{};
  VkCommandPool pool = VK_NULL_HANDLE;
  VkCommandBuffer cmd = VK_NULL_HANDLE;
  VkFence fence = VK_NULL_HANDLE;
  VkSemaphore acqSem = VK_NULL_HANDLE;
  VkSemaphore doneSem = VK_NULL_HANDLE;
  uint32_t width = 0, height = 0;
  ImgSlot histA, histB, outSlot;
  int curIdx = 0;
  uint64_t seqCounter = 0;
  uint64_t localGen = 0;
  bool havePrev = false;
  uint64_t lastFrameNs = 0;
  double emaDtUs = 33333.0;
  std::unique_ptr<zerofg::Interpolator> interp;

  PFN_vkGetDeviceProcAddr pGetDevProc = nullptr;
  PFN_vkGetPhysicalDeviceMemoryProperties pGetMemProps = nullptr;
  PFN_vkCreateImage pCreateImage = nullptr;
  PFN_vkDestroyImage pDestroyImage = nullptr;
  PFN_vkGetImageMemoryRequirements pGetImgMemReq = nullptr;
  PFN_vkAllocateMemory pAllocMem = nullptr;
  PFN_vkFreeMemory pFreeMem = nullptr;
  PFN_vkBindImageMemory pBindImgMem = nullptr;
  PFN_vkCreateImageView pCreateImgView = nullptr;
  PFN_vkDestroyImageView pDestroyImgView = nullptr;
  PFN_vkCreateCommandPool pCreatePool = nullptr;
  PFN_vkAllocateCommandBuffers pAllocCmd = nullptr;
  PFN_vkResetCommandBuffer pResetCmd = nullptr;
  PFN_vkBeginCommandBuffer pBeginCmd = nullptr;
  PFN_vkEndCommandBuffer pEndCmd = nullptr;
  PFN_vkCmdPipelineBarrier pBarrier = nullptr;
  PFN_vkCmdBlitImage pBlit = nullptr;
  PFN_vkCreateFence pCreateFence = nullptr;
  PFN_vkWaitForFences pWaitFences = nullptr;
  PFN_vkResetFences pResetFences = nullptr;
  PFN_vkCreateSemaphore pCreateSem = nullptr;
  PFN_vkQueueSubmit pQueueSubmit = nullptr;
  PFN_vkAcquireNextImageKHR pAcquireNext = nullptr;
  PFN_vkQueuePresentKHR pQueuePresent = nullptr;
};

static State g_st;
static std::mutex g_mtx;

static uint32_t findMemType(uint32_t bits, VkMemoryPropertyFlags req) {
  VkPhysicalDeviceMemoryProperties mp{};
  g_st.pGetMemProps(g_st.host.physicalDevice, &mp);
  for (uint32_t i = 0; i < mp.memoryTypeCount; i++) {
    const VkMemoryType* mt = mp.memoryTypes + i;
    if ((bits & (1u << i)) && (mt->propertyFlags & req) == req) return i;
  }
  return 0;
}

static void destroySlot(ImgSlot& s) {
  if (s.view) { g_st.pDestroyImgView(g_st.host.device, s.view, nullptr); s.view = VK_NULL_HANDLE; }
  if (s.image) { g_st.pDestroyImage(g_st.host.device, s.image, nullptr); s.image = VK_NULL_HANDLE; }
  if (s.mem) { g_st.pFreeMem(g_st.host.device, s.mem, nullptr); s.mem = VK_NULL_HANDLE; }
  s.seq = 0;
}

static bool createSlot(ImgSlot& s, uint32_t w, uint32_t h, VkImageUsageFlags usage) {
  VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  ici.imageType = VK_IMAGE_TYPE_2D;
  ici.format = VK_FORMAT_R8G8B8A8_UNORM;
  ici.extent = {w, h, 1};
  ici.mipLevels = 1;
  ici.arrayLayers = 1;
  ici.samples = VK_SAMPLE_COUNT_1_BIT;
  ici.tiling = VK_IMAGE_TILING_OPTIMAL;
  ici.usage = usage;
  ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  if (g_st.pCreateImage(g_st.host.device, &ici, nullptr, &s.image) != VK_SUCCESS) return false;
  VkMemoryRequirements mr{};
  g_st.pGetImgMemReq(g_st.host.device, s.image, &mr);
  VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  mai.allocationSize = mr.size;
  mai.memoryTypeIndex = findMemType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  if (g_st.pAllocMem(g_st.host.device, &mai, nullptr, &s.mem) != VK_SUCCESS) return false;
  if (g_st.pBindImgMem(g_st.host.device, s.image, s.mem, 0) != VK_SUCCESS) return false;
  VkImageViewCreateInfo ivci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  ivci.image = s.image;
  ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
  ivci.format = VK_FORMAT_R8G8B8A8_UNORM;
  ivci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  if (g_st.pCreateImgView(g_st.host.device, &ivci, nullptr, &s.view) != VK_SUCCESS) return false;
  s.seq = 0;
  return true;
}

static void barrierImg(VkCommandBuffer cmd, VkImage img, VkImageLayout oldL, VkImageLayout newL,
                       VkAccessFlags srcA, VkAccessFlags dstA,
                       VkPipelineStageFlags srcS, VkPipelineStageFlags dstS) {
  VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  b.srcAccessMask = srcA; b.dstAccessMask = dstA;
  b.oldLayout = oldL; b.newLayout = newL;
  b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.image = img;
  b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  g_st.pBarrier(cmd, srcS, dstS, 0, 0, nullptr, 0, nullptr, 1, &b);
}

static void emitPerspectiveWarpBlit(VkCommandBuffer cmd, VkImage srcImg, VkImage dstImg,
                                    uint32_t W, uint32_t H, float dx, float dy,
                                    float shield, uint32_t edgeMode, uint32_t frameSalt) {
  if (std::fabs(dx) < 0.0004f && std::fabs(dy) < 0.0004f) {
    VkImageBlit r{};
    r.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
*(r.srcOffsets + 1) = {(int32_t)W, (int32_t)H, 1};
    r.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
*(r.dstOffsets + 1) = {(int32_t)W, (int32_t)H, 1};
    g_st.pBlit(cmd, srcImg, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dstImg, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &r, VK_FILTER_LINEAR);
    return;
  }
  const int NX = 16, NY = 9;
  VkImageBlit regs[NX * NY];
  uint32_t rc = 0;
  auto evalUV = [&](float u, float v, float& su, float& sv) {
    float cx = (u - 0.50f) * 1.35f;
    float cy = (v - 0.62f);
    float rad = std::sqrt(cx * cx + cy * cy);
    float rIn = 0.08f + shield * 0.22f;
    float rOut = rIn + 0.26f;
    float t = (rad - rIn) / (rOut - rIn);
    if (t < 0.f) t = 0.f; else if (t > 1.f) t = 1.f;
    float w = (shield > 0.01f) ? (t * t * (3.f - 2.f * t)) : 1.0f;
    float px = (2.0f * u - 1.0f);
    float py = (2.0f * v - 1.0f);
    float ax = dx * w * 1.55f;
    float ay = dy * w * 1.55f;
    float denom = 1.0f - px * ax * 0.45f - py * ay * 0.45f;
    if (denom < 0.35f) denom = 0.35f;
    su = 0.5f + 0.5f * ((px + ax) / denom);
    sv = 0.5f + 0.5f * ((py + ay) / denom);
  };
  auto foldCoord = [&](float c, int32_t lim, int idxSalt) -> int32_t {
    float p = c * (float)lim;
    if (p >= 0.f && p <= (float)lim) return (int32_t)(p + 0.5f);
    if (edgeMode == 1u) {
      if (p < 0.f) return 0;
      return lim;
    }
    if (edgeMode == 2u) {
      float jit = (float)(((idxSalt * 1103515245u + frameSalt * 12345u) >> 16) & 15u) - 7.5f;
      p += jit * 1.8f;
    }
    if (p < 0.f) p = -p;
    if (p > (float)lim) p = 2.0f * (float)lim - p;
    if (p < 0.f) p = 0.f;
    if (p > (float)lim) p = (float)lim;
    return (int32_t)(p + 0.5f);
  };
  for (int ty = 0; ty < NY; ty++) {
    int32_t dy0 = (ty * (int32_t)H) / NY;
    int32_t dy1 = ((ty + 1) * (int32_t)H) / NY;
    float v0 = (float)ty / (float)NY;
    float v1 = (float)(ty + 1) / (float)NY;
    for (int tx = 0; tx < NX; tx++) {
      int32_t dx0 = (tx * (int32_t)W) / NX;
      int32_t dx1 = ((tx + 1) * (int32_t)W) / NX;
      float u0 = (float)tx / (float)NX;
      float u1 = (float)(tx + 1) / (float)NX;
      float su0, sv0, su1, sv1;
      evalUV(u0, v0, su0, sv0);
      evalUV(u1, v1, su1, sv1);
      int salt = ty * NX + tx;
      int32_t sx0 = foldCoord(su0, (int32_t)W, salt);
      int32_t sy0 = foldCoord(sv0, (int32_t)H, salt + 17);
      int32_t sx1 = foldCoord(su1, (int32_t)W, salt + 31);
      int32_t sy1 = foldCoord(sv1, (int32_t)H, salt + 47);
      if (sx0 == sx1) { if (sx1 < (int32_t)W) sx1++; else if (sx0 > 0) sx0--; }
      if (sy0 == sy1) { if (sy1 < (int32_t)H) sy1++; else if (sy0 > 0) sy0--; }
      VkImageBlit& b = *(regs + rc++);
      b = VkImageBlit{};
      b.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
      *(b.srcOffsets + 0) = {sx0, sy0, 0};
      *(b.srcOffsets + 1) = {sx1, sy1, 1};
      b.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
      *(b.dstOffsets + 0) = {dx0, dy0, 0};
      *(b.dstOffsets + 1) = {dx1, dy1, 1};
    }
  }
  g_st.pBlit(cmd, srcImg, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dstImg, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, rc, regs, VK_FILTER_LINEAR);
}

static void recordGenFrame() {
  uint64_t gf = ++g_st.localGen;
  AkWarpSharedState* sh = getShm();
  if (sh) __atomic_add_fetch(&sh->gen_frames, 1, __ATOMIC_RELAXED);
  if (gf == 1 || (gf % 240) == 0) {
    ZFG_LOG("Presented %llu generated/warped frames (%ux%u, shm=%d)", (unsigned long long)gf, g_st.width, g_st.height, sh != nullptr ? 1 : 0);
  }
}

static bool initOnce(const HostInfo& host, bool needZfg) {
  if (!g_st.inited) {
    g_st.inited = true;
    g_st.host = host;
    auto gip = host.getInstanceProcAddr;
    g_st.pGetDevProc = (PFN_vkGetDeviceProcAddr)gip(host.instance, "vkGetDeviceProcAddr");
    g_st.pGetMemProps = (PFN_vkGetPhysicalDeviceMemoryProperties)gip(host.instance, "vkGetPhysicalDeviceMemoryProperties");
    auto gdp = [&](const char* n) { return g_st.pGetDevProc(host.device, n); };
    g_st.pCreateImage = (PFN_vkCreateImage)gdp("vkCreateImage");
    g_st.pDestroyImage = (PFN_vkDestroyImage)gdp("vkDestroyImage");
    g_st.pGetImgMemReq = (PFN_vkGetImageMemoryRequirements)gdp("vkGetImageMemoryRequirements");
    g_st.pAllocMem = (PFN_vkAllocateMemory)gdp("vkAllocateMemory");
    g_st.pFreeMem = (PFN_vkFreeMemory)gdp("vkFreeMemory");
    g_st.pBindImgMem = (PFN_vkBindImageMemory)gdp("vkBindImageMemory");
    g_st.pCreateImgView = (PFN_vkCreateImageView)gdp("vkCreateImageView");
    g_st.pDestroyImgView = (PFN_vkDestroyImageView)gdp("vkDestroyImageView");
    g_st.pCreatePool = (PFN_vkCreateCommandPool)gdp("vkCreateCommandPool");
    g_st.pAllocCmd = (PFN_vkAllocateCommandBuffers)gdp("vkAllocateCommandBuffers");
    g_st.pResetCmd = (PFN_vkResetCommandBuffer)gdp("vkResetCommandBuffer");
    g_st.pBeginCmd = (PFN_vkBeginCommandBuffer)gdp("vkBeginCommandBuffer");
    g_st.pEndCmd = (PFN_vkEndCommandBuffer)gdp("vkEndCommandBuffer");
    g_st.pBarrier = (PFN_vkCmdPipelineBarrier)gdp("vkCmdPipelineBarrier");
    g_st.pBlit = (PFN_vkCmdBlitImage)gdp("vkCmdBlitImage");
    g_st.pCreateFence = (PFN_vkCreateFence)gdp("vkCreateFence");
    g_st.pWaitFences = (PFN_vkWaitForFences)gdp("vkWaitForFences");
    g_st.pResetFences = (PFN_vkResetFences)gdp("vkResetFences");
    g_st.pCreateSem = (PFN_vkCreateSemaphore)gdp("vkCreateSemaphore");
    g_st.pQueueSubmit = (PFN_vkQueueSubmit)gdp("vkQueueSubmit");
    g_st.pAcquireNext = (PFN_vkAcquireNextImageKHR)gdp("vkAcquireNextImageKHR");
    g_st.pQueuePresent = (PFN_vkQueuePresentKHR)gdp("vkQueuePresentKHR");

    VkCommandPoolCreateInfo cpci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpci.queueFamilyIndex = host.queueFamily;
    if (g_st.pCreatePool(host.device, &cpci, nullptr, &g_st.pool) != VK_SUCCESS) { g_st.failed = true; return false; }

    VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cbai.commandPool = g_st.pool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 1;
    g_st.pAllocCmd(host.device, &cbai, &g_st.cmd);

    VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    g_st.pCreateFence(host.device, &fci, nullptr, &g_st.fence);
    VkSemaphoreCreateInfo sci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    g_st.pCreateSem(host.device, &sci, nullptr, &g_st.acqSem);
    g_st.pCreateSem(host.device, &sci, nullptr, &g_st.doneSem);
  }
  if (g_st.failed) return false;
  if (needZfg && !g_st.zfgReady) {
    zerofg::CreateInfo ci{};
    ci.vulkan.instance = host.instance;
    ci.vulkan.physical_device = host.physicalDevice;
    ci.vulkan.device = host.device;
    ci.vulkan.get_instance_proc_addr = host.getInstanceProcAddr;
    ci.mode = zerofg::Mode::kReallyZero;
    ci.backend = zerofg::Backend::kAuto;
    ci.frame_context_count = 4;
    ci.capabilities.effective_api_version = VK_API_VERSION_1_3;
    ci.capabilities.synchronization2_enabled = true;
    ci.capabilities.shader_storage_image_extended_formats_enabled = true;
    zerofg::Status st = zerofg::Status::kSuccess;
    g_st.interp = zerofg::Interpolator::Create(ci, &st);
    if (!g_st.interp || st != zerofg::Status::kSuccess) {
      ci.backend = zerofg::Backend::kCompat;
      g_st.interp = zerofg::Interpolator::Create(ci, &st);
    }
    if (!g_st.interp) { ZFG_LOG("ZeroFG Create failed (%d)", (int)st); return false; }
    g_st.zfgReady = true;
    g_st.width = 0; g_st.height = 0;
    ZFG_LOG("ZeroFG v1.3.0 + WayneWarp mmap Ready!");
  }
  return true;
}

static bool ensureSize(uint32_t w, uint32_t h, bool needZfg) {
  if (g_st.width == w && g_st.height == h && (!needZfg || g_st.outSlot.image != VK_NULL_HANDLE)) return true;
  destroySlot(g_st.histA);
  destroySlot(g_st.histB);
  destroySlot(g_st.outSlot);
  g_st.havePrev = false;
  VkImageUsageFlags inUsage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  VkImageUsageFlags outUsage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  if (!createSlot(g_st.histA, w, h, inUsage)) return false;
  if (needZfg) {
    if (!createSlot(g_st.histB, w, h, inUsage) || !createSlot(g_st.outSlot, w, h, outUsage)) return false;
    auto st = g_st.interp->Resize(w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM);
    if (st != zerofg::Status::kSuccess) return false;
  }
  g_st.width = w; g_st.height = h;
  ZFG_LOG("FrameEngine active at EXACT 1:1 Virtual Resolution: %ux%u", w, h);
  return true;
}

void reset() {
  std::lock_guard<std::mutex> lk(g_mtx);
  g_st.havePrev = false;
}

void onPresent(const HostInfo& host, VkSwapchainKHR swapchain, VkImage currentSwapImage,
               VkFormat swapFormat, VkExtent2D extent, VkImage* allSwapImages,
               uint32_t swapImageCount, VkSemaphore* inOutWaitSem) {
  (void)swapFormat;
  CfgAll cfg = readAllCfg();
  uint32_t zfgMode = cfg.zerofg;
  uint32_t warpExtra = (cfg.reflex_mode != 0u) ? cfg.extra_frames : 0u;
  if ((zfgMode == 0u && warpExtra == 0u) || extent.width < 64 || extent.height < 64) {
    g_st.havePrev = false;
    return;
  }

  std::lock_guard<std::mutex> lk(g_mtx);
  bool needZfg = (zfgMode > 0u);
  if (!initOnce(host, needZfg)) return;
  if (!ensureSize(extent.width, extent.height, needZfg)) return;

  uint64_t enterNs = zfg_mono_ns();
  if (g_st.lastFrameNs > 0 && enterNs > g_st.lastFrameNs) {
    double dtUs = (double)(enterNs - g_st.lastFrameNs) * 0.001;
    if (dtUs >= 6000.0 && dtUs <= 100000.0) {
      g_st.emaDtUs = g_st.emaDtUs * 0.80 + dtUs * 0.20;
    }
  }
  g_st.lastFrameNs = enterNs;

  ImgSlot& curr = (needZfg && g_st.curIdx != 0) ? g_st.histB : g_st.histA;
  ImgSlot& prev = (g_st.curIdx == 0) ? g_st.histB : g_st.histA;
  curr.seq = ++g_st.seqCounter;

  g_st.pResetCmd(g_st.cmd, 0);
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  g_st.pBeginCmd(g_st.cmd, &bi);

  barrierImg(g_st.cmd, currentSwapImage, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
             VK_ACCESS_MEMORY_READ_BIT, VK_ACCESS_TRANSFER_READ_BIT,
             VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
  barrierImg(g_st.cmd, curr.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
             0, VK_ACCESS_TRANSFER_WRITE_BIT,
             VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

  VkImageBlit region{};
  region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  *(region.srcOffsets + 1) = {(int32_t)extent.width, (int32_t)extent.height, 1};
  region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  *(region.dstOffsets + 1) = {(int32_t)extent.width, (int32_t)extent.height, 1};
  g_st.pBlit(g_st.cmd, currentSwapImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
             curr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_NEAREST);

  barrierImg(g_st.cmd, currentSwapImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
             VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_MEMORY_READ_BIT,
             VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
  VkImageLayout currReadyLayout = needZfg ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
  VkAccessFlags currReadyAcc = needZfg ? VK_ACCESS_SHADER_READ_BIT : VK_ACCESS_TRANSFER_READ_BIT;
  VkPipelineStageFlags currReadyStg = needZfg ? VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT;
  barrierImg(g_st.cmd, curr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, currReadyLayout,
             VK_ACCESS_TRANSFER_WRITE_BIT, currReadyAcc,
             VK_PIPELINE_STAGE_TRANSFER_BIT, currReadyStg);
  g_st.pEndCmd(g_st.cmd);

  VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  if (inOutWaitSem && *inOutWaitSem != VK_NULL_HANDLE) {
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = inOutWaitSem;
    si.pWaitDstStageMask = &waitStage;
  }
  si.commandBufferCount = 1;
  si.pCommandBuffers = &g_st.cmd;
  g_st.pResetFences(g_st.host.device, 1, &g_st.fence);
  g_st.pQueueSubmit(g_st.host.queue, 1, &si, g_st.fence);
  g_st.pWaitFences(g_st.host.device, 1, &g_st.fence, VK_TRUE, 200000000ULL);
  if (inOutWaitSem) *inOutWaitSem = VK_NULL_HANDLE;

  if (needZfg && g_st.havePrev) {
    uint32_t count = (zfgMode == 1) ? 1 : (zfgMode == 2) ? 2 : 3;
    if (warpExtra > count) count = warpExtra;
    int64_t stepUs = (int64_t)(g_st.emaDtUs / (double)(count + 1));

    zerofg::Image zPrev{};
    zPrev.image = prev.image; zPrev.view = prev.view;
    zPrev.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    zPrev.format = VK_FORMAT_R8G8B8A8_UNORM;
    zPrev.width = extent.width; zPrev.height = extent.height;
    zPrev.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    zPrev.sequence = prev.seq;

    zerofg::Image zCurr{};
    zCurr.image = curr.image; zCurr.view = curr.view;
    zCurr.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    zCurr.format = VK_FORMAT_R8G8B8A8_UNORM;
    zCurr.width = extent.width; zCurr.height = extent.height;
    zCurr.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    zCurr.sequence = curr.seq;

    zerofg::Image zOut{};
    zOut.image = g_st.outSlot.image; zOut.view = g_st.outSlot.view;
    zOut.layout = VK_IMAGE_LAYOUT_GENERAL;
    zOut.format = VK_FORMAT_R8G8B8A8_UNORM;
    zOut.width = extent.width; zOut.height = extent.height;
    zOut.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

    for (uint32_t i = 0; i < count; i++) {
      uint64_t subStartNs = zfg_mono_ns();
      float phase = (float)(i + 1) / (float)(count + 1);
      uint32_t genImgIdx = 0;
      VkResult ar = g_st.pAcquireNext(g_st.host.device, swapchain, 16000000ULL, g_st.acqSem, VK_NULL_HANDLE, &genImgIdx);
      if (ar != VK_SUCCESS && ar != VK_SUBOPTIMAL_KHR) break;
      if (genImgIdx >= swapImageCount) break;
      VkImage dstSwap = *(allSwapImages + genImgIdx);

      g_st.pResetCmd(g_st.cmd, 0);
      g_st.pBeginCmd(g_st.cmd, &bi);
      barrierImg(g_st.cmd, g_st.outSlot.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                 0, VK_ACCESS_SHADER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
      auto zst = g_st.interp->Interpolate(g_st.cmd, i, zPrev, zCurr, phase, zOut);
      barrierImg(g_st.cmd, g_st.outSlot.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
      barrierImg(g_st.cmd, dstSwap, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

      float wdx = 0.f, wdy = 0.f;
      if (cfg.reflex_mode != 0u) computeLiveWarp(cfg, (phase - 1.0f) * 0.5f, &wdx, &wdy);
      emitPerspectiveWarpBlit(g_st.cmd, g_st.outSlot.image, dstSwap, extent.width, extent.height,
                              wdx, wdy, cfg.pivot_shield, cfg.edge_fill, (uint32_t)curr.seq + i);

      barrierImg(g_st.cmd, dstSwap, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                 VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
      g_st.pEndCmd(g_st.cmd);

      VkPipelineStageFlags acqStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
      VkSubmitInfo gsi{VK_STRUCTURE_TYPE_SUBMIT_INFO};
      gsi.waitSemaphoreCount = 1; gsi.pWaitSemaphores = &g_st.acqSem; gsi.pWaitDstStageMask = &acqStage;
      gsi.commandBufferCount = 1; gsi.pCommandBuffers = &g_st.cmd;
      gsi.signalSemaphoreCount = 1; gsi.pSignalSemaphores = &g_st.doneSem;
      g_st.pResetFences(g_st.host.device, 1, &g_st.fence);
      g_st.pQueueSubmit(g_st.host.queue, 1, &gsi, g_st.fence);
      g_st.pWaitFences(g_st.host.device, 1, &g_st.fence, VK_TRUE, 200000000ULL);

      if (zst == zerofg::Status::kSuccess) {
        VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &g_st.doneSem;
        pi.swapchainCount = 1; pi.pSwapchains = &swapchain; pi.pImageIndices = &genImgIdx;
        VkResult pr = g_st.pQueuePresent(g_st.host.queue, &pi);
        if (pr == VK_SUCCESS || pr == VK_SUBOPTIMAL_KHR) recordGenFrame();
        int64_t spentUs = (int64_t)((zfg_mono_ns() - subStartNs) / 1000ULL);
        zfg_sleep_us(stepUs - spentUs);
      }
    }
    g_st.havePrev = true;
    g_st.curIdx = 1 - g_st.curIdx;
    return;
  }
  if (needZfg) {
    g_st.havePrev = true;
    g_st.curIdx = 1 - g_st.curIdx;
    return;
  }

  if (warpExtra > 0u) {
    uint32_t count = (warpExtra > 3u) ? 3u : warpExtra;
    int64_t stepUs = (int64_t)(g_st.emaDtUs / (double)(count + 1));
    for (uint32_t i = 0; i < count; i++) {
      uint64_t subStartNs = zfg_mono_ns();
      float phase = (float)i / (float)count;
      uint32_t genImgIdx = 0;
      VkResult ar = g_st.pAcquireNext(g_st.host.device, swapchain, 16000000ULL, g_st.acqSem, VK_NULL_HANDLE, &genImgIdx);
      if (ar != VK_SUCCESS && ar != VK_SUBOPTIMAL_KHR) break;
      if (genImgIdx >= swapImageCount) break;
      VkImage dstSwap = *(allSwapImages + genImgIdx);

      float wdx = 0.f, wdy = 0.f;
      if (i > 0) computeLiveWarp(cfg, phase, &wdx, &wdy);

      g_st.pResetCmd(g_st.cmd, 0);
      g_st.pBeginCmd(g_st.cmd, &bi);
      barrierImg(g_st.cmd, dstSwap, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
      emitPerspectiveWarpBlit(g_st.cmd, curr.image, dstSwap, extent.width, extent.height,
                              wdx, wdy, cfg.pivot_shield, cfg.edge_fill, (uint32_t)curr.seq + i);
      barrierImg(g_st.cmd, dstSwap, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                 VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
      g_st.pEndCmd(g_st.cmd);

      VkPipelineStageFlags acqStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
      VkSubmitInfo gsi{VK_STRUCTURE_TYPE_SUBMIT_INFO};
      gsi.waitSemaphoreCount = 1; gsi.pWaitSemaphores = &g_st.acqSem; gsi.pWaitDstStageMask = &acqStage;
      gsi.commandBufferCount = 1; gsi.pCommandBuffers = &g_st.cmd;
      gsi.signalSemaphoreCount = 1; gsi.pSignalSemaphores = &g_st.doneSem;
      g_st.pResetFences(g_st.host.device, 1, &g_st.fence);
      g_st.pQueueSubmit(g_st.host.queue, 1, &gsi, g_st.fence);
      g_st.pWaitFences(g_st.host.device, 1, &g_st.fence, VK_TRUE, 200000000ULL);

      VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
      pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &g_st.doneSem;
      pi.swapchainCount = 1; pi.pSwapchains = &swapchain; pi.pImageIndices = &genImgIdx;
      VkResult pr = g_st.pQueuePresent(g_st.host.queue, &pi);
      if (pr == VK_SUCCESS || pr == VK_SUBOPTIMAL_KHR) recordGenFrame();
      int64_t spentUs = (int64_t)((zfg_mono_ns() - subStartNs) / 1000ULL);
      zfg_sleep_us(stepUs - spentUs);
    }
    float finalDx = 0.f, finalDy = 0.f;
    computeLiveWarp(cfg, 1.0f, &finalDx, &finalDy);
    if (std::fabs(finalDx) > 0.0005f || std::fabs(finalDy) > 0.0005f) {
      g_st.pResetCmd(g_st.cmd, 0);
      g_st.pBeginCmd(g_st.cmd, &bi);
      barrierImg(g_st.cmd, currentSwapImage, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 VK_ACCESS_MEMORY_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
      emitPerspectiveWarpBlit(g_st.cmd, curr.image, currentSwapImage, extent.width, extent.height,
                              finalDx, finalDy, cfg.pivot_shield, cfg.edge_fill, (uint32_t)curr.seq + 99u);
      barrierImg(g_st.cmd, currentSwapImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                 VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
      g_st.pEndCmd(g_st.cmd);
      VkSubmitInfo fsi{VK_STRUCTURE_TYPE_SUBMIT_INFO};
      fsi.commandBufferCount = 1; fsi.pCommandBuffers = &g_st.cmd;
      g_st.pResetFences(g_st.host.device, 1, &g_st.fence);
      g_st.pQueueSubmit(g_st.host.queue, 1, &fsi, g_st.fence);
      g_st.pWaitFences(g_st.host.device, 1, &g_st.fence, VK_TRUE, 200000000ULL);
    }
  }
}

} // namespace ak_zfg
