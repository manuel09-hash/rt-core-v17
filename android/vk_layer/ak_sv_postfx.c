#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t VkFlags;
typedef int32_t  VkResult;
typedef void*    VkInstance;
typedef void*    VkPhysicalDevice;
typedef void*    VkDevice;
typedef void*    VkQueue;
typedef void*    VkCommandBuffer;
typedef uint64_t VkSwapchainKHR;
typedef uint64_t VkImage;
typedef uint64_t VkImageView;
typedef uint64_t VkPipeline;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkCommandPool;
typedef uint64_t VkRenderPass;
typedef void (*PFN_vkVoidFunction)(void);
typedef PFN_vkVoidFunction (*PFN_gdpa_t)(VkDevice, const char*);

typedef struct { uint32_t width, height, depth; } VkExtent3D;
typedef struct { uint32_t aspectMask, baseMipLevel, levelCount, baseArrayLayer, layerCount; } VkImageSubresourceRange;
typedef struct { uint32_t r, g, b, a; } VkComponentMapping;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; uint32_t imageType;
    uint32_t format; VkExtent3D extent; uint32_t mipLevels, arrayLayers;
    uint32_t samples, tiling; VkFlags usage; uint32_t sharingMode;
    uint32_t queueFamilyIndexCount; const uint32_t *pQueueFamilyIndices;
    uint32_t initialLayout;
} VkImageCreateInfo;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags; VkImage image;
    uint32_t viewType, format; VkComponentMapping components;
    VkImageSubresourceRange subresourceRange;
} VkImageViewCreateInfo;
typedef struct {
    VkFlags flags; uint32_t format, samples, loadOp, storeOp;
    uint32_t stencilLoadOp, stencilStoreOp, initialLayout, finalLayout;
} VkAttachmentDescription;
typedef struct {
    uint32_t sType; const void *pNext; VkFlags flags;
    uint32_t attachmentCount; const VkAttachmentDescription *pAttachments;
    uint32_t subpassCount; const void *pSubpasses;
    uint32_t dependencyCount; const void *pDependencies;
} VkRenderPassCreateInfo;

typedef VkResult (*pfn_createSwap_t)(VkDevice, const void*, const void*, VkSwapchainKHR*);
typedef VkResult (*pfn_queuePresent_t)(VkQueue, const void*);
typedef VkResult (*pfn_createImg_t)(VkDevice, const VkImageCreateInfo*, const void*, VkImage*);
typedef void     (*pfn_destroyImg_t)(VkDevice, VkImage, const void*);
typedef VkResult (*pfn_createView_t)(VkDevice, const VkImageViewCreateInfo*, const void*, VkImageView*);
typedef VkResult (*pfn_createRP_t)(VkDevice, const VkRenderPassCreateInfo*, const void*, VkRenderPass*);
typedef VkResult (*pfn_createGP_t)(VkDevice, VkPipelineCache, uint32_t, const void*, const void*, VkPipeline*);
typedef VkResult (*pfn_createCP_t)(VkDevice, VkPipelineCache, uint32_t, const void*, const void*, VkPipeline*);
typedef VkResult (*pfn_createCmdPool_t)(VkDevice, const void*, const void*, VkCommandPool*);
typedef void     (*pfn_destroyCmdPool_t)(VkDevice, VkCommandPool, const void*);
typedef void     (*pfn_trimCmdPool_t)(VkDevice, VkCommandPool, VkFlags);
typedef VkResult (*pfn_beginCB_t)(VkCommandBuffer, const void*);
typedef void     (*pfn_cmdBindPipe_t)(VkCommandBuffer, uint32_t, VkPipeline);

extern void ak_s2fg_on_device(VkDevice dev, PFN_gdpa_t gdpa);
extern void ak_s2fg_destroy_swapchain(VkDevice dev);
extern void ak_s2fg_on_present(VkQueue q, const void *pi);
static VkDevice g_sv_dev = NULL;
static PFN_gdpa_t g_sv_gdpa = NULL;
static pfn_createSwap_t     p_createSwap = NULL;
static pfn_queuePresent_t   p_queuePresent = NULL;
static pfn_createImg_t      p_createImg = NULL;
static pfn_destroyImg_t     p_destroyImg = NULL;
static pfn_createView_t     p_createView = NULL;
static pfn_createRP_t       p_createRP = NULL;
static pfn_createGP_t       p_createGP = NULL;
static pfn_createCP_t       p_createCP = NULL;
static pfn_createCmdPool_t  p_createCmdPool = NULL;
static pfn_destroyCmdPool_t p_destroyCmdPool = NULL;
static pfn_trimCmdPool_t    p_trimCmdPool = NULL;
static pfn_beginCB_t        p_beginCB = NULL;
static pfn_cmdBindPipe_t    p_cmdBindPipe = NULL;

typedef struct { uintptr_t cb; VkPipeline gfx_pipe; } AkCbState;
static AkCbState g_cb_state[0x40];
typedef struct { uint64_t img; uint16_t max_dim; uint8_t mips; uint8_t is_bc; } AkImgTrack;
static AkImgTrack g_img_tbl[0x2000];
static VkCommandPool g_cmd_pools[0x80];
static pthread_mutex_t g_cp_mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_v17_compile_mtx = PTHREAD_MUTEX_INITIALIZER;
static uint32_t g_frame_no = 0;

void ak_pw_notify_shader(uint32_t addCnt) { (void)addCnt; }
int ak_v17_is_post_boot(void) { return g_frame_no > 120u ? 1 : 0; }
void ak_v17_compile_lock(void) { pthread_mutex_lock(&g_v17_compile_mtx); }
void ak_v17_compile_unlock(void) { pthread_mutex_unlock(&g_v17_compile_mtx); }

int ak_mirage_create_gfx_pipes(VkDevice dev, VkPipelineCache pc, uint32_t cnt, const void *pCI, const void *pAlloc, VkPipeline *pPipes) {
    return p_createGP ? (int)p_createGP(dev, pc, cnt, pCI, pAlloc, pPipes) : -1;
}
int ak_mirage_create_comp_pipes(VkDevice dev, VkPipelineCache pc, uint32_t cnt, const void *pCI, const void *pAlloc, VkPipeline *pPipes) {
    return p_createCP ? (int)p_createCP(dev, pc, cnt, pCI, pAlloc, pPipes) : -1;
}
int ak_encfast_begin_cb(VkCommandBuffer cb, const void *pBI) {
    uint32_t s = (uint32_t)(((uintptr_t)cb >> 4) ^ ((uintptr_t)cb >> 12)) & 0x3Fu;
    (g_cb_state + s)->cb = (uintptr_t)cb;
    (g_cb_state + s)->gfx_pipe = 0;
    return p_beginCB ? (int)p_beginCB(cb, pBI) : -1;
}
void ak_encfast_bind_pipe(VkCommandBuffer cb, uint32_t bindPoint, VkPipeline pipe) {
    if (bindPoint == 0u && pipe != 0) {
        uint32_t s = (uint32_t)(((uintptr_t)cb >> 4) ^ ((uintptr_t)cb >> 12)) & 0x3Fu;
        if ((g_cb_state + s)->cb == (uintptr_t)cb && (g_cb_state + s)->gfx_pipe == pipe) return;
        (g_cb_state + s)->cb = (uintptr_t)cb;
        (g_cb_state + s)->gfx_pipe = pipe;
    }
    if (p_cmdBindPipe) p_cmdBindPipe(cb, bindPoint, pipe);
}

static inline int is_bc_fmt(uint32_t fmt) { return (fmt >= 131u && fmt <= 146u); }
int ak_mipshield_create_image(VkDevice dev, const VkImageCreateInfo *pCI, const void *pAlloc, VkImage *pImg) {
    if (!p_createImg && g_sv_gdpa && dev) p_createImg = (pfn_createImg_t)g_sv_gdpa(dev, "vkCreateImage");
    if (!p_createImg) return -1;
    VkResult r = p_createImg(dev, pCI, pAlloc, pImg);
    if (r == 0 && pCI && pImg && *pImg) {
        uint32_t mx = pCI->extent.width > pCI->extent.height ? pCI->extent.width : pCI->extent.height;
        uint32_t h = (uint32_t)((*pImg >> 4) ^ (*pImg >> 17)) & 0x1FFFu;
        (g_img_tbl + h)->img = *pImg;
        (g_img_tbl + h)->max_dim = mx > 65535u ? 65535u : (uint16_t)mx;
        (g_img_tbl + h)->mips = pCI->mipLevels > 255u ? 255u : (uint8_t)pCI->mipLevels;
        (g_img_tbl + h)->is_bc = (uint8_t)(is_bc_fmt(pCI->format) && pCI->mipLevels >= 4u && mx > 512u);
    }
    return (int)r;
}
void ak_mipshield_destroy_image(VkDevice dev, VkImage img, const void *pAlloc) {
    if (!p_destroyImg && g_sv_gdpa && dev) p_destroyImg = (pfn_destroyImg_t)g_sv_gdpa(dev, "vkDestroyImage");
    if (img) {
        uint32_t h = (uint32_t)((img >> 4) ^ (img >> 17)) & 0x1FFFu;
        if ((g_img_tbl + h)->img == img) (g_img_tbl + h)->img = 0;
    }
    if (p_destroyImg) p_destroyImg(dev, img, pAlloc);
}
int ak_mipshield_create_view(VkDevice dev, const VkImageViewCreateInfo *pCI, const void *pAlloc, VkImageView *pView) {
    if (!p_createView && g_sv_gdpa && dev) p_createView = (pfn_createView_t)g_sv_gdpa(dev, "vkCreateImageView");
    if (!p_createView) return -1;
    if (pCI && pCI->image && pCI->subresourceRange.levelCount >= 3u && is_bc_fmt(pCI->format)) {
        uint32_t h = (uint32_t)((pCI->image >> 4) ^ (pCI->image >> 17)) & 0x1FFFu;
        if ((g_img_tbl + h)->img == pCI->image && (g_img_tbl + h)->is_bc) {
            uint32_t mx = (g_img_tbl + h)->max_dim, skip = 0, cap_px = 1024u;
            while ((mx >> skip) > cap_px && (pCI->subresourceRange.baseMipLevel + skip + 1u) < (g_img_tbl + h)->mips) skip++;
            if (skip > 0 && pCI->subresourceRange.levelCount > skip) {
                VkImageViewCreateInfo mod = *pCI;
                mod.subresourceRange.baseMipLevel += skip;
                mod.subresourceRange.levelCount -= skip;
                return (int)p_createView(dev, &mod, pAlloc, pView);
            }
        }
    }
    return (int)p_createView(dev, pCI, pAlloc, pView);
}

int ak_memgov_create_cmdpool(VkDevice dev, const void *pCI, const void *pAlloc, VkCommandPool *pPool) {
    if (!p_createCmdPool) return -1;
    VkResult r = p_createCmdPool(dev, pCI, pAlloc, pPool);
    if (r == 0 && pPool && *pPool) {
        pthread_mutex_lock(&g_cp_mtx);
        for (int i = 0; i < 0x80; i++) if (*(g_cmd_pools + i) == 0) { *(g_cmd_pools + i) = *pPool; break; }
        pthread_mutex_unlock(&g_cp_mtx);
    }
    return (int)r;
}
void ak_memgov_destroy_cmdpool(VkDevice dev, VkCommandPool pool, const void *pAlloc) {
    if (pool) {
        pthread_mutex_lock(&g_cp_mtx);
        for (int i = 0; i < 0x80; i++) if (*(g_cmd_pools + i) == pool) *(g_cmd_pools + i) = 0;
        pthread_mutex_unlock(&g_cp_mtx);
    }
    if (p_destroyCmdPool) p_destroyCmdPool(dev, pool, pAlloc);
}

int ak_mirage_rpnone_create_rp(VkDevice dev, const VkRenderPassCreateInfo *pCI, const void *pAlloc, VkRenderPass *pRP) {
    if (!p_createRP && g_sv_gdpa && dev) p_createRP = (pfn_createRP_t)g_sv_gdpa(dev, "vkCreateRenderPass");
    if (!p_createRP) return -1;
    if (pCI && pCI->attachmentCount > 0 && pCI->attachmentCount <= 8u && pCI->pAttachments) {
        VkAttachmentDescription atts[0x10]; int mod = 0;
        memcpy(atts, pCI->pAttachments, pCI->attachmentCount * sizeof(VkAttachmentDescription));
        for (uint32_t i = 0; i < pCI->attachmentCount; ++i) {
            uint32_t fmt = (atts + i)->format;
            if ((fmt == 124u || fmt == 125u || fmt == 126u) && (atts + i)->stencilStoreOp == 0u) {
                (atts + i)->stencilStoreOp = 1u; mod = 1;
            }
        }
        if (mod) {
            VkRenderPassCreateInfo mci = *pCI; mci.pAttachments = atts;
            if (p_createRP(dev, &mci, pAlloc, pRP) == 0) return 0;
        }
    }
    return (int)p_createRP(dev, pCI, pAlloc, pRP);
}

void ak_sv_on_instance(void *inst, void *gipa) { (void)inst; (void)gipa; }
void ak_sv_on_device(void *pd, void *dev, void *gdpa) {
    ak_s2fg_on_device(pd, dev);
    (void)pd; g_sv_dev = (VkDevice)dev; g_sv_gdpa = (PFN_gdpa_t)gdpa;
    if (!g_sv_dev || !g_sv_gdpa) return;
    p_createSwap     = (pfn_createSwap_t)g_sv_gdpa(g_sv_dev, "vkCreateSwapchainKHR");
    p_queuePresent   = (pfn_queuePresent_t)g_sv_gdpa(g_sv_dev, "vkQueuePresentKHR");
    p_createImg      = (pfn_createImg_t)g_sv_gdpa(g_sv_dev, "vkCreateImage");
    p_destroyImg     = (pfn_destroyImg_t)g_sv_gdpa(g_sv_dev, "vkDestroyImage");
    p_createView     = (pfn_createView_t)g_sv_gdpa(g_sv_dev, "vkCreateImageView");
    p_createRP       = (pfn_createRP_t)g_sv_gdpa(g_sv_dev, "vkCreateRenderPass");
    p_createGP       = (pfn_createGP_t)g_sv_gdpa(g_sv_dev, "vkCreateGraphicsPipelines");
    p_createCP       = (pfn_createCP_t)g_sv_gdpa(g_sv_dev, "vkCreateComputePipelines");
    p_createCmdPool  = (pfn_createCmdPool_t)g_sv_gdpa(g_sv_dev, "vkCreateCommandPool");
    p_destroyCmdPool = (pfn_destroyCmdPool_t)g_sv_gdpa(g_sv_dev, "vkDestroyCommandPool");
    p_trimCmdPool    = (pfn_trimCmdPool_t)g_sv_gdpa(g_sv_dev, "vkTrimCommandPool");
    if (!p_trimCmdPool) p_trimCmdPool = (pfn_trimCmdPool_t)g_sv_gdpa(g_sv_dev, "vkTrimCommandPoolKHR");
    p_beginCB        = (pfn_beginCB_t)g_sv_gdpa(g_sv_dev, "vkBeginCommandBuffer");
    p_cmdBindPipe    = (pfn_cmdBindPipe_t)g_sv_gdpa(g_sv_dev, "vkCmdBindPipeline");
}

int ak_sv_create_swapchain(void *dev, const void *pCI_raw, const void *pAlloc, uint64_t *pSwap) {
    return p_createSwap ? (int)p_createSwap((VkDevice)dev, pCI_raw, pAlloc, pSwap) : -1;
}
void ak_sv_destroy_swapchain(void *dev, uint64_t sw) {
    ak_s2fg_destroy_swapchain(g_sv_dev); (void)dev; (void)sw; }
int ak_sv_queue_present(void *q_raw, const void *pPI_raw) {
    ak_s2fg_on_present(q_raw, pPI_raw);
    if (!p_queuePresent) return -1;
    if ((++g_frame_no % 600u) == 0u && g_sv_dev && p_trimCmdPool) {
        pthread_mutex_lock(&g_cp_mtx);
        for (int i = 0; i < 0x80; i++) if (*(g_cmd_pools + i)) p_trimCmdPool(g_sv_dev, *(g_cmd_pools + i), 0);
        pthread_mutex_unlock(&g_cp_mtx);
    }
    return (int)p_queuePresent((VkQueue)q_raw, pPI_raw);
}
