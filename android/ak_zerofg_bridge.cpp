#include "ak_zerofg_bridge.h"
#include "zerofg/zerofg.h"
#include <android/log.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>


#include <cstdarg>
static uint64_t g_zfg_gen_frames = 0;
extern "C" __attribute__((visibility("default"))) uint64_t ak_zfg_get_gen_frames() {
  return __atomic_load_n(&g_zfg_gen_frames, __ATOMIC_RELAXED);
}
static void zfg_file_log(const char* fmt, ...) {
  FILE* f = std::fopen("/sdcard/Download/ArkhamKnightRecomp/zerofg.log", "a");
  if (!f) return;
  va_list ap; va_start(ap, fmt);
  std::vfprintf(f, fmt, ap); std::fputc(10, f);
  std::fprintf(f, "");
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
  HostInfo host{};
  VkCommandPool pool = VK_NULL_HANDLE;
  VkCommandBuffer cmd = VK_NULL_HANDLE;
  VkFence fence = VK_NULL_HANDLE;
  VkSemaphore acqSem = VK_NULL_HANDLE;
  VkSemaphore doneSem = VK_NULL_HANDLE;

  uint32_t width = 0, height = 0;
  ImgSlot histA;
  ImgSlot histB;
  ImgSlot outSlot;
  int curIdx = 0;
  uint64_t seqCounter = 0;
  bool havePrev = false;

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

static uint32_t readZeroFgMode() {
  static uint32_t cached = 0;
  static int ticks = 0;
  if ((ticks++ & 15) == 0) {
    const char* p = std::getenv("ARKHAM_POSTFX_CFG");
    if (p && p[0]) {
      FILE* f = std::fopen(p, "r");
      if (f) {
        unsigned up = 0, fg = 0;
        if (std::fscanf(f, "%u %u", &up, &fg) == 2) cached = fg;
        std::fclose(f);
      }
    }
  }
  return cached;
}

static uint32_t findMemType(uint32_t bits, VkMemoryPropertyFlags req) {
  VkPhysicalDeviceMemoryProperties mp{};
  g_st.pGetMemProps(g_st.host.physicalDevice, &mp);
  for (uint32_t i = 0; i < mp.memoryTypeCount; i++) {
    if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & req) == req)
      return i;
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
  b.srcAccessMask = srcA;
  b.dstAccessMask = dstA;
  b.oldLayout = oldL;
  b.newLayout = newL;
  b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.image = img;
  b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  g_st.pBarrier(cmd, srcS, dstS, 0, 0, nullptr, 0, nullptr, 1, &b);
}

static bool initOnce(const HostInfo& host) {
  if (g_st.inited) return !g_st.failed;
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
    ZFG_LOG("ZeroFG kAuto failed (status=%d), trying kCompat...", (int)st);
    ci.backend = zerofg::Backend::kCompat;
    g_st.interp = zerofg::Interpolator::Create(ci, &st);
  }
  if (!g_st.interp) {
    ZFG_LOG("ZeroFG v1.3.0 Create failed (status=%d)", (int)st);
    g_st.failed = true;
    return false;
  }
  ZFG_LOG("ZeroFG v1.3.0 REAL Optical-Flow Engine initialized!");
  return true;
}

static bool ensureSize(uint32_t w, uint32_t h) {
  if (g_st.width == w && g_st.height == h) return true;
  destroySlot(g_st.histA);
  destroySlot(g_st.histB);
  destroySlot(g_st.outSlot);
  g_st.havePrev = false;

  VkImageUsageFlags inUsage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  VkImageUsageFlags outUsage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  if (!createSlot(g_st.histA, w, h, inUsage) ||
      !createSlot(g_st.histB, w, h, inUsage) ||
      !createSlot(g_st.outSlot, w, h, outUsage)) {
    return false;
  }
  auto st = g_st.interp->Resize(w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM);
  if (st != zerofg::Status::kSuccess) {
    ZFG_LOG("ZeroFG Resize(%ux%u) failed: %d", w, h, (int)st);
    return false;
  }
  g_st.width = w;
  g_st.height = h;
  ZFG_LOG("ZeroFG v1.3.0 resized to %ux%u", w, h);
  return true;
}

void reset() {
  std::lock_guard<std::mutex> lk(g_mtx);
  g_st.havePrev = false;
}

void onPresent(const HostInfo& host,
               VkSwapchainKHR swapchain,
               VkImage currentSwapImage,
               VkFormat swapFormat,
               VkExtent2D extent,
               VkImage* allSwapImages,
               uint32_t swapImageCount,
               VkSemaphore* inOutWaitSem) {
  uint32_t mode = readZeroFgMode();
  if (mode == 0 || extent.width < 64 || extent.height < 64) {
    g_st.havePrev = false;
    return;
  }
  std::lock_guard<std::mutex> lk(g_mtx);
  if (!initOnce(host)) return;
  if (!ensureSize(extent.width, extent.height)) return;

  ImgSlot& curr = (g_st.curIdx == 0) ? g_st.histA : g_st.histB;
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
  barrierImg(g_st.cmd, curr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
             VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
             VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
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

  if (g_st.havePrev) {
    uint32_t count = (mode == 1) ? 1 : (mode == 2) ? 2 : 3;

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
      float phase = (float)(i + 1) / (float)(count + 1);
      uint32_t genImgIdx = 0;
      VkResult ar = g_st.pAcquireNext(g_st.host.device, swapchain, 16000000ULL, g_st.acqSem, VK_NULL_HANDLE, &genImgIdx);
      if (ar != VK_SUCCESS && ar != VK_SUBOPTIMAL_KHR) break;
      if (genImgIdx >= swapImageCount) break;
      VkImage dstSwap = allSwapImages[genImgIdx];

      g_st.pResetCmd(g_st.cmd, 0);
      g_st.pBeginCmd(g_st.cmd, &bi);

      barrierImg(g_st.cmd, g_st.outSlot.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                 0, VK_ACCESS_SHADER_WRITE_BIT,
                 VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

      auto zst = g_st.interp->Interpolate(g_st.cmd, i, zPrev, zCurr, phase, zOut);

      barrierImg(g_st.cmd, g_st.outSlot.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                 VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
      barrierImg(g_st.cmd, dstSwap, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 0, VK_ACCESS_TRANSFER_WRITE_BIT,
                 VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

      g_st.pBlit(g_st.cmd, g_st.outSlot.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 dstSwap, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_NEAREST);

      barrierImg(g_st.cmd, dstSwap, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                 VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT,
                 VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
      g_st.pEndCmd(g_st.cmd);

      VkPipelineStageFlags acqStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
      VkSubmitInfo gsi{VK_STRUCTURE_TYPE_SUBMIT_INFO};
      gsi.waitSemaphoreCount = 1;
      gsi.pWaitSemaphores = &g_st.acqSem;
      gsi.pWaitDstStageMask = &acqStage;
      gsi.commandBufferCount = 1;
      gsi.pCommandBuffers = &g_st.cmd;
      gsi.signalSemaphoreCount = 1;
      gsi.pSignalSemaphores = &g_st.doneSem;
      g_st.pResetFences(g_st.host.device, 1, &g_st.fence);
      g_st.pQueueSubmit(g_st.host.queue, 1, &gsi, g_st.fence);
      g_st.pWaitFences(g_st.host.device, 1, &g_st.fence, VK_TRUE, 200000000ULL);

      if (zst != zerofg::Status::kSuccess) { static int ec=0; if (ec++ < 5) ZFG_LOG("ZeroFG Interpolate err=%d", (int)zst); }
      if (zst == zerofg::Status::kSuccess) {
        VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        pi.waitSemaphoreCount = 1;
        pi.pWaitSemaphores = &g_st.doneSem;
        pi.swapchainCount = 1;
        pi.pSwapchains = &swapchain;
        pi.pImageIndices = &genImgIdx;
        VkResult pr = g_st.pQueuePresent(g_st.host.queue, &pi);
        if (pr == VK_SUCCESS || pr == VK_SUBOPTIMAL_KHR) {
          uint64_t gf = __atomic_add_fetch(&g_zfg_gen_frames, 1, __ATOMIC_RELAXED);
          if (gf == 1 || (gf % 120) == 0) ZFG_LOG("ZeroFG presented %llu real optical-flow frames (mode=%u, %ux%u)", (unsigned long long)gf, mode, extent.width, extent.height);
        } else { ZFG_LOG("ZeroFG vkQueuePresentKHR err=%d", (int)pr); }
      }
    }
  }

  g_st.havePrev = true;
  g_st.curIdx = 1 - g_st.curIdx;
}

} // namespace ak_zfg
