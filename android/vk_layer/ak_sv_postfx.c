#define _GNU_SOURCE
#include <android/log.h>
#include <dirent.h>
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#ifndef POSIX_FADV_DONTNEED
#define POSIX_FADV_DONTNEED 4
#endif
#ifndef M_PURGE_ALL
#define M_PURGE_ALL (-104)
#endif

typedef uint32_t VkFlags;
typedef uint32_t VkBool32;
typedef uint64_t VkDeviceSize;
typedef int32_t  VkResult;
typedef void*    VkInstance;
typedef void*    VkPhysicalDevice;
typedef void*    VkDevice;
typedef void*    VkQueue;
typedef void*    VkCommandBuffer;
typedef uint64_t VkSwapchainKHR;
typedef uint64_t VkImage;
typedef uint64_t VkImageView;
typedef uint64_t VkDeviceMemory;
typedef uint64_t VkSampler;
typedef uint64_t VkRenderPass;
typedef uint64_t VkFramebuffer;
typedef uint64_t VkDescriptorSetLayout;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkShaderModule;
typedef uint64_t VkPipeline;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkDescriptorPool;
typedef uint64_t VkDescriptorSet;
typedef uint64_t VkCommandPool;
typedef uint64_t VkSemaphore;
typedef uint64_t VkFence;
typedef void (*PFN_vkVoidFunction)(void);

typedef struct { uint32_t width, height; } VkExtent2D;
typedef struct { uint32_t width, height, depth; } VkExtent3D;
typedef struct { int32_t x, y; } VkOffset2D;
typedef struct { VkOffset2D offset; VkExtent2D extent; } VkRect2D;
typedef struct { uint32_t aspectMask, baseMipLevel, levelCount, baseArrayLayer, layerCount; } VkImageSubresourceRange;
typedef struct { uint32_t r, g, b, a; } VkComponentMapping;
typedef struct { uint32_t format, colorSpace; } VkSurfaceFormatKHR;

typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; uint64_t surface;
    uint32_t minImageCount, imageFormat, imageColorSpace; VkExtent2D imageExtent;
    uint32_t imageArrayLayers; VkFlags imageUsage; uint32_t imageSharingMode;
    uint32_t queueFamilyIndexCount; const uint32_t *pQueueFamilyIndices;
    uint32_t preTransform, compositeAlpha, presentMode; VkBool32 clipped;
    VkSwapchainKHR oldSwapchain;
} VkSwapchainCreateInfoKHR;

typedef struct {
    uint32_t sType; const void *pNext; uint32_t waitSemaphoreCount;
    const VkSemaphore *pWaitSemaphores; uint32_t swapchainCount;
    const VkSwapchainKHR *pSwapchains; const uint32_t *pImageIndices;
    VkResult *pResults;
} VkPresentInfoKHR;

typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; uint32_t imageType;
    uint32_t format; VkExtent3D extent; uint32_t mipLevels, arrayLayers;
    uint32_t samples, tiling; VkFlags usage; uint32_t sharingMode;
    uint32_t queueFamilyIndexCount; const uint32_t *pQueueFamilyIndices;
    uint32_t initialLayout;
} VkImageCreateInfo;

typedef struct { VkDeviceSize size, alignment; uint32_t memoryTypeBits; } VkMemoryRequirements;
typedef struct { VkFlags propertyFlags; uint32_t heapIndex; } VkMemoryType;
typedef struct { VkDeviceSize size; VkFlags flags; } VkMemoryHeap;
typedef struct {
    uint32_t memoryTypeCount; VkMemoryType memoryTypes[32];
    uint32_t memoryHeapCount; VkMemoryHeap memoryHeaps[16];
} VkPhysicalDeviceMemoryProperties;

typedef struct { uint32_t sType; const void *pNext; VkDeviceSize allocationSize; uint32_t memoryTypeIndex; } VkMemoryAllocateInfo;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; VkImage image;
    uint32_t viewType, format; VkComponentMapping components;
    VkImageSubresourceRange subresourceRange;
} VkImageViewCreateInfo;

typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags;
    uint32_t magFilter, minFilter, mipmapMode, addressModeU, addressModeV, addressModeW;
    float mipLodBias; VkBool32 anisotropyEnable; float maxAnisotropy;
    VkBool32 compareEnable; uint32_t compareOp; float minLod, maxLod;
    uint32_t borderColor; VkBool32 unnormalizedCoordinates;
} VkSamplerCreateInfo;

typedef struct {
    VkFlags flags; uint32_t format, samples, loadOp, storeOp;
    uint32_t stencilLoadOp, stencilStoreOp, initialLayout, finalLayout;
} VkAttachmentDescription;
typedef struct { uint32_t attachment, layout; } VkAttachmentReference;
typedef struct {
    VkFlags flags; uint32_t pipelineBindPoint, inputAttachmentCount;
    const VkAttachmentReference *pInputAttachments; uint32_t colorAttachmentCount;
    const VkAttachmentReference *pColorAttachments, *pResolveAttachments;
    const VkAttachmentReference *pDepthStencilAttachment;
    uint32_t preserveAttachmentCount; const uint32_t *pPreserveAttachments;
} VkSubpassDescription;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags;
    uint32_t attachmentCount; const VkAttachmentDescription *pAttachments;
    uint32_t subpassCount; const VkSubpassDescription *pSubpasses;
    uint32_t dependencyCount; const void *pDependencies;
} VkRenderPassCreateInfo;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; VkRenderPass renderPass;
    uint32_t attachmentCount; const VkImageView *pAttachments;
    uint32_t width, height, layers;
} VkFramebufferCreateInfo;
typedef struct { uint32_t binding, descriptorType, descriptorCount; VkFlags stageFlags; const VkSampler *pImmutableSamplers; } VkDescriptorSetLayoutBinding;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t bindingCount; const VkDescriptorSetLayoutBinding *pBindings; } VkDescriptorSetLayoutCreateInfo;
typedef struct { VkFlags stageFlags; uint32_t offset, size; } VkPushConstantRange;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags;
    uint32_t setLayoutCount; const VkDescriptorSetLayout *pSetLayouts;
    uint32_t pushConstantRangeCount; const VkPushConstantRange *pPushConstantRanges;
} VkPipelineLayoutCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; size_t codeSize; const uint32_t *pCode; } VkShaderModuleCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; size_t initialDataSize; const void *pInitialData; } VkPipelineCacheCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t stage; VkShaderModule module; const char *pName; const void *pSpecializationInfo; } VkPipelineShaderStageCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t vertexBindingDescriptionCount; const void *pVertexBindingDescriptions; uint32_t vertexAttributeDescriptionCount; const void *pVertexAttributeDescriptions; } VkPipelineVertexInputStateCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t topology; VkBool32 primitiveRestartEnable; } VkPipelineInputAssemblyStateCreateInfo;
typedef struct { float x, y, width, height, minDepth, maxDepth; } VkViewport;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t viewportCount; const VkViewport *pViewports; uint32_t scissorCount; const VkRect2D *pScissors; } VkPipelineViewportStateCreateInfo;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; VkBool32 depthClampEnable;
    VkBool32 rasterizerDiscardEnable; uint32_t polygonMode, cullMode, frontFace;
    VkBool32 depthBiasEnable; float depthBiasConstantFactor, depthBiasClamp, depthBiasSlopeFactor;
    float lineWidth;
} VkPipelineRasterizationStateCreateInfo;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; uint32_t rasterizationSamples;
    VkBool32 sampleShadingEnable; float minSampleShading; const void *pSampleMask;
    VkBool32 alphaToCoverageEnable, alphaToOneEnable;
} VkPipelineMultisampleStateCreateInfo;
typedef struct {
    VkBool32 blendEnable; uint32_t srcColorBlendFactor, dstColorBlendFactor, colorBlendOp;
    uint32_t srcAlphaBlendFactor, dstAlphaBlendFactor, alphaBlendOp; VkFlags colorWriteMask;
} VkPipelineColorBlendAttachmentState;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; VkBool32 logicOpEnable; uint32_t logicOp;
    uint32_t attachmentCount; const VkPipelineColorBlendAttachmentState *pAttachments;
    float blendConstants[4];
} VkPipelineColorBlendStateCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t dynamicStateCount; const uint32_t *pDynamicStates; } VkPipelineDynamicStateCreateInfo;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; uint32_t stageCount;
    const VkPipelineShaderStageCreateInfo *pStages;
    const VkPipelineVertexInputStateCreateInfo *pVertexInputState;
    const VkPipelineInputAssemblyStateCreateInfo *pInputAssemblyState;
    const void *pTessellationState;
    const VkPipelineViewportStateCreateInfo *pViewportState;
    const VkPipelineRasterizationStateCreateInfo *pRasterizationState;
    const VkPipelineMultisampleStateCreateInfo *pMultisampleState;
    const void *pDepthStencilState;
    const VkPipelineColorBlendStateCreateInfo *pColorBlendState;
    const VkPipelineDynamicStateCreateInfo *pDynamicState;
    VkPipelineLayout layout; VkRenderPass renderPass; uint32_t subpass;
    VkPipeline basePipelineHandle; int32_t basePipelineIndex;
} VkGraphicsPipelineCreateInfo;
typedef struct { uint32_t type, descriptorCount; } VkDescriptorPoolSize;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t maxSets, poolSizeCount; const VkDescriptorPoolSize *pPoolSizes; } VkDescriptorPoolCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkDescriptorPool descriptorPool; uint32_t descriptorSetCount; const VkDescriptorSetLayout *pSetLayouts; } VkDescriptorSetAllocateInfo;
typedef struct { VkSampler sampler; VkImageView imageView; uint32_t imageLayout; } VkDescriptorImageInfo;
typedef struct {
    uint32_t sType; const void *pNext; VkDescriptorSet dstSet;
    uint32_t dstBinding, dstArrayElement, descriptorCount, descriptorType;
    const VkDescriptorImageInfo *pImageInfo; const void *pBufferInfo, *pTexelBufferView;
} VkWriteDescriptorSet;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; uint32_t queueFamilyIndex; } VkCommandPoolCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkCommandPool commandPool; uint32_t level, commandBufferCount; } VkCommandBufferAllocateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; const void *pInheritanceInfo; } VkCommandBufferBeginInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags srcAccessMask, dstAccessMask; uint32_t oldLayout, newLayout, srcQueueFamilyIndex, dstQueueFamilyIndex; VkImage image; VkImageSubresourceRange subresourceRange; } VkImageMemoryBarrier;
typedef struct { uint32_t aspectMask, mipLevel, baseArrayLayer, layerCount; } VkImageSubresourceLayers;
typedef struct { int32_t x, y, z; } VkOffset3D;
typedef struct { VkImageSubresourceLayers srcSubresource; VkOffset3D srcOffsets[2]; VkImageSubresourceLayers dstSubresource; VkOffset3D dstOffsets[2]; } VkImageBlit;
typedef struct { uint32_t sType; const void *pNext; VkRenderPass renderPass; VkFramebuffer framebuffer; VkRect2D renderArea; uint32_t clearValueCount; const void *pClearValues; } VkRenderPassBeginInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; } VkSemaphoreCreateInfo;
typedef struct { uint32_t sType; const void *pNext; VkFlags flags; } VkFenceCreateInfo;
typedef struct {
    uint32_t sType; const void *pNext; uint32_t waitSemaphoreCount;
    const VkSemaphore *pWaitSemaphores; const VkFlags *pWaitDstStageMask;
    uint32_t commandBufferCount; const VkCommandBuffer *pCommandBuffers;
    uint32_t signalSemaphoreCount; const VkSemaphore *pSignalSemaphores;
} VkSubmitInfo;
typedef struct { VkFlags queueFlags; uint32_t queueCount, timestampValidBits; VkExtent3D minImageTransferGranularity; } VkQueueFamilyProperties;

static const uint32_t k_sv_vert_spv[] = {
    0x07230203u, 0x00010300u, 0x0008000bu, 0x0000002eu, 0x00000000u, 0x00020011u, 0x00000001u, 0x0006000bu,
    0x00000001u, 0x4c534c47u, 0x6474732eu, 0x3035342eu, 0x00000000u, 0x0003000eu, 0x00000000u, 0x00000001u,
    0x0008000fu, 0x00000000u, 0x00000004u, 0x6e69616du, 0x00000000u, 0x0000000cu, 0x00000018u, 0x00000020u,
    0x00030003u, 0x00000002u, 0x000001c2u, 0x00040005u, 0x00000004u, 0x6e69616du, 0x00000000u, 0x00030005u,
    0x00000009u, 0x00007675u, 0x00060005u, 0x0000000cu, 0x565f6c67u, 0x65747265u, 0x646e4978u, 0x00007865u,
    0x00030005u, 0x00000018u, 0x00565576u, 0x00060005u, 0x0000001eu, 0x505f6c67u, 0x65567265u, 0x78657472u,
    0x00000000u, 0x00060006u, 0x0000001eu, 0x00000000u, 0x505f6c67u, 0x7469736fu, 0x006e6f69u, 0x00070006u,
    0x0000001eu, 0x00000001u, 0x505f6c67u, 0x746e696fu, 0x657a6953u, 0x00000000u, 0x00070006u, 0x0000001eu,
    0x00000002u, 0x435f6c67u, 0x4470696cu, 0x61747369u, 0x0065636eu, 0x00070006u, 0x0000001eu, 0x00000003u,
    0x435f6c67u, 0x446c6c75u, 0x61747369u, 0x0065636eu, 0x00030005u, 0x00000020u, 0x00000000u, 0x00040047u,
    0x0000000cu, 0x0000000bu, 0x0000002au, 0x00040047u, 0x00000018u, 0x0000001eu, 0x00000000u, 0x00030047u,
    0x0000001eu, 0x00000002u, 0x00050048u, 0x0000001eu, 0x00000000u, 0x0000000bu, 0x00000000u, 0x00050048u,
    0x0000001eu, 0x00000001u, 0x0000000bu, 0x00000001u, 0x00050048u, 0x0000001eu, 0x00000002u, 0x0000000bu,
    0x00000003u, 0x00050048u, 0x0000001eu, 0x00000003u, 0x0000000bu, 0x00000004u, 0x00020013u, 0x00000002u,
    0x00030021u, 0x00000003u, 0x00000002u, 0x00030016u, 0x00000006u, 0x00000020u, 0x00040017u, 0x00000007u,
    0x00000006u, 0x00000002u, 0x00040020u, 0x00000008u, 0x00000007u, 0x00000007u, 0x00040015u, 0x0000000au,
    0x00000020u, 0x00000001u, 0x00040020u, 0x0000000bu, 0x00000001u, 0x0000000au, 0x0004003bu, 0x0000000bu,
    0x0000000cu, 0x00000001u, 0x0004002bu, 0x0000000au, 0x0000000eu, 0x00000001u, 0x0004002bu, 0x0000000au,
    0x00000010u, 0x00000002u, 0x00040020u, 0x00000017u, 0x00000003u, 0x00000007u, 0x0004003bu, 0x00000017u,
    0x00000018u, 0x00000003u, 0x00040017u, 0x0000001au, 0x00000006u, 0x00000004u, 0x00040015u, 0x0000001bu,
    0x00000020u, 0x00000000u, 0x0004002bu, 0x0000001bu, 0x0000001cu, 0x00000001u, 0x0004001cu, 0x0000001du,
    0x00000006u, 0x0000001cu, 0x0006001eu, 0x0000001eu, 0x0000001au, 0x00000006u, 0x0000001du, 0x0000001du,
    0x00040020u, 0x0000001fu, 0x00000003u, 0x0000001eu, 0x0004003bu, 0x0000001fu, 0x00000020u, 0x00000003u,
    0x0004002bu, 0x0000000au, 0x00000021u, 0x00000000u, 0x0004002bu, 0x00000006u, 0x00000023u, 0x40000000u,
    0x0004002bu, 0x00000006u, 0x00000025u, 0x3f800000u, 0x0004002bu, 0x00000006u, 0x00000028u, 0x00000000u,
    0x00040020u, 0x0000002cu, 0x00000003u, 0x0000001au, 0x00050036u, 0x00000002u, 0x00000004u, 0x00000000u,
    0x00000003u, 0x000200f8u, 0x00000005u, 0x0004003bu, 0x00000008u, 0x00000009u, 0x00000007u, 0x0004003du,
    0x0000000au, 0x0000000du, 0x0000000cu, 0x000500c4u, 0x0000000au, 0x0000000fu, 0x0000000du, 0x0000000eu,
    0x000500c7u, 0x0000000au, 0x00000011u, 0x0000000fu, 0x00000010u, 0x0004006fu, 0x00000006u, 0x00000012u,
    0x00000011u, 0x0004003du, 0x0000000au, 0x00000013u, 0x0000000cu, 0x000500c7u, 0x0000000au, 0x00000014u,
    0x00000013u, 0x00000010u, 0x0004006fu, 0x00000006u, 0x00000015u, 0x00000014u, 0x00050050u, 0x00000007u,
    0x00000016u, 0x00000012u, 0x00000015u, 0x0003003eu, 0x00000009u, 0x00000016u, 0x0004003du, 0x00000007u,
    0x00000019u, 0x00000009u, 0x0003003eu, 0x00000018u, 0x00000019u, 0x0004003du, 0x00000007u, 0x00000022u,
    0x00000009u, 0x0005008eu, 0x00000007u, 0x00000024u, 0x00000022u, 0x00000023u, 0x00050050u, 0x00000007u,
    0x00000026u, 0x00000025u, 0x00000025u, 0x00050083u, 0x00000007u, 0x00000027u, 0x00000024u, 0x00000026u,
    0x00050051u, 0x00000006u, 0x00000029u, 0x00000027u, 0x00000000u, 0x00050051u, 0x00000006u, 0x0000002au,
    0x00000027u, 0x00000001u, 0x00070050u, 0x0000001au, 0x0000002bu, 0x00000029u, 0x0000002au, 0x00000028u,
    0x00000025u, 0x00050041u, 0x0000002cu, 0x0000002du, 0x00000020u, 0x00000021u, 0x0003003eu, 0x0000002du,
    0x0000002bu, 0x000100fdu, 0x00010038u,
};
static const uint32_t k_sv_frag_spv[] = {
    0x07230203u, 0x00010300u, 0x0008000bu, 0x0000047bu, 0x00000000u, 0x00020011u, 0x00000001u, 0x0006000bu,
    0x00000001u, 0x4c534c47u, 0x6474732eu, 0x3035342eu, 0x00000000u, 0x0003000eu, 0x00000000u, 0x00000001u,
    0x0008000fu, 0x00000004u, 0x00000004u, 0x6e69616du, 0x00000000u, 0x00000050u, 0x00000273u, 0x00000475u,
    0x00030010u, 0x00000004u, 0x00000007u, 0x00030003u, 0x00000002u, 0x000001c2u, 0x00040005u, 0x00000004u,
    0x6e69616du, 0x00000000u, 0x00050005u, 0x0000000bu, 0x616d756cu, 0x33667628u, 0x0000003bu, 0x00030005u,
    0x0000000au, 0x00000063u, 0x00080005u, 0x00000011u, 0x706d6173u, 0x6550656cu, 0x70656372u, 0x6c617574u,
    0x32667628u, 0x0000003bu, 0x00030005u, 0x00000010u, 0x00007675u, 0x00030005u, 0x0000001bu, 0x00000063u,
    0x00040005u, 0x0000001fu, 0x65635375u, 0x0000656eu, 0x00050005u, 0x0000002bu, 0x68737550u, 0x736e6f43u,
    0x00007374u, 0x00050006u, 0x0000002bu, 0x00000000u, 0x74646977u, 0x00000068u, 0x00050006u, 0x0000002bu,
    0x00000001u, 0x67696568u, 0x00007468u, 0x00050006u, 0x0000002bu, 0x00000002u, 0x6f4d7673u, 0x00006564u,
    0x00050006u, 0x0000002bu, 0x00000003u, 0x656e6f74u, 0x00007846u, 0x00060006u, 0x0000002bu, 0x00000004u,
    0x67697262u, 0x656e7468u, 0x00007373u, 0x00060006u, 0x0000002bu, 0x00000005u, 0x746e6f63u, 0x74736172u,
    0x00000000u, 0x00060006u, 0x0000002bu, 0x00000006u, 0x75746173u, 0x69746172u, 0x00006e6fu, 0x00050006u,
    0x0000002bu, 0x00000007u, 0x6d6d6167u, 0x00000061u, 0x00060006u, 0x0000002bu, 0x00000008u, 0x72626976u,
    0x65636e61u, 0x00000000u, 0x00060006u, 0x0000002bu, 0x00000009u, 0x6f6c6f63u, 0x6d655472u, 0x00000070u,
    0x00060006u, 0x0000002bu, 0x0000000au, 0x64616873u, 0x694c776fu, 0x00007466u, 0x00060006u, 0x0000002bu,
    0x0000000bu, 0x72616873u, 0x73656e70u, 0x00000073u, 0x00050006u, 0x0000002bu, 0x0000000cu, 0x656b6166u,
    0x00726448u, 0x00060006u, 0x0000002bu, 0x0000000du, 0x61487673u, 0x6f74666cu, 0x0000656eu, 0x00060006u,
    0x0000002bu, 0x0000000eu, 0x61487673u, 0x69686374u, 0x0000676eu, 0x00070006u, 0x0000002bu, 0x0000000fu,
    0x6e497673u, 0x74754f6bu, 0x656e696cu, 0x00000000u, 0x00060006u, 0x0000002bu, 0x00000010u, 0x6d437673u,
    0x70536b79u, 0x0074696cu, 0x00060006u, 0x0000002bu, 0x00000011u, 0x65437673u, 0x6574536cu, 0x00007370u,
    0x00050006u, 0x0000002bu, 0x00000012u, 0x72537369u, 0x00006267u, 0x00050006u, 0x0000002bu, 0x00000013u,
    0x656d6974u, 0x00636553u, 0x00030005u, 0x0000002du, 0x00006370u, 0x00040005u, 0x00000041u, 0x65786574u,
    0x0000006cu, 0x00030005u, 0x0000004eu, 0x00007675u, 0x00030005u, 0x00000050u, 0x00565576u, 0x00030005u,
    0x00000052u, 0x006c6f63u, 0x00040005u, 0x00000053u, 0x61726170u, 0x0000006du, 0x00050005u, 0x00000064u,
    0x746e6563u, 0x64657265u, 0x00000000u, 0x00040005u, 0x00000072u, 0x69646172u, 0x00006c61u, 0x00040005u,
    0x00000078u, 0x66696873u, 0x00785074u, 0x00040005u, 0x00000086u, 0x5266666fu, 0x00000000u, 0x00040005u,
    0x0000008du, 0x4266666fu, 0x00000000u, 0x00030005u, 0x00000095u, 0x00684372u, 0x00040005u, 0x00000099u,
    0x61726170u, 0x0000006du, 0x00030005u, 0x0000009eu, 0x00684362u, 0x00040005u, 0x000000a2u, 0x61726170u,
    0x0000006du, 0x00030005u, 0x000000acu, 0x00004e63u, 0x00040005u, 0x000000b3u, 0x61726170u, 0x0000006du,
    0x00030005u, 0x000000b5u, 0x00005363u, 0x00040005u, 0x000000bbu, 0x61726170u, 0x0000006du, 0x00030005u,
    0x000000bdu, 0x00005763u, 0x00040005u, 0x000000c4u, 0x61726170u, 0x0000006du, 0x00030005u, 0x000000c6u,
    0x00004563u, 0x00040005u, 0x000000ccu, 0x61726170u, 0x0000006du, 0x00040005u, 0x000000d4u, 0x72756c62u,
    0x00000034u, 0x00040005u, 0x000000ebu, 0x4d6b6e69u, 0x006b7361u, 0x00030005u, 0x000000f8u, 0x00574e63u,
    0x00040005u, 0x00000102u, 0x61726170u, 0x0000006du, 0x00030005u, 0x00000104u, 0x00454e63u, 0x00040005u,
    0x0000010du, 0x61726170u, 0x0000006du, 0x00030005u, 0x0000010fu, 0x00575363u, 0x00040005u, 0x00000118u,
    0x61726170u, 0x0000006du, 0x00030005u, 0x0000011au, 0x00455363u, 0x00040005u, 0x00000122u, 0x61726170u,
    0x0000006du, 0x00030005u, 0x00000124u, 0x00574e6cu, 0x00040005u, 0x00000125u, 0x61726170u, 0x0000006du,
    0x00030005u, 0x00000128u, 0x00004e6cu, 0x00040005u, 0x00000129u, 0x61726170u, 0x0000006du, 0x00030005u,
    0x0000012cu, 0x00454e6cu, 0x00040005u, 0x0000012du, 0x61726170u, 0x0000006du, 0x00030005u, 0x00000130u,
    0x0000576cu, 0x00040005u, 0x00000131u, 0x61726170u, 0x0000006du, 0x00030005u, 0x00000134u, 0x0000456cu,
    0x00040005u, 0x00000135u, 0x61726170u, 0x0000006du, 0x00030005u, 0x00000138u, 0x0057536cu, 0x00040005u,
    0x00000139u, 0x61726170u, 0x0000006du, 0x00030005u, 0x0000013cu, 0x0000536cu, 0x00040005u, 0x0000013du,
    0x61726170u, 0x0000006du, 0x00030005u, 0x00000140u, 0x0045536cu, 0x00040005u, 0x00000141u, 0x61726170u,
    0x0000006du, 0x00030005u, 0x00000144u, 0x00007867u, 0x00030005u, 0x00000154u, 0x00007967u, 0x00050005u,
    0x00000163u, 0x616d756cu, 0x65676445u, 0x00000000u, 0x00050005u, 0x0000016cu, 0x6f726863u, 0x6445616du,
    0x00006567u, 0x00040005u, 0x00000176u, 0x45776172u, 0x00656764u, 0x00040005u, 0x0000017fu, 0x47736976u,
    0x00657461u, 0x00040005u, 0x00000182u, 0x61726170u, 0x0000006du, 0x00030005u, 0x0000019du, 0x00006c73u,
    0x00040005u, 0x000001a0u, 0x61726170u, 0x0000006du, 0x00040005u, 0x000001ceu, 0x65736162u, 0x0000004cu,
    0x00040005u, 0x000001cfu, 0x61726170u, 0x0000006du, 0x00040005u, 0x000001d2u, 0x4378616du, 0x00000000u,
    0x00040005u, 0x000001dbu, 0x436e696du, 0x00000000u, 0x00040005u, 0x000001e4u, 0x53727563u, 0x00007461u,
    0x00040005u, 0x000001e8u, 0x4d746173u, 0x00746c75u, 0x00040005u, 0x00000200u, 0x72754373u, 0x00006576u,
    0x00030005u, 0x00000242u, 0x00006968u, 0x00040005u, 0x00000244u, 0x61726170u, 0x0000006du, 0x00030005u,
    0x00000255u, 0x00006c67u, 0x00040005u, 0x00000256u, 0x61726170u, 0x0000006du, 0x00030005u, 0x0000026du,
    0x00000059u, 0x00040005u, 0x0000026eu, 0x61726170u, 0x0000006du, 0x00030005u, 0x00000271u, 0x00786970u,
    0x00060005u, 0x00000273u, 0x465f6c67u, 0x43676172u, 0x64726f6fu, 0x00000000u, 0x00040005u, 0x00000276u,
    0x6c616373u, 0x00000065u, 0x00040005u, 0x00000281u, 0x646e6162u, 0x00000073u, 0x00040005u, 0x00000288u,
    0x6c616373u, 0x00596465u, 0x00030005u, 0x0000028cu, 0x00006c66u, 0x00030005u, 0x0000028fu, 0x00007266u,
    0x00050005u, 0x00000293u, 0x74666f73u, 0x70657453u, 0x00000000u, 0x00040005u, 0x00000298u, 0x596c6563u,
    0x00000000u, 0x00040005u, 0x0000029eu, 0x69746172u, 0x0000006fu, 0x00040005u, 0x000002aau, 0x436c6563u,
    0x00006c6fu, 0x00040005u, 0x000002b9u, 0x61726170u, 0x0000006du, 0x00050005u, 0x000002c1u, 0x64616873u,
    0x6954776fu, 0x0000746eu, 0x00040005u, 0x000002c6u, 0x6c6f6f63u, 0x006d6952u, 0x00050005u, 0x000002cau,
    0x6c6f6976u, 0x69527465u, 0x0000006du, 0x00040005u, 0x000002cfu, 0x6c6f6f63u, 0x006d6f44u, 0x00050005u,
    0x000002deu, 0x53726964u, 0x74696c70u, 0x00000000u, 0x00040005u, 0x000002e8u, 0x6e6f656eu, 0x006d6952u,
    0x00040005u, 0x000002eeu, 0x4d64696du, 0x006b7361u, 0x00040005u, 0x00000314u, 0x61726170u, 0x0000006du,
    0x00050005u, 0x00000322u, 0x6e617963u, 0x68736157u, 0x00000000u, 0x00050005u, 0x00000325u, 0x6567616du,
    0x5761746eu, 0x00687361u, 0x00050005u, 0x00000328u, 0x70656564u, 0x61626f43u, 0x0000746cu, 0x00050005u,
    0x0000032bu, 0x6d726177u, 0x6c6f6f43u, 0x00000000u, 0x00050005u, 0x00000335u, 0x696d6f63u, 0x73615763u,
    0x00000068u, 0x00040005u, 0x00000351u, 0x61726170u, 0x0000006du, 0x00040005u, 0x0000035fu, 0x72696f6eu,
    0x00000059u, 0x00040005u, 0x0000036cu, 0x50646572u, 0x0000706fu, 0x00030005u, 0x00000377u, 0x00007762u,
    0x00040005u, 0x0000037eu, 0x6d697263u, 0x006e6f73u, 0x00040005u, 0x0000038fu, 0x61726170u, 0x0000006du,
    0x00040005u, 0x00000398u, 0x6c6c6563u, 0x00000000u, 0x00040005u, 0x0000039eu, 0x48746f72u, 0x00000000u,
    0x00030005u, 0x000003a5u, 0x00000067u, 0x00030005u, 0x000003acu, 0x00007667u, 0x00040005u, 0x000003b1u,
    0x74736964u, 0x00000000u, 0x00040005u, 0x000003b4u, 0x614d6968u, 0x00006b73u, 0x00040005u, 0x000003b7u,
    0x69646172u, 0x00007375u, 0x00050005u, 0x000003bau, 0x53746f64u, 0x65706168u, 0x00000000u, 0x00040005u,
    0x000003c2u, 0x41706f70u, 0x0000746du, 0x00050005u, 0x000003cdu, 0x42746f64u, 0x74736f6fu, 0x00000000u,
    0x00040005u, 0x000003d6u, 0x42746f64u, 0x00657361u, 0x00040005u, 0x000003eau, 0x63746970u, 0x00000068u,
    0x00040005u, 0x000003eeu, 0x67616964u, 0x00000031u, 0x00040005u, 0x000003fau, 0x65766177u, 0x00000031u,
    0x00040005u, 0x00000400u, 0x65446873u, 0x00687470u, 0x00040005u, 0x00000405u, 0x656e696cu, 0x00726854u,
    0x00040005u, 0x0000040cu, 0x63746168u, 0x00003168u, 0x00040005u, 0x00000414u, 0x67616964u, 0x00000032u,
    0x00040005u, 0x0000041fu, 0x65766177u, 0x00000032u, 0x00040005u, 0x00000425u, 0x70656564u, 0x00006853u,
    0x00040005u, 0x00000429u, 0x63746168u, 0x00003268u, 0x00040005u, 0x0000042fu, 0x63746168u, 0x00000068u,
    0x00050005u, 0x00000437u, 0x536b6e69u, 0x6f646168u, 0x00000077u, 0x00040005u, 0x00000456u, 0x436b6e69u,
    0x00006c6fu, 0x00050005u, 0x00000475u, 0x4374756fu, 0x726f6c6fu, 0x00000000u, 0x00040047u, 0x0000001fu,
    0x00000021u, 0x00000000u, 0x00040047u, 0x0000001fu, 0x00000022u, 0x00000000u, 0x00030047u, 0x0000002bu,
    0x00000002u, 0x00050048u, 0x0000002bu, 0x00000000u, 0x00000023u, 0x00000000u, 0x00050048u, 0x0000002bu,
    0x00000001u, 0x00000023u, 0x00000004u, 0x00050048u, 0x0000002bu, 0x00000002u, 0x00000023u, 0x00000008u,
    0x00050048u, 0x0000002bu, 0x00000003u, 0x00000023u, 0x0000000cu, 0x00050048u, 0x0000002bu, 0x00000004u,
    0x00000023u, 0x00000010u, 0x00050048u, 0x0000002bu, 0x00000005u, 0x00000023u, 0x00000014u, 0x00050048u,
    0x0000002bu, 0x00000006u, 0x00000023u, 0x00000018u, 0x00050048u, 0x0000002bu, 0x00000007u, 0x00000023u,
    0x0000001cu, 0x00050048u, 0x0000002bu, 0x00000008u, 0x00000023u, 0x00000020u, 0x00050048u, 0x0000002bu,
    0x00000009u, 0x00000023u, 0x00000024u, 0x00050048u, 0x0000002bu, 0x0000000au, 0x00000023u, 0x00000028u,
    0x00050048u, 0x0000002bu, 0x0000000bu, 0x00000023u, 0x0000002cu, 0x00050048u, 0x0000002bu, 0x0000000cu,
    0x00000023u, 0x00000030u, 0x00050048u, 0x0000002bu, 0x0000000du, 0x00000023u, 0x00000034u, 0x00050048u,
    0x0000002bu, 0x0000000eu, 0x00000023u, 0x00000038u, 0x00050048u, 0x0000002bu, 0x0000000fu, 0x00000023u,
    0x0000003cu, 0x00050048u, 0x0000002bu, 0x00000010u, 0x00000023u, 0x00000040u, 0x00050048u, 0x0000002bu,
    0x00000011u, 0x00000023u, 0x00000044u, 0x00050048u, 0x0000002bu, 0x00000012u, 0x00000023u, 0x00000048u,
    0x00050048u, 0x0000002bu, 0x00000013u, 0x00000023u, 0x0000004cu, 0x00040047u, 0x00000050u, 0x0000001eu,
    0x00000000u, 0x00040047u, 0x00000273u, 0x0000000bu, 0x0000000fu, 0x00040047u, 0x00000475u, 0x0000001eu,
    0x00000000u, 0x00020013u, 0x00000002u, 0x00030021u, 0x00000003u, 0x00000002u, 0x00030016u, 0x00000006u,
    0x00000020u, 0x00040017u, 0x00000007u, 0x00000006u, 0x00000003u, 0x00040020u, 0x00000008u, 0x00000007u,
    0x00000007u, 0x00040021u, 0x00000009u, 0x00000006u, 0x00000008u, 0x00040017u, 0x0000000du, 0x00000006u,
    0x00000002u, 0x00040020u, 0x0000000eu, 0x00000007u, 0x0000000du, 0x00040021u, 0x0000000fu, 0x00000007u,
    0x0000000eu, 0x0004002bu, 0x00000006u, 0x00000014u, 0x3e59b3d0u, 0x0004002bu, 0x00000006u, 0x00000015u,
    0x3f371759u, 0x0004002bu, 0x00000006u, 0x00000016u, 0x3d93dd98u, 0x0006002cu, 0x00000007u, 0x00000017u,
    0x00000014u, 0x00000015u, 0x00000016u, 0x00090019u, 0x0000001cu, 0x00000006u, 0x00000001u, 0x00000000u,
    0x00000000u, 0x00000000u, 0x00000001u, 0x00000000u, 0x0003001bu, 0x0000001du, 0x0000001cu, 0x00040020u,
    0x0000001eu, 0x00000000u, 0x0000001du, 0x0004003bu, 0x0000001eu, 0x0000001fu, 0x00000000u, 0x0004002bu,
    0x00000006u, 0x00000022u, 0x3a03126fu, 0x0005002cu, 0x0000000du, 0x00000023u, 0x00000022u, 0x00000022u,
    0x0004002bu, 0x00000006u, 0x00000024u, 0x3f7fdf3bu, 0x0005002cu, 0x0000000du, 0x00000025u, 0x00000024u,
    0x00000024u, 0x00040017u, 0x00000027u, 0x00000006u, 0x00000004u, 0x00040015u, 0x0000002au, 0x00000020u,
    0x00000001u, 0x0016001eu, 0x0000002bu, 0x00000006u, 0x00000006u, 0x0000002au, 0x0000002au, 0x00000006u,
    0x00000006u, 0x00000006u, 0x00000006u, 0x00000006u, 0x00000006u, 0x00000006u, 0x00000006u, 0x00000006u,
    0x00000006u, 0x00000006u, 0x00000006u, 0x00000006u, 0x00000006u, 0x0000002au, 0x00000006u, 0x00040020u,
    0x0000002cu, 0x00000009u, 0x0000002bu, 0x0004003bu, 0x0000002cu, 0x0000002du, 0x00000009u, 0x0004002bu,
    0x0000002au, 0x0000002eu, 0x00000012u, 0x00040020u, 0x0000002fu, 0x00000009u, 0x0000002au, 0x0004002bu,
    0x0000002au, 0x00000032u, 0x00000000u, 0x00020014u, 0x00000033u, 0x0004002bu, 0x00000006u, 0x00000038u,
    0x00000000u, 0x0006002cu, 0x00000007u, 0x00000039u, 0x00000038u, 0x00000038u, 0x00000038u, 0x0004002bu,
    0x00000006u, 0x0000003bu, 0x3ee8ba2fu, 0x0006002cu, 0x00000007u, 0x0000003cu, 0x0000003bu, 0x0000003bu,
    0x0000003bu, 0x0004002bu, 0x00000006u, 0x00000042u, 0x3f800000u, 0x00040020u, 0x00000043u, 0x00000009u,
    0x00000006u, 0x0004002bu, 0x0000002au, 0x00000048u, 0x00000001u, 0x00040020u, 0x0000004fu, 0x00000001u,
    0x0000000du, 0x0004003bu, 0x0000004fu, 0x00000050u, 0x00000001u, 0x0004002bu, 0x0000002au, 0x00000056u,
    0x00000002u, 0x0004002bu, 0x0000002au, 0x0000005cu, 0x00000010u, 0x0004002bu, 0x00000006u, 0x0000005fu,
    0x3c23d70au, 0x0004002bu, 0x00000006u, 0x00000066u, 0x3f000000u, 0x00040020u, 0x00000071u, 0x00000007u,
    0x00000006u, 0x0004002bu, 0x00000006u, 0x00000073u, 0x3dcccccdu, 0x0004002bu, 0x00000006u, 0x00000074u,
    0x3f6b851fu, 0x0004002bu, 0x00000006u, 0x0000007bu, 0x3f59999au, 0x0004002bu, 0x00000006u, 0x0000007cu,
    0x4029999au, 0x0004002bu, 0x00000006u, 0x00000083u, 0x44870000u, 0x0004002bu, 0x00000006u, 0x00000087u,
    0x3ed70a3du, 0x0005002cu, 0x0000000du, 0x00000088u, 0x00000042u, 0x00000087u, 0x0004002bu, 0x00000006u,
    0x0000008eu, 0xbf6b851fu, 0x0004002bu, 0x00000006u, 0x0000008fu, 0xbf051eb8u, 0x0005002cu, 0x0000000du,
    0x00000090u, 0x0000008eu, 0x0000008fu, 0x00040015u, 0x0000009bu, 0x00000020u, 0x00000000u, 0x0004002bu,
    0x0000009bu, 0x0000009cu, 0x00000000u, 0x0004002bu, 0x0000009bu, 0x000000a4u, 0x00000002u, 0x0004002bu,
    0x0000009bu, 0x000000a7u, 0x00000001u, 0x0004002bu, 0x0000002au, 0x000000ceu, 0x0000000bu, 0x0004002bu,
    0x00000006u, 0x000000d5u, 0x3e800000u, 0x0004002bu, 0x00000006u, 0x000000e4u, 0x3fcccccdu, 0x0004002bu,
    0x0000002au, 0x000000f1u, 0x0000000fu, 0x0004002bu, 0x00000006u, 0x00000147u, 0x40000000u, 0x0004002bu,
    0x00000006u, 0x00000179u, 0x3f2e147bu, 0x0004002bu, 0x00000006u, 0x00000180u, 0x3ca3d70au, 0x0004002bu,
    0x00000006u, 0x00000181u, 0x3e0f5c29u, 0x0004002bu, 0x00000006u, 0x0000018au, 0x3e23d70au, 0x0004002bu,
    0x00000006u, 0x0000018bu, 0x3eeb851fu, 0x0004002bu, 0x0000002au, 0x00000190u, 0x00000004u, 0x0004002bu,
    0x0000002au, 0x00000196u, 0x0000000au, 0x0004002bu, 0x00000006u, 0x00000199u, 0x3a83126fu, 0x0004002bu,
    0x00000006u, 0x000001a6u, 0x3eb33333u, 0x0004002bu, 0x0000002au, 0x000001aeu, 0x00000005u, 0x0004002bu,
    0x0000002au, 0x000001b8u, 0x00000009u, 0x0004002bu, 0x00000006u, 0x000001c1u, 0x3da3d70au, 0x0004002bu,
    0x0000002au, 0x000001e9u, 0x00000006u, 0x0004002bu, 0x0000002au, 0x000001ecu, 0x00000008u, 0x0004002bu,
    0x0000002au, 0x000001fau, 0x0000000cu, 0x0004002bu, 0x00000006u, 0x00000204u, 0x40400000u, 0x0004002bu,
    0x00000006u, 0x0000020eu, 0x3f266666u, 0x0004002bu, 0x0000002au, 0x00000212u, 0x00000007u, 0x0004002bu,
    0x00000006u, 0x0000021eu, 0x3e4ccccdu, 0x0004002bu, 0x0000002au, 0x00000223u, 0x00000003u, 0x0004002bu,
    0x00000006u, 0x0000022au, 0x4020a3d7u, 0x0004002bu, 0x00000006u, 0x0000022du, 0x3cf5c28fu, 0x0004002bu,
    0x00000006u, 0x00000232u, 0x401b851fu, 0x0004002bu, 0x00000006u, 0x00000235u, 0x3f170a3du, 0x0004002bu,
    0x00000006u, 0x00000243u, 0x3f0ccccdu, 0x0004002bu, 0x00000006u, 0x0000024bu, 0x3e8f5c29u, 0x0004002bu,
    0x00000006u, 0x0000025bu, 0x3f5c28f6u, 0x0004002bu, 0x00000006u, 0x0000025cu, 0x3f75c28fu, 0x0004002bu,
    0x00000006u, 0x0000025du, 0x3f8f5c29u, 0x0006002cu, 0x00000007u, 0x0000025eu, 0x0000025bu, 0x0000025cu,
    0x0000025du, 0x00040020u, 0x00000272u, 0x00000001u, 0x00000027u, 0x0004003bu, 0x00000272u, 0x00000273u,
    0x00000001u, 0x0004002bu, 0x0000002au, 0x0000027bu, 0x00000011u, 0x0004002bu, 0x00000006u, 0x00000282u,
    0x41300000u, 0x0004002bu, 0x00000006u, 0x00000283u, 0x40900000u, 0x0004002bu, 0x00000006u, 0x00000294u,
    0x3ec28f5cu, 0x0004002bu, 0x00000006u, 0x00000295u, 0x3f1eb852u, 0x0004002bu, 0x00000006u, 0x000002a0u,
    0x3b83126fu, 0x0004002bu, 0x00000006u, 0x000002c2u, 0x3e051eb8u, 0x0004002bu, 0x00000006u, 0x000002c3u,
    0x3db851ecu, 0x0004002bu, 0x00000006u, 0x000002c4u, 0x3eae147bu, 0x0006002cu, 0x00000007u, 0x000002c5u,
    0x000002c2u, 0x000002c3u, 0x000002c4u, 0x0004002bu, 0x00000006u, 0x000002c7u, 0x3d4ccccdu, 0x0004002bu,
    0x00000006u, 0x000002c8u, 0x3f147ae1u, 0x0006002cu, 0x00000007u, 0x000002c9u, 0x000002c7u, 0x00000074u,
    0x000002c8u, 0x0004002bu, 0x00000006u, 0x000002cbu, 0x3ea3d70au, 0x0004002bu, 0x00000006u, 0x000002ccu,
    0x3e75c28fu, 0x0004002bu, 0x00000006u, 0x000002cdu, 0x3f7ae148u, 0x0006002cu, 0x00000007u, 0x000002ceu,
    0x000002cbu, 0x000002ccu, 0x000002cdu, 0x0004002bu, 0x00000006u, 0x000002d4u, 0x3f19999au, 0x0004002bu,
    0x00000006u, 0x000002d9u, 0x3f933333u, 0x0004002bu, 0x00000006u, 0x000002e4u, 0x404ccccdu, 0x0004002bu,
    0x00000006u, 0x000002efu, 0x3d75c28fu, 0x0004002bu, 0x00000006u, 0x000002f2u, 0x3f6147aeu, 0x0004002bu,
    0x00000006u, 0x000002fau, 0x3f400000u, 0x0004002bu, 0x00000006u, 0x00000300u, 0x3f051eb8u, 0x0004002bu,
    0x00000006u, 0x00000307u, 0x3ee66666u, 0x0004002bu, 0x00000006u, 0x0000030cu, 0x3ee147aeu, 0x0004002bu,
    0x00000006u, 0x00000319u, 0x3fa3d70au, 0x0004002bu, 0x00000006u, 0x00000323u, 0x3d23d70au, 0x0006002cu,
    0x00000007u, 0x00000324u, 0x00000323u, 0x0000025bu, 0x00000042u, 0x0004002bu, 0x00000006u, 0x00000326u,
    0x3f0f5c29u, 0x0006002cu, 0x00000007u, 0x00000327u, 0x00000042u, 0x0000018au, 0x00000326u, 0x0004002bu,
    0x00000006u, 0x00000329u, 0x3e99999au, 0x0006002cu, 0x00000007u, 0x0000032au, 0x000002c3u, 0x000002efu,
    0x00000329u, 0x0004002bu, 0x00000006u, 0x00000331u, 0x4019999au, 0x0004002bu, 0x00000006u, 0x00000356u,
    0x3fb0a3d7u, 0x0004002bu, 0x00000006u, 0x0000036au, 0x3f47ae14u, 0x0004002bu, 0x00000006u, 0x0000036du,
    0x3e6147aeu, 0x0004002bu, 0x00000006u, 0x0000037au, 0x3f7851ecu, 0x0004002bu, 0x00000006u, 0x0000037bu,
    0x3f828f5cu, 0x0006002cu, 0x00000007u, 0x0000037cu, 0x0000037au, 0x000002cdu, 0x0000037bu, 0x0004002bu,
    0x00000006u, 0x0000037fu, 0x3df5c28fu, 0x0006002cu, 0x00000007u, 0x00000380u, 0x00000074u, 0x000001c1u,
    0x0000037fu, 0x0004002bu, 0x0000002au, 0x00000392u, 0x0000000du, 0x0004002bu, 0x00000006u, 0x00000399u,
    0x40a66666u, 0x00040018u, 0x0000039cu, 0x0000000du, 0x00000002u, 0x00040020u, 0x0000039du, 0x00000007u,
    0x0000039cu, 0x0004002bu, 0x00000006u, 0x0000039fu, 0x3f64f92bu, 0x0004002bu, 0x00000006u, 0x000003a0u,
    0xbee4f93cu, 0x0005002cu, 0x0000000du, 0x000003a1u, 0x0000039fu, 0x000003a0u, 0x0004002bu, 0x00000006u,
    0x000003a2u, 0x3ee4f93cu, 0x0005002cu, 0x0000000du, 0x000003a3u, 0x000003a2u, 0x0000039fu, 0x0005002cu,
    0x0000039cu, 0x000003a4u, 0x000003a1u, 0x000003a3u, 0x0004002bu, 0x00000006u, 0x000003cau, 0x3fc00000u,
    0x0004002bu, 0x00000006u, 0x000003cfu, 0x3fa8f5c3u, 0x0006002cu, 0x00000007u, 0x000003d1u, 0x000001c1u,
    0x000001c1u, 0x000001c1u, 0x0004002bu, 0x00000006u, 0x000003d8u, 0x3f570a3du, 0x0004002bu, 0x0000002au,
    0x000003e4u, 0x0000000eu, 0x0004002bu, 0x00000006u, 0x000003ebu, 0x40933333u, 0x0004002bu, 0x00000006u,
    0x000003f1u, 0x3f49bb06u, 0x0004002bu, 0x00000006u, 0x000003f5u, 0x3f1d9be5u, 0x0004002bu, 0x00000006u,
    0x00000401u, 0x3ecccccdu, 0x0006002cu, 0x00000007u, 0x0000043eu, 0x00000180u, 0x00000180u, 0x00000180u,
    0x0004002bu, 0x00000006u, 0x00000441u, 0x3e3851ecu, 0x0004002bu, 0x00000006u, 0x00000442u, 0x3eb851ecu,
    0x0006002cu, 0x00000007u, 0x00000443u, 0x0000036du, 0x00000441u, 0x00000442u, 0x0004002bu, 0x00000006u,
    0x00000449u, 0x3f3851ecu, 0x0004002bu, 0x00000006u, 0x0000044du, 0x3fa00000u, 0x0004002bu, 0x00000006u,
    0x0000045au, 0x3de147aeu, 0x0006002cu, 0x00000007u, 0x0000045bu, 0x000002c7u, 0x00000180u, 0x0000045au,
    0x0006002cu, 0x00000007u, 0x0000045cu, 0x00000180u, 0x00000180u, 0x00000323u, 0x00040017u, 0x0000045du,
    0x00000033u, 0x00000003u, 0x0004002bu, 0x00000006u, 0x00000463u, 0x3f70a3d7u, 0x0004002bu, 0x00000006u,
    0x00000471u, 0x400ccccdu, 0x0006002cu, 0x00000007u, 0x00000472u, 0x00000471u, 0x00000471u, 0x00000471u,
    0x00040020u, 0x00000474u, 0x00000003u, 0x00000027u, 0x0004003bu, 0x00000474u, 0x00000475u, 0x00000003u,
    0x00050036u, 0x00000002u, 0x00000004u, 0x00000000u, 0x00000003u, 0x000200f8u, 0x00000005u, 0x0004003bu,
    0x0000000eu, 0x00000041u, 0x00000007u, 0x0004003bu, 0x0000000eu, 0x0000004eu, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000052u, 0x00000007u, 0x0004003bu, 0x0000000eu, 0x00000053u, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x00000064u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000072u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x00000078u, 0x00000007u, 0x0004003bu, 0x0000000eu, 0x00000086u, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x0000008du, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000095u, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x00000099u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x0000009eu, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x000000a2u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000000acu, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x000000b3u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000000b5u, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x000000bbu, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000000bdu, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x000000c4u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000000c6u, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x000000ccu, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000000d4u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000000ebu, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000000f8u, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x00000102u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x00000104u, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x0000010du, 0x00000007u, 0x0004003bu, 0x00000008u, 0x0000010fu, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x00000118u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x0000011au, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x00000122u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000124u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000125u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000128u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000129u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x0000012cu, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x0000012du, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000130u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000131u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000134u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000135u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000138u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000139u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x0000013cu, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x0000013du, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000140u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000141u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000144u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x00000154u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000163u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x0000016cu, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000176u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x0000017fu, 0x00000007u, 0x0004003bu, 0x00000008u, 0x00000182u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x0000019du, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000001a0u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000001ceu, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000001cfu, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000001d2u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x000001dbu, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000001e4u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x000001e8u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000200u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000242u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000244u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000255u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000256u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x0000026du, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x0000026eu, 0x00000007u, 0x0004003bu, 0x0000000eu, 0x00000271u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x00000276u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000281u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x00000288u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x0000028cu, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x0000028fu, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000293u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x00000298u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x0000029eu, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000002a2u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000002aau, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x000002b9u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000002c1u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x000002c6u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000002cau, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000002cfu, 0x00000007u, 0x0004003bu, 0x00000071u, 0x000002deu, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x000002e8u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x000002eeu, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000314u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x00000322u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000325u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x00000328u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x0000032bu, 0x00000007u, 0x0004003bu, 0x00000008u, 0x00000335u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000351u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x0000035fu, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x0000036cu, 0x00000007u, 0x0004003bu, 0x00000008u, 0x00000377u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x0000037eu, 0x00000007u, 0x0004003bu, 0x00000008u, 0x0000038fu, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x00000398u, 0x00000007u, 0x0004003bu, 0x0000039du, 0x0000039eu, 0x00000007u, 0x0004003bu,
    0x0000000eu, 0x000003a5u, 0x00000007u, 0x0004003bu, 0x0000000eu, 0x000003acu, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000003b1u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x000003b4u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000003b7u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x000003bau, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000003c2u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000003cdu, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x000003d6u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x000003eau, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x000003eeu, 0x00000007u, 0x0004003bu, 0x00000071u, 0x000003fau, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x00000400u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000405u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x0000040cu, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000414u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x0000041fu, 0x00000007u, 0x0004003bu, 0x00000071u, 0x00000425u, 0x00000007u, 0x0004003bu,
    0x00000071u, 0x00000429u, 0x00000007u, 0x0004003bu, 0x00000071u, 0x0000042fu, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000437u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x0000043bu, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000456u, 0x00000007u, 0x00050041u, 0x00000043u, 0x00000044u, 0x0000002du, 0x00000032u,
    0x0004003du, 0x00000006u, 0x00000045u, 0x00000044u, 0x0007000cu, 0x00000006u, 0x00000046u, 0x00000001u,
    0x00000028u, 0x00000045u, 0x00000042u, 0x00050088u, 0x00000006u, 0x00000047u, 0x00000042u, 0x00000046u,
    0x00050041u, 0x00000043u, 0x00000049u, 0x0000002du, 0x00000048u, 0x0004003du, 0x00000006u, 0x0000004au,
    0x00000049u, 0x0007000cu, 0x00000006u, 0x0000004bu, 0x00000001u, 0x00000028u, 0x0000004au, 0x00000042u,
    0x00050088u, 0x00000006u, 0x0000004cu, 0x00000042u, 0x0000004bu, 0x00050050u, 0x0000000du, 0x0000004du,
    0x00000047u, 0x0000004cu, 0x0003003eu, 0x00000041u, 0x0000004du, 0x0004003du, 0x0000000du, 0x00000051u,
    0x00000050u, 0x0003003eu, 0x0000004eu, 0x00000051u, 0x0004003du, 0x0000000du, 0x00000054u, 0x0000004eu,
    0x0003003eu, 0x00000053u, 0x00000054u, 0x00050039u, 0x00000007u, 0x00000055u, 0x00000011u, 0x00000053u,
    0x0003003eu, 0x00000052u, 0x00000055u, 0x00050041u, 0x0000002fu, 0x00000057u, 0x0000002du, 0x00000056u,
    0x0004003du, 0x0000002au, 0x00000058u, 0x00000057u, 0x000500adu, 0x00000033u, 0x00000059u, 0x00000058u,
    0x00000032u, 0x000300f7u, 0x0000005bu, 0x00000000u, 0x000400fau, 0x00000059u, 0x0000005au, 0x0000005bu,
    0x000200f8u, 0x0000005au, 0x00050041u, 0x00000043u, 0x0000005du, 0x0000002du, 0x0000005cu, 0x0004003du,
    0x00000006u, 0x0000005eu, 0x0000005du, 0x000500bau, 0x00000033u, 0x00000060u, 0x0000005eu, 0x0000005fu,
    0x000200f9u, 0x0000005bu, 0x000200f8u, 0x0000005bu, 0x000700f5u, 0x00000033u, 0x00000061u, 0x00000059u,
    0x00000005u, 0x00000060u, 0x0000005au, 0x000300f7u, 0x00000063u, 0x00000000u, 0x000400fau, 0x00000061u,
    0x00000062u, 0x00000063u, 0x000200f8u, 0x00000062u, 0x0004003du, 0x0000000du, 0x00000065u, 0x0000004eu,
    0x00050050u, 0x0000000du, 0x00000067u, 0x00000066u, 0x00000066u, 0x00050083u, 0x0000000du, 0x00000068u,
    0x00000065u, 0x00000067u, 0x00050041u, 0x00000043u, 0x00000069u, 0x0000002du, 0x00000032u, 0x0004003du,
    0x00000006u, 0x0000006au, 0x00000069u, 0x00050041u, 0x00000043u, 0x0000006bu, 0x0000002du, 0x00000048u,
    0x0004003du, 0x00000006u, 0x0000006cu, 0x0000006bu, 0x0007000cu, 0x00000006u, 0x0000006du, 0x00000001u,
    0x00000028u, 0x0000006cu, 0x00000042u, 0x00050088u, 0x00000006u, 0x0000006eu, 0x0000006au, 0x0000006du,
    0x00050050u, 0x0000000du, 0x0000006fu, 0x0000006eu, 0x00000042u, 0x00050085u, 0x0000000du, 0x00000070u,
    0x00000068u, 0x0000006fu, 0x0003003eu, 0x00000064u, 0x00000070u, 0x0004003du, 0x0000000du, 0x00000075u,
    0x00000064u, 0x0006000cu, 0x00000006u, 0x00000076u, 0x00000001u, 0x00000042u, 0x00000075u, 0x0008000cu,
    0x00000006u, 0x00000077u, 0x00000001u, 0x00000031u, 0x00000073u, 0x00000074u, 0x00000076u, 0x0003003eu,
    0x00000072u, 0x00000077u, 0x00050041u, 0x00000043u, 0x00000079u, 0x0000002du, 0x0000005cu, 0x0004003du,
    0x00000006u, 0x0000007au, 0x00000079u, 0x0004003du, 0x00000006u, 0x0000007du, 0x00000072u, 0x00050085u,
    0x00000006u, 0x0000007eu, 0x0000007cu, 0x0000007du, 0x00050081u, 0x00000006u, 0x0000007fu, 0x0000007bu,
    0x0000007eu, 0x00050085u, 0x00000006u, 0x00000080u, 0x0000007au, 0x0000007fu, 0x00050041u, 0x00000043u,
    0x00000081u, 0x0000002du, 0x00000048u, 0x0004003du, 0x00000006u, 0x00000082u, 0x00000081u, 0x00050088u,
    0x00000006u, 0x00000084u, 0x00000082u, 0x00000083u, 0x00050085u, 0x00000006u, 0x00000085u, 0x00000080u,
    0x00000084u, 0x0003003eu, 0x00000078u, 0x00000085u, 0x0004003du, 0x0000000du, 0x00000089u, 0x00000041u,
    0x00050085u, 0x0000000du, 0x0000008au, 0x00000088u, 0x00000089u, 0x0004003du, 0x00000006u, 0x0000008bu,
    0x00000078u, 0x0005008eu, 0x0000000du, 0x0000008cu, 0x0000008au, 0x0000008bu, 0x0003003eu, 0x00000086u,
    0x0000008cu, 0x0004003du, 0x0000000du, 0x00000091u, 0x00000041u, 0x00050085u, 0x0000000du, 0x00000092u,
    0x00000090u, 0x00000091u, 0x0004003du, 0x00000006u, 0x00000093u, 0x00000078u, 0x0005008eu, 0x0000000du,
    0x00000094u, 0x00000092u, 0x00000093u, 0x0003003eu, 0x0000008du, 0x00000094u, 0x0004003du, 0x0000000du,
    0x00000096u, 0x0000004eu, 0x0004003du, 0x0000000du, 0x00000097u, 0x00000086u, 0x00050081u, 0x0000000du,
    0x00000098u, 0x00000096u, 0x00000097u, 0x0003003eu, 0x00000099u, 0x00000098u, 0x00050039u, 0x00000007u,
    0x0000009au, 0x00000011u, 0x00000099u, 0x00050051u, 0x00000006u, 0x0000009du, 0x0000009au, 0x00000000u,
    0x0003003eu, 0x00000095u, 0x0000009du, 0x0004003du, 0x0000000du, 0x0000009fu, 0x0000004eu, 0x0004003du,
    0x0000000du, 0x000000a0u, 0x0000008du, 0x00050081u, 0x0000000du, 0x000000a1u, 0x0000009fu, 0x000000a0u,
    0x0003003eu, 0x000000a2u, 0x000000a1u, 0x00050039u, 0x00000007u, 0x000000a3u, 0x00000011u, 0x000000a2u,
    0x00050051u, 0x00000006u, 0x000000a5u, 0x000000a3u, 0x00000002u, 0x0003003eu, 0x0000009eu, 0x000000a5u,
    0x0004003du, 0x00000006u, 0x000000a6u, 0x00000095u, 0x00050041u, 0x00000071u, 0x000000a8u, 0x00000052u,
    0x000000a7u, 0x0004003du, 0x00000006u, 0x000000a9u, 0x000000a8u, 0x0004003du, 0x00000006u, 0x000000aau,
    0x0000009eu, 0x00060050u, 0x00000007u, 0x000000abu, 0x000000a6u, 0x000000a9u, 0x000000aau, 0x0003003eu,
    0x00000052u, 0x000000abu, 0x000200f9u, 0x00000063u, 0x000200f8u, 0x00000063u, 0x0004003du, 0x0000000du,
    0x000000adu, 0x0000004eu, 0x00050041u, 0x00000071u, 0x000000aeu, 0x00000041u, 0x000000a7u, 0x0004003du,
    0x00000006u, 0x000000afu, 0x000000aeu, 0x0004007fu, 0x00000006u, 0x000000b0u, 0x000000afu, 0x00050050u,
    0x0000000du, 0x000000b1u, 0x00000038u, 0x000000b0u, 0x00050081u, 0x0000000du, 0x000000b2u, 0x000000adu,
    0x000000b1u, 0x0003003eu, 0x000000b3u, 0x000000b2u, 0x00050039u, 0x00000007u, 0x000000b4u, 0x00000011u,
    0x000000b3u, 0x0003003eu, 0x000000acu, 0x000000b4u, 0x0004003du, 0x0000000du, 0x000000b6u, 0x0000004eu,
    0x00050041u, 0x00000071u, 0x000000b7u, 0x00000041u, 0x000000a7u, 0x0004003du, 0x00000006u, 0x000000b8u,
    0x000000b7u, 0x00050050u, 0x0000000du, 0x000000b9u, 0x00000038u, 0x000000b8u, 0x00050081u, 0x0000000du,
    0x000000bau, 0x000000b6u, 0x000000b9u, 0x0003003eu, 0x000000bbu, 0x000000bau, 0x00050039u, 0x00000007u,
    0x000000bcu, 0x00000011u, 0x000000bbu, 0x0003003eu, 0x000000b5u, 0x000000bcu, 0x0004003du, 0x0000000du,
    0x000000beu, 0x0000004eu, 0x00050041u, 0x00000071u, 0x000000bfu, 0x00000041u, 0x0000009cu, 0x0004003du,
    0x00000006u, 0x000000c0u, 0x000000bfu, 0x0004007fu, 0x00000006u, 0x000000c1u, 0x000000c0u, 0x00050050u,
    0x0000000du, 0x000000c2u, 0x000000c1u, 0x00000038u, 0x00050081u, 0x0000000du, 0x000000c3u, 0x000000beu,
    0x000000c2u, 0x0003003eu, 0x000000c4u, 0x000000c3u, 0x00050039u, 0x00000007u, 0x000000c5u, 0x00000011u,
    0x000000c4u, 0x0003003eu, 0x000000bdu, 0x000000c5u, 0x0004003du, 0x0000000du, 0x000000c7u, 0x0000004eu,
    0x00050041u, 0x00000071u, 0x000000c8u, 0x00000041u, 0x0000009cu, 0x0004003du, 0x00000006u, 0x000000c9u,
    0x000000c8u, 0x00050050u, 0x0000000du, 0x000000cau, 0x000000c9u, 0x00000038u, 0x00050081u, 0x0000000du,
    0x000000cbu, 0x000000c7u, 0x000000cau, 0x0003003eu, 0x000000ccu, 0x000000cbu, 0x00050039u, 0x00000007u,
    0x000000cdu, 0x00000011u, 0x000000ccu, 0x0003003eu, 0x000000c6u, 0x000000cdu, 0x00050041u, 0x00000043u,
    0x000000cfu, 0x0000002du, 0x000000ceu, 0x0004003du, 0x00000006u, 0x000000d0u, 0x000000cfu, 0x000500bau,
    0x00000033u, 0x000000d1u, 0x000000d0u, 0x0000005fu, 0x000300f7u, 0x000000d3u, 0x00000000u, 0x000400fau,
    0x000000d1u, 0x000000d2u, 0x000000d3u, 0x000200f8u, 0x000000d2u, 0x0004003du, 0x00000007u, 0x000000d6u,
    0x000000acu, 0x0004003du, 0x00000007u, 0x000000d7u, 0x000000b5u, 0x00050081u, 0x00000007u, 0x000000d8u,
    0x000000d6u, 0x000000d7u, 0x0004003du, 0x00000007u, 0x000000d9u, 0x000000bdu, 0x00050081u, 0x00000007u,
    0x000000dau, 0x000000d8u, 0x000000d9u, 0x0004003du, 0x00000007u, 0x000000dbu, 0x000000c6u, 0x00050081u,
    0x00000007u, 0x000000dcu, 0x000000dau, 0x000000dbu, 0x0005008eu, 0x00000007u, 0x000000ddu, 0x000000dcu,
    0x000000d5u, 0x0003003eu, 0x000000d4u, 0x000000ddu, 0x0004003du, 0x00000007u, 0x000000deu, 0x00000052u,
    0x0004003du, 0x00000007u, 0x000000dfu, 0x00000052u, 0x0004003du, 0x00000007u, 0x000000e0u, 0x000000d4u,
    0x00050083u, 0x00000007u, 0x000000e1u, 0x000000dfu, 0x000000e0u, 0x00050041u, 0x00000043u, 0x000000e2u,
    0x0000002du, 0x000000ceu, 0x0004003du, 0x00000006u, 0x000000e3u, 0x000000e2u, 0x00050085u, 0x00000006u,
    0x000000e5u, 0x000000e3u, 0x000000e4u, 0x0005008eu, 0x00000007u, 0x000000e6u, 0x000000e1u, 0x000000e5u,
    0x00050081u, 0x00000007u, 0x000000e7u, 0x000000deu, 0x000000e6u, 0x00060050u, 0x00000007u, 0x000000e8u,
    0x00000038u, 0x00000038u, 0x00000038u, 0x00060050u, 0x00000007u, 0x000000e9u, 0x00000042u, 0x00000042u,
    0x00000042u, 0x0008000cu, 0x00000007u, 0x000000eau, 0x00000001u, 0x0000002bu, 0x000000e7u, 0x000000e8u,
    0x000000e9u, 0x0003003eu, 0x00000052u, 0x000000eau, 0x000200f9u, 0x000000d3u, 0x000200f8u, 0x000000d3u,
    0x0003003eu, 0x000000ebu, 0x00000038u, 0x00050041u, 0x0000002fu, 0x000000ecu, 0x0000002du, 0x00000056u,
    0x0004003du, 0x0000002au, 0x000000edu, 0x000000ecu, 0x000500adu, 0x00000033u, 0x000000eeu, 0x000000edu,
    0x00000032u, 0x000300f7u, 0x000000f0u, 0x00000000u, 0x000400fau, 0x000000eeu, 0x000000efu, 0x000000f0u,
    0x000200f8u, 0x000000efu, 0x00050041u, 0x00000043u, 0x000000f2u, 0x0000002du, 0x000000f1u, 0x0004003du,
    0x00000006u, 0x000000f3u, 0x000000f2u, 0x000500bau, 0x00000033u, 0x000000f4u, 0x000000f3u, 0x0000005fu,
    0x000200f9u, 0x000000f0u, 0x000200f8u, 0x000000f0u, 0x000700f5u, 0x00000033u, 0x000000f5u, 0x000000eeu,
    0x000000d3u, 0x000000f4u, 0x000000efu, 0x000300f7u, 0x000000f7u, 0x00000000u, 0x000400fau, 0x000000f5u,
    0x000000f6u, 0x000000f7u, 0x000200f8u, 0x000000f6u, 0x0004003du, 0x0000000du, 0x000000f9u, 0x0000004eu,
    0x00050041u, 0x00000071u, 0x000000fau, 0x00000041u, 0x0000009cu, 0x0004003du, 0x00000006u, 0x000000fbu,
    0x000000fau, 0x0004007fu, 0x00000006u, 0x000000fcu, 0x000000fbu, 0x00050041u, 0x00000071u, 0x000000fdu,
    0x00000041u, 0x000000a7u, 0x0004003du, 0x00000006u, 0x000000feu, 0x000000fdu, 0x0004007fu, 0x00000006u,
    0x000000ffu, 0x000000feu, 0x00050050u, 0x0000000du, 0x00000100u, 0x000000fcu, 0x000000ffu, 0x00050081u,
    0x0000000du, 0x00000101u, 0x000000f9u, 0x00000100u, 0x0003003eu, 0x00000102u, 0x00000101u, 0x00050039u,
    0x00000007u, 0x00000103u, 0x00000011u, 0x00000102u, 0x0003003eu, 0x000000f8u, 0x00000103u, 0x0004003du,
    0x0000000du, 0x00000105u, 0x0000004eu, 0x00050041u, 0x00000071u, 0x00000106u, 0x00000041u, 0x0000009cu,
    0x0004003du, 0x00000006u, 0x00000107u, 0x00000106u, 0x00050041u, 0x00000071u, 0x00000108u, 0x00000041u,
    0x000000a7u, 0x0004003du, 0x00000006u, 0x00000109u, 0x00000108u, 0x0004007fu, 0x00000006u, 0x0000010au,
    0x00000109u, 0x00050050u, 0x0000000du, 0x0000010bu, 0x00000107u, 0x0000010au, 0x00050081u, 0x0000000du,
    0x0000010cu, 0x00000105u, 0x0000010bu, 0x0003003eu, 0x0000010du, 0x0000010cu, 0x00050039u, 0x00000007u,
    0x0000010eu, 0x00000011u, 0x0000010du, 0x0003003eu, 0x00000104u, 0x0000010eu, 0x0004003du, 0x0000000du,
    0x00000110u, 0x0000004eu, 0x00050041u, 0x00000071u, 0x00000111u, 0x00000041u, 0x0000009cu, 0x0004003du,
    0x00000006u, 0x00000112u, 0x00000111u, 0x0004007fu, 0x00000006u, 0x00000113u, 0x00000112u, 0x00050041u,
    0x00000071u, 0x00000114u, 0x00000041u, 0x000000a7u, 0x0004003du, 0x00000006u, 0x00000115u, 0x00000114u,
    0x00050050u, 0x0000000du, 0x00000116u, 0x00000113u, 0x00000115u, 0x00050081u, 0x0000000du, 0x00000117u,
    0x00000110u, 0x00000116u, 0x0003003eu, 0x00000118u, 0x00000117u, 0x00050039u, 0x00000007u, 0x00000119u,
    0x00000011u, 0x00000118u, 0x0003003eu, 0x0000010fu, 0x00000119u, 0x0004003du, 0x0000000du, 0x0000011bu,
    0x0000004eu, 0x00050041u, 0x00000071u, 0x0000011cu, 0x00000041u, 0x0000009cu, 0x0004003du, 0x00000006u,
    0x0000011du, 0x0000011cu, 0x00050041u, 0x00000071u, 0x0000011eu, 0x00000041u, 0x000000a7u, 0x0004003du,
    0x00000006u, 0x0000011fu, 0x0000011eu, 0x00050050u, 0x0000000du, 0x00000120u, 0x0000011du, 0x0000011fu,
    0x00050081u, 0x0000000du, 0x00000121u, 0x0000011bu, 0x00000120u, 0x0003003eu, 0x00000122u, 0x00000121u,
    0x00050039u, 0x00000007u, 0x00000123u, 0x00000011u, 0x00000122u, 0x0003003eu, 0x0000011au, 0x00000123u,
    0x0004003du, 0x00000007u, 0x00000126u, 0x000000f8u, 0x0003003eu, 0x00000125u, 0x00000126u, 0x00050039u,
    0x00000006u, 0x00000127u, 0x0000000bu, 0x00000125u, 0x0003003eu, 0x00000124u, 0x00000127u, 0x0004003du,
    0x00000007u, 0x0000012au, 0x000000acu, 0x0003003eu, 0x00000129u, 0x0000012au, 0x00050039u, 0x00000006u,
    0x0000012bu, 0x0000000bu, 0x00000129u, 0x0003003eu, 0x00000128u, 0x0000012bu, 0x0004003du, 0x00000007u,
    0x0000012eu, 0x00000104u, 0x0003003eu, 0x0000012du, 0x0000012eu, 0x00050039u, 0x00000006u, 0x0000012fu,
    0x0000000bu, 0x0000012du, 0x0003003eu, 0x0000012cu, 0x0000012fu, 0x0004003du, 0x00000007u, 0x00000132u,
    0x000000bdu, 0x0003003eu, 0x00000131u, 0x00000132u, 0x00050039u, 0x00000006u, 0x00000133u, 0x0000000bu,
    0x00000131u, 0x0003003eu, 0x00000130u, 0x00000133u, 0x0004003du, 0x00000007u, 0x00000136u, 0x000000c6u,
    0x0003003eu, 0x00000135u, 0x00000136u, 0x00050039u, 0x00000006u, 0x00000137u, 0x0000000bu, 0x00000135u,
    0x0003003eu, 0x00000134u, 0x00000137u, 0x0004003du, 0x00000007u, 0x0000013au, 0x0000010fu, 0x0003003eu,
    0x00000139u, 0x0000013au, 0x00050039u, 0x00000006u, 0x0000013bu, 0x0000000bu, 0x00000139u, 0x0003003eu,
    0x00000138u, 0x0000013bu, 0x0004003du, 0x00000007u, 0x0000013eu, 0x000000b5u, 0x0003003eu, 0x0000013du,
    0x0000013eu, 0x00050039u, 0x00000006u, 0x0000013fu, 0x0000000bu, 0x0000013du, 0x0003003eu, 0x0000013cu,
    0x0000013fu, 0x0004003du, 0x00000007u, 0x00000142u, 0x0000011au, 0x0003003eu, 0x00000141u, 0x00000142u,
    0x00050039u, 0x00000006u, 0x00000143u, 0x0000000bu, 0x00000141u, 0x0003003eu, 0x00000140u, 0x00000143u,
    0x0004003du, 0x00000006u, 0x00000145u, 0x00000124u, 0x0004007fu, 0x00000006u, 0x00000146u, 0x00000145u,
    0x0004003du, 0x00000006u, 0x00000148u, 0x00000130u, 0x00050085u, 0x00000006u, 0x00000149u, 0x00000147u,
    0x00000148u, 0x00050083u, 0x00000006u, 0x0000014au, 0x00000146u, 0x00000149u, 0x0004003du, 0x00000006u,
    0x0000014bu, 0x00000138u, 0x00050083u, 0x00000006u, 0x0000014cu, 0x0000014au, 0x0000014bu, 0x0004003du,
    0x00000006u, 0x0000014du, 0x0000012cu, 0x00050081u, 0x00000006u, 0x0000014eu, 0x0000014cu, 0x0000014du,
    0x0004003du, 0x00000006u, 0x0000014fu, 0x00000134u, 0x00050085u, 0x00000006u, 0x00000150u, 0x00000147u,
    0x0000014fu, 0x00050081u, 0x00000006u, 0x00000151u, 0x0000014eu, 0x00000150u, 0x0004003du, 0x00000006u,
    0x00000152u, 0x00000140u, 0x00050081u, 0x00000006u, 0x00000153u, 0x00000151u, 0x00000152u, 0x0003003eu,
    0x00000144u, 0x00000153u, 0x0004003du, 0x00000006u, 0x00000155u, 0x00000124u, 0x0004007fu, 0x00000006u,
    0x00000156u, 0x00000155u, 0x0004003du, 0x00000006u, 0x00000157u, 0x00000128u, 0x00050085u, 0x00000006u,
    0x00000158u, 0x00000147u, 0x00000157u, 0x00050083u, 0x00000006u, 0x00000159u, 0x00000156u, 0x00000158u,
    0x0004003du, 0x00000006u, 0x0000015au, 0x0000012cu, 0x00050083u, 0x00000006u, 0x0000015bu, 0x00000159u,
    0x0000015au, 0x0004003du, 0x00000006u, 0x0000015cu, 0x00000138u, 0x00050081u, 0x00000006u, 0x0000015du,
    0x0000015bu, 0x0000015cu, 0x0004003du, 0x00000006u, 0x0000015eu, 0x0000013cu, 0x00050085u, 0x00000006u,
    0x0000015fu, 0x00000147u, 0x0000015eu, 0x00050081u, 0x00000006u, 0x00000160u, 0x0000015du, 0x0000015fu,
    0x0004003du, 0x00000006u, 0x00000161u, 0x00000140u, 0x00050081u, 0x00000006u, 0x00000162u, 0x00000160u,
    0x00000161u, 0x0003003eu, 0x00000154u, 0x00000162u, 0x0004003du, 0x00000006u, 0x00000164u, 0x00000144u,
    0x0004003du, 0x00000006u, 0x00000165u, 0x00000144u, 0x00050085u, 0x00000006u, 0x00000166u, 0x00000164u,
    0x00000165u, 0x0004003du, 0x00000006u, 0x00000167u, 0x00000154u, 0x0004003du, 0x00000006u, 0x00000168u,
    0x00000154u, 0x00050085u, 0x00000006u, 0x00000169u, 0x00000167u, 0x00000168u, 0x00050081u, 0x00000006u,
    0x0000016au, 0x00000166u, 0x00000169u, 0x0006000cu, 0x00000006u, 0x0000016bu, 0x00000001u, 0x0000001fu,
    0x0000016au, 0x0003003eu, 0x00000163u, 0x0000016bu, 0x0004003du, 0x00000007u, 0x0000016du, 0x000000c6u,
    0x0004003du, 0x00000007u, 0x0000016eu, 0x000000bdu, 0x00050083u, 0x00000007u, 0x0000016fu, 0x0000016du,
    0x0000016eu, 0x0006000cu, 0x00000006u, 0x00000170u, 0x00000001u, 0x00000042u, 0x0000016fu, 0x0004003du,
    0x00000007u, 0x00000171u, 0x000000b5u, 0x0004003du, 0x00000007u, 0x00000172u, 0x000000acu, 0x00050083u,
    0x00000007u, 0x00000173u, 0x00000171u, 0x00000172u, 0x0006000cu, 0x00000006u, 0x00000174u, 0x00000001u,
    0x00000042u, 0x00000173u, 0x00050081u, 0x00000006u, 0x00000175u, 0x00000170u, 0x00000174u, 0x0003003eu,
    0x0000016cu, 0x00000175u, 0x0004003du, 0x00000006u, 0x00000177u, 0x00000163u, 0x0004003du, 0x00000006u,
    0x00000178u, 0x0000016cu, 0x00050085u, 0x00000006u, 0x0000017au, 0x00000178u, 0x00000179u, 0x0007000cu,
    0x00000006u, 0x0000017bu, 0x00000001u, 0x00000028u, 0x00000177u, 0x0000017au, 0x00050041u, 0x00000043u,
    0x0000017cu, 0x0000002du, 0x000000f1u, 0x0004003du, 0x00000006u, 0x0000017du, 0x0000017cu, 0x00050085u,
    0x00000006u, 0x0000017eu, 0x0000017bu, 0x0000017du, 0x0003003eu, 0x00000176u, 0x0000017eu, 0x0004003du,
    0x00000007u, 0x00000183u, 0x00000052u, 0x0003003eu, 0x00000182u, 0x00000183u, 0x00050039u, 0x00000006u,
    0x00000184u, 0x0000000bu, 0x00000182u, 0x0004003du, 0x00000006u, 0x00000185u, 0x00000128u, 0x0004003du,
    0x00000006u, 0x00000186u, 0x0000013cu, 0x0007000cu, 0x00000006u, 0x00000187u, 0x00000001u, 0x00000028u,
    0x00000185u, 0x00000186u, 0x0007000cu, 0x00000006u, 0x00000188u, 0x00000001u, 0x00000028u, 0x00000184u,
    0x00000187u, 0x0008000cu, 0x00000006u, 0x00000189u, 0x00000001u, 0x00000031u, 0x00000180u, 0x00000181u,
    0x00000188u, 0x0003003eu, 0x0000017fu, 0x00000189u, 0x0004003du, 0x00000006u, 0x0000018cu, 0x00000176u,
    0x0008000cu, 0x00000006u, 0x0000018du, 0x00000001u, 0x00000031u, 0x0000018au, 0x0000018bu, 0x0000018cu,
    0x0004003du, 0x00000006u, 0x0000018eu, 0x0000017fu, 0x00050085u, 0x00000006u, 0x0000018fu, 0x0000018du,
    0x0000018eu, 0x0003003eu, 0x000000ebu, 0x0000018fu, 0x000200f9u, 0x000000f7u, 0x000200f8u, 0x000000f7u,
    0x00050041u, 0x00000043u, 0x00000191u, 0x0000002du, 0x00000190u, 0x0004003du, 0x00000006u, 0x00000192u,
    0x00000191u, 0x00060050u, 0x00000007u, 0x00000193u, 0x00000192u, 0x00000192u, 0x00000192u, 0x0004003du,
    0x00000007u, 0x00000194u, 0x00000052u, 0x00050081u, 0x00000007u, 0x00000195u, 0x00000194u, 0x00000193u,
    0x0003003eu, 0x00000052u, 0x00000195u, 0x00050041u, 0x00000043u, 0x00000197u, 0x0000002du, 0x00000196u,
    0x0004003du, 0x00000006u, 0x00000198u, 0x00000197u, 0x000500bau, 0x00000033u, 0x0000019au, 0x00000198u,
    0x00000199u, 0x000300f7u, 0x0000019cu, 0x00000000u, 0x000400fau, 0x0000019au, 0x0000019bu, 0x0000019cu,
    0x000200f8u, 0x0000019bu, 0x00050041u, 0x00000043u, 0x0000019eu, 0x0000002du, 0x00000196u, 0x0004003du,
    0x00000006u, 0x0000019fu, 0x0000019eu, 0x0004003du, 0x00000007u, 0x000001a1u, 0x00000052u, 0x0003003eu,
    0x000001a0u, 0x000001a1u, 0x00050039u, 0x00000006u, 0x000001a2u, 0x0000000bu, 0x000001a0u, 0x00050083u,
    0x00000006u, 0x000001a3u, 0x00000042u, 0x000001a2u, 0x00050085u, 0x00000006u, 0x000001a4u, 0x0000019fu,
    0x000001a3u, 0x0003003eu, 0x0000019du, 0x000001a4u, 0x0004003du, 0x00000006u, 0x000001a5u, 0x0000019du,
    0x00050085u, 0x00000006u, 0x000001a7u, 0x000001a5u, 0x000001a6u, 0x00060050u, 0x00000007u, 0x000001a8u,
    0x000001a7u, 0x000001a7u, 0x000001a7u, 0x0004003du, 0x00000007u, 0x000001a9u, 0x00000052u, 0x00050081u,
    0x00000007u, 0x000001aau, 0x000001a9u, 0x000001a8u, 0x0003003eu, 0x00000052u, 0x000001aau, 0x000200f9u,
    0x0000019cu, 0x000200f8u, 0x0000019cu, 0x0004003du, 0x00000007u, 0x000001abu, 0x00000052u, 0x00060050u,
    0x00000007u, 0x000001acu, 0x00000066u, 0x00000066u, 0x00000066u, 0x00050083u, 0x00000007u, 0x000001adu,
    0x000001abu, 0x000001acu, 0x00050041u, 0x00000043u, 0x000001afu, 0x0000002du, 0x000001aeu, 0x0004003du,
    0x00000006u, 0x000001b0u, 0x000001afu, 0x0005008eu, 0x00000007u, 0x000001b1u, 0x000001adu, 0x000001b0u,
    0x00060050u, 0x00000007u, 0x000001b2u, 0x00000066u, 0x00000066u, 0x00000066u, 0x00050081u, 0x00000007u,
    0x000001b3u, 0x000001b1u, 0x000001b2u, 0x0003003eu, 0x00000052u, 0x000001b3u, 0x0004003du, 0x00000007u,
    0x000001b4u, 0x00000052u, 0x00060050u, 0x00000007u, 0x000001b5u, 0x00000038u, 0x00000038u, 0x00000038u,
    0x00060050u, 0x00000007u, 0x000001b6u, 0x00000042u, 0x00000042u, 0x00000042u, 0x0008000cu, 0x00000007u,
    0x000001b7u, 0x00000001u, 0x0000002bu, 0x000001b4u, 0x000001b5u, 0x000001b6u, 0x0003003eu, 0x00000052u,
    0x000001b7u, 0x00050041u, 0x00000043u, 0x000001b9u, 0x0000002du, 0x000001b8u, 0x0004003du, 0x00000006u,
    0x000001bau, 0x000001b9u, 0x0006000cu, 0x00000006u, 0x000001bbu, 0x00000001u, 0x00000004u, 0x000001bau,
    0x000500bau, 0x00000033u, 0x000001bcu, 0x000001bbu, 0x00000199u, 0x000300f7u, 0x000001beu, 0x00000000u,
    0x000400fau, 0x000001bcu, 0x000001bdu, 0x000001beu, 0x000200f8u, 0x000001bdu, 0x00050041u, 0x00000043u,
    0x000001bfu, 0x0000002du, 0x000001b8u, 0x0004003du, 0x00000006u, 0x000001c0u, 0x000001bfu, 0x00050085u,
    0x00000006u, 0x000001c2u, 0x000001c0u, 0x000001c1u, 0x00050041u, 0x00000071u, 0x000001c3u, 0x00000052u,
    0x0000009cu, 0x0004003du, 0x00000006u, 0x000001c4u, 0x000001c3u, 0x00050081u, 0x00000006u, 0x000001c5u,
    0x000001c4u, 0x000001c2u, 0x00050041u, 0x00000071u, 0x000001c6u, 0x00000052u, 0x0000009cu, 0x0003003eu,
    0x000001c6u, 0x000001c5u, 0x00050041u, 0x00000043u, 0x000001c7u, 0x0000002du, 0x000001b8u, 0x0004003du,
    0x00000006u, 0x000001c8u, 0x000001c7u, 0x00050085u, 0x00000006u, 0x000001c9u, 0x000001c8u, 0x000001c1u,
    0x00050041u, 0x00000071u, 0x000001cau, 0x00000052u, 0x000000a4u, 0x0004003du, 0x00000006u, 0x000001cbu,
    0x000001cau, 0x00050083u, 0x00000006u, 0x000001ccu, 0x000001cbu, 0x000001c9u, 0x00050041u, 0x00000071u,
    0x000001cdu, 0x00000052u, 0x000000a4u, 0x0003003eu, 0x000001cdu, 0x000001ccu, 0x000200f9u, 0x000001beu,
    0x000200f8u, 0x000001beu, 0x0004003du, 0x00000007u, 0x000001d0u, 0x00000052u, 0x0003003eu, 0x000001cfu,
    0x000001d0u, 0x00050039u, 0x00000006u, 0x000001d1u, 0x0000000bu, 0x000001cfu, 0x0003003eu, 0x000001ceu,
    0x000001d1u, 0x00050041u, 0x00000071u, 0x000001d3u, 0x00000052u, 0x0000009cu, 0x0004003du, 0x00000006u,
    0x000001d4u, 0x000001d3u, 0x00050041u, 0x00000071u, 0x000001d5u, 0x00000052u, 0x000000a7u, 0x0004003du,
    0x00000006u, 0x000001d6u, 0x000001d5u, 0x00050041u, 0x00000071u, 0x000001d7u, 0x00000052u, 0x000000a4u,
    0x0004003du, 0x00000006u, 0x000001d8u, 0x000001d7u, 0x0007000cu, 0x00000006u, 0x000001d9u, 0x00000001u,
    0x00000028u, 0x000001d6u, 0x000001d8u, 0x0007000cu, 0x00000006u, 0x000001dau, 0x00000001u, 0x00000028u,
    0x000001d4u, 0x000001d9u, 0x0003003eu, 0x000001d2u, 0x000001dau, 0x00050041u, 0x00000071u, 0x000001dcu,
    0x00000052u, 0x0000009cu, 0x0004003du, 0x00000006u, 0x000001ddu, 0x000001dcu, 0x00050041u, 0x00000071u,
    0x000001deu, 0x00000052u, 0x000000a7u, 0x0004003du, 0x00000006u, 0x000001dfu, 0x000001deu, 0x00050041u,
    0x00000071u, 0x000001e0u, 0x00000052u, 0x000000a4u, 0x0004003du, 0x00000006u, 0x000001e1u, 0x000001e0u,
    0x0007000cu, 0x00000006u, 0x000001e2u, 0x00000001u, 0x00000025u, 0x000001dfu, 0x000001e1u, 0x0007000cu,
    0x00000006u, 0x000001e3u, 0x00000001u, 0x00000025u, 0x000001ddu, 0x000001e2u, 0x0003003eu, 0x000001dbu,
    0x000001e3u, 0x0004003du, 0x00000006u, 0x000001e5u, 0x000001d2u, 0x0004003du, 0x00000006u, 0x000001e6u,
    0x000001dbu, 0x00050083u, 0x00000006u, 0x000001e7u, 0x000001e5u, 0x000001e6u, 0x0003003eu, 0x000001e4u,
    0x000001e7u, 0x00050041u, 0x00000043u, 0x000001eau, 0x0000002du, 0x000001e9u, 0x0004003du, 0x00000006u,
    0x000001ebu, 0x000001eau, 0x00050041u, 0x00000043u, 0x000001edu, 0x0000002du, 0x000001ecu, 0x0004003du,
    0x00000006u, 0x000001eeu, 0x000001edu, 0x0004003du, 0x00000006u, 0x000001efu, 0x000001e4u, 0x00050083u,
    0x00000006u, 0x000001f0u, 0x00000042u, 0x000001efu, 0x00050085u, 0x00000006u, 0x000001f1u, 0x000001eeu,
    0x000001f0u, 0x00050081u, 0x00000006u, 0x000001f2u, 0x000001ebu, 0x000001f1u, 0x0003003eu, 0x000001e8u,
    0x000001f2u, 0x0004003du, 0x00000006u, 0x000001f3u, 0x000001ceu, 0x00060050u, 0x00000007u, 0x000001f4u,
    0x000001f3u, 0x000001f3u, 0x000001f3u, 0x0004003du, 0x00000007u, 0x000001f5u, 0x00000052u, 0x0004003du,
    0x00000006u, 0x000001f6u, 0x000001e8u, 0x0007000cu, 0x00000006u, 0x000001f7u, 0x00000001u, 0x00000028u,
    0x000001f6u, 0x00000038u, 0x00060050u, 0x00000007u, 0x000001f8u, 0x000001f7u, 0x000001f7u, 0x000001f7u,
    0x0008000cu, 0x00000007u, 0x000001f9u, 0x00000001u, 0x0000002eu, 0x000001f4u, 0x000001f5u, 0x000001f8u,
    0x0003003eu, 0x00000052u, 0x000001f9u, 0x00050041u, 0x00000043u, 0x000001fbu, 0x0000002du, 0x000001fau,
    0x0004003du, 0x00000006u, 0x000001fcu, 0x000001fbu, 0x000500bau, 0x00000033u, 0x000001fdu, 0x000001fcu,
    0x0000005fu, 0x000300f7u, 0x000001ffu, 0x00000000u, 0x000400fau, 0x000001fdu, 0x000001feu, 0x000001ffu,
    0x000200f8u, 0x000001feu, 0x0004003du, 0x00000007u, 0x00000201u, 0x00000052u, 0x0004003du, 0x00000007u,
    0x00000202u, 0x00000052u, 0x00050085u, 0x00000007u, 0x00000203u, 0x00000201u, 0x00000202u, 0x0004003du,
    0x00000007u, 0x00000205u, 0x00000052u, 0x0005008eu, 0x00000007u, 0x00000206u, 0x00000205u, 0x00000147u,
    0x00060050u, 0x00000007u, 0x00000207u, 0x00000204u, 0x00000204u, 0x00000204u, 0x00050083u, 0x00000007u,
    0x00000208u, 0x00000207u, 0x00000206u, 0x00050085u, 0x00000007u, 0x00000209u, 0x00000203u, 0x00000208u,
    0x0003003eu, 0x00000200u, 0x00000209u, 0x0004003du, 0x00000007u, 0x0000020au, 0x00000052u, 0x0004003du,
    0x00000007u, 0x0000020bu, 0x00000200u, 0x00050041u, 0x00000043u, 0x0000020cu, 0x0000002du, 0x000001fau,
    0x0004003du, 0x00000006u, 0x0000020du, 0x0000020cu, 0x00050085u, 0x00000006u, 0x0000020fu, 0x0000020du,
    0x0000020eu, 0x00060050u, 0x00000007u, 0x00000210u, 0x0000020fu, 0x0000020fu, 0x0000020fu, 0x0008000cu,
    0x00000007u, 0x00000211u, 0x00000001u, 0x0000002eu, 0x0000020au, 0x0000020bu, 0x00000210u, 0x0003003eu,
    0x00000052u, 0x00000211u, 0x000200f9u, 0x000001ffu, 0x000200f8u, 0x000001ffu, 0x00050041u, 0x00000043u,
    0x00000213u, 0x0000002du, 0x00000212u, 0x0004003du, 0x00000006u, 0x00000214u, 0x00000213u, 0x00050083u,
    0x00000006u, 0x00000215u, 0x00000214u, 0x00000042u, 0x0006000cu, 0x00000006u, 0x00000216u, 0x00000001u,
    0x00000004u, 0x00000215u, 0x000500bau, 0x00000033u, 0x00000217u, 0x00000216u, 0x0000005fu, 0x000300f7u,
    0x00000219u, 0x00000000u, 0x000400fau, 0x00000217u, 0x00000218u, 0x00000219u, 0x000200f8u, 0x00000218u,
    0x0004003du, 0x00000007u, 0x0000021au, 0x00000052u, 0x0007000cu, 0x00000007u, 0x0000021bu, 0x00000001u,
    0x00000028u, 0x0000021au, 0x00000039u, 0x00050041u, 0x00000043u, 0x0000021cu, 0x0000002du, 0x00000212u,
    0x0004003du, 0x00000006u, 0x0000021du, 0x0000021cu, 0x0007000cu, 0x00000006u, 0x0000021fu, 0x00000001u,
    0x00000028u, 0x0000021du, 0x0000021eu, 0x00050088u, 0x00000006u, 0x00000220u, 0x00000042u, 0x0000021fu,
    0x00060050u, 0x00000007u, 0x00000221u, 0x00000220u, 0x00000220u, 0x00000220u, 0x0007000cu, 0x00000007u,
    0x00000222u, 0x00000001u, 0x0000001au, 0x0000021bu, 0x00000221u, 0x0003003eu, 0x00000052u, 0x00000222u,
    0x000200f9u, 0x00000219u, 0x000200f8u, 0x00000219u, 0x00050041u, 0x0000002fu, 0x00000224u, 0x0000002du,
    0x00000223u, 0x0004003du, 0x0000002au, 0x00000225u, 0x00000224u, 0x000500aau, 0x00000033u, 0x00000226u,
    0x00000225u, 0x00000048u, 0x000300f7u, 0x00000228u, 0x00000000u, 0x000400fau, 0x00000226u, 0x00000227u,
    0x0000023cu, 0x000200f8u, 0x00000227u, 0x0004003du, 0x00000007u, 0x00000229u, 0x00000052u, 0x0004003du,
    0x00000007u, 0x0000022bu, 0x00000052u, 0x0005008eu, 0x00000007u, 0x0000022cu, 0x0000022bu, 0x0000022au,
    0x00060050u, 0x00000007u, 0x0000022eu, 0x0000022du, 0x0000022du, 0x0000022du, 0x00050081u, 0x00000007u,
    0x0000022fu, 0x0000022cu, 0x0000022eu, 0x00050085u, 0x00000007u, 0x00000230u, 0x00000229u, 0x0000022fu,
    0x0004003du, 0x00000007u, 0x00000231u, 0x00000052u, 0x0004003du, 0x00000007u, 0x00000233u, 0x00000052u,
    0x0005008eu, 0x00000007u, 0x00000234u, 0x00000233u, 0x00000232u, 0x00060050u, 0x00000007u, 0x00000236u,
    0x00000235u, 0x00000235u, 0x00000235u, 0x00050081u, 0x00000007u, 0x00000237u, 0x00000234u, 0x00000236u,
    0x00050085u, 0x00000007u, 0x00000238u, 0x00000231u, 0x00000237u, 0x00060050u, 0x00000007u, 0x00000239u,
    0x00000181u, 0x00000181u, 0x00000181u, 0x00050081u, 0x00000007u, 0x0000023au, 0x00000238u, 0x00000239u,
    0x00050088u, 0x00000007u, 0x0000023bu, 0x00000230u, 0x0000023au, 0x0003003eu, 0x00000052u, 0x0000023bu,
    0x000200f9u, 0x00000228u, 0x000200f8u, 0x0000023cu, 0x00050041u, 0x0000002fu, 0x0000023du, 0x0000002du,
    0x00000223u, 0x0004003du, 0x0000002au, 0x0000023eu, 0x0000023du, 0x000500aau, 0x00000033u, 0x0000023fu,
    0x0000023eu, 0x00000056u, 0x000300f7u, 0x00000241u, 0x00000000u, 0x000400fau, 0x0000023fu, 0x00000240u,
    0x0000024fu, 0x000200f8u, 0x00000240u, 0x0004003du, 0x00000007u, 0x00000245u, 0x00000052u, 0x0003003eu,
    0x00000244u, 0x00000245u, 0x00050039u, 0x00000006u, 0x00000246u, 0x0000000bu, 0x00000244u, 0x0008000cu,
    0x00000006u, 0x00000247u, 0x00000001u, 0x00000031u, 0x00000243u, 0x00000042u, 0x00000246u, 0x0003003eu,
    0x00000242u, 0x00000247u, 0x0004003du, 0x00000007u, 0x00000248u, 0x00000052u, 0x0004003du, 0x00000006u,
    0x00000249u, 0x00000242u, 0x0005008eu, 0x00000007u, 0x0000024au, 0x00000248u, 0x00000249u, 0x0005008eu,
    0x00000007u, 0x0000024cu, 0x0000024au, 0x0000024bu, 0x0004003du, 0x00000007u, 0x0000024du, 0x00000052u,
    0x00050081u, 0x00000007u, 0x0000024eu, 0x0000024du, 0x0000024cu, 0x0003003eu, 0x00000052u, 0x0000024eu,
    0x000200f9u, 0x00000241u, 0x000200f8u, 0x0000024fu, 0x00050041u, 0x0000002fu, 0x00000250u, 0x0000002du,
    0x00000223u, 0x0004003du, 0x0000002au, 0x00000251u, 0x00000250u, 0x000500aau, 0x00000033u, 0x00000252u,
    0x00000251u, 0x00000223u, 0x000300f7u, 0x00000254u, 0x00000000u, 0x000400fau, 0x00000252u, 0x00000253u,
    0x00000254u, 0x000200f8u, 0x00000253u, 0x0004003du, 0x00000007u, 0x00000257u, 0x00000052u, 0x0003003eu,
    0x00000256u, 0x00000257u, 0x00050039u, 0x00000006u, 0x00000258u, 0x0000000bu, 0x00000256u, 0x0003003eu,
    0x00000255u, 0x00000258u, 0x0004003du, 0x00000007u, 0x00000259u, 0x00000052u, 0x0004003du, 0x00000007u,
    0x0000025au, 0x00000052u, 0x00050085u, 0x00000007u, 0x0000025fu, 0x0000025au, 0x0000025eu, 0x0004003du,
    0x00000006u, 0x00000260u, 0x00000255u, 0x00050083u, 0x00000006u, 0x00000261u, 0x00000042u, 0x00000260u,
    0x00060050u, 0x00000007u, 0x00000262u, 0x00000261u, 0x00000261u, 0x00000261u, 0x0008000cu, 0x00000007u,
    0x00000263u, 0x00000001u, 0x0000002eu, 0x00000259u, 0x0000025fu, 0x00000262u, 0x0003003eu, 0x00000052u,
    0x00000263u, 0x000200f9u, 0x00000254u, 0x000200f8u, 0x00000254u, 0x000200f9u, 0x00000241u, 0x000200f8u,
    0x00000241u, 0x000200f9u, 0x00000228u, 0x000200f8u, 0x00000228u, 0x0004003du, 0x00000007u, 0x00000264u,
    0x00000052u, 0x00060050u, 0x00000007u, 0x00000265u, 0x00000038u, 0x00000038u, 0x00000038u, 0x00060050u,
    0x00000007u, 0x00000266u, 0x00000042u, 0x00000042u, 0x00000042u, 0x0008000cu, 0x00000007u, 0x00000267u,
    0x00000001u, 0x0000002bu, 0x00000264u, 0x00000265u, 0x00000266u, 0x0003003eu, 0x00000052u, 0x00000267u,
    0x00050041u, 0x0000002fu, 0x00000268u, 0x0000002du, 0x00000056u, 0x0004003du, 0x0000002au, 0x00000269u,
    0x00000268u, 0x000500adu, 0x00000033u, 0x0000026au, 0x00000269u, 0x00000032u, 0x000300f7u, 0x0000026cu,
    0x00000000u, 0x000400fau, 0x0000026au, 0x0000026bu, 0x0000026cu, 0x000200f8u, 0x0000026bu, 0x0004003du,
    0x00000007u, 0x0000026fu, 0x00000052u, 0x0003003eu, 0x0000026eu, 0x0000026fu, 0x00050039u, 0x00000006u,
    0x00000270u, 0x0000000bu, 0x0000026eu, 0x0003003eu, 0x0000026du, 0x00000270u, 0x0004003du, 0x00000027u,
    0x00000274u, 0x00000273u, 0x0007004fu, 0x0000000du, 0x00000275u, 0x00000274u, 0x00000274u, 0x00000000u,
    0x00000001u, 0x0003003eu, 0x00000271u, 0x00000275u, 0x00050041u, 0x00000043u, 0x00000277u, 0x0000002du,
    0x00000048u, 0x0004003du, 0x00000006u, 0x00000278u, 0x00000277u, 0x00050088u, 0x00000006u, 0x00000279u,
    0x00000278u, 0x00000083u, 0x0007000cu, 0x00000006u, 0x0000027au, 0x00000001u, 0x00000028u, 0x00000279u,
    0x0000020eu, 0x0003003eu, 0x00000276u, 0x0000027au, 0x00050041u, 0x00000043u, 0x0000027cu, 0x0000002du,
    0x0000027bu, 0x0004003du, 0x00000006u, 0x0000027du, 0x0000027cu, 0x000500bau, 0x00000033u, 0x0000027eu,
    0x0000027du, 0x0000005fu, 0x000300f7u, 0x00000280u, 0x00000000u, 0x000400fau, 0x0000027eu, 0x0000027fu,
    0x00000280u, 0x000200f8u, 0x0000027fu, 0x00050041u, 0x00000043u, 0x00000284u, 0x0000002du, 0x0000027bu,
    0x0004003du, 0x00000006u, 0x00000285u, 0x00000284u, 0x0008000cu, 0x00000006u, 0x00000286u, 0x00000001u,
    0x0000002bu, 0x00000285u, 0x00000038u, 0x00000042u, 0x0008000cu, 0x00000006u, 0x00000287u, 0x00000001u,
    0x0000002eu, 0x00000282u, 0x00000283u, 0x00000286u, 0x0003003eu, 0x00000281u, 0x00000287u, 0x0004003du,
    0x00000006u, 0x00000289u, 0x0000026du, 0x0004003du, 0x00000006u, 0x0000028au, 0x00000281u, 0x00050085u,
    0x00000006u, 0x0000028bu, 0x00000289u, 0x0000028au, 0x0003003eu, 0x00000288u, 0x0000028bu, 0x0004003du,
    0x00000006u, 0x0000028du, 0x00000288u, 0x0006000cu, 0x00000006u, 0x0000028eu, 0x00000001u, 0x00000008u,
    0x0000028du, 0x0003003eu, 0x0000028cu, 0x0000028eu, 0x0004003du, 0x00000006u, 0x00000290u, 0x00000288u,
    0x0004003du, 0x00000006u, 0x00000291u, 0x0000028cu, 0x00050083u, 0x00000006u, 0x00000292u, 0x00000290u,
    0x00000291u, 0x0003003eu, 0x0000028fu, 0x00000292u, 0x0004003du, 0x00000006u, 0x00000296u, 0x0000028fu,
    0x0008000cu, 0x00000006u, 0x00000297u, 0x00000001u, 0x00000031u, 0x00000294u, 0x00000295u, 0x00000296u,
    0x0003003eu, 0x00000293u, 0x00000297u, 0x0004003du, 0x00000006u, 0x00000299u, 0x0000028cu, 0x0004003du,
    0x00000006u, 0x0000029au, 0x00000293u, 0x00050081u, 0x00000006u, 0x0000029bu, 0x00000299u, 0x0000029au,
    0x0004003du, 0x00000006u, 0x0000029cu, 0x00000281u, 0x00050088u, 0x00000006u, 0x0000029du, 0x0000029bu,
    0x0000029cu, 0x0003003eu, 0x00000298u, 0x0000029du, 0x0004003du, 0x00000006u, 0x0000029fu, 0x0000026du,
    0x000500bau, 0x00000033u, 0x000002a1u, 0x0000029fu, 0x000002a0u, 0x000300f7u, 0x000002a4u, 0x00000000u,
    0x000400fau, 0x000002a1u, 0x000002a3u, 0x000002a8u, 0x000200f8u, 0x000002a3u, 0x0004003du, 0x00000006u,
    0x000002a5u, 0x00000298u, 0x0004003du, 0x00000006u, 0x000002a6u, 0x0000026du, 0x00050088u, 0x00000006u,
    0x000002a7u, 0x000002a5u, 0x000002a6u, 0x0003003eu, 0x000002a2u, 0x000002a7u, 0x000200f9u, 0x000002a4u,
    0x000200f8u, 0x000002a8u, 0x0003003eu, 0x000002a2u, 0x00000042u, 0x000200f9u, 0x000002a4u, 0x000200f8u,
    0x000002a4u, 0x0004003du, 0x00000006u, 0x000002a9u, 0x000002a2u, 0x0003003eu, 0x0000029eu, 0x000002a9u,
    0x0004003du, 0x00000007u, 0x000002abu, 0x00000052u, 0x0004003du, 0x00000006u, 0x000002acu, 0x0000029eu,
    0x0005008eu, 0x00000007u, 0x000002adu, 0x000002abu, 0x000002acu, 0x00060050u, 0x00000007u, 0x000002aeu,
    0x00000038u, 0x00000038u, 0x00000038u, 0x00060050u, 0x00000007u, 0x000002afu, 0x00000042u, 0x00000042u,
    0x00000042u, 0x0008000cu, 0x00000007u, 0x000002b0u, 0x00000001u, 0x0000002bu, 0x000002adu, 0x000002aeu,
    0x000002afu, 0x0003003eu, 0x000002aau, 0x000002b0u, 0x0004003du, 0x00000007u, 0x000002b1u, 0x00000052u,
    0x0004003du, 0x00000007u, 0x000002b2u, 0x000002aau, 0x00050041u, 0x00000043u, 0x000002b3u, 0x0000002du,
    0x0000027bu, 0x0004003du, 0x00000006u, 0x000002b4u, 0x000002b3u, 0x00050085u, 0x00000006u, 0x000002b5u,
    0x000002b4u, 0x00000074u, 0x0008000cu, 0x00000006u, 0x000002b6u, 0x00000001u, 0x0000002bu, 0x000002b5u,
    0x00000038u, 0x00000042u, 0x00060050u, 0x00000007u, 0x000002b7u, 0x000002b6u, 0x000002b6u, 0x000002b6u,
    0x0008000cu, 0x00000007u, 0x000002b8u, 0x00000001u, 0x0000002eu, 0x000002b1u, 0x000002b2u, 0x000002b7u,
    0x0003003eu, 0x00000052u, 0x000002b8u, 0x0004003du, 0x00000007u, 0x000002bau, 0x00000052u, 0x0003003eu,
    0x000002b9u, 0x000002bau, 0x00050039u, 0x00000006u, 0x000002bbu, 0x0000000bu, 0x000002b9u, 0x0003003eu,
    0x0000026du, 0x000002bbu, 0x000200f9u, 0x00000280u, 0x000200f8u, 0x00000280u, 0x00050041u, 0x0000002fu,
    0x000002bcu, 0x0000002du, 0x00000056u, 0x0004003du, 0x0000002au, 0x000002bdu, 0x000002bcu, 0x000500aau,
    0x00000033u, 0x000002beu, 0x000002bdu, 0x00000048u, 0x000300f7u, 0x000002c0u, 0x00000000u, 0x000400fau,
    0x000002beu, 0x000002bfu, 0x0000031cu, 0x000200f8u, 0x000002bfu, 0x0003003eu, 0x000002c1u, 0x000002c5u,
    0x0003003eu, 0x000002c6u, 0x000002c9u, 0x0003003eu, 0x000002cau, 0x000002ceu, 0x00050041u, 0x00000071u,
    0x000002d0u, 0x00000052u, 0x000000a4u, 0x0004003du, 0x00000006u, 0x000002d1u, 0x000002d0u, 0x00050041u,
    0x00000071u, 0x000002d2u, 0x00000052u, 0x000000a7u, 0x0004003du, 0x00000006u, 0x000002d3u, 0x000002d2u,
    0x00050085u, 0x00000006u, 0x000002d5u, 0x000002d3u, 0x000002d4u, 0x00050081u, 0x00000006u, 0x000002d6u,
    0x000002d1u, 0x000002d5u, 0x00050041u, 0x00000071u, 0x000002d7u, 0x00000052u, 0x0000009cu, 0x0004003du,
    0x00000006u, 0x000002d8u, 0x000002d7u, 0x00050085u, 0x00000006u, 0x000002dau, 0x000002d8u, 0x000002d9u,
    0x00050083u, 0x00000006u, 0x000002dbu, 0x000002d6u, 0x000002dau, 0x00050085u, 0x00000006u, 0x000002dcu,
    0x000002dbu, 0x000000e4u, 0x0008000cu, 0x00000006u, 0x000002ddu, 0x00000001u, 0x0000002bu, 0x000002dcu,
    0x00000038u, 0x00000042u, 0x0003003eu, 0x000002cfu, 0x000002ddu, 0x00050041u, 0x00000071u, 0x000002dfu,
    0x00000052u, 0x000000a7u, 0x0004003du, 0x00000006u, 0x000002e0u, 0x000002dfu, 0x00050041u, 0x00000071u,
    0x000002e1u, 0x00000052u, 0x000000a4u, 0x0004003du, 0x00000006u, 0x000002e2u, 0x000002e1u, 0x00050083u,
    0x00000006u, 0x000002e3u, 0x000002e0u, 0x000002e2u, 0x00050085u, 0x00000006u, 0x000002e5u, 0x000002e3u,
    0x000002e4u, 0x00050081u, 0x00000006u, 0x000002e6u, 0x000002e5u, 0x00000066u, 0x0008000cu, 0x00000006u,
    0x000002e7u, 0x00000001u, 0x0000002bu, 0x000002e6u, 0x00000038u, 0x00000042u, 0x0003003eu, 0x000002deu,
    0x000002e7u, 0x0004003du, 0x00000007u, 0x000002e9u, 0x000002cau, 0x0004003du, 0x00000007u, 0x000002eau,
    0x000002c6u, 0x0004003du, 0x00000006u, 0x000002ebu, 0x000002deu, 0x00060050u, 0x00000007u, 0x000002ecu,
    0x000002ebu, 0x000002ebu, 0x000002ebu, 0x0008000cu, 0x00000007u, 0x000002edu, 0x00000001u, 0x0000002eu,
    0x000002e9u, 0x000002eau, 0x000002ecu, 0x0003003eu, 0x000002e8u, 0x000002edu, 0x0004003du, 0x00000006u,
    0x000002f0u, 0x0000026du, 0x0008000cu, 0x00000006u, 0x000002f1u, 0x00000001u, 0x00000031u, 0x000002efu,
    0x00000294u, 0x000002f0u, 0x0004003du, 0x00000006u, 0x000002f3u, 0x0000026du, 0x0008000cu, 0x00000006u,
    0x000002f4u, 0x00000001u, 0x00000031u, 0x00000243u, 0x000002f2u, 0x000002f3u, 0x00050083u, 0x00000006u,
    0x000002f5u, 0x00000042u, 0x000002f4u, 0x00050085u, 0x00000006u, 0x000002f6u, 0x000002f1u, 0x000002f5u,
    0x0003003eu, 0x000002eeu, 0x000002f6u, 0x0004003du, 0x00000007u, 0x000002f7u, 0x00000052u, 0x0004003du,
    0x00000007u, 0x000002f8u, 0x000002c1u, 0x0004003du, 0x00000007u, 0x000002f9u, 0x00000052u, 0x0005008eu,
    0x00000007u, 0x000002fbu, 0x000002f9u, 0x000002fau, 0x00050081u, 0x00000007u, 0x000002fcu, 0x000002f8u,
    0x000002fbu, 0x0004003du, 0x00000006u, 0x000002fdu, 0x0000026du, 0x0008000cu, 0x00000006u, 0x000002feu,
    0x00000001u, 0x00000031u, 0x00000038u, 0x0000024bu, 0x000002fdu, 0x00050083u, 0x00000006u, 0x000002ffu,
    0x00000042u, 0x000002feu, 0x00050085u, 0x00000006u, 0x00000301u, 0x000002ffu, 0x00000300u, 0x00060050u,
    0x00000007u, 0x00000302u, 0x00000301u, 0x00000301u, 0x00000301u, 0x0008000cu, 0x00000007u, 0x00000303u,
    0x00000001u, 0x0000002eu, 0x000002f7u, 0x000002fcu, 0x00000302u, 0x0003003eu, 0x00000052u, 0x00000303u,
    0x0004003du, 0x00000007u, 0x00000304u, 0x00000052u, 0x0004003du, 0x00000007u, 0x00000305u, 0x00000052u,
    0x0004003du, 0x00000007u, 0x00000306u, 0x000002e8u, 0x0004003du, 0x00000006u, 0x00000308u, 0x0000026du,
    0x00050085u, 0x00000006u, 0x00000309u, 0x0000007bu, 0x00000308u, 0x00050081u, 0x00000006u, 0x0000030au,
    0x00000307u, 0x00000309u, 0x0005008eu, 0x00000007u, 0x0000030bu, 0x00000306u, 0x0000030au, 0x00060050u,
    0x00000007u, 0x0000030du, 0x0000030cu, 0x0000030cu, 0x0000030cu, 0x0008000cu, 0x00000007u, 0x0000030eu,
    0x00000001u, 0x0000002eu, 0x00000305u, 0x0000030bu, 0x0000030du, 0x0004003du, 0x00000006u, 0x0000030fu,
    0x000002cfu, 0x0004003du, 0x00000006u, 0x00000310u, 0x000002eeu, 0x00050085u, 0x00000006u, 0x00000311u,
    0x0000030fu, 0x00000310u, 0x00060050u, 0x00000007u, 0x00000312u, 0x00000311u, 0x00000311u, 0x00000311u,
    0x0008000cu, 0x00000007u, 0x00000313u, 0x00000001u, 0x0000002eu, 0x00000304u, 0x0000030eu, 0x00000312u,
    0x0003003eu, 0x00000052u, 0x00000313u, 0x0004003du, 0x00000007u, 0x00000315u, 0x00000052u, 0x0003003eu,
    0x00000314u, 0x00000315u, 0x00050039u, 0x00000006u, 0x00000316u, 0x0000000bu, 0x00000314u, 0x00060050u,
    0x00000007u, 0x00000317u, 0x00000316u, 0x00000316u, 0x00000316u, 0x0004003du, 0x00000007u, 0x00000318u,
    0x00000052u, 0x00060050u, 0x00000007u, 0x0000031au, 0x00000319u, 0x00000319u, 0x00000319u, 0x0008000cu,
    0x00000007u, 0x0000031bu, 0x00000001u, 0x0000002eu, 0x00000317u, 0x00000318u, 0x0000031au, 0x0003003eu,
    0x00000052u, 0x0000031bu, 0x000200f9u, 0x000002c0u, 0x000200f8u, 0x0000031cu, 0x00050041u, 0x0000002fu,
    0x0000031du, 0x0000002du, 0x00000056u, 0x0004003du, 0x0000002au, 0x0000031eu, 0x0000031du, 0x000500aau,
    0x00000033u, 0x0000031fu, 0x0000031eu, 0x00000056u, 0x000300f7u, 0x00000321u, 0x00000000u, 0x000400fau,
    0x0000031fu, 0x00000320u, 0x00000359u, 0x000200f8u, 0x00000320u, 0x0003003eu, 0x00000322u, 0x00000324u,
    0x0003003eu, 0x00000325u, 0x00000327u, 0x0003003eu, 0x00000328u, 0x0000032au, 0x00050041u, 0x00000071u,
    0x0000032cu, 0x00000052u, 0x0000009cu, 0x0004003du, 0x00000006u, 0x0000032du, 0x0000032cu, 0x00050041u,
    0x00000071u, 0x0000032eu, 0x00000052u, 0x000000a4u, 0x0004003du, 0x00000006u, 0x0000032fu, 0x0000032eu,
    0x00050083u, 0x00000006u, 0x00000330u, 0x0000032du, 0x0000032fu, 0x00050085u, 0x00000006u, 0x00000332u,
    0x00000330u, 0x00000331u, 0x00050081u, 0x00000006u, 0x00000333u, 0x00000332u, 0x00000066u, 0x0008000cu,
    0x00000006u, 0x00000334u, 0x00000001u, 0x0000002bu, 0x00000333u, 0x00000038u, 0x00000042u, 0x0003003eu,
    0x0000032bu, 0x00000334u, 0x0004003du, 0x00000007u, 0x00000336u, 0x00000322u, 0x0004003du, 0x00000007u,
    0x00000337u, 0x00000325u, 0x0004003du, 0x00000006u, 0x00000338u, 0x0000032bu, 0x00060050u, 0x00000007u,
    0x00000339u, 0x00000338u, 0x00000338u, 0x00000338u, 0x0008000cu, 0x00000007u, 0x0000033au, 0x00000001u,
    0x0000002eu, 0x00000336u, 0x00000337u, 0x00000339u, 0x0003003eu, 0x00000335u, 0x0000033au, 0x0004003du,
    0x00000007u, 0x0000033bu, 0x00000052u, 0x0004003du, 0x00000007u, 0x0000033cu, 0x00000328u, 0x0004003du,
    0x00000007u, 0x0000033du, 0x00000052u, 0x0005008eu, 0x00000007u, 0x0000033eu, 0x0000033du, 0x0000020eu,
    0x00050081u, 0x00000007u, 0x0000033fu, 0x0000033cu, 0x0000033eu, 0x0004003du, 0x00000006u, 0x00000340u,
    0x0000026du, 0x0008000cu, 0x00000006u, 0x00000341u, 0x00000001u, 0x00000031u, 0x00000038u, 0x000002cbu,
    0x00000340u, 0x00050083u, 0x00000006u, 0x00000342u, 0x00000042u, 0x00000341u, 0x00050085u, 0x00000006u,
    0x00000343u, 0x00000342u, 0x000002d4u, 0x00060050u, 0x00000007u, 0x00000344u, 0x00000343u, 0x00000343u,
    0x00000343u, 0x0008000cu, 0x00000007u, 0x00000345u, 0x00000001u, 0x0000002eu, 0x0000033bu, 0x0000033fu,
    0x00000344u, 0x0003003eu, 0x00000052u, 0x00000345u, 0x0004003du, 0x00000007u, 0x00000346u, 0x00000052u,
    0x0004003du, 0x00000007u, 0x00000347u, 0x00000335u, 0x0004003du, 0x00000006u, 0x00000348u, 0x0000026du,
    0x00050085u, 0x00000006u, 0x00000349u, 0x00000074u, 0x00000348u, 0x00050081u, 0x00000006u, 0x0000034au,
    0x000001a6u, 0x00000349u, 0x0005008eu, 0x00000007u, 0x0000034bu, 0x00000347u, 0x0000034au, 0x0004003du,
    0x00000006u, 0x0000034cu, 0x0000026du, 0x0008000cu, 0x00000006u, 0x0000034du, 0x00000001u, 0x00000031u,
    0x000001c1u, 0x000002fau, 0x0000034cu, 0x00050085u, 0x00000006u, 0x0000034eu, 0x000002c4u, 0x0000034du,
    0x00060050u, 0x00000007u, 0x0000034fu, 0x0000034eu, 0x0000034eu, 0x0000034eu, 0x0008000cu, 0x00000007u,
    0x00000350u, 0x00000001u, 0x0000002eu, 0x00000346u, 0x0000034bu, 0x0000034fu, 0x0003003eu, 0x00000052u,
    0x00000350u, 0x0004003du, 0x00000007u, 0x00000352u, 0x00000052u, 0x0003003eu, 0x00000351u, 0x00000352u,
    0x00050039u, 0x00000006u, 0x00000353u, 0x0000000bu, 0x00000351u, 0x00060050u, 0x00000007u, 0x00000354u,
    0x00000353u, 0x00000353u, 0x00000353u, 0x0004003du, 0x00000007u, 0x00000355u, 0x00000052u, 0x00060050u,
    0x00000007u, 0x00000357u, 0x00000356u, 0x00000356u, 0x00000356u, 0x0008000cu, 0x00000007u, 0x00000358u,
    0x00000001u, 0x0000002eu, 0x00000354u, 0x00000355u, 0x00000357u, 0x0003003eu, 0x00000052u, 0x00000358u,
    0x000200f9u, 0x00000321u, 0x000200f8u, 0x00000359u, 0x00050041u, 0x0000002fu, 0x0000035au, 0x0000002du,
    0x00000056u, 0x0004003du, 0x0000002au, 0x0000035bu, 0x0000035au, 0x000500aau, 0x00000033u, 0x0000035cu,
    0x0000035bu, 0x00000223u, 0x000300f7u, 0x0000035eu, 0x00000000u, 0x000400fau, 0x0000035cu, 0x0000035du,
    0x0000035eu, 0x000200f8u, 0x0000035du, 0x0004003du, 0x00000006u, 0x00000360u, 0x0000026du, 0x0008000cu,
    0x00000006u, 0x00000361u, 0x00000001u, 0x00000031u, 0x000001c1u, 0x0000025bu, 0x00000360u, 0x0003003eu,
    0x0000035fu, 0x00000361u, 0x0004003du, 0x00000006u, 0x00000362u, 0x0000026du, 0x0004003du, 0x00000006u,
    0x00000363u, 0x0000035fu, 0x0004003du, 0x00000006u, 0x00000364u, 0x0000035fu, 0x00050085u, 0x00000006u,
    0x00000365u, 0x00000363u, 0x00000364u, 0x0004003du, 0x00000006u, 0x00000366u, 0x0000035fu, 0x00050085u,
    0x00000006u, 0x00000367u, 0x00000147u, 0x00000366u, 0x00050083u, 0x00000006u, 0x00000368u, 0x00000204u,
    0x00000367u, 0x00050085u, 0x00000006u, 0x00000369u, 0x00000365u, 0x00000368u, 0x0008000cu, 0x00000006u,
    0x0000036bu, 0x00000001u, 0x0000002eu, 0x00000362u, 0x00000369u, 0x0000036au, 0x0003003eu, 0x0000035fu,
    0x0000036bu, 0x00050041u, 0x00000071u, 0x0000036eu, 0x00000052u, 0x0000009cu, 0x0004003du, 0x00000006u,
    0x0000036fu, 0x0000036eu, 0x00050041u, 0x00000071u, 0x00000370u, 0x00000052u, 0x000000a7u, 0x0004003du,
    0x00000006u, 0x00000371u, 0x00000370u, 0x00050041u, 0x00000071u, 0x00000372u, 0x00000052u, 0x000000a4u,
    0x0004003du, 0x00000006u, 0x00000373u, 0x00000372u, 0x0007000cu, 0x00000006u, 0x00000374u, 0x00000001u,
    0x00000028u, 0x00000371u, 0x00000373u, 0x00050083u, 0x00000006u, 0x00000375u, 0x0000036fu, 0x00000374u,
    0x0008000cu, 0x00000006u, 0x00000376u, 0x00000001u, 0x00000031u, 0x0000036du, 0x00000300u, 0x00000375u,
    0x0003003eu, 0x0000036cu, 0x00000376u, 0x0004003du, 0x00000006u, 0x00000378u, 0x0000035fu, 0x00060050u,
    0x00000007u, 0x00000379u, 0x00000378u, 0x00000378u, 0x00000378u, 0x00050085u, 0x00000007u, 0x0000037du,
    0x00000379u, 0x0000037cu, 0x0003003eu, 0x00000377u, 0x0000037du, 0x0004003du, 0x00000006u, 0x00000381u,
    0x0000035fu, 0x00050085u, 0x00000006u, 0x00000382u, 0x0000007bu, 0x00000381u, 0x00050081u, 0x00000006u,
    0x00000383u, 0x000001a6u, 0x00000382u, 0x0005008eu, 0x00000007u, 0x00000384u, 0x00000380u, 0x00000383u,
    0x0003003eu, 0x0000037eu, 0x00000384u, 0x0004003du, 0x00000007u, 0x00000385u, 0x00000377u, 0x0004003du,
    0x00000007u, 0x00000386u, 0x0000037eu, 0x0004003du, 0x00000006u, 0x00000387u, 0x0000036cu, 0x00050085u,
    0x00000006u, 0x00000388u, 0x00000387u, 0x0000007bu, 0x00060050u, 0x00000007u, 0x00000389u, 0x00000388u,
    0x00000388u, 0x00000388u, 0x0008000cu, 0x00000007u, 0x0000038au, 0x00000001u, 0x0000002eu, 0x00000385u,
    0x00000386u, 0x00000389u, 0x0003003eu, 0x00000052u, 0x0000038au, 0x000200f9u, 0x0000035eu, 0x000200f8u,
    0x0000035eu, 0x000200f9u, 0x00000321u, 0x000200f8u, 0x00000321u, 0x000200f9u, 0x000002c0u, 0x000200f8u,
    0x000002c0u, 0x0004003du, 0x00000007u, 0x0000038bu, 0x00000052u, 0x00060050u, 0x00000007u, 0x0000038cu,
    0x00000038u, 0x00000038u, 0x00000038u, 0x00060050u, 0x00000007u, 0x0000038du, 0x00000042u, 0x00000042u,
    0x00000042u, 0x0008000cu, 0x00000007u, 0x0000038eu, 0x00000001u, 0x0000002bu, 0x0000038bu, 0x0000038cu,
    0x0000038du, 0x0003003eu, 0x00000052u, 0x0000038eu, 0x0004003du, 0x00000007u, 0x00000390u, 0x00000052u,
    0x0003003eu, 0x0000038fu, 0x00000390u, 0x00050039u, 0x00000006u, 0x00000391u, 0x0000000bu, 0x0000038fu,
    0x0003003eu, 0x0000026du, 0x00000391u, 0x00050041u, 0x00000043u, 0x00000393u, 0x0000002du, 0x00000392u,
    0x0004003du, 0x00000006u, 0x00000394u, 0x00000393u, 0x000500bau, 0x00000033u, 0x00000395u, 0x00000394u,
    0x0000005fu, 0x000300f7u, 0x00000397u, 0x00000000u, 0x000400fau, 0x00000395u, 0x00000396u, 0x00000397u,
    0x000200f8u, 0x00000396u, 0x0004003du, 0x00000006u, 0x0000039au, 0x00000276u, 0x00050085u, 0x00000006u,
    0x0000039bu, 0x00000399u, 0x0000039au, 0x0003003eu, 0x00000398u, 0x0000039bu, 0x0003003eu, 0x0000039eu,
    0x000003a4u, 0x0004003du, 0x0000039cu, 0x000003a6u, 0x0000039eu, 0x0004003du, 0x0000000du, 0x000003a7u,
    0x00000271u, 0x00050091u, 0x0000000du, 0x000003a8u, 0x000003a6u, 0x000003a7u, 0x0004003du, 0x00000006u,
    0x000003a9u, 0x00000398u, 0x00050050u, 0x0000000du, 0x000003aau, 0x000003a9u, 0x000003a9u, 0x00050088u,
    0x0000000du, 0x000003abu, 0x000003a8u, 0x000003aau, 0x0003003eu, 0x000003a5u, 0x000003abu, 0x0004003du,
    0x0000000du, 0x000003adu, 0x000003a5u, 0x0006000cu, 0x0000000du, 0x000003aeu, 0x00000001u, 0x0000000au,
    0x000003adu, 0x00050050u, 0x0000000du, 0x000003afu, 0x00000066u, 0x00000066u, 0x00050083u, 0x0000000du,
    0x000003b0u, 0x000003aeu, 0x000003afu, 0x0003003eu, 0x000003acu, 0x000003b0u, 0x0004003du, 0x0000000du,
    0x000003b2u, 0x000003acu, 0x0006000cu, 0x00000006u, 0x000003b3u, 0x00000001u, 0x00000042u, 0x000003b2u,
    0x0003003eu, 0x000003b1u, 0x000003b3u, 0x0004003du, 0x00000006u, 0x000003b5u, 0x0000026du, 0x0008000cu,
    0x00000006u, 0x000003b6u, 0x00000001u, 0x00000031u, 0x00000087u, 0x000002f2u, 0x000003b5u, 0x0003003eu,
    0x000003b4u, 0x000003b6u, 0x0004003du, 0x00000006u, 0x000003b8u, 0x000003b4u, 0x0008000cu, 0x00000006u,
    0x000003b9u, 0x00000001u, 0x0000002eu, 0x00000181u, 0x0000018bu, 0x000003b8u, 0x0003003eu, 0x000003b7u,
    0x000003b9u, 0x0004003du, 0x00000006u, 0x000003bbu, 0x000003b7u, 0x00050083u, 0x00000006u, 0x000003bcu,
    0x000003bbu, 0x000002c3u, 0x0004003du, 0x00000006u, 0x000003bdu, 0x000003b7u, 0x00050081u, 0x00000006u,
    0x000003beu, 0x000003bdu, 0x000002c3u, 0x0004003du, 0x00000006u, 0x000003bfu, 0x000003b1u, 0x0008000cu,
    0x00000006u, 0x000003c0u, 0x00000001u, 0x00000031u, 0x000003bcu, 0x000003beu, 0x000003bfu, 0x00050083u,
    0x00000006u, 0x000003c1u, 0x00000042u, 0x000003c0u, 0x0003003eu, 0x000003bau, 0x000003c1u, 0x0004003du,
    0x00000006u, 0x000003c3u, 0x000003b4u, 0x0004003du, 0x00000006u, 0x000003c4u, 0x0000026du, 0x0008000cu,
    0x00000006u, 0x000003c5u, 0x00000001u, 0x00000031u, 0x00000074u, 0x00000042u, 0x000003c4u, 0x00050083u,
    0x00000006u, 0x000003c6u, 0x00000042u, 0x000003c5u, 0x00050085u, 0x00000006u, 0x000003c7u, 0x000003c3u,
    0x000003c6u, 0x00050041u, 0x00000043u, 0x000003c8u, 0x0000002du, 0x00000392u, 0x0004003du, 0x00000006u,
    0x000003c9u, 0x000003c8u, 0x0008000cu, 0x00000006u, 0x000003cbu, 0x00000001u, 0x0000002bu, 0x000003c9u,
    0x00000038u, 0x000003cau, 0x00050085u, 0x00000006u, 0x000003ccu, 0x000003c7u, 0x000003cbu, 0x0003003eu,
    0x000003c2u, 0x000003ccu, 0x0004003du, 0x00000007u, 0x000003ceu, 0x00000052u, 0x0005008eu, 0x00000007u,
    0x000003d0u, 0x000003ceu, 0x000003cfu, 0x00050081u, 0x00000007u, 0x000003d2u, 0x000003d0u, 0x000003d1u,
    0x00060050u, 0x00000007u, 0x000003d3u, 0x00000038u, 0x00000038u, 0x00000038u, 0x00060050u, 0x00000007u,
    0x000003d4u, 0x00000042u, 0x00000042u, 0x00000042u, 0x0008000cu, 0x00000007u, 0x000003d5u, 0x00000001u,
    0x0000002bu, 0x000003d2u, 0x000003d3u, 0x000003d4u, 0x0003003eu, 0x000003cdu, 0x000003d5u, 0x0004003du,
    0x00000007u, 0x000003d7u, 0x00000052u, 0x0005008eu, 0x00000007u, 0x000003d9u, 0x000003d7u, 0x000003d8u,
    0x0003003eu, 0x000003d6u, 0x000003d9u, 0x0004003du, 0x00000007u, 0x000003dau, 0x00000052u, 0x0004003du,
    0x00000007u, 0x000003dbu, 0x000003d6u, 0x0004003du, 0x00000007u, 0x000003dcu, 0x000003cdu, 0x0004003du,
    0x00000006u, 0x000003ddu, 0x000003bau, 0x00060050u, 0x00000007u, 0x000003deu, 0x000003ddu, 0x000003ddu,
    0x000003ddu, 0x0008000cu, 0x00000007u, 0x000003dfu, 0x00000001u, 0x0000002eu, 0x000003dbu, 0x000003dcu,
    0x000003deu, 0x0004003du, 0x00000006u, 0x000003e0u, 0x000003c2u, 0x00050085u, 0x00000006u, 0x000003e1u,
    0x000003e0u, 0x00000295u, 0x00060050u, 0x00000007u, 0x000003e2u, 0x000003e1u, 0x000003e1u, 0x000003e1u,
    0x0008000cu, 0x00000007u, 0x000003e3u, 0x00000001u, 0x0000002eu, 0x000003dau, 0x000003dfu, 0x000003e2u,
    0x0003003eu, 0x00000052u, 0x000003e3u, 0x000200f9u, 0x00000397u, 0x000200f8u, 0x00000397u, 0x00050041u,
    0x00000043u, 0x000003e5u, 0x0000002du, 0x000003e4u, 0x0004003du, 0x00000006u, 0x000003e6u, 0x000003e5u,
    0x000500bau, 0x00000033u, 0x000003e7u, 0x000003e6u, 0x0000005fu, 0x000300f7u, 0x000003e9u, 0x00000000u,
    0x000400fau, 0x000003e7u, 0x000003e8u, 0x000003e9u, 0x000200f8u, 0x000003e8u, 0x0004003du, 0x00000006u,
    0x000003ecu, 0x00000276u, 0x00050085u, 0x00000006u, 0x000003edu, 0x000003ebu, 0x000003ecu, 0x0003003eu,
    0x000003eau, 0x000003edu, 0x00050041u, 0x00000071u, 0x000003efu, 0x00000271u, 0x0000009cu, 0x0004003du,
    0x00000006u, 0x000003f0u, 0x000003efu, 0x00050085u, 0x00000006u, 0x000003f2u, 0x000003f0u, 0x000003f1u,
    0x00050041u, 0x00000071u, 0x000003f3u, 0x00000271u, 0x000000a7u, 0x0004003du, 0x00000006u, 0x000003f4u,
    0x000003f3u, 0x00050085u, 0x00000006u, 0x000003f6u, 0x000003f4u, 0x000003f5u, 0x00050083u, 0x00000006u,
    0x000003f7u, 0x000003f2u, 0x000003f6u, 0x0004003du, 0x00000006u, 0x000003f8u, 0x000003eau, 0x00050088u,
    0x00000006u, 0x000003f9u, 0x000003f7u, 0x000003f8u, 0x0003003eu, 0x000003eeu, 0x000003f9u, 0x0004003du,
    0x00000006u, 0x000003fbu, 0x000003eeu, 0x0006000cu, 0x00000006u, 0x000003fcu, 0x00000001u, 0x0000000au,
    0x000003fbu, 0x00050083u, 0x00000006u, 0x000003fdu, 0x000003fcu, 0x00000066u, 0x0006000cu, 0x00000006u,
    0x000003feu, 0x00000001u, 0x00000004u, 0x000003fdu, 0x00050085u, 0x00000006u, 0x000003ffu, 0x000003feu,
    0x00000147u, 0x0003003eu, 0x000003fau, 0x000003ffu, 0x0004003du, 0x00000006u, 0x00000402u, 0x0000026du,
    0x0008000cu, 0x00000006u, 0x00000403u, 0x00000001u, 0x00000031u, 0x0000022du, 0x00000401u, 0x00000402u,
    0x00050083u, 0x00000006u, 0x00000404u, 0x00000042u, 0x00000403u, 0x0003003eu, 0x00000400u, 0x00000404u,
    0x0004003du, 0x00000006u, 0x00000406u, 0x00000400u, 0x0008000cu, 0x00000006u, 0x00000407u, 0x00000001u,
    0x0000002eu, 0x0000037fu, 0x00000300u, 0x00000406u, 0x00050041u, 0x00000043u, 0x00000408u, 0x0000002du,
    0x000003e4u, 0x0004003du, 0x00000006u, 0x00000409u, 0x00000408u, 0x0008000cu, 0x00000006u, 0x0000040au,
    0x00000001u, 0x0000002bu, 0x00000409u, 0x00000038u, 0x000003cau, 0x00050085u, 0x00000006u, 0x0000040bu,
    0x00000407u, 0x0000040au, 0x0003003eu, 0x00000405u, 0x0000040bu, 0x0004003du, 0x00000006u, 0x0000040du,
    0x00000405u, 0x00050083u, 0x00000006u, 0x0000040eu, 0x0000040du, 0x0000037fu, 0x0004003du, 0x00000006u,
    0x0000040fu, 0x00000405u, 0x00050081u, 0x00000006u, 0x00000410u, 0x0000040fu, 0x0000037fu, 0x0004003du,
    0x00000006u, 0x00000411u, 0x000003fau, 0x0008000cu, 0x00000006u, 0x00000412u, 0x00000001u, 0x00000031u,
    0x0000040eu, 0x00000410u, 0x00000411u, 0x00050083u, 0x00000006u, 0x00000413u, 0x00000042u, 0x00000412u,
    0x0003003eu, 0x0000040cu, 0x00000413u, 0x00050041u, 0x00000071u, 0x00000415u, 0x00000271u, 0x0000009cu,
    0x0004003du, 0x00000006u, 0x00000416u, 0x00000415u, 0x00050085u, 0x00000006u, 0x00000417u, 0x00000416u,
    0x000003f5u, 0x00050041u, 0x00000071u, 0x00000418u, 0x00000271u, 0x000000a7u, 0x0004003du, 0x00000006u,
    0x00000419u, 0x00000418u, 0x00050085u, 0x00000006u, 0x0000041au, 0x00000419u, 0x000003f1u, 0x00050081u,
    0x00000006u, 0x0000041bu, 0x00000417u, 0x0000041au, 0x0004003du, 0x00000006u, 0x0000041cu, 0x000003eau,
    0x00050085u, 0x00000006u, 0x0000041du, 0x0000041cu, 0x000002d9u, 0x00050088u, 0x00000006u, 0x0000041eu,
    0x0000041bu, 0x0000041du, 0x0003003eu, 0x00000414u, 0x0000041eu, 0x0004003du, 0x00000006u, 0x00000420u,
    0x00000414u, 0x0006000cu, 0x00000006u, 0x00000421u, 0x00000001u, 0x0000000au, 0x00000420u, 0x00050083u,
    0x00000006u, 0x00000422u, 0x00000421u, 0x00000066u, 0x0006000cu, 0x00000006u, 0x00000423u, 0x00000001u,
    0x00000004u, 0x00000422u, 0x00050085u, 0x00000006u, 0x00000424u, 0x00000423u, 0x00000147u, 0x0003003eu,
    0x0000041fu, 0x00000424u, 0x0004003du, 0x00000006u, 0x00000426u, 0x0000026du, 0x0008000cu, 0x00000006u,
    0x00000427u, 0x00000001u, 0x00000031u, 0x00000180u, 0x0000021eu, 0x00000426u, 0x00050083u, 0x00000006u,
    0x00000428u, 0x00000042u, 0x00000427u, 0x0003003eu, 0x00000425u, 0x00000428u, 0x0004003du, 0x00000006u,
    0x0000042au, 0x0000041fu, 0x0008000cu, 0x00000006u, 0x0000042bu, 0x00000001u, 0x00000031u, 0x00000181u,
    0x000002c4u, 0x0000042au, 0x00050083u, 0x00000006u, 0x0000042cu, 0x00000042u, 0x0000042bu, 0x0004003du,
    0x00000006u, 0x0000042du, 0x00000425u, 0x00050085u, 0x00000006u, 0x0000042eu, 0x0000042cu, 0x0000042du,
    0x0003003eu, 0x00000429u, 0x0000042eu, 0x0004003du, 0x00000006u, 0x00000430u, 0x0000040cu, 0x0004003du,
    0x00000006u, 0x00000431u, 0x00000429u, 0x00050085u, 0x00000006u, 0x00000432u, 0x00000431u, 0x0000007bu,
    0x0007000cu, 0x00000006u, 0x00000433u, 0x00000001u, 0x00000028u, 0x00000430u, 0x00000432u, 0x0004003du,
    0x00000006u, 0x00000434u, 0x00000400u, 0x00050085u, 0x00000006u, 0x00000435u, 0x00000433u, 0x00000434u,
    0x0008000cu, 0x00000006u, 0x00000436u, 0x00000001u, 0x0000002bu, 0x00000435u, 0x00000038u, 0x00000042u,
    0x0003003eu, 0x0000042fu, 0x00000436u, 0x00050041u, 0x0000002fu, 0x00000438u, 0x0000002du, 0x00000056u,
    0x0004003du, 0x0000002au, 0x00000439u, 0x00000438u, 0x000500aau, 0x00000033u, 0x0000043au, 0x00000439u,
    0x00000223u, 0x000300f7u, 0x0000043du, 0x00000000u, 0x000400fau, 0x0000043au, 0x0000043cu, 0x0000043fu,
    0x000200f8u, 0x0000043cu, 0x0003003eu, 0x0000043bu, 0x0000043eu, 0x000200f9u, 0x0000043du, 0x000200f8u,
    0x0000043fu, 0x0004003du, 0x00000007u, 0x00000440u, 0x00000052u, 0x00050085u, 0x00000007u, 0x00000444u,
    0x00000440u, 0x00000443u, 0x0003003eu, 0x0000043bu, 0x00000444u, 0x000200f9u, 0x0000043du, 0x000200f8u,
    0x0000043du, 0x0004003du, 0x00000007u, 0x00000445u, 0x0000043bu, 0x0003003eu, 0x00000437u, 0x00000445u,
    0x0004003du, 0x00000007u, 0x00000446u, 0x00000052u, 0x0004003du, 0x00000007u, 0x00000447u, 0x00000437u,
    0x0004003du, 0x00000006u, 0x00000448u, 0x0000042fu, 0x00050085u, 0x00000006u, 0x0000044au, 0x00000448u,
    0x00000449u, 0x00050041u, 0x00000043u, 0x0000044bu, 0x0000002du, 0x000003e4u, 0x0004003du, 0x00000006u,
    0x0000044cu, 0x0000044bu, 0x0007000cu, 0x00000006u, 0x0000044eu, 0x00000001u, 0x00000025u, 0x0000044cu,
    0x0000044du, 0x00050085u, 0x00000006u, 0x0000044fu, 0x0000044au, 0x0000044eu, 0x00060050u, 0x00000007u,
    0x00000450u, 0x0000044fu, 0x0000044fu, 0x0000044fu, 0x0008000cu, 0x00000007u, 0x00000451u, 0x00000001u,
    0x0000002eu, 0x00000446u, 0x00000447u, 0x00000450u, 0x0003003eu, 0x00000052u, 0x00000451u, 0x000200f9u,
    0x000003e9u, 0x000200f8u, 0x000003e9u, 0x0004003du, 0x00000006u, 0x00000452u, 0x000000ebu, 0x000500bau,
    0x00000033u, 0x00000453u, 0x00000452u, 0x00000199u, 0x000300f7u, 0x00000455u, 0x00000000u, 0x000400fau,
    0x00000453u, 0x00000454u, 0x00000455u, 0x000200f8u, 0x00000454u, 0x00050041u, 0x0000002fu, 0x00000457u,
    0x0000002du, 0x00000056u, 0x0004003du, 0x0000002au, 0x00000458u, 0x00000457u, 0x000500aau, 0x00000033u,
    0x00000459u, 0x00000458u, 0x00000056u, 0x00060050u, 0x0000045du, 0x0000045eu, 0x00000459u, 0x00000459u,
    0x00000459u, 0x000600a9u, 0x00000007u, 0x0000045fu, 0x0000045eu, 0x0000045bu, 0x0000045cu, 0x0003003eu,
    0x00000456u, 0x0000045fu, 0x0004003du, 0x00000007u, 0x00000460u, 0x00000052u, 0x0004003du, 0x00000007u,
    0x00000461u, 0x00000456u, 0x0004003du, 0x00000006u, 0x00000462u, 0x000000ebu, 0x0008000cu, 0x00000006u,
    0x00000464u, 0x00000001u, 0x0000002bu, 0x00000462u, 0x00000038u, 0x00000463u, 0x00060050u, 0x00000007u,
    0x00000465u, 0x00000464u, 0x00000464u, 0x00000464u, 0x0008000cu, 0x00000007u, 0x00000466u, 0x00000001u,
    0x0000002eu, 0x00000460u, 0x00000461u, 0x00000465u, 0x0003003eu, 0x00000052u, 0x00000466u, 0x000200f9u,
    0x00000455u, 0x000200f8u, 0x00000455u, 0x000200f9u, 0x0000026cu, 0x000200f8u, 0x0000026cu, 0x0004003du,
    0x00000007u, 0x00000467u, 0x00000052u, 0x00060050u, 0x00000007u, 0x00000468u, 0x00000038u, 0x00000038u,
    0x00000038u, 0x00060050u, 0x00000007u, 0x00000469u, 0x00000042u, 0x00000042u, 0x00000042u, 0x0008000cu,
    0x00000007u, 0x0000046au, 0x00000001u, 0x0000002bu, 0x00000467u, 0x00000468u, 0x00000469u, 0x0003003eu,
    0x00000052u, 0x0000046au, 0x00050041u, 0x0000002fu, 0x0000046bu, 0x0000002du, 0x0000002eu, 0x0004003du,
    0x0000002au, 0x0000046cu, 0x0000046bu, 0x000500abu, 0x00000033u, 0x0000046du, 0x0000046cu, 0x00000032u,
    0x000300f7u, 0x0000046fu, 0x00000000u, 0x000400fau, 0x0000046du, 0x0000046eu, 0x0000046fu, 0x000200f8u,
    0x0000046eu, 0x0004003du, 0x00000007u, 0x00000470u, 0x00000052u, 0x0007000cu, 0x00000007u, 0x00000473u,
    0x00000001u, 0x0000001au, 0x00000470u, 0x00000472u, 0x0003003eu, 0x00000052u, 0x00000473u, 0x000200f9u,
    0x0000046fu, 0x000200f8u, 0x0000046fu, 0x0004003du, 0x00000007u, 0x00000476u, 0x00000052u, 0x00050051u,
    0x00000006u, 0x00000477u, 0x00000476u, 0x00000000u, 0x00050051u, 0x00000006u, 0x00000478u, 0x00000476u,
    0x00000001u, 0x00050051u, 0x00000006u, 0x00000479u, 0x00000476u, 0x00000002u, 0x00070050u, 0x00000027u,
    0x0000047au, 0x00000477u, 0x00000478u, 0x00000479u, 0x00000042u, 0x0003003eu, 0x00000475u, 0x0000047au,
    0x000100fdu, 0x00010038u, 0x00050036u, 0x00000006u, 0x0000000bu, 0x00000000u, 0x00000009u, 0x00030037u,
    0x00000008u, 0x0000000au, 0x000200f8u, 0x0000000cu, 0x0004003du, 0x00000007u, 0x00000013u, 0x0000000au,
    0x00050094u, 0x00000006u, 0x00000018u, 0x00000013u, 0x00000017u, 0x000200feu, 0x00000018u, 0x00010038u,
    0x00050036u, 0x00000007u, 0x00000011u, 0x00000000u, 0x0000000fu, 0x00030037u, 0x0000000eu, 0x00000010u,
    0x000200f8u, 0x00000012u, 0x0004003bu, 0x00000008u, 0x0000001bu, 0x00000007u, 0x0004003du, 0x0000001du,
    0x00000020u, 0x0000001fu, 0x0004003du, 0x0000000du, 0x00000021u, 0x00000010u, 0x0008000cu, 0x0000000du,
    0x00000026u, 0x00000001u, 0x0000002bu, 0x00000021u, 0x00000023u, 0x00000025u, 0x00050057u, 0x00000027u,
    0x00000028u, 0x00000020u, 0x00000026u, 0x0008004fu, 0x00000007u, 0x00000029u, 0x00000028u, 0x00000028u,
    0x00000000u, 0x00000001u, 0x00000002u, 0x0003003eu, 0x0000001bu, 0x00000029u, 0x00050041u, 0x0000002fu,
    0x00000030u, 0x0000002du, 0x0000002eu, 0x0004003du, 0x0000002au, 0x00000031u, 0x00000030u, 0x000500abu,
    0x00000033u, 0x00000034u, 0x00000031u, 0x00000032u, 0x000300f7u, 0x00000036u, 0x00000000u, 0x000400fau,
    0x00000034u, 0x00000035u, 0x00000036u, 0x000200f8u, 0x00000035u, 0x0004003du, 0x00000007u, 0x00000037u,
    0x0000001bu, 0x0007000cu, 0x00000007u, 0x0000003au, 0x00000001u, 0x00000028u, 0x00000037u, 0x00000039u,
    0x0007000cu, 0x00000007u, 0x0000003du, 0x00000001u, 0x0000001au, 0x0000003au, 0x0000003cu, 0x0003003eu,
    0x0000001bu, 0x0000003du, 0x000200f9u, 0x00000036u, 0x000200f8u, 0x00000036u, 0x0004003du, 0x00000007u,
    0x0000003eu, 0x0000001bu, 0x000200feu, 0x0000003eu, 0x00010038u,
};

typedef PFN_vkVoidFunction (*PFN_gipa_t)(VkInstance, const char*);
typedef PFN_vkVoidFunction (*PFN_gdpa_t)(VkDevice, const char*);
static VkInstance g_sv_inst = NULL;
static VkPhysicalDevice g_sv_pd = NULL;
static VkDevice g_sv_dev = NULL;
static PFN_gipa_t g_sv_gipa = NULL;
static PFN_gdpa_t g_sv_gdpa = NULL;

static VkResult (*p_getMemProps)(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties*) = NULL;
static void     (*p_getQFProps)(VkPhysicalDevice, uint32_t*, VkQueueFamilyProperties*) = NULL;
static VkResult (*p_createSwap)(VkDevice, const VkSwapchainCreateInfoKHR*, const void*, VkSwapchainKHR*) = NULL;
static void     (*p_destroySwap)(VkDevice, VkSwapchainKHR, const void*) = NULL;
static VkResult (*p_getSwapImgs)(VkDevice, VkSwapchainKHR, uint32_t*, VkImage*) = NULL;
static VkResult (*p_queuePresent)(VkQueue, const VkPresentInfoKHR*) = NULL;
static VkResult (*p_queueSubmit)(VkQueue, uint32_t, const VkSubmitInfo*, VkFence) = NULL;
static VkResult (*p_createImg)(VkDevice, const VkImageCreateInfo*, const void*, VkImage*) = NULL;
static void     (*p_destroyImg)(VkDevice, VkImage, const void*) = NULL;
static void     (*p_getImgMemReq)(VkDevice, VkImage, VkMemoryRequirements*) = NULL;
static VkResult (*p_allocMem)(VkDevice, const VkMemoryAllocateInfo*, const void*, VkDeviceMemory*) = NULL;
static void     (*p_freeMem)(VkDevice, VkDeviceMemory, const void*) = NULL;
static VkResult (*p_bindImgMem)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize) = NULL;
static VkResult (*p_createView)(VkDevice, const VkImageViewCreateInfo*, const void*, VkImageView*) = NULL;
static void     (*p_destroyView)(VkDevice, VkImageView, const void*) = NULL;
static VkResult (*p_createSampler)(VkDevice, const VkSamplerCreateInfo*, const void*, VkSampler*) = NULL;
static VkResult (*p_createRP)(VkDevice, const VkRenderPassCreateInfo*, const void*, VkRenderPass*) = NULL;
static VkResult (*p_createFB)(VkDevice, const VkFramebufferCreateInfo*, const void*, VkFramebuffer*) = NULL;
static void     (*p_destroyFB)(VkDevice, VkFramebuffer, const void*) = NULL;
static VkResult (*p_createDSL)(VkDevice, const VkDescriptorSetLayoutCreateInfo*, const void*, VkDescriptorSetLayout*) = NULL;
static VkResult (*p_createPL)(VkDevice, const VkPipelineLayoutCreateInfo*, const void*, VkPipelineLayout*) = NULL;
static VkResult (*p_createSM)(VkDevice, const VkShaderModuleCreateInfo*, const void*, VkShaderModule*) = NULL;
static void     (*p_destroySM)(VkDevice, VkShaderModule, const void*) = NULL;
static VkResult (*p_createPipeCache)(VkDevice, const VkPipelineCacheCreateInfo*, const void*, VkPipelineCache*) = NULL;
static VkResult (*p_getPipeCacheData)(VkDevice, VkPipelineCache, size_t*, void*) = NULL;
static VkResult (*p_createGP)(VkDevice, VkPipelineCache, uint32_t, const VkGraphicsPipelineCreateInfo*, const void*, VkPipeline*) = NULL;
static VkResult (*p_createCP)(VkDevice, VkPipelineCache, uint32_t, const void*, const void*, VkPipeline*) = NULL;
static VkResult (*p_createDP)(VkDevice, const VkDescriptorPoolCreateInfo*, const void*, VkDescriptorPool*) = NULL;
static VkResult (*p_allocDS)(VkDevice, const VkDescriptorSetAllocateInfo*, VkDescriptorSet*) = NULL;
static void     (*p_updateDS)(VkDevice, uint32_t, const VkWriteDescriptorSet*, uint32_t, const void*) = NULL;
static VkResult (*p_createCmdPool)(VkDevice, const VkCommandPoolCreateInfo*, const void*, VkCommandPool*) = NULL;
static void     (*p_destroyCmdPool)(VkDevice, VkCommandPool, const void*) = NULL;
static void     (*p_trimCmdPool)(VkDevice, VkCommandPool, VkFlags) = NULL;
static VkResult (*p_allocCB)(VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer*) = NULL;
static VkResult (*p_beginCB)(VkCommandBuffer, const VkCommandBufferBeginInfo*) = NULL;
static VkResult (*p_endCB)(VkCommandBuffer) = NULL;
static VkResult (*p_resetCB)(VkCommandBuffer, VkFlags) = NULL;
static void     (*p_cmdBarrier)(VkCommandBuffer, VkFlags, VkFlags, VkFlags, uint32_t, const void*, uint32_t, const void*, uint32_t, const VkImageMemoryBarrier*) = NULL;
static void     (*p_cmdBlit)(VkCommandBuffer, VkImage, uint32_t, VkImage, uint32_t, uint32_t, const VkImageBlit*, uint32_t) = NULL;
static void     (*p_cmdBeginRP)(VkCommandBuffer, const VkRenderPassBeginInfo*, uint32_t) = NULL;
static void     (*p_cmdEndRP)(VkCommandBuffer) = NULL;
static void     (*p_cmdBindPipe)(VkCommandBuffer, uint32_t, VkPipeline) = NULL;
static void     (*p_cmdBindDS)(VkCommandBuffer, uint32_t, VkPipelineLayout, uint32_t, uint32_t, const VkDescriptorSet*, uint32_t, const uint32_t*) = NULL;
static void     (*p_cmdPushConst)(VkCommandBuffer, VkPipelineLayout, VkFlags, uint32_t, uint32_t, const void*) = NULL;
static void     (*p_cmdSetVP)(VkCommandBuffer, uint32_t, uint32_t, const VkViewport*) = NULL;
static void     (*p_cmdSetScissor)(VkCommandBuffer, uint32_t, uint32_t, const VkRect2D*) = NULL;
static void     (*p_cmdDraw)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t) = NULL;
static VkResult (*p_createSem)(VkDevice, const VkSemaphoreCreateInfo*, const void*, VkSemaphore*) = NULL;
static VkResult (*p_createFence)(VkDevice, const VkFenceCreateInfo*, const void*, VkFence*) = NULL;
static VkResult (*p_waitFences)(VkDevice, uint32_t, const VkFence*, VkBool32, uint64_t) = NULL;
static VkResult (*p_resetFences)(VkDevice, uint32_t, const VkFence*) = NULL;

static void sv_log(const char *msg) {
    __android_log_print(ANDROID_LOG_INFO, "AK_VK_SV", "%s", msg);
    FILE *fp = fopen("/sdcard/Download/ak_vk_sv.log", "ae");
    if (fp) { fputs(msg, fp); fputc(10, fp); fclose(fp); }
}

// ============================================================================
// 1. LIVE MIRAGE PSO PROGRESS WRITER (/sdcard/Download/ak_prewarm_prog.shm)
// ============================================================================
static volatile uint32_t g_pw_state = 0;
static volatile uint32_t g_pw_done  = 0;
static volatile uint32_t g_pw_total = 0;

static void ak_pw_sync_shm(uint32_t st, uint32_t done, uint32_t tot) {
    int fd = open("/sdcard/Download/ak_prewarm_prog.shm", O_CREAT | O_RDWR, 0666);
    if (fd >= 0) {
        uint32_t hdr[4];
        *(hdr + 0) = st; *(hdr + 1) = done; *(hdr + 2) = tot; *(hdr + 3) = 0;
        pwrite(fd, hdr, sizeof(hdr), 0);
        close(fd);
    }
}

void ak_pw_notify_shader(uint32_t addCnt) {
    uint32_t d = __atomic_add_fetch(&g_pw_done, addCnt, __ATOMIC_RELAXED);
    uint32_t st = __atomic_load_n(&g_pw_state, __ATOMIC_RELAXED);
    uint32_t tot = __atomic_load_n(&g_pw_total, __ATOMIC_RELAXED);
    if (st == 1 && (d & 31u) == 0u) ak_pw_sync_shm(1u, d, tot > d ? tot : d + 64u);
}

// ============================================================================
// 2. PERSISTENT VkPipelineCache (mirage-vk-pipelines.bin) + vk_encfast FILTER
// ============================================================================
static VkPipelineCache g_mirage_pcache = 0;
static volatile uint32_t g_pcache_dirty = 0;

static void ak_pcache_init(VkDevice dev) {
    if (!p_createPipeCache || g_mirage_pcache) return;
    const char *cdir = getenv("AK_MIRAGE_CACHE_DIR");
    char path[384];
    snprintf(path, sizeof(path), "%s/mirage-vk-pipelines.bin", cdir ? cdir : "/sdcard/Download/ArkhamKnightRecomp");
    void *initData = NULL;
    size_t initSz = 0;
    FILE *f = fopen(path, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz > 32 && sz < (128L << 20)) {
            initData = malloc((size_t)sz);
            if (initData && fread(initData, 1, (size_t)sz, f) == (size_t)sz) initSz = (size_t)sz;
        }
        fclose(f);
    }
    VkPipelineCacheCreateInfo ci; memset(&ci, 0, sizeof(ci));
    ci.sType = 17; ci.initialDataSize = initSz; ci.pInitialData = initData;
    if (p_createPipeCache(dev, &ci, NULL, &g_mirage_pcache) == 0) {
        char lb[160];
        snprintf(lb, sizeof(lb), "[MiragePSO] VkPipelineCache ready (loaded %zu KB)", initSz >> 10);
        sv_log(lb);
    }
    if (initData) free(initData); /* pso_drop_big_cache: free initial blob immediately! */
}

static volatile uint32_t g_gpl_pipes_built = 0;
static void ak_pcache_save_if_dirty(void) {
    if (!g_sv_dev || !g_mirage_pcache || !p_getPipeCacheData) return;
    if (__atomic_exchange_n(&g_pcache_dirty, 0u, __ATOMIC_RELAXED) == 0u) return;
    size_t sz = 0;
    if (p_getPipeCacheData(g_sv_dev, g_mirage_pcache, &sz, NULL) != 0
        || sz < 32 || sz > (128u << 20)) return;
    void *buf = malloc(sz);
    if (!buf) return;
    if (p_getPipeCacheData(g_sv_dev, g_mirage_pcache, &sz, buf) == 0) {
        const char *cdir = getenv("AK_MIRAGE_CACHE_DIR");
        const char *bd = (cdir && *cdir) ? cdir : "/sdcard/Download/ArkhamKnightRecomp";
        char path[384], tp[400], lb[192];
        snprintf(path, sizeof(path), "%s/mirage-vk-pipelines.bin", bd);
        snprintf(tp, sizeof(tp), "%s.tmp", path);
        FILE *f = fopen(tp, "wb");
        if (f) {
            fwrite(buf, 1, sz, f); fclose(f); rename(tp, path);
            snprintf(lb, sizeof(lb), "[MiragePSO] Saved VkPipelineCache -> %zu KB (psos=%u)",
                sz >> 10, __atomic_load_n(&g_gpl_pipes_built, __ATOMIC_RELAXED));
            sv_log(lb);
        }
    }
    free(buf);
}
int ak_mirage_create_gfx_pipes(VkDevice dev, VkPipelineCache pc, uint32_t cnt,
    const VkGraphicsPipelineCreateInfo *pCI, const void *pAlloc, VkPipeline *pPipes) {
    if (!p_createGP) return -1;
    VkPipelineCache usePc = g_mirage_pcache ? g_mirage_pcache : pc;
    VkResult r = p_createGP(dev, usePc, cnt, pCI, pAlloc, pPipes);
    if (r == 0) {
        __atomic_add_fetch(&g_gpl_pipes_built, cnt, __ATOMIC_RELAXED);
        __atomic_store_n(&g_pcache_dirty, 1u, __ATOMIC_RELAXED);
    }
    return (int)r;
}
int ak_mirage_create_comp_pipes(VkDevice dev, VkPipelineCache pc, uint32_t cnt,
    const void *pCI, const void *pAlloc, VkPipeline *pPipes) {
    if (!p_createCP) return -1;
    VkPipelineCache usePc = g_mirage_pcache ? g_mirage_pcache : pc;
    VkResult r = p_createCP(dev, usePc, cnt, pCI, pAlloc, pPipes);
    if (r == 0) {
        __atomic_add_fetch(&g_gpl_pipes_built, cnt, __ATOMIC_RELAXED);
        __atomic_store_n(&g_pcache_dirty, 1u, __ATOMIC_RELAXED);
    }
    return (int)r;
}
// Conservative vk_encfast duplicate graphics pipeline bind filter
enum { ENC_SLOTS = 64 };
typedef struct { uintptr_t cb; VkPipeline gfx_pipe; } AkCbState;
static AkCbState g_cb_state[ENC_SLOTS];
static volatile uint32_t g_dup_pipe_skipped = 0;

int ak_encfast_begin_cb(VkCommandBuffer cb, const VkCommandBufferBeginInfo *pBI) {
    uint32_t s = (uint32_t)(((uintptr_t)cb >> 4) ^ ((uintptr_t)cb >> 12)) & (ENC_SLOTS - 1u);
    g_cb_state[s].cb = (uintptr_t)cb;
    g_cb_state[s].gfx_pipe = 0;
    return p_beginCB ? (int)p_beginCB(cb, pBI) : -1;
}

void ak_encfast_bind_pipe(VkCommandBuffer cb, uint32_t bindPoint, VkPipeline pipe) {
    if (bindPoint == 0u && pipe != 0) {
        uint32_t s = (uint32_t)(((uintptr_t)cb >> 4) ^ ((uintptr_t)cb >> 12)) & (ENC_SLOTS - 1u);
        if (g_cb_state[s].cb == (uintptr_t)cb && g_cb_state[s].gfx_pipe == pipe) {
            __atomic_fetch_add(&g_dup_pipe_skipped, 1u, __ATOMIC_RELAXED);
            return;
        }
        g_cb_state[s].cb = (uintptr_t)cb;
        g_cb_state[s].gfx_pipe = pipe;
    }
    if (p_cmdBindPipe) p_cmdBindPipe(cb, bindPoint, pipe);
}

// ============================================================================
// 3. 1024px HIGH BC MIPSHIELD (SHARP 1024px HIGH TEXTURES, BLOCKS 2K/4K RAINBOW)
// ============================================================================
enum { MIP_SLOTS = 8192 };
typedef struct { uint64_t img; uint16_t max_dim; uint8_t mips; uint8_t is_bc; } AkImgTrack;
static AkImgTrack g_img_tbl[MIP_SLOTS];
static volatile uint32_t g_mip_clamped_cnt = 0;

static inline int is_bc_color_or_norm(uint32_t fmt) { return (fmt >= 131u && fmt <= 146u); }

int ak_mipshield_create_image(VkDevice dev, const VkImageCreateInfo *pCI, const void *pAlloc, VkImage *pImg) {
    if (!p_createImg && g_sv_gdpa && dev) p_createImg = (VkResult(*)(VkDevice,const VkImageCreateInfo*,const void*,VkImage*))g_sv_gdpa(dev, "vkCreateImage");
    if (!p_createImg) return -1;
    VkResult r = p_createImg(dev, pCI, pAlloc, pImg);
    if (r == 0 && pCI && pImg && *pImg) {
        uint32_t mx = pCI->extent.width > pCI->extent.height ? pCI->extent.width : pCI->extent.height;
        uint32_t h = (uint32_t)((*pImg >> 4) ^ (*pImg >> 17)) & (MIP_SLOTS - 1u);
        g_img_tbl[h].img = *pImg;
        g_img_tbl[h].max_dim = mx > 65535u ? 65535u : (uint16_t)mx;
        g_img_tbl[h].mips = pCI->mipLevels > 255u ? 255u : (uint8_t)pCI->mipLevels;
        g_img_tbl[h].is_bc = (uint8_t)(is_bc_color_or_norm(pCI->format) && pCI->mipLevels >= 5u && mx > 512u);
    }
    return (int)r;
}

void ak_mipshield_destroy_image(VkDevice dev, VkImage img, const void *pAlloc) {
    if (!p_destroyImg && g_sv_gdpa && dev) p_destroyImg = (void(*)(VkDevice,VkImage,const void*))g_sv_gdpa(dev, "vkDestroyImage");
    if (img) {
        uint32_t h = (uint32_t)((img >> 4) ^ (img >> 17)) & (MIP_SLOTS - 1u);
        if (g_img_tbl[h].img == img) g_img_tbl[h].img = 0;
    }
    if (p_destroyImg) p_destroyImg(dev, img, pAlloc);
}

int ak_mipshield_create_view(VkDevice dev, const VkImageViewCreateInfo *pCI, const void *pAlloc, VkImageView *pView) {
    if (!p_createView && g_sv_gdpa && dev) p_createView = (VkResult(*)(VkDevice,const VkImageViewCreateInfo*,const void*,VkImageView*))g_sv_gdpa(dev, "vkCreateImageView");
    if (!p_createView) return -1;
    if (pCI && pCI->image && pCI->subresourceRange.levelCount >= 4u && is_bc_color_or_norm(pCI->format)) {
        uint32_t h = (uint32_t)((pCI->image >> 4) ^ (pCI->image >> 17)) & (MIP_SLOTS - 1u);
        if (g_img_tbl[h].img == pCI->image && g_img_tbl[h].is_bc) {
            uint32_t mx = g_img_tbl[h].max_dim;
            uint32_t skip = 0;
            uint32_t cap_px = 1024u; { static const volatile uint8_t *_wshm = NULL; static int _wi = 0; if (!_wi) { _wi = 1; int _fd = open("/sdcard/Download/ak_warp.shm", O_RDONLY); if (_fd >= 0) { void *_m = mmap(NULL, 256, PROT_READ, MAP_SHARED, _fd, 0); close(_fd); if (_m != MAP_FAILED) _wshm = (const volatile uint8_t *)_m; } } if (_wshm) { int32_t _mm = *(const volatile int32_t *)(_wshm + 212); if (_mm == 0) cap_px = 512u; else if (_mm == 2) cap_px = 4096u; } } while ((mx >> skip) > cap_px && (pCI->subresourceRange.baseMipLevel + skip + 1u) < g_img_tbl[h].mips) skip++;
            if (skip > 0 && pCI->subresourceRange.levelCount > skip) {
                VkImageViewCreateInfo mod = *pCI;
                mod.subresourceRange.baseMipLevel += skip;
                mod.subresourceRange.levelCount -= skip;
                __atomic_fetch_add(&g_mip_clamped_cnt, 1u, __ATOMIC_RELAXED);
                return (int)p_createView(dev, &mod, pAlloc, pView);
            }
        }
    }
    return (int)p_createView(dev, pCI, pAlloc, pView);
}

// ============================================================================
// 4. ZERO-STALL ASYNC STREAMING RING + MIRAGE MEMGOV (vkTrimCommandPool + KGSL)
// ============================================================================
enum { FD_TRACK_MAX = 256, RA_RING_SZ = 256, CMDPOOL_MAX = 128 };
typedef struct { int fd; uint8_t kind; off_t last_ra; } AkStreamFd;
static AkStreamFd g_sfd[FD_TRACK_MAX];

typedef struct { int fd; off_t off; size_t len; } AkRaJob;
static AkRaJob g_ra_ring[RA_RING_SZ];
static volatile uint32_t g_ra_w = 0, g_ra_r = 0;
static pthread_mutex_t g_ra_mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_ra_cv  = PTHREAD_COND_INITIALIZER;
static volatile uint32_t g_tfc_ra_cnt = 0, g_upk_ra_cnt = 0, g_tfc_seen = 0, g_upk_seen = 0;

static VkCommandPool g_cmd_pools[CMDPOOL_MAX];
static pthread_mutex_t g_cp_mtx = PTHREAD_MUTEX_INITIALIZER;
typedef int (*PFN_mallopt_t)(int, int);
static PFN_mallopt_t g_fn_mallopt = NULL;

int ak_memgov_create_cmdpool(VkDevice dev, const VkCommandPoolCreateInfo *pCI, const void *pAlloc, VkCommandPool *pPool) {
    if (!p_createCmdPool) return -1;
    VkResult r = p_createCmdPool(dev, pCI, pAlloc, pPool);
    if (r == 0 && pPool && *pPool) {
        pthread_mutex_lock(&g_cp_mtx);
        for (int i = 0; i < CMDPOOL_MAX; i++) { if (g_cmd_pools[i] == 0) { g_cmd_pools[i] = *pPool; break; } }
        pthread_mutex_unlock(&g_cp_mtx);
    }
    return (int)r;
}

void ak_memgov_destroy_cmdpool(VkDevice dev, VkCommandPool pool, const void *pAlloc) {
    if (pool) {
        pthread_mutex_lock(&g_cp_mtx);
        for (int i = 0; i < CMDPOOL_MAX; i++) { if (g_cmd_pools[i] == pool) g_cmd_pools[i] = 0; }
        pthread_mutex_unlock(&g_cp_mtx);
    }
    if (p_destroyCmdPool) p_destroyCmdPool(dev, pool, pAlloc);
}

static void *ak_ra_worker_fn(void *arg) {
    (void)arg;
    cpu_set_t lset; CPU_ZERO(&lset);
    CPU_SET(0, &lset); CPU_SET(1, &lset); CPU_SET(2, &lset);
    sched_setaffinity(0, sizeof(lset), &lset);
    setpriority(PRIO_PROCESS, 0, 10);
    for (;;) {
        pthread_mutex_lock(&g_ra_mtx);
        while (g_ra_r == g_ra_w) pthread_cond_wait(&g_ra_cv, &g_ra_mtx);
        AkRaJob job = g_ra_ring[g_ra_r & (RA_RING_SZ - 1u)];
        g_ra_r++;
        pthread_mutex_unlock(&g_ra_mtx);
        if (job.fd >= 3 && job.len > 0) syscall(__NR_readahead, job.fd, job.off, job.len);
    }
    return NULL;
}

static uint8_t classify_fd_fast(int fd) {
    if (fd < 3) return 0;
    uint32_t s = (uint32_t)fd & (FD_TRACK_MAX - 1u);
    if (g_sfd[s].fd == fd && g_sfd[s].kind != 0) return g_sfd[s].kind;
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) return 0;
    uint8_t k = 1;
    if (st.st_size >= (80LL << 20)) { k = 2; __atomic_fetch_add(&g_tfc_seen, 1u, __ATOMIC_RELAXED); }
    else if (st.st_size >= (2LL << 20)) { k = 3; __atomic_fetch_add(&g_upk_seen, 1u, __ATOMIC_RELAXED); }
    g_sfd[s].fd = fd; g_sfd[s].kind = k; g_sfd[s].last_ra = -1;
    return k;
}

static inline void enqueue_async_ra(int fd, off_t off, size_t cnt) {
    if (cnt < 8192u) return;
    uint8_t k = classify_fd_fast(fd);
    if (k < 2) return;
    uint32_t s = (uint32_t)fd & (FD_TRACK_MAX - 1u);
    off_t step = (k == 2) ? (1LL << 20) : (2LL << 20);
    off_t aligned = off & ~(step - 1LL);
    if (g_sfd[s].last_ra == aligned) return;
    g_sfd[s].last_ra = aligned;
    size_t ra_len = (k == 2) ? (2u << 20) : (4u << 20);
    if ((g_ra_w - g_ra_r) < (RA_RING_SZ - 4u)) {
        uint32_t wi = __atomic_fetch_add(&g_ra_w, 1u, __ATOMIC_RELAXED);
        g_ra_ring[wi & (RA_RING_SZ - 1u)].fd = fd;
        g_ra_ring[wi & (RA_RING_SZ - 1u)].off = aligned;
        g_ra_ring[wi & (RA_RING_SZ - 1u)].len = ra_len;
        pthread_cond_signal(&g_ra_cv);
        if (k == 2) __atomic_fetch_add(&g_tfc_ra_cnt, 1u, __ATOMIC_RELAXED);
        else __atomic_fetch_add(&g_upk_ra_cnt, 1u, __ATOMIC_RELAXED);
    }
}

static ssize_t (*g_real_pread64)(int, void*, size_t, off_t) = NULL;
static ssize_t (*g_real_pread64_chk)(int, void*, size_t, off_t, size_t) = NULL;
static ssize_t (*g_real_pread)(int, void*, size_t, off_t) = NULL;
static ssize_t (*g_real_read)(int, void*, size_t) = NULL;
static size_t  (*g_real_fread)(void*, size_t, size_t, FILE*) = NULL;

static ssize_t ak_hk_pread64(int fd, void *buf, size_t cnt, off_t off) {
    enqueue_async_ra(fd, off, cnt);
    return g_real_pread64 ? g_real_pread64(fd, buf, cnt, off) : syscall(__NR_pread64, fd, buf, cnt, off);
}
static ssize_t ak_hk_pread64_chk(int fd, void *buf, size_t cnt, off_t off, size_t buflen) {
    enqueue_async_ra(fd, off, cnt);
    return g_real_pread64_chk ? g_real_pread64_chk(fd, buf, cnt, off, buflen) : syscall(__NR_pread64, fd, buf, cnt, off);
}
static ssize_t ak_hk_pread(int fd, void *buf, size_t cnt, off_t off) {
    enqueue_async_ra(fd, off, cnt);
    return g_real_pread ? g_real_pread(fd, buf, cnt, off) : syscall(__NR_pread64, fd, buf, cnt, off);
}
static ssize_t ak_hk_read(int fd, void *buf, size_t cnt) {
    if (cnt >= 16384u) { off_t c = lseek(fd, 0, SEEK_CUR); if (c >= 0) enqueue_async_ra(fd, c, cnt); }
    return g_real_read ? g_real_read(fd, buf, cnt) : syscall(__NR_read, fd, buf, cnt);
}
static size_t ak_hk_fread(void *ptr, size_t sz, size_t nmemb, FILE *fp) {
    size_t tot = sz * nmemb;
    if (fp && tot >= 16384u) { int fd = fileno(fp); if (fd >= 3) { off_t c = lseek(fd, 0, SEEK_CUR); if (c >= 0) enqueue_async_ra(fd, c, tot); } }
    return g_real_fread ? g_real_fread(ptr, sz, nmemb, fp) : 0;
}

static long get_used_sys_ram_mb(long *out_kgsl_mb) {
    if (out_kgsl_mb) {
        *out_kgsl_mb = 0;
        FILE *kf = fopen("/sys/class/kgsl/kgsl/page_alloc", "r");
        if (kf) { long long b = 0; if (fscanf(kf, "%lld", &b) == 1) *out_kgsl_mb = (long)(b >> 20); fclose(kf); }
    }
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return 0;
    long tot_kb = 0, avail_kb = 0;
    char ln[128];
    while (fgets(ln, sizeof(ln), f)) {
        if (!strncmp(ln, "MemTotal:", 9)) tot_kb = atol(ln + 9);
        else if (!strncmp(ln, "MemAvailable:", 13)) { avail_kb = atol(ln + 13); break; }
    }
    fclose(f);
    return (tot_kb > avail_kb && tot_kb > 0) ? ((tot_kb - avail_kb) / 1024L) : 0L;
}

static void ak_memgov_tick(uint32_t frameNo) {
    int force_trim = 0;
    if (access("/sdcard/Download/ak_trim.req", F_OK) == 0) {
        unlink("/sdcard/Download/ak_trim.req");
        force_trim = 1;
    }
    if (!force_trim && (frameNo % 90u) != 0u) return;
    long kgsl_mb = 0;
    long used_mb = get_used_sys_ram_mb(&kgsl_mb);
    if (!force_trim && used_mb < 8600L) return;
    for (int s = 0; s < FD_TRACK_MAX; s++) {
        if (g_sfd[s].fd >= 3 && g_sfd[s].kind >= 2) {
            posix_fadvise(g_sfd[s].fd, 0, 0, POSIX_FADV_DONTNEED);
        }
    }
    if ((force_trim || used_mb >= 8950L) && g_sv_dev && p_trimCmdPool) {
        pthread_mutex_lock(&g_cp_mtx);
        for (int i = 0; i < CMDPOOL_MAX; i++) {
            if (g_cmd_pools[i] != 0) p_trimCmdPool(g_sv_dev, g_cmd_pools[i], 0);
        }
        pthread_mutex_unlock(&g_cp_mtx);
    }
    if (force_trim || used_mb >= 9050L) {
        if (!g_fn_mallopt) g_fn_mallopt = (PFN_mallopt_t)dlsym(RTLD_DEFAULT, "mallopt");
        if (g_fn_mallopt) g_fn_mallopt(M_PURGE_ALL, 0);
    }
}

// ============================================================================
// 5. FULL 6,241-SHADER DXBC BOOT PRE-COMPILER (4-THREAD PARALLEL + 0MB RELEASE)
// ============================================================================
typedef int32_t (*PFN_D3D11CreateDevice_t)(void*, uint32_t, void*, uint32_t, const void*, uint32_t, uint32_t, void**, void*, void**);
typedef int32_t (*PFN_D3D11CreateDeviceAndSwapChain_t)(void*, uint32_t, void*, uint32_t, const void*, uint32_t, uint32_t, const void*, void**, void**, void*, void**);
static PFN_D3D11CreateDevice_t g_real_d3d_cd = NULL;
static PFN_D3D11CreateDeviceAndSwapChain_t g_real_d3d_cdsc = NULL;
static void *(*g_real_dlsym)(void*, const char*) = NULL;
static volatile int g_pso_boot_ran = 0;

typedef struct { uint32_t off, sz, stage; } AkDxbcJob;
static uint8_t   *g_pso_pack_mem = NULL;
static AkDxbcJob *g_pso_jobs = NULL;
static uint32_t   g_pso_njobs = 0;
static volatile uint32_t g_pso_next = 0;
static void      *g_pso_d3d_dev = NULL;

static void ak_enforce_mirage_dxvk_env(void) {
    setenv("DXVK_CONFIG", "d3d11.maxDeviceMemory = 1408; d3d11.maxSharedMemory = 640; dxvk.maxChunkSize = 8; dxvk.numCompilerThreads = 3; dxvk.enableMemoryDefrag = True; d3d11.maxImplicitDiscardSize = 48; d3d11.cachedDynamicResources = a; d3d11.maxFrameLatency = 2; dxvk.trackPipelineLifetime = True", 1);
}
static uint32_t parse_dxbc_stage(const uint8_t *bc, uint32_t len) {
    if (len < 48u || memcmp(bc, "DXBC", 4) != 0) return 99u;
    uint32_t nchunks = 0; memcpy(&nchunks, bc + 28, 4);
    if (nchunks > 32u) nchunks = 32u;
    for (uint32_t i = 0; i < nchunks; i++) {
        uint32_t co = 0; memcpy(&co, bc + 32 + i * 4u, 4);
        if (co + 12u <= len) {
            uint32_t fcc = 0; memcpy(&fcc, bc + co, 4);
            if (fcc == 0x52444853u || fcc == 0x58454853u) {
                uint32_t ver = 0; memcpy(&ver, bc + co + 8u, 4);
                return (ver >> 16) & 0xFFFFu;
            }
        }
    }
    return 99u;
}
static void run_mirage_6241_pso_prewarm(void *d3dDev) {
    (void)g_pso_pack_mem; (void)g_pso_jobs; (void)g_pso_njobs;
    (void)g_pso_next; (void)g_pso_d3d_dev;
    if (!d3dDev) return;
    if (__atomic_exchange_n(&g_pso_boot_ran, 1, __ATOMIC_SEQ_CST) != 0) return;
    const char *cdir = getenv("AK_MIRAGE_CACHE_DIR");
    const char *bd = (cdir && *cdir) ? cdir : "/sdcard/Download/ArkhamKnightRecomp";
    char donePath[384], pcPath[384], lb[192];
    snprintf(donePath, sizeof(donePath), "%s/pso_6241.done", bd);
    snprintf(pcPath, sizeof(pcPath), "%s/mirage-vk-pipelines.bin", bd);
    struct stat pst;
    if (access(donePath, F_OK) == 0 && stat(pcPath, &pst) == 0 && pst.st_size > 65536) {
        __atomic_store_n(&g_pw_state, 2u, __ATOMIC_RELAXED);
        ak_pw_sync_shm(2u, 6241u, 6241u);
        sv_log("[MiragePSO] Warm disk cache active -> 0 MB unused shader RAM!");
        return;
    }
    int fd = open("/sdcard/Download/ArkhamKnightRecomp/ak_all_dxbc.pack", O_RDONLY);
    if (fd < 0) { __atomic_store_n(&g_pw_state, 2u, __ATOMIC_RELAXED); ak_pw_sync_shm(2u, 0u, 0u); return; }
    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size < 64) { close(fd); ak_pw_sync_shm(2u, 0u, 0u); return; }
    size_t fsz = (size_t)st.st_size;
    uint8_t *map = (uint8_t *)mmap(NULL, fsz, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (map == MAP_FAILED) { ak_pw_sync_shm(2u, 0u, 0u); return; }
    uint32_t magic = 0, cnt = 0;
    memcpy(&magic, map, 4); memcpy(&cnt, map + 4, 4);
    if (magic != 0x50425844u || cnt == 0u || cnt > 40000u) {
        munmap(map, fsz); ak_pw_sync_shm(2u, 0u, 0u); return;
    }
    uint8_t *abuf = (uint8_t *)malloc(524288u);
    if (!abuf) { munmap(map, fsz); ak_pw_sync_shm(2u, 0u, 0u); return; }
    typedef uint32_t (*PFN_Rel_t)(void*);
    typedef int32_t  (*PFN_CrSh_t)(void*, const void*, size_t, void*, void**);
    void **devVtbl = *(void ***)d3dDev;
    __atomic_store_n(&g_pw_state, 1u, __ATOMIC_RELAXED);
    __atomic_store_n(&g_pw_done, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&g_pw_total, cnt, __ATOMIC_RELAXED);
    ak_pw_sync_shm(1u, 0u, cnt);
    snprintf(lb, sizeof(lb), "[MiragePSO] Cold-baking %u shaders -> disk VkPipelineCache...", cnt);
    sv_log(lb);
    size_t pos = 8; uint32_t ok = 0;
    for (uint32_t i = 0; i < cnt && pos + 5u <= fsz; i++) {
        uint8_t sb = *(map + pos);
        uint32_t bsz = 0; memcpy(&bsz, map + pos + 1u, 4); pos += 5u;
        if (bsz < 48u || bsz > 524288u || pos + bsz > fsz) break;
        memcpy(abuf, map + pos, bsz); pos += bsz;
        uint32_t stg = sb <= 5u ? (uint32_t)sb : parse_dxbc_stage(abuf, bsz);
        uint32_t slot = (stg==0u)?15u:(stg==1u)?12u:(stg==2u)?13u:(stg==3u)?16u:(stg==4u)?17u:(stg==5u)?18u:0u;
        if (slot != 0u && memcmp(abuf, "DXBC", 4) == 0) {
            PFN_CrSh_t fnCr = (PFN_CrSh_t)*(devVtbl + slot);
            void *shObj = NULL;
            if (fnCr && fnCr(d3dDev, abuf, bsz, NULL, &shObj) == 0 && shObj) {
                void **svt = *(void ***)shObj;
                PFN_Rel_t fnR = svt ? (PFN_Rel_t)*(svt + 2) : NULL;
                if (fnR) fnR(shObj);
                ok++;
            }
        }
        __atomic_store_n(&g_pw_done, i + 1u, __ATOMIC_RELAXED);
        if (((i + 1u) & 31u) == 0u || (i + 1u) == cnt) ak_pw_sync_shm(1u, i + 1u, cnt);
    }
    free(abuf); madvise(map, fsz, MADV_DONTNEED); munmap(map, fsz);
    uint32_t prev = __atomic_load_n(&g_gpl_pipes_built, __ATOMIC_RELAXED);
    int idle = 0;
    for (int w = 0; w < 300 && idle < 8; w++) {
        usleep(100000);
        uint32_t cur = __atomic_load_n(&g_gpl_pipes_built, __ATOMIC_RELAXED);
        if (cur == prev && cur > 0u) idle++; else { idle = 0; prev = cur; }
    }
    ak_pcache_save_if_dirty();
    FILE *df = fopen(donePath, "wb");
    if (df) { fputs("OK", df); fclose(df); }
    if (!g_fn_mallopt) g_fn_mallopt = (PFN_mallopt_t)dlsym(RTLD_DEFAULT, "mallopt");
    if (g_fn_mallopt) g_fn_mallopt(M_PURGE_ALL, 0);
    __atomic_store_n(&g_pw_state, 2u, __ATOMIC_RELAXED);
    ak_pw_sync_shm(2u, ok, cnt);
    snprintf(lb, sizeof(lb), "[MiragePSO] Cold-bake COMPLETE -> %u shaders, psos=%u",
        ok, __atomic_load_n(&g_gpl_pipes_built, __ATOMIC_RELAXED));
    sv_log(lb);
}
static int32_t wrap_D3D11CreateDeviceAndSwapChain(void *a0, uint32_t a1, void *a2, uint32_t a3, const void *a4, uint32_t a5, uint32_t a6, const void *a7, void **ppSwap, void **ppDev, void *a10, void **ppCtx) {
    ak_enforce_mirage_dxvk_env(); int32_t hr = g_real_d3d_cdsc(a0, a1, a2, a3, a4, a5, a6, a7, ppSwap, ppDev, a10, ppCtx);
    if (hr == 0 && ppDev && *ppDev) run_mirage_6241_pso_prewarm(*ppDev);
    return hr;
}

static int32_t wrap_D3D11CreateDevice(void *a0, uint32_t a1, void *a2, uint32_t a3, const void *a4, uint32_t a5, uint32_t a6, void **ppDev, void *a8, void **ppCtx) {
    ak_enforce_mirage_dxvk_env(); int32_t hr = g_real_d3d_cd(a0, a1, a2, a3, a4, a5, a6, ppDev, a8, ppCtx);
    if (hr == 0 && ppDev && *ppDev) run_mirage_6241_pso_prewarm(*ppDev);
    return hr;
}

static void *ak_hk_dlsym(void *handle, const char *symbol) {
    void *res = g_real_dlsym ? g_real_dlsym(handle, symbol) : NULL;
    if (res && symbol) {
        if (!strcmp(symbol, "D3D11CreateDeviceAndSwapChain")) {
            g_real_d3d_cdsc = (PFN_D3D11CreateDeviceAndSwapChain_t)res;
            return (void *)wrap_D3D11CreateDeviceAndSwapChain;
        }
        if (!strcmp(symbol, "D3D11CreateDevice")) {
            g_real_d3d_cd = (PFN_D3D11CreateDevice_t)res;
            return (void *)wrap_D3D11CreateDevice;
        }
    }
    return res;
}

// ============================================================================
// 6. 5ms EARLY GOT POLLER + NON-BOUNCING CLUSTER LOCK + MIRAGE fps_adpf_live
// ============================================================================
static void patch_got_table(uintptr_t base, const Elf64_Dyn *dyn, uintptr_t rel_off, size_t rel_sz, int is_rela) {
    const Elf64_Sym *symtab = NULL; const char *strtab = NULL;
    for (const Elf64_Dyn *d = dyn; d->d_tag != DT_NULL; d++) {
        if (d->d_tag == DT_SYMTAB) symtab = (const Elf64_Sym *)(d->d_un.d_ptr < base ? base + d->d_un.d_ptr : d->d_un.d_ptr);
        else if (d->d_tag == DT_STRTAB) strtab = (const char *)(d->d_un.d_ptr < base ? base + d->d_un.d_ptr : d->d_un.d_ptr);
    }
    if (!symtab || !strtab || !rel_off || !rel_sz) return;
    uintptr_t tbl = (rel_off < base) ? (base + rel_off) : rel_off;
    size_t step = is_rela ? sizeof(Elf64_Rela) : sizeof(Elf64_Rel);
    size_t cnt = rel_sz / step;
    long psize = sysconf(_SC_PAGESIZE);
    for (size_t i = 0; i < cnt; i++) {
        const Elf64_Rela *ra = (const Elf64_Rela *)(tbl + i * step);
        uint32_t sym_idx = ELF64_R_SYM(ra->r_info);
        if (!sym_idx) continue;
        const char *sn = strtab + symtab[sym_idx].st_name;
        void *rep = NULL; void **orig_out = NULL;
        if (!strcmp(sn, "dlsym"))            { rep = (void *)ak_hk_dlsym;       orig_out = (void **)&g_real_dlsym; }
        else if (!strcmp(sn, "pread64"))     { rep = (void *)ak_hk_pread64;     orig_out = (void **)&g_real_pread64; }
        else if (!strcmp(sn, "__pread64_chk")){ rep = (void *)ak_hk_pread64_chk; orig_out = (void **)&g_real_pread64_chk; }
        else if (!strcmp(sn, "pread"))       { rep = (void *)ak_hk_pread;       orig_out = (void **)&g_real_pread; }
        else if (!strcmp(sn, "read"))        { rep = (void *)ak_hk_read;        orig_out = (void **)&g_real_read; }
        else if (!strcmp(sn, "fread"))       { rep = (void *)ak_hk_fread;       orig_out = (void **)&g_real_fread; }
        if (!rep) continue;
        void **slot = (void **)(base + ra->r_offset);
        uintptr_t pg = (uintptr_t)slot & ~((uintptr_t)psize - 1u);
        if (mprotect((void *)pg, (size_t)psize, PROT_READ | PROT_WRITE) == 0) {
            if (*slot != rep) { if (orig_out && !*orig_out) *orig_out = *slot; *slot = rep; }
        }
    }
}

static volatile int g_ak_so_hooked = 0;
static int phdr_cb(struct dl_phdr_info *info, size_t sz, void *data) {
    (void)sz; (void)data;
    if (!info->dlpi_name) return 0;
    int is_ak = (strstr(info->dlpi_name, "libarkham_knight.so") != NULL);
    int is_st = (strstr(info->dlpi_name, "libak_streamer.so") != NULL);
    if (!is_ak && !is_st) return 0;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type == PT_DYNAMIC) {
            const Elf64_Dyn *dyn = (const Elf64_Dyn *)(info->dlpi_addr + info->dlpi_phdr[i].p_vaddr);
            uintptr_t jmprel = 0, rela = 0; size_t pltrelsz = 0, relasz = 0; int is_rela = 1;
            for (const Elf64_Dyn *d = dyn; d->d_tag != DT_NULL; d++) {
                if (d->d_tag == DT_JMPREL) jmprel = d->d_un.d_ptr;
                else if (d->d_tag == DT_PLTRELSZ) pltrelsz = d->d_un.d_val;
                else if (d->d_tag == DT_PLTREL) is_rela = (d->d_un.d_val == DT_RELA);
                else if (d->d_tag == DT_RELA) rela = d->d_un.d_ptr;
                else if (d->d_tag == DT_RELASZ) relasz = d->d_un.d_val;
            }
            patch_got_table(info->dlpi_addr, dyn, jmprel, pltrelsz, is_rela);
            patch_got_table(info->dlpi_addr, dyn, rela, relasz, 1);
            if (is_ak) __atomic_store_n(&g_ak_so_hooked, 1, __ATOMIC_RELEASE);
            break;
        }
    }
    return 0;
}

static void *ak_early_got_poller(void *arg) {
    (void)arg;
    for (int i = 0; i < 600; i++) {
        dl_iterate_phdr(phdr_cb, NULL);
        if (__atomic_load_n(&g_ak_so_hooked, __ATOMIC_ACQUIRE)) break;
        usleep(5000);
    }
    return NULL;
}

__attribute__((constructor)) static void ak_v16_ctor(void) {
    unlink("/sdcard/Download/ak_prewarm_prog.shm");
    dl_iterate_phdr(phdr_cb, NULL);
    pthread_t pt, r0, r1;
    if (pthread_create(&pt, NULL, ak_early_got_poller, NULL) == 0) pthread_detach(pt);
    if (pthread_create(&r0, NULL, ak_ra_worker_fn, NULL) == 0) pthread_detach(r0);
    if (pthread_create(&r1, NULL, ak_ra_worker_fn, NULL) == 0) pthread_detach(r1);
}

// Mirage fps_adpf_live + Non-Bouncing Cluster Lock
typedef void* (*PFN_hm_get_t)(void);
typedef void* (*PFN_hm_create_t)(void*, const int32_t*, size_t, int64_t);
typedef void  (*PFN_hm_report_t)(void*, int64_t);
typedef int   (*PFN_hm_set_threads_t)(void*, const int32_t*, size_t);
typedef int   (*PFN_hm_set_eff_t)(void*, int);
typedef void  (*PFN_at_turbo_t)(int);

static void *g_adpf_sess = NULL;
static PFN_hm_report_t g_adpf_report = NULL;
static PFN_hm_set_threads_t g_adpf_set_threads = NULL;
static uint64_t g_prev_present_ns = 0;
static volatile int32_t g_render_tid = 0, g_cs_tid = 0, g_main_tid = 0;

static void ak_adpf_init_once(void) {
    static int done = 0;
    if (done) return;
    done = 1;
    g_main_tid = (int32_t)getpid();
    PFN_at_turbo_t fn_turbo = (PFN_at_turbo_t)dlsym(RTLD_DEFAULT, "adrenotools_set_turbo");
    if (fn_turbo) fn_turbo(1);
    void *la = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (!la) return;
    PFN_hm_get_t p_get = (PFN_hm_get_t)dlsym(la, "APerformanceHint_getManager");
    PFN_hm_create_t p_cr = (PFN_hm_create_t)dlsym(la, "APerformanceHint_createSession");
    g_adpf_report = (PFN_hm_report_t)dlsym(la, "APerformanceHint_reportActualWorkDuration");
    g_adpf_set_threads = (PFN_hm_set_threads_t)dlsym(la, "APerformanceHint_setThreads");
    PFN_hm_set_eff_t p_eff = (PFN_hm_set_eff_t)dlsym(la, "APerformanceHint_setPreferPowerEfficiency");
    if (p_get && p_cr && g_adpf_report) {
        void *mgr = p_get();
        if (mgr) {
            int32_t t0 = (int32_t)syscall(__NR_gettid);
            g_adpf_sess = p_cr(mgr, &t0, 1, 8333333LL);
            if (g_adpf_sess && p_eff) p_eff(g_adpf_sess, 0);
            sv_log(g_adpf_sess ? "[MirageADPF] Live 120Hz/8.3ms ADPF Session ACTIVE (PowerEff=0, Turbo=1)" : "[MirageADPF] Session returned NULL");
        }
    }
}

static void ak_adpf_tick_frame(void) {
    if (!g_adpf_sess || !g_adpf_report) return;
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t now = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
    if (g_prev_present_ns != 0) {
        int64_t dt = (int64_t)(now - g_prev_present_ns);
        if (dt > 2000000LL && dt < 200000000LL) g_adpf_report(g_adpf_sess, dt < 20000000LL ? 20000000LL : dt);
    }
    g_prev_present_ns = now;
}

static long read_cpu_khz(int cpu, const char *node) {
    char p[128]; snprintf(p, sizeof(p), "/sys/devices/system/cpu/cpu%d/cpufreq/%s", cpu, node);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    long v = 0; if (fscanf(f, "%ld", &v) != 1) v = 0; fclose(f);
    return v / 1000L;
}

// Non-bouncing cluster governor: pins each TID ONCE to Prime+Big (CPUs 3..7) or Little (CPUs 0..2)
enum { PIN_TRACK_MAX = 256 };
static int32_t g_pinned_tids[PIN_TRACK_MAX];
static int g_pinned_cnt = 0;

static int is_tid_already_pinned(int32_t tid) {
    for (int i = 0; i < g_pinned_cnt; i++) if (g_pinned_tids[i] == tid) return 1;
    if (g_pinned_cnt < PIN_TRACK_MAX) g_pinned_tids[g_pinned_cnt++] = tid;
    return 0;
}

static void *ak_cluster_governor_fn(void *arg) {
    (void)arg;
    cpu_set_t fast_cls, little_cls;
    CPU_ZERO(&fast_cls); for (int c = 3; c <= 7; c++) CPU_SET(c, &fast_cls);
    CPU_ZERO(&little_cls); for (int c = 0; c <= 2; c++) CPU_SET(c, &little_cls);
    int32_t adpf_tids[12]; int adpf_n = 0;
    for (;;) {
        usleep(3000000);
        DIR *d = opendir("/proc/self/task");
        if (!d) continue;
        int new_adpf = 0;
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            int32_t tid = atoi(de->d_name);
            if (tid <= 0 || is_tid_already_pinned(tid)) continue;
            char cp[64], comm[32]; comm[0] = 0;
            snprintf(cp, sizeof(cp), "/proc/self/task/%d/comm", tid);
            FILE *cf = fopen(cp, "r");
            if (cf) { if (fgets(comm, sizeof(comm), cf)) { for (int q = 0; q < 31 && *(comm + q); q++) if (*(comm + q) == 10 || *(comm + q) == 13) *(comm + q) = 0; } fclose(cf); }
            int is_bg = (strstr(comm, "PhysX") || strstr(comm, "APEX") || strstr(comm, "GC") || strstr(comm, "Finalizer") || strstr(comm, "Audio") || strstr(comm, "FAsync"));
            int is_crit = (!is_bg && (tid == g_main_tid || tid == g_render_tid || tid == g_cs_tid || strstr(comm, "Game") || strstr(comm, "Render") || strstr(comm, "SDL") || strstr(comm, "dxvk-cs") || strstr(comm, "dxvk-submit")));
            if (is_bg) {
                sched_setaffinity(tid, sizeof(little_cls), &little_cls);
                setpriority(PRIO_PROCESS, (id_t)tid, 10);
            } else if (is_crit) {
                sched_setaffinity(tid, sizeof(fast_cls), &fast_cls);
                setpriority(PRIO_PROCESS, (id_t)tid, -20);
                if (adpf_n < 12) { adpf_tids[adpf_n++] = tid; new_adpf = 1; }
            }
        }
        closedir(d);
        if (new_adpf && g_adpf_sess && g_adpf_set_threads && adpf_n > 0) {
            g_adpf_set_threads(g_adpf_sess, adpf_tids, (size_t)adpf_n);
        }
    }
    return NULL;
}

// ============================================================================
// 7. ZERO-LEAK SPIDER-VERSE POSTFX ENGINE + LIVE TELEMETRY
// ============================================================================
enum { MAX_IMGS = 8, MAX_SWAPS = 4 };
typedef struct {
    VkSwapchainKHR sw; uint32_t w, h, fmt, imgCnt; int ready;
    VkImage scImgs[MAX_IMGS]; VkImage srcImg; VkDeviceMemory srcMem; VkImageView srcView;
    VkSampler samp; VkRenderPass rp; VkImageView scViews[MAX_IMGS]; VkFramebuffer fbs[MAX_IMGS];
    VkDescriptorSetLayout dsl; VkPipelineLayout pl; VkShaderModule vs, fs; VkPipeline pipe;
    VkDescriptorPool dp; VkDescriptorSet ds;
    VkCommandPool cp; VkCommandBuffer cbs[MAX_IMGS]; VkSemaphore sems[MAX_IMGS]; VkFence fences[MAX_IMGS];
    uint8_t fenceUsed[MAX_IMGS];
} SvSwapCtx;
static SvSwapCtx g_ctx[MAX_SWAPS];
static uint32_t g_gfx_qfi = 0;
static uint32_t g_frame_no = 0;
static pthread_mutex_t g_sv_mtx = PTHREAD_MUTEX_INITIALIZER;

typedef struct { float resX, resY, timeSec, presetId; float halftone, hatching, outline, cmyk, posterize, pad0, pad1, pad2; } SvPush;
static volatile uint8_t *g_sv_shm = NULL;
static int g_shm_tried = 0;

static void open_sv_shm_once(void) {
    if (g_shm_tried) return;
    g_shm_tried = 1;
    int fd = open("/sdcard/Download/ak_sv_fx.shm", O_CREAT | O_RDWR, 0666);
    if (fd >= 0) {
        ftruncate(fd, 256);
        void *m = mmap(NULL, 256, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        close(fd);
        if (m != MAP_FAILED) g_sv_shm = (volatile uint8_t *)m;
    }
}

static int read_sv_params(SvPush *out) {
    open_sv_shm_once();
    if (!g_sv_shm) return 0;
    int32_t preset = *(volatile int32_t *)(g_sv_shm + 128);
    if (preset <= 0 || preset > 3) return 0;
    int32_t h = *(volatile int32_t *)(g_sv_shm + 132);
    int32_t x = *(volatile int32_t *)(g_sv_shm + 136);
    int32_t o = *(volatile int32_t *)(g_sv_shm + 140);
    int32_t c = *(volatile int32_t *)(g_sv_shm + 144);
    int32_t p = *(volatile int32_t *)(g_sv_shm + 148);
    out->presetId  = (float)preset;
    out->halftone  = (float)(h < 0 ? 0 : (h > 100 ? 100 : h)) * 0.01f;
    out->hatching  = (float)(x < 0 ? 0 : (x > 100 ? 100 : x)) * 0.01f;
    out->outline   = (float)(o < 0 ? 0 : (o > 100 ? 100 : o)) * 0.01f;
    out->cmyk      = (float)(c < 0 ? 0 : (c > 100 ? 100 : c)) * 0.01f;
    out->posterize = (float)(p < 0 ? 0 : (p > 100 ? 100 : p)) * 0.01f;
    return 1;
}

static int find_mem_type(uint32_t typeBits, VkFlags req) {
    if (!g_sv_pd || !p_getMemProps) return 0;
    VkPhysicalDeviceMemoryProperties mp; memset(&mp, 0, sizeof(mp));
    p_getMemProps(g_sv_pd, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++) {
        if ((typeBits & (1u << i)) && ((mp.memoryTypes[i].propertyFlags & req) == req)) return (int)i;
    }
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++) if (typeBits & (1u << i)) return (int)i;
    return 0;
}

static void destroy_ctx_gpu(SvSwapCtx *c) {
    if (!g_sv_dev || !c->ready) { c->ready = 0; return; }
    if (p_waitFences) { for (uint32_t i = 0; i < c->imgCnt; i++) if (c->fences[i] && c->fenceUsed[i]) p_waitFences(g_sv_dev, 1, &c->fences[i], 1, 200000000ULL); }
    for (uint32_t i = 0; i < c->imgCnt; i++) {
        if (c->fbs[i] && p_destroyFB) p_destroyFB(g_sv_dev, c->fbs[i], NULL);
        if (c->scViews[i] && p_destroyView) p_destroyView(g_sv_dev, c->scViews[i], NULL);
    }
    if (c->srcView && p_destroyView) p_destroyView(g_sv_dev, c->srcView, NULL);
    if (c->srcImg && p_destroyImg) p_destroyImg(g_sv_dev, c->srcImg, NULL);
    if (c->srcMem && p_freeMem) p_freeMem(g_sv_dev, c->srcMem, NULL);
    c->srcView = 0; c->srcImg = 0; c->srcMem = 0; c->ready = 0;
}

static int build_ctx_lazy(SvSwapCtx *c) {
    if (c->ready) return 1;
    if (!g_sv_dev || !c->sw || !c->w || !c->h || !p_getSwapImgs) return 0;
    uint32_t cnt = 0;
    if (p_getSwapImgs(g_sv_dev, c->sw, &cnt, NULL) != 0 || cnt == 0) return 0;
    if (cnt > MAX_IMGS) cnt = MAX_IMGS;
    if (p_getSwapImgs(g_sv_dev, c->sw, &cnt, c->scImgs) != 0) return 0;
    c->imgCnt = cnt;
    VkImageCreateInfo ici; memset(&ici, 0, sizeof(ici));
    ici.sType = 14; ici.imageType = 1; ici.format = c->fmt;
    ici.extent.width = c->w; ici.extent.height = c->h; ici.extent.depth = 1;
    ici.mipLevels = 1; ici.arrayLayers = 1; ici.samples = 1; ici.tiling = 0;
    ici.usage = 0x00000002u | 0x00000004u;
    if (p_createImg(g_sv_dev, &ici, NULL, &c->srcImg) != 0) return 0;
    VkMemoryRequirements mr; memset(&mr, 0, sizeof(mr));
    p_getImgMemReq(g_sv_dev, c->srcImg, &mr);
    VkMemoryAllocateInfo mai; memset(&mai, 0, sizeof(mai));
    mai.sType = 5; mai.allocationSize = mr.size; mai.memoryTypeIndex = (uint32_t)find_mem_type(mr.memoryTypeBits, 1u);
    if (p_allocMem(g_sv_dev, &mai, NULL, &c->srcMem) != 0) return 0;
    if (p_bindImgMem(g_sv_dev, c->srcImg, c->srcMem, 0) != 0) return 0;
    VkImageViewCreateInfo vci; memset(&vci, 0, sizeof(vci));
    vci.sType = 15; vci.image = c->srcImg; vci.viewType = 1; vci.format = c->fmt;
    vci.subresourceRange.aspectMask = 1; vci.subresourceRange.levelCount = 1; vci.subresourceRange.layerCount = 1;
    if (p_createView(g_sv_dev, &vci, NULL, &c->srcView) != 0) return 0;
    VkSamplerCreateInfo sci; memset(&sci, 0, sizeof(sci));
    sci.sType = 31; sci.magFilter = 1; sci.minFilter = 1; sci.mipmapMode = 1;
    sci.addressModeU = 2; sci.addressModeV = 2; sci.addressModeW = 2; sci.maxLod = 1.0f;
    if (p_createSampler(g_sv_dev, &sci, NULL, &c->samp) != 0) return 0;
    VkAttachmentDescription att; memset(&att, 0, sizeof(att));
    att.format = c->fmt; att.samples = 1; att.loadOp = 2; att.storeOp = 0;
    att.stencilLoadOp = 2; att.stencilStoreOp = 1; att.initialLayout = 0; att.finalLayout = 1000001002u;
    VkAttachmentReference ref = { 0, 2 };
    VkSubpassDescription sub; memset(&sub, 0, sizeof(sub));
    sub.pipelineBindPoint = 0; sub.colorAttachmentCount = 1; sub.pColorAttachments = &ref;
    VkRenderPassCreateInfo rpci; memset(&rpci, 0, sizeof(rpci));
    rpci.sType = 38; rpci.attachmentCount = 1; rpci.pAttachments = &att; rpci.subpassCount = 1; rpci.pSubpasses = &sub;
    if (p_createRP(g_sv_dev, &rpci, NULL, &c->rp) != 0) return 0;
    for (uint32_t i = 0; i < cnt; i++) {
        vci.image = c->scImgs[i];
        if (p_createView(g_sv_dev, &vci, NULL, &c->scViews[i]) != 0) return 0;
        VkFramebufferCreateInfo fbci; memset(&fbci, 0, sizeof(fbci));
        fbci.sType = 37; fbci.renderPass = c->rp; fbci.attachmentCount = 1; fbci.pAttachments = &c->scViews[i];
        fbci.width = c->w; fbci.height = c->h; fbci.layers = 1;
        if (p_createFB(g_sv_dev, &fbci, NULL, &c->fbs[i]) != 0) return 0;
    }
    VkDescriptorSetLayoutBinding bnd; memset(&bnd, 0, sizeof(bnd));
    bnd.binding = 0; bnd.descriptorType = 1; bnd.descriptorCount = 1; bnd.stageFlags = 0x10;
    VkDescriptorSetLayoutCreateInfo dslci; memset(&dslci, 0, sizeof(dslci));
    dslci.sType = 32; dslci.bindingCount = 1; dslci.pBindings = &bnd;
    if (p_createDSL(g_sv_dev, &dslci, NULL, &c->dsl) != 0) return 0;
    VkPushConstantRange pcr = { 0x10, 0, sizeof(SvPush) };
    VkPipelineLayoutCreateInfo plci; memset(&plci, 0, sizeof(plci));
    plci.sType = 30; plci.setLayoutCount = 1; plci.pSetLayouts = &c->dsl; plci.pushConstantRangeCount = 1; plci.pPushConstantRanges = &pcr;
    if (p_createPL(g_sv_dev, &plci, NULL, &c->pl) != 0) return 0;
    VkShaderModuleCreateInfo smv = { 16, NULL, 0, sizeof(k_sv_vert_spv), k_sv_vert_spv };
    VkShaderModuleCreateInfo smf = { 16, NULL, 0, sizeof(k_sv_frag_spv), k_sv_frag_spv };
    if (p_createSM(g_sv_dev, &smv, NULL, &c->vs) != 0) return 0;
    if (p_createSM(g_sv_dev, &smf, NULL, &c->fs) != 0) return 0;
    VkPipelineShaderStageCreateInfo stg[2]; memset(stg, 0, sizeof(stg));
    stg[0].sType = 18; stg[0].stage = 0x01; stg[0].module = c->vs; stg[0].pName = "main";
    (stg + 1)->sType = 18; (stg + 1)->stage = 0x10; (stg + 1)->module = c->fs; (stg + 1)->pName = stg->pName;
    VkPipelineVertexInputStateCreateInfo vis; memset(&vis, 0, sizeof(vis)); vis.sType = 19;
    VkPipelineInputAssemblyStateCreateInfo ias; memset(&ias, 0, sizeof(ias)); ias.sType = 20; ias.topology = 3;
    VkPipelineViewportStateCreateInfo vps; memset(&vps, 0, sizeof(vps)); vps.sType = 22; vps.viewportCount = 1; vps.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs; memset(&rs, 0, sizeof(rs)); rs.sType = 23; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms; memset(&ms, 0, sizeof(ms)); ms.sType = 24; ms.rasterizationSamples = 1;
    VkPipelineColorBlendAttachmentState cba; memset(&cba, 0, sizeof(cba)); cba.colorWriteMask = 0xF;
    VkPipelineColorBlendStateCreateInfo cbs; memset(&cbs, 0, sizeof(cbs)); cbs.sType = 26; cbs.attachmentCount = 1; cbs.pAttachments = &cba;
    uint32_t dyns[2] = { 0, 1 };
    VkPipelineDynamicStateCreateInfo dsi; memset(&dsi, 0, sizeof(dsi)); dsi.sType = 27; dsi.dynamicStateCount = 2; dsi.pDynamicStates = dyns;
    VkGraphicsPipelineCreateInfo gpci; memset(&gpci, 0, sizeof(gpci));
    gpci.sType = 28; gpci.stageCount = 2; gpci.pStages = stg;
    gpci.pVertexInputState = &vis; gpci.pInputAssemblyState = &ias; gpci.pViewportState = &vps;
    gpci.pRasterizationState = &rs; gpci.pMultisampleState = &ms; gpci.pColorBlendState = &cbs;
    gpci.pDynamicState = &dsi; gpci.layout = c->pl; gpci.renderPass = c->rp;
    if (p_createGP(g_sv_dev, g_mirage_pcache, 1, &gpci, NULL, &c->pipe) != 0) return 0;
    VkDescriptorPoolSize psz = { 1, 2 };
    VkDescriptorPoolCreateInfo dpci = { 33, NULL, 0, 2, 1, &psz };
    if (p_createDP(g_sv_dev, &dpci, NULL, &c->dp) != 0) return 0;
    VkDescriptorSetAllocateInfo dsai = { 34, NULL, c->dp, 1, &c->dsl };
    if (p_allocDS(g_sv_dev, &dsai, &c->ds) != 0) return 0;
    VkDescriptorImageInfo dii = { c->samp, c->srcView, 5 };
    VkWriteDescriptorSet wds; memset(&wds, 0, sizeof(wds));
    wds.sType = 35; wds.dstSet = c->ds; wds.descriptorCount = 1; wds.descriptorType = 1; wds.pImageInfo = &dii;
    p_updateDS(g_sv_dev, 1, &wds, 0, NULL);
    VkCommandPoolCreateInfo cpci = { 39, NULL, 0x02, g_gfx_qfi };
    if (p_createCmdPool(g_sv_dev, &cpci, NULL, &c->cp) != 0) return 0;
    VkCommandBufferAllocateInfo cbai = { 40, NULL, c->cp, 0, cnt };
    if (p_allocCB(g_sv_dev, &cbai, c->cbs) != 0) return 0;
    VkSemaphoreCreateInfo semci = { 9, NULL, 0 };
    VkFenceCreateInfo fci = { 8, NULL, 0 };
    for (uint32_t i = 0; i < cnt; i++) { p_createSem(g_sv_dev, &semci, NULL, &c->sems[i]); p_createFence(g_sv_dev, &fci, NULL, &c->fences[i]); c->fenceUsed[i] = 0; }
    c->ready = 1;
    return 1;
}

void ak_sv_on_instance(void *inst, void *gipa) {
    g_sv_inst = (VkInstance)inst; g_sv_gipa = (PFN_gipa_t)gipa;
    if (g_sv_inst && g_sv_gipa) {
        p_getMemProps = (VkResult(*)(VkPhysicalDevice,VkPhysicalDeviceMemoryProperties*))g_sv_gipa(g_sv_inst, "vkGetPhysicalDeviceMemoryProperties");
        p_getQFProps  = (void(*)(VkPhysicalDevice,uint32_t*,VkQueueFamilyProperties*))g_sv_gipa(g_sv_inst, "vkGetPhysicalDeviceQueueFamilyProperties");
    }
    dl_iterate_phdr(phdr_cb, NULL);
    static int once_boot = 0;
    if (!once_boot) {
        once_boot = 1;
        sv_log("=== AK VK SV V17-ULTIMATE-COMPLETE (6241-PSO + MEMGOV-KGSL + ASYNC-RA + CLUSTER-ADPF) ===");
        ak_adpf_init_once();
        pthread_t gt;
        (void)gt; /* V17: CPU7/CPU6 affinity exclusively owned by libarkham_knight.so */
    }
}

#define SV_GDPA(fn, nm) fn = (__typeof__(fn))g_sv_gdpa(g_sv_dev, nm)
void ak_sv_on_device(void *pd, void *dev, void *gdpa) {
    g_sv_pd = (VkPhysicalDevice)pd; g_sv_dev = (VkDevice)dev; g_sv_gdpa = (PFN_gdpa_t)gdpa;
    if (!g_sv_dev || !g_sv_gdpa) return;
    if (g_sv_pd && p_getQFProps) {
        uint32_t qn = 0; p_getQFProps(g_sv_pd, &qn, NULL);
        if (qn > 0 && qn <= 16) {
            VkQueueFamilyProperties qp[16]; p_getQFProps(g_sv_pd, &qn, qp);
            for (uint32_t i = 0; i < qn; i++) if (qp[i].queueFlags & 1u) { g_gfx_qfi = i; break; }
        }
    }
    SV_GDPA(p_createSwap, "vkCreateSwapchainKHR"); SV_GDPA(p_destroySwap, "vkDestroySwapchainKHR");
    SV_GDPA(p_getSwapImgs, "vkGetSwapchainImagesKHR"); SV_GDPA(p_queuePresent, "vkQueuePresentKHR");
    SV_GDPA(p_queueSubmit, "vkQueueSubmit"); SV_GDPA(p_createImg, "vkCreateImage");
    SV_GDPA(p_destroyImg, "vkDestroyImage"); SV_GDPA(p_getImgMemReq, "vkGetImageMemoryRequirements");
    SV_GDPA(p_allocMem, "vkAllocateMemory"); SV_GDPA(p_freeMem, "vkFreeMemory");
    SV_GDPA(p_bindImgMem, "vkBindImageMemory"); SV_GDPA(p_createView, "vkCreateImageView");
    SV_GDPA(p_destroyView, "vkDestroyImageView"); SV_GDPA(p_createSampler, "vkCreateSampler");
    SV_GDPA(p_createRP, "vkCreateRenderPass"); SV_GDPA(p_createFB, "vkCreateFramebuffer");
    SV_GDPA(p_destroyFB, "vkDestroyFramebuffer"); SV_GDPA(p_createDSL, "vkCreateDescriptorSetLayout");
    SV_GDPA(p_createPL, "vkCreatePipelineLayout"); SV_GDPA(p_createSM, "vkCreateShaderModule");
    SV_GDPA(p_destroySM, "vkDestroyShaderModule");
    SV_GDPA(p_createPipeCache, "vkCreatePipelineCache"); SV_GDPA(p_getPipeCacheData, "vkGetPipelineCacheData");
    SV_GDPA(p_createGP, "vkCreateGraphicsPipelines"); SV_GDPA(p_createCP, "vkCreateComputePipelines");
    SV_GDPA(p_createDP, "vkCreateDescriptorPool"); SV_GDPA(p_allocDS, "vkAllocateDescriptorSets");
    SV_GDPA(p_updateDS, "vkUpdateDescriptorSets"); SV_GDPA(p_createCmdPool, "vkCreateCommandPool");
    SV_GDPA(p_destroyCmdPool, "vkDestroyCommandPool"); SV_GDPA(p_trimCmdPool, "vkTrimCommandPool");
    if (!p_trimCmdPool) SV_GDPA(p_trimCmdPool, "vkTrimCommandPoolKHR");
    SV_GDPA(p_allocCB, "vkAllocateCommandBuffers"); SV_GDPA(p_beginCB, "vkBeginCommandBuffer");
    SV_GDPA(p_endCB, "vkEndCommandBuffer"); SV_GDPA(p_resetCB, "vkResetCommandBuffer");
    SV_GDPA(p_cmdBarrier, "vkCmdPipelineBarrier"); SV_GDPA(p_cmdBlit, "vkCmdBlitImage");
    SV_GDPA(p_cmdBeginRP, "vkCmdBeginRenderPass"); SV_GDPA(p_cmdEndRP, "vkCmdEndRenderPass");
    SV_GDPA(p_cmdBindPipe, "vkCmdBindPipeline"); SV_GDPA(p_cmdBindDS, "vkCmdBindDescriptorSets");
    SV_GDPA(p_cmdPushConst, "vkCmdPushConstants"); SV_GDPA(p_cmdSetVP, "vkCmdSetViewport");
    SV_GDPA(p_cmdSetScissor, "vkCmdSetScissor"); SV_GDPA(p_cmdDraw, "vkCmdDraw");
    SV_GDPA(p_createSem, "vkCreateSemaphore"); SV_GDPA(p_createFence, "vkCreateFence");
    SV_GDPA(p_waitFences, "vkWaitForFences"); SV_GDPA(p_resetFences, "vkResetFences");
    ak_pcache_init(g_sv_dev);
    dl_iterate_phdr(phdr_cb, NULL);
}

int ak_sv_create_swapchain(void *dev, const void *pCI_raw, const void *pAlloc, uint64_t *pSwap) {
    if (!p_createSwap) return -1;
    const VkSwapchainCreateInfoKHR *inCI = (const VkSwapchainCreateInfoKHR *)pCI_raw;
    VkSwapchainCreateInfoKHR modCI = *inCI;
    modCI.imageUsage |= (0x00000010u | 0x00000001u);
    modCI.preTransform = 1u;
    VkResult r = p_createSwap((VkDevice)dev, &modCI, pAlloc, pSwap);
    if (r != 0) r = p_createSwap((VkDevice)dev, inCI, pAlloc, pSwap);
    if (r == 0 && pSwap && *pSwap) {
        pthread_mutex_lock(&g_sv_mtx);
        int slot = 0;
        for (int i = 0; i < MAX_SWAPS; i++) if (g_ctx[i].sw == 0) { slot = i; break; }
        destroy_ctx_gpu(&g_ctx[slot]);
        memset(&g_ctx[slot], 0, sizeof(SvSwapCtx));
        g_ctx[slot].sw = *pSwap; g_ctx[slot].w = modCI.imageExtent.width;
        g_ctx[slot].h = modCI.imageExtent.height; g_ctx[slot].fmt = modCI.imageFormat;
        pthread_mutex_unlock(&g_sv_mtx);
    }
    return (int)r;
}

void ak_sv_destroy_swapchain(void *dev, uint64_t sw) {
    (void)dev;
    pthread_mutex_lock(&g_sv_mtx);
    for (int i = 0; i < MAX_SWAPS; i++) if (g_ctx[i].sw == sw) { destroy_ctx_gpu(&g_ctx[i]); g_ctx[i].sw = 0; }
    pthread_mutex_unlock(&g_sv_mtx);
}

int ak_sv_queue_present(void *q_raw, const void *pPI_raw) {
    if (!p_queuePresent) return -1;
    VkQueue q = (VkQueue)q_raw;
    const VkPresentInfoKHR *pi = (const VkPresentInfoKHR *)pPI_raw;
    g_frame_no++;
    g_cs_tid = (int32_t)syscall(__NR_gettid);
    ak_adpf_tick_frame();
    ak_memgov_tick(g_frame_no);
    if ((g_frame_no % 240u) == 0u) ak_pcache_save_if_dirty();
    if ((g_frame_no % 300u) == 0u) {
        long kgsl_mb = 0;
        long ram_mb = get_used_sys_ram_mb(&kgsl_mb);
        long c7_cur = read_cpu_khz(7, "scaling_cur_freq");
        long c7_max = read_cpu_khz(7, "scaling_max_freq");
        long c6_cur = read_cpu_khz(6, "scaling_cur_freq");
        char lb[240];
        snprintf(lb, sizeof(lb), "Frame %u | RAM=%ldMB KGSL=%ldMB | X4=%ld/%ldMHz Big=%ldMHz | mipClamp=%u | tfc=%u(ra=%u) upk=%u(ra=%u) | dupSkip=%u",
            g_frame_no, ram_mb, kgsl_mb, c7_cur, c7_max, c6_cur, g_mip_clamped_cnt, g_tfc_seen, g_tfc_ra_cnt, g_upk_seen, g_upk_ra_cnt, g_dup_pipe_skipped);
        sv_log(lb);
    }
    if (!pi || pi->swapchainCount == 0 || !pi->pSwapchains || !pi->pImageIndices) return (int)p_queuePresent(q, pi);
    SvPush pc; memset(&pc, 0, sizeof(pc));
    if (!read_sv_params(&pc)) return (int)p_queuePresent(q, pi);

    pthread_mutex_lock(&g_sv_mtx);
    SvSwapCtx *c = NULL;
    VkSwapchainKHR targetSw = pi->pSwapchains[0];
    for (int i = 0; i < MAX_SWAPS; i++) if (g_ctx[i].sw == targetSw) { c = &g_ctx[i]; break; }
    if (!c || (!c->ready && !build_ctx_lazy(c))) { pthread_mutex_unlock(&g_sv_mtx); return (int)p_queuePresent(q, pi); }
    uint32_t idx = pi->pImageIndices[0];
    if (idx >= c->imgCnt) { pthread_mutex_unlock(&g_sv_mtx); return (int)p_queuePresent(q, pi); }
    if (c->fenceUsed[idx]) { p_waitFences(g_sv_dev, 1, &c->fences[idx], 1, 200000000ULL); p_resetFences(g_sv_dev, 1, &c->fences[idx]); } else c->fenceUsed[idx] = 1;
    VkCommandBuffer cb = c->cbs[idx];
    p_resetCB(cb, 0);
    VkCommandBufferBeginInfo bi = { 42, NULL, 1u, NULL };
    p_beginCB(cb, &bi);
    VkImageMemoryBarrier b[2]; memset(b, 0, sizeof(b));
    b[0].sType = 45; b[0].srcAccessMask = 0x100u; b[0].dstAccessMask = 0x800u;
    b[0].oldLayout = 1000001002u; b[0].newLayout = 6; b[0].srcQueueFamilyIndex = ~0u; b[0].dstQueueFamilyIndex = ~0u;
    b[0].image = c->scImgs[idx]; b[0].subresourceRange.aspectMask = 1; b[0].subresourceRange.levelCount = 1; b[0].subresourceRange.layerCount = 1;
    b[1] = b[0]; b[1].srcAccessMask = 0; b[1].dstAccessMask = 0x1000u; b[1].oldLayout = 0; b[1].newLayout = 7; b[1].image = c->srcImg;
    p_cmdBarrier(cb, 0x400u, 0x1000u, 0, 0, NULL, 0, NULL, 2, b);
    VkImageBlit bl; memset(&bl, 0, sizeof(bl));
    bl.srcSubresource.aspectMask = 1; bl.srcSubresource.layerCount = 1; (bl.srcOffsets + 1)->x = (int32_t)c->w; (bl.srcOffsets + 1)->y = (int32_t)c->h; (bl.srcOffsets + 1)->z = 1;
    bl.dstSubresource = bl.srcSubresource; bl.dstOffsets[1] = bl.srcOffsets[1];
    p_cmdBlit(cb, c->scImgs[idx], 6, c->srcImg, 7, 1, &bl, 0);
    VkImageMemoryBarrier b2 = b[1]; b2.srcAccessMask = 0x1000u; b2.dstAccessMask = 0x20u; b2.oldLayout = 7; b2.newLayout = 5;
    p_cmdBarrier(cb, 0x1000u, 0x80u, 0, 0, NULL, 0, NULL, 1, &b2);
    VkRenderPassBeginInfo rbi; memset(&rbi, 0, sizeof(rbi));
    rbi.sType = 43; rbi.renderPass = c->rp; rbi.framebuffer = c->fbs[idx]; rbi.renderArea.extent.width = c->w; rbi.renderArea.extent.height = c->h;
    p_cmdBeginRP(cb, &rbi, 0);
    p_cmdBindPipe(cb, 0, c->pipe);
    VkViewport vp = { 0.0f, 0.0f, (float)c->w, (float)c->h, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {c->w, c->h} };
    p_cmdSetVP(cb, 0, 1, &vp); p_cmdSetScissor(cb, 0, 1, &sc);
    p_cmdBindDS(cb, 0, c->pl, 0, 1, &c->ds, 0, NULL);
    pc.resX = (float)c->w; pc.resY = (float)c->h; pc.timeSec = (float)((g_frame_no / 2) % 100000u) * 0.033f;
    p_cmdPushConst(cb, c->pl, 0x10, 0, sizeof(SvPush), &pc);
    p_cmdDraw(cb, 3, 1, 0, 0);
    p_cmdEndRP(cb); p_endCB(cb);
    VkFlags waitStages[8]; for (int i = 0; i < 8; i++) waitStages[i] = 0x400u;
    uint32_t wcnt = pi->waitSemaphoreCount > 8 ? 8 : pi->waitSemaphoreCount;
    VkSubmitInfo si; memset(&si, 0, sizeof(si));
    si.sType = 4; si.waitSemaphoreCount = wcnt; si.pWaitSemaphores = pi->pWaitSemaphores; si.pWaitDstStageMask = waitStages;
    si.commandBufferCount = 1; si.pCommandBuffers = &cb; si.signalSemaphoreCount = 1; si.pSignalSemaphores = &c->sems[idx];
    VkResult sr = p_queueSubmit(q, 1, &si, c->fences[idx]);
    VkSemaphore outSem = c->sems[idx];
    pthread_mutex_unlock(&g_sv_mtx);
    if (sr != 0) return (int)p_queuePresent(q, pi);
    VkPresentInfoKHR modPI = *pi; modPI.waitSemaphoreCount = 1; modPI.pWaitSemaphores = &outSem;
    return (int)p_queuePresent(q, &modPI);
}
static pthread_mutex_t g_v17_compile_mtx = PTHREAD_MUTEX_INITIALIZER;
int ak_v17_is_post_boot(void) { return __atomic_load_n(&g_pw_state, __ATOMIC_RELAXED) == 2u ? 1 : 0; }
void ak_v17_compile_lock(void) { pthread_mutex_lock(&g_v17_compile_mtx); }
void ak_v17_compile_unlock(void) { pthread_mutex_unlock(&g_v17_compile_mtx); }
int ak_mirage_rpnone_create_rp(VkDevice dev, const VkRenderPassCreateInfo *pCI, const void *pAlloc, VkRenderPass *pRP) {
    if (!p_createRP && g_sv_gdpa && dev) p_createRP = (VkResult(*)(VkDevice,const VkRenderPassCreateInfo*,const void*,VkRenderPass*))g_sv_gdpa(dev, "vkCreateRenderPass");
    if (!p_createRP) return -1;
    if (pCI && pCI->attachmentCount > 0 && pCI->attachmentCount <= 8u && pCI->pAttachments) {
        VkAttachmentDescription atts[8];
        int mod = 0;
        memcpy(atts, pCI->pAttachments, pCI->attachmentCount * sizeof(VkAttachmentDescription));
        for (uint32_t i = 0; i < pCI->attachmentCount; ++i) {
            uint32_t fmt = (atts + i)->format;
            if ((fmt == 124u || fmt == 125u || fmt == 126u) && (atts + i)->stencilStoreOp == 0u) {
                (atts + i)->stencilStoreOp = 1u; mod = 1;
            }
        }
        if (mod) {
            VkRenderPassCreateInfo mci = *pCI; mci.pAttachments = atts;
            VkResult mr = p_createRP(dev, &mci, pAlloc, pRP);
            if (mr == 0) return 0;
        }
    }
    return (int)p_createRP(dev, pCI, pAlloc, pRP);
}
