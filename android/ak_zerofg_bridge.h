#pragma once
#include <vulkan/vulkan.h>
#include <cstdint>
extern "C" void ak_zfg_bind_shared(void* ptr);
extern "C" void ak_zfg_eval_frame_warp(float* outDx, float* outDy, uint32_t* outFlags);
namespace ak_zfg {
struct HostInfo {
  VkInstance instance;
  VkPhysicalDevice physicalDevice;
  VkDevice device;
  VkQueue queue;
  uint32_t queueFamily;
  PFN_vkGetInstanceProcAddr getInstanceProcAddr;
};
void onPresent(const HostInfo& host, VkSwapchainKHR swapchain, VkImage currentSwapImage,
               VkFormat swapFormat, VkExtent2D extent, VkImage* allSwapImages,
               uint32_t swapImageCount, VkSemaphore* inOutWaitSem);
void reset();
} // namespace ak_zfg
