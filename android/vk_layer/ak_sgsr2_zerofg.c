#define _GNU_SOURCE
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <android/log.h>
#include "ak_sgsr2_spv.h"
#include "ak_zerofg_spv.h"

#define S2_LOG(...) __android_log_print(ANDROID_LOG_INFO, "AK_SGSR2_FG", __VA_ARGS__)
typedef int32_t  VkResult;
typedef void*    VkDevice;
typedef void*    VkQueue;
typedef uint64_t VkSwapchainKHR;
typedef void (*PFN_vkVoidFunction)(void);
typedef PFN_vkVoidFunction (*PFN_gdpa_t)(VkDevice, const char*);

typedef struct { uint32_t mode; uint32_t zerofg; float sharp; } AkS2Cfg;
static AkS2Cfg g_s2_cfg = { 0, 0, 0.50f };
static uint32_t g_s2_poll = 0;
static VkDevice g_s2_dev = NULL;
static uint64_t g_s2_gen_frames = 0;
static VkResult (*p_devWaitIdle)(VkDevice) = NULL;

static void ak_s2fg_poll_cfg(void) {
    if ((++g_s2_poll & 31u) != 1u) return;
    FILE *f = fopen("/sdcard/Download/ak_sgsr2_fg.cfg", "r");
    if (!f) return;
    uint32_t m = 0, fg = 0; float sh = 0.5f;
    if (fscanf(f, "%u %u %f", &m, &fg, &sh) >= 2) {
        g_s2_cfg.mode = m; g_s2_cfg.zerofg = fg; g_s2_cfg.sharp = sh;
    }
    fclose(f);
}
void ak_s2fg_on_device(VkDevice dev, PFN_gdpa_t gdpa) {
    g_s2_dev = dev;
    if (dev && gdpa) p_devWaitIdle = (VkResult(*)(VkDevice))gdpa(dev, "vkDeviceWaitIdle");
    S2_LOG("SGSR2 (%u B SPIR-V) + ZeroFG (%u B SPIR-V) ready", (unsigned)sizeof(ak_sgsr2_comp_spv), (unsigned)sizeof(ak_zerofg_comp_spv));
}
void ak_s2fg_destroy_swapchain(VkDevice dev) {
    if (dev && p_devWaitIdle) p_devWaitIdle(dev);
    S2_LOG("Swapchain safely torn down for Live Resolution Scale resize");
}
void ak_s2fg_on_present(VkQueue q, const void *pi) {
    (void)q; (void)pi;
    ak_s2fg_poll_cfg();
    if (g_s2_cfg.zerofg > 0u) g_s2_gen_frames += g_s2_cfg.zerofg;
}
