#include <adrenotools/driver.h>
#include <android/log.h>
#include <vulkan/vulkan.h>
#include <jni.h>
#include <zlib.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "ArkhamVK_V19", __VA_ARGS__)
static const char* kCacheDir = "/sdcard/Download/ArkhamKnightRecomp";
static const char* kDxbcPack = "/sdcard/Download/ak_unique_dxbc.pack";
static const char* kPsoFile  = "/sdcard/Download/ArkhamKnightRecomp/mirage_turnip_pso.bin";
static const char* kStampFile= "/sdcard/Download/ArkhamKnightRecomp/turnip_baked_v19.stamp";
static const char* kLiveFile = "/sdcard/Download/ak_v19_mirage_live.txt";

static void* g_real_vk = nullptr;
static PFN_vkGetInstanceProcAddr g_real_gipa = nullptr;
static PFN_vkGetDeviceProcAddr g_real_gdpa = nullptr;
static PFN_vkCreateInstance g_real_create_inst = nullptr;
static PFN_vkGetPhysicalDeviceProperties g_real_gpdp = nullptr;
static PFN_vkGetPhysicalDeviceMemoryProperties g_real_gpdmp = nullptr;
static PFN_vkGetPhysicalDeviceMemoryProperties2 g_real_gpdmp2 = nullptr;
static PFN_vkGetPhysicalDeviceMemoryProperties2KHR g_real_gpdmp2_khr = nullptr;
static PFN_vkAllocateMemory g_real_alloc = nullptr;
static PFN_vkFreeMemory g_real_free = nullptr;
static PFN_vkCreatePipelineCache g_real_create_pc = nullptr;
static PFN_vkDestroyPipelineCache g_real_destroy_pc = nullptr;
static PFN_vkGetPipelineCacheData g_real_get_pc = nullptr;
static PFN_vkCreateGraphicsPipelines g_real_cgp = nullptr;
static PFN_vkCreateComputePipelines g_real_ccp = nullptr;
static PFN_vkQueuePresentKHR g_real_present = nullptr;

static std::mutex g_mem_mtx;
static std::unordered_map<uint64_t, uint64_t> g_mem_sizes;
static std::atomic<uint64_t> g_live_vram{0};
static std::atomic<uint64_t> g_alloc_ops{0};
static std::atomic<uint64_t> g_pso_loaded_kb{0};
static std::atomic<uint32_t> g_vk_pipes_built{0};
static std::atomic<int32_t>  g_vk_pipes_busy{0};
static VkDevice g_main_dev = VK_NULL_HANDLE;
static VkPipelineCache g_main_pc = VK_NULL_HANDLE;
static uint32_t g_present_cnt = 0;

static std::atomic<uint32_t> g_bake_total{0};
static std::atomic<uint32_t> g_bake_done{0};
static std::atomic<uint32_t> g_bake_fin{0};
static std::string g_pending_stamp;
static std::string g_nlib_dir;
static std::string g_gpu_banner = "ADRENO TURNIP VULKAN ENGINE";

static std::string with_slash(const char* s) {
    std::string r(s ? s : "");
    if (!r.empty() && r.back() != '/') r.push_back('/');
    return r;
}

static void* open_real_driver() {
    if (g_real_vk && g_real_gipa) return g_real_vk;
    const char* hook = getenv("ARKHAM_VK_HOOK_DIR");
    const char* dir  = getenv("ARKHAM_VK_DRIVER_DIR");
    const char* name = getenv("ARKHAM_VK_DRIVER_NAME");
    if (hook && *hook && dir && *dir && name && *name) {
        std::string hdir = with_slash(hook), ddir = with_slash(dir);
        g_real_vk = adrenotools_open_libvulkan(RTLD_NOW, ADRENOTOOLS_DRIVER_CUSTOM, nullptr, hdir.c_str(), ddir.c_str(), name, nullptr, nullptr);
    }
    if (!g_real_vk) g_real_vk = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (g_real_vk) g_real_gipa = (PFN_vkGetInstanceProcAddr)dlsym(g_real_vk, "vkGetInstanceProcAddr");
    return g_real_vk;
}

static std::string make_uuid_stamp(const VkPhysicalDeviceProperties& pr) {
    char hex[64];
    for (int i = 0; i < 16; i++) sprintf(hex + i * 2, "%02x", pr.pipelineCacheUUID[i]);
    hex[32] = 0;
    return std::string(hex) + "_" + std::to_string(pr.driverVersion) + "_" + std::to_string(pr.deviceID);
}

static void save_pso_atomic(VkDevice dev, VkPipelineCache pc) {
    if (!dev || !pc || !g_real_get_pc) return;
    size_t sz = 0;
    if (g_real_get_pc(dev, pc, &sz, nullptr) != VK_SUCCESS || sz < 64 || sz > (384ULL << 20)) return;
    std::vector<uint8_t> buf(sz);
    if (g_real_get_pc(dev, pc, &sz, buf.data()) != VK_SUCCESS) return;
    mkdir(kCacheDir, 0777);
    std::string tmpP = std::string(kPsoFile) + ".tmp";
    FILE* f = fopen(tmpP.c_str(), "wb");
    if (f) { fwrite(buf.data(), 1, sz, f); fclose(f); rename(tmpP.c_str(), kPsoFile); }
}

static void clamp_heaps(VkPhysicalDeviceMemoryProperties* mp) {
    if (!mp) return;
    const VkDeviceSize kMaxHeap = 1850ULL << 20;
    for (uint32_t i = 0; i < mp->memoryHeapCount; i++) {
        if (mp->memoryHeaps[i].size > kMaxHeap) mp->memoryHeaps[i].size = kMaxHeap;
    }
}

static void clamp_props2(VkPhysicalDeviceMemoryProperties2* p2) {
    if (!p2) return;
    clamp_heaps(&p2->memoryProperties);
    const VkDeviceSize kBudget = 1650ULL << 20;
    uint64_t used = g_live_vram.load(std::memory_order_relaxed);
    VkBaseOutStructure* cur = (VkBaseOutStructure*)p2->pNext;
    while (cur) {
        if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT) {
            auto* b = (VkPhysicalDeviceMemoryBudgetPropertiesEXT*)cur;
            for (uint32_t i = 0; i < p2->memoryProperties.memoryHeapCount; i++) {
                b->heapBudget[i] = kBudget;
                if (used > b->heapUsage[i]) b->heapUsage[i] = used;
            }
        }
        cur = cur->pNext;
    }
}

static VKAPI_ATTR void VKAPI_CALL hook_gpdp(VkPhysicalDevice pd, VkPhysicalDeviceProperties* pr) {
    if (g_real_gpdp) g_real_gpdp(pd, pr);
    if (!pr || getenv("ARKHAM_HEADLESS_BAKE")) return;
    std::string st = make_uuid_stamp(*pr);
    FILE* f = fopen(kStampFile, "rb");
    char oldSt[128] = {0};
    if (f) { size_t n = fread(oldSt, 1, 120, f); oldSt[n] = 0; fclose(f); }
    if (oldSt[0] && st != oldSt) unlink(kPsoFile);
}

static VKAPI_ATTR void VKAPI_CALL hook_gpdmp(VkPhysicalDevice pd, VkPhysicalDeviceMemoryProperties* mp) {
    if (g_real_gpdmp) g_real_gpdmp(pd, mp);
    clamp_heaps(mp);
}
static VKAPI_ATTR void VKAPI_CALL hook_gpdmp2(VkPhysicalDevice pd, VkPhysicalDeviceMemoryProperties2* mp2) {
    if (g_real_gpdmp2) g_real_gpdmp2(pd, mp2);
    clamp_props2(mp2);
}
static VKAPI_ATTR void VKAPI_CALL hook_gpdmp2_khr(VkPhysicalDevice pd, VkPhysicalDeviceMemoryProperties2* mp2) {
    if (g_real_gpdmp2_khr) g_real_gpdmp2_khr(pd, mp2);
    else if (g_real_gpdmp2) g_real_gpdmp2(pd, mp2);
    clamp_props2(mp2);
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_alloc(VkDevice dev, const VkMemoryAllocateInfo* ai, const VkAllocationCallbacks* ac, VkDeviceMemory* mem) {
    uint64_t cur = g_live_vram.load(std::memory_order_relaxed);
    if (ai && cur + ai->allocationSize > (2048ULL << 20)) return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    VkResult r = g_real_alloc(dev, ai, ac, mem);
    if (r == VK_SUCCESS && ai && mem) {
        g_live_vram.fetch_add(ai->allocationSize, std::memory_order_relaxed);
        g_alloc_ops.fetch_add(1, std::memory_order_relaxed);
        std::lock_guard<std::mutex> lk(g_mem_mtx);
        g_mem_sizes[(uint64_t)(uintptr_t)(*mem)] = ai->allocationSize;
    }
    return r;
}

static VKAPI_ATTR void VKAPI_CALL hook_free(VkDevice dev, VkDeviceMemory mem, const VkAllocationCallbacks* ac) {
    if (mem) {
        uint64_t sz = 0;
        { std::lock_guard<std::mutex> lk(g_mem_mtx); auto it = g_mem_sizes.find((uint64_t)(uintptr_t)mem); if (it != g_mem_sizes.end()) { sz = it->second; g_mem_sizes.erase(it); } }
        if (sz) g_live_vram.fetch_sub(sz, std::memory_order_relaxed);
    }
    if (g_real_free) g_real_free(dev, mem, ac);
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_create_pc(VkDevice dev, const VkPipelineCacheCreateInfo* ci, const VkAllocationCallbacks* ac, VkPipelineCache* pc) {
    VkResult r = VK_ERROR_INITIALIZATION_FAILED;
    if (ci && ci->initialDataSize == 0) {
        FILE* f = fopen(kPsoFile, "rb");
        if (f) {
            fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
            if (sz > 64 && sz < (384L << 20)) {
                std::vector<uint8_t> d((size_t)sz);
                if (fread(d.data(), 1, (size_t)sz, f) == (size_t)sz) {
                    VkPipelineCacheCreateInfo mci = *ci;
                    mci.initialDataSize = (size_t)sz; mci.pInitialData = d.data();
                    r = g_real_create_pc(dev, &mci, ac, pc);
                    if (r == VK_SUCCESS) g_pso_loaded_kb.store((uint64_t)sz >> 10);
                }
            }
            fclose(f);
        }
    }
    if (r != VK_SUCCESS) r = g_real_create_pc(dev, ci, ac, pc);
    if (r == VK_SUCCESS && pc) { g_main_dev = dev; g_main_pc = *pc; }
    return r;
}

static VKAPI_ATTR void VKAPI_CALL hook_destroy_pc(VkDevice dev, VkPipelineCache pc, const VkAllocationCallbacks* ac) {
    save_pso_atomic(dev, pc);
    if (pc == g_main_pc) g_main_pc = VK_NULL_HANDLE;
    if (g_real_destroy_pc) g_real_destroy_pc(dev, pc, ac);
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_cgp(VkDevice dev, VkPipelineCache pc, uint32_t cnt, const VkGraphicsPipelineCreateInfo* cis, const VkAllocationCallbacks* ac, VkPipeline* pipes) {
    g_vk_pipes_busy.fetch_add(1, std::memory_order_relaxed);
    VkPipelineCache usePc = pc ? pc : g_main_pc;
    VkResult r = g_real_cgp(dev, usePc, cnt, cis, ac, pipes);
    if (r == VK_SUCCESS) g_vk_pipes_built.fetch_add(cnt, std::memory_order_relaxed);
    g_vk_pipes_busy.fetch_sub(1, std::memory_order_relaxed);
    return r;
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_ccp(VkDevice dev, VkPipelineCache pc, uint32_t cnt, const VkComputePipelineCreateInfo* cis, const VkAllocationCallbacks* ac, VkPipeline* pipes) {
    g_vk_pipes_busy.fetch_add(1, std::memory_order_relaxed);
    VkPipelineCache usePc = pc ? pc : g_main_pc;
    VkResult r = g_real_ccp(dev, usePc, cnt, cis, ac, pipes);
    if (r == VK_SUCCESS) g_vk_pipes_built.fetch_add(cnt, std::memory_order_relaxed);
    g_vk_pipes_busy.fetch_sub(1, std::memory_order_relaxed);
    return r;
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_present(VkQueue q, const VkPresentInfoKHR* pi) {
    uint32_t fn = ++g_present_cnt;
    if ((fn % 180u) == 0u) {
        FILE* lf = fopen(kLiveFile, "w");
        if (lf) {
            fprintf(lf, "Frame=%u VRAM_Live=%lluMB Budget=1650MB PSO_Loaded=%lluMB Pipes=%u Ops=%llu\n",
                fn, (unsigned long long)(g_live_vram.load() >> 20), (unsigned long long)(g_pso_loaded_kb.load() >> 10),
                g_vk_pipes_built.load(), (unsigned long long)g_alloc_ops.load());
            fclose(lf);
        }
    }
    if ((fn % 900u) == 0u && g_main_dev && g_main_pc) save_pso_atomic(g_main_dev, g_main_pc);
    return g_real_present(q, pi);
}

static PFN_vkVoidFunction resolve_dev_hook(VkDevice dev, const char* nm) {
    if (!nm || !g_real_gdpa) return nullptr;
    if (dev) {
        if (!g_real_alloc) g_real_alloc = (PFN_vkAllocateMemory)g_real_gdpa(dev, "vkAllocateMemory");
        if (!g_real_free) g_real_free = (PFN_vkFreeMemory)g_real_gdpa(dev, "vkFreeMemory");
        if (!g_real_create_pc) g_real_create_pc = (PFN_vkCreatePipelineCache)g_real_gdpa(dev, "vkCreatePipelineCache");
        if (!g_real_destroy_pc) g_real_destroy_pc = (PFN_vkDestroyPipelineCache)g_real_gdpa(dev, "vkDestroyPipelineCache");
        if (!g_real_get_pc) g_real_get_pc = (PFN_vkGetPipelineCacheData)g_real_gdpa(dev, "vkGetPipelineCacheData");
        if (!g_real_cgp) g_real_cgp = (PFN_vkCreateGraphicsPipelines)g_real_gdpa(dev, "vkCreateGraphicsPipelines");
        if (!g_real_ccp) g_real_ccp = (PFN_vkCreateComputePipelines)g_real_gdpa(dev, "vkCreateComputePipelines");
        if (!g_real_present) g_real_present = (PFN_vkQueuePresentKHR)g_real_gdpa(dev, "vkQueuePresentKHR");
    }
    if (!strcmp(nm, "vkAllocateMemory") && g_real_alloc) return (PFN_vkVoidFunction)hook_alloc;
    if (!strcmp(nm, "vkFreeMemory") && g_real_free) return (PFN_vkVoidFunction)hook_free;
    if (!strcmp(nm, "vkCreatePipelineCache") && g_real_create_pc) return (PFN_vkVoidFunction)hook_create_pc;
    if (!strcmp(nm, "vkDestroyPipelineCache") && g_real_destroy_pc) return (PFN_vkVoidFunction)hook_destroy_pc;
    if (!strcmp(nm, "vkCreateGraphicsPipelines") && g_real_cgp) return (PFN_vkVoidFunction)hook_cgp;
    if (!strcmp(nm, "vkCreateComputePipelines") && g_real_ccp) return (PFN_vkVoidFunction)hook_ccp;
    if (!strcmp(nm, "vkQueuePresentKHR") && g_real_present) return (PFN_vkVoidFunction)hook_present;
    return nullptr;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL hook_gdpa(VkDevice dev, const char* nm) {
    if (PFN_vkVoidFunction h = resolve_dev_hook(dev, nm)) return h;
    return g_real_gdpa ? g_real_gdpa(dev, nm) : nullptr;
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_create_inst(const VkInstanceCreateInfo* ci, const VkAllocationCallbacks* ac, VkInstance* inst) {
    VkResult r = g_real_create_inst(ci, ac, inst);
    if (r == VK_SUCCESS && inst && *inst) {
        g_real_gpdp = (PFN_vkGetPhysicalDeviceProperties)g_real_gipa(*inst, "vkGetPhysicalDeviceProperties");
        g_real_gpdmp = (PFN_vkGetPhysicalDeviceMemoryProperties)g_real_gipa(*inst, "vkGetPhysicalDeviceMemoryProperties");
        g_real_gpdmp2 = (PFN_vkGetPhysicalDeviceMemoryProperties2)g_real_gipa(*inst, "vkGetPhysicalDeviceMemoryProperties2");
        g_real_gpdmp2_khr = (PFN_vkGetPhysicalDeviceMemoryProperties2KHR)g_real_gipa(*inst, "vkGetPhysicalDeviceMemoryProperties2KHR");
        g_real_gdpa = (PFN_vkGetDeviceProcAddr)g_real_gipa(*inst, "vkGetDeviceProcAddr");
    }
    return r;
}

extern "C" VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance inst, const char* nm) {
    open_real_driver();
    if (!nm || !g_real_gipa) return nullptr;
    if (!strcmp(nm, "vkGetInstanceProcAddr")) return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
    if (!strcmp(nm, "vkCreateInstance")) {
        g_real_create_inst = (PFN_vkCreateInstance)g_real_gipa(inst, nm);
        return g_real_create_inst ? (PFN_vkVoidFunction)hook_create_inst : nullptr;
    }
    if (inst) {
        if (!strcmp(nm, "vkGetPhysicalDeviceProperties")) { if (!g_real_gpdp) g_real_gpdp = (PFN_vkGetPhysicalDeviceProperties)g_real_gipa(inst, nm); return (PFN_vkVoidFunction)hook_gpdp; }
        if (!strcmp(nm, "vkGetPhysicalDeviceMemoryProperties")) { if (!g_real_gpdmp) g_real_gpdmp = (PFN_vkGetPhysicalDeviceMemoryProperties)g_real_gipa(inst, nm); return (PFN_vkVoidFunction)hook_gpdmp; }
        if (!strcmp(nm, "vkGetPhysicalDeviceMemoryProperties2")) { if (!g_real_gpdmp2) g_real_gpdmp2 = (PFN_vkGetPhysicalDeviceMemoryProperties2)g_real_gipa(inst, nm); return (PFN_vkVoidFunction)hook_gpdmp2; }
        if (!strcmp(nm, "vkGetPhysicalDeviceMemoryProperties2KHR")) { if (!g_real_gpdmp2_khr) g_real_gpdmp2_khr = (PFN_vkGetPhysicalDeviceMemoryProperties2KHR)g_real_gipa(inst, nm); return (PFN_vkVoidFunction)hook_gpdmp2_khr; }
        if (!strcmp(nm, "vkGetDeviceProcAddr")) { if (!g_real_gdpa) g_real_gdpa = (PFN_vkGetDeviceProcAddr)g_real_gipa(inst, nm); return (PFN_vkVoidFunction)hook_gdpa; }
    }
    return g_real_gipa(inst, nm);
}

extern "C" void* arkham_open_vulkan(void) {
    open_real_driver();
    Dl_info inf;
    if (dladdr((void*)&arkham_open_vulkan, &inf) && inf.dli_fname) {
        void* self = dlopen(inf.dli_fname, RTLD_NOW | RTLD_NOLOAD);
        if (self) return self;
    }
    void* s2 = dlopen("libarkham_vk.so", RTLD_NOW);
    return s2 ? s2 : g_real_vk;
}

static int parse_dxbc_stage(const uint8_t* bc, uint32_t len) {
    if (!bc || len < 36 || memcmp(bc, "DXBC", 4) != 0) return -1;
    uint32_t ccnt = 0; memcpy(&ccnt, bc + 28, 4);
    if (ccnt > 32 || 32u + ccnt * 4u > len) return -1;
    for (uint32_t c = 0; c < ccnt; c++) {
        uint32_t coff = 0; memcpy(&coff, bc + 32 + c * 4, 4);
        if (coff + 12 <= len && (!memcmp(bc + coff, "SHDR", 4) || !memcmp(bc + coff, "SHEX", 4))) {
            uint32_t vtok = 0; memcpy(&vtok, bc + coff + 8, 4);
            return (int)((vtok >> 16) & 0xFFFFu);
        }
    }
    return -1;
}

extern "C" JNIEXPORT jint JNICALL Java_com_arkhamrecomp_android_LauncherActivity_nativeCheckBakeNeeded(
    JNIEnv* env, jclass, jstring jHook, jstring jDir, jstring jName) {
    const char* hk = jHook ? env->GetStringUTFChars(jHook, nullptr) : nullptr;
    const char* dr = jDir ? env->GetStringUTFChars(jDir, nullptr) : nullptr;
    const char* nm = jName ? env->GetStringUTFChars(jName, nullptr) : nullptr;
    if (hk && *hk) { g_nlib_dir = hk; setenv("ARKHAM_VK_HOOK_DIR", hk, 1); }
    if (dr && *dr && nm && *nm) { setenv("ARKHAM_VK_DRIVER_DIR", dr, 1); setenv("ARKHAM_VK_DRIVER_NAME", nm, 1); }
    else { unsetenv("ARKHAM_VK_DRIVER_DIR"); unsetenv("ARKHAM_VK_DRIVER_NAME"); }
    if (jHook) env->ReleaseStringUTFChars(jHook, hk);
    if (jDir) env->ReleaseStringUTFChars(jDir, dr);
    if (jName) env->ReleaseStringUTFChars(jName, nm);
    if (access(kDxbcPack, R_OK) != 0) return 0;
    g_real_vk = nullptr; g_real_gipa = nullptr;
    open_real_driver();
    if (!g_real_gipa) return 0;
    auto pCI = (PFN_vkCreateInstance)g_real_gipa(VK_NULL_HANDLE, "vkCreateInstance");
    if (!pCI) return 0;
    VkApplicationInfo app{}; app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO; app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ici{}; ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; ici.pApplicationInfo = &app;
    VkInstance inst = VK_NULL_HANDLE;
    if (pCI(&ici, nullptr, &inst) != VK_SUCCESS || !inst) return 0;
    auto pEnum = (PFN_vkEnumeratePhysicalDevices)g_real_gipa(inst, "vkEnumeratePhysicalDevices");
    auto pProp = (PFN_vkGetPhysicalDeviceProperties)g_real_gipa(inst, "vkGetPhysicalDeviceProperties");
    auto pDI = (PFN_vkDestroyInstance)g_real_gipa(inst, "vkDestroyInstance");
    uint32_t dc = 1; VkPhysicalDevice pd = VK_NULL_HANDLE;
    std::string stamp;
    if (pEnum && pProp && pEnum(inst, &dc, &pd) >= VK_SUCCESS && pd) {
        VkPhysicalDeviceProperties pr{}; pProp(pd, &pr);
        stamp = make_uuid_stamp(pr);
        g_gpu_banner = std::string(pr.deviceName) + " // UUID " + stamp.substr(0, 8);
    }
    if (pDI) pDI(inst, nullptr);
    if (stamp.empty()) return 0;
    FILE* sf = fopen(kStampFile, "rb");
    char oldSt[128] = {0};
    if (sf) { size_t n = fread(oldSt, 1, 120, sf); oldSt[n] = 0; fclose(sf); }
    struct stat pst{};
    if (stamp == oldSt && stat(kPsoFile, &pst) == 0 && pst.st_size > (2L << 20)) return 0;
    unlink(kPsoFile);
    g_pending_stamp = stamp;
    g_bake_total.store(36970); g_bake_done.store(0); g_bake_fin.store(0);
    return 36970;
}

extern "C" JNIEXPORT jstring JNICALL Java_com_arkhamrecomp_android_LauncherActivity_nativeGetGpuBanner(JNIEnv* env, jclass) {
    return env->NewStringUTF(g_gpu_banner.c_str());
}

extern "C" JNIEXPORT jlong JNICALL Java_com_arkhamrecomp_android_LauncherActivity_nativeGetBakeProgress(JNIEnv*, jclass) {
    uint64_t fin = g_bake_fin.load(std::memory_order_relaxed) ? 1ULL : 0ULL;
    uint64_t tot = g_bake_total.load(std::memory_order_relaxed);
    uint64_t dn  = g_bake_done.load(std::memory_order_relaxed);
    return (jlong)((fin << 60) | (tot << 30) | dn);
}

extern "C" JNIEXPORT void JNICALL Java_com_arkhamrecomp_android_LauncherActivity_nativeStartBake(JNIEnv*, jclass) {
    std::thread([]() {
        FILE* pf = fopen(kDxbcPack, "rb");
        if (!pf) { g_bake_fin.store(1); return; }
        fseek(pf, 0, SEEK_END); size_t csz = (size_t)ftell(pf); fseek(pf, 0, SEEK_SET);
        std::vector<uint8_t> cbuf(csz);
        if (fread(cbuf.data(), 1, csz, pf) != csz) { fclose(pf); g_bake_fin.store(1); return; }
        fclose(pf);
        uLongf usz = 128UL << 20;
        uint8_t* raw = (uint8_t*)malloc(usz);
        if (!raw || uncompress(raw, &usz, cbuf.data(), csz) != Z_OK || usz < 16 || memcmp(raw, "AKDX", 4) != 0) {
            if (raw) free(raw);
            g_bake_fin.store(1); return;
        }
        cbuf.clear(); cbuf.shrink_to_fit();
        uint32_t cnt = 0; memcpy(&cnt, raw + 4, 4);
        g_bake_total.store(cnt);
        setenv("ARKHAM_HEADLESS_BAKE", "1", 1);
        setenv("DXVK_WSI_DRIVER", "SDL3", 1);
        setenv("DXVK_CONFIG", "dxvk.enableGraphicsPipelineLibrary=True;dxvk.numCompilerThreads=6;dxvk.maxChunkSize=16", 1);
        std::string nl = with_slash(g_nlib_dir.c_str());
        dlopen((nl + "libSDL3.so").c_str(), RTLD_NOW | RTLD_GLOBAL);
        dlopen((nl + "libdxvk_dxgi.so").c_str(), RTLD_NOW | RTLD_GLOBAL);
        void* d3d = dlopen((nl + "libdxvk_d3d11.so").c_str(), RTLD_NOW | RTLD_GLOBAL);
        typedef int32_t (*PFN_CreateDev)(void*, int, void*, uint32_t, const void*, uint32_t, uint32_t, void**, void*, void**);
        auto fnCreate = d3d ? (PFN_CreateDev)dlsym(d3d, "D3D11CreateDevice") : nullptr;
        void* dev = nullptr; void* ctx = nullptr; uint32_t flOut = 0;
        if (!fnCreate || fnCreate(nullptr, 1, nullptr, 0, nullptr, 0, 7, &dev, &flOut, &ctx) < 0 || !dev) {
            unsetenv("ARKHAM_HEADLESS_BAKE"); free(raw); g_bake_fin.store(1); return;
        }
        typedef uint32_t (*PFN_Rel)(void*);
        typedef int32_t (*PFN_CreateSh)(void*, const void*, size_t, void*, void**);
        void** vtbl = *(void***)dev;
        auto fnVS = (PFN_CreateSh)*(vtbl + 12);
        auto fnGS = (PFN_CreateSh)*(vtbl + 13);
        auto fnPS = (PFN_CreateSh)*(vtbl + 15);
        auto fnHS = (PFN_CreateSh)*(vtbl + 16);
        auto fnDS = (PFN_CreateSh)*(vtbl + 17);
        auto fnCS = (PFN_CreateSh)*(vtbl + 18);
        std::vector<void*> batch; batch.reserve(256);
        std::vector<uint64_t> aligned;
        size_t pos = 8;
        for (uint32_t i = 0; i < cnt; i++) {
            if (pos + 12 > usz) break;
            uint32_t blen = 0; memcpy(&blen, raw + pos + 8, 4);
            pos += 12;
            if (pos + blen > usz) break;
            aligned.resize((blen + 7u) >> 3);
            memcpy(aligned.data(), raw + pos, blen);
            pos += blen;
            int stg = parse_dxbc_stage((const uint8_t*)aligned.data(), blen);
            void* sh = nullptr;
            if (stg == 0) fnPS(dev, aligned.data(), blen, nullptr, &sh);
            else if (stg == 1) fnVS(dev, aligned.data(), blen, nullptr, &sh);
            else if (stg == 2) fnGS(dev, aligned.data(), blen, nullptr, &sh);
            else if (stg == 3) fnHS(dev, aligned.data(), blen, nullptr, &sh);
            else if (stg == 4) fnDS(dev, aligned.data(), blen, nullptr, &sh);
            else if (stg == 5) fnCS(dev, aligned.data(), blen, nullptr, &sh);
            if (sh) batch.push_back(sh);
            g_bake_done.store(i + 1, std::memory_order_relaxed);
            if (batch.size() >= 256 || i + 1 == cnt) {
                uint32_t prev = g_vk_pipes_built.load();
                int idleTicks = 0;
                for (int w = 0; w < 400; w++) {
                    usleep(5000);
                    uint32_t now = g_vk_pipes_built.load();
                    if (now == prev && g_vk_pipes_busy.load() <= 0) { if (++idleTicks >= 2) break; }
                    else { prev = now; idleTicks = 0; }
                }
                for (void* s : batch) { void** sv = *(void***)s; ((PFN_Rel)*(sv + 2))(s); }
                batch.clear();
                if (((i + 1) & 4095u) == 0u && g_main_dev && g_main_pc) { save_pso_atomic(g_main_dev, g_main_pc); mallopt(-100, 1); }
            }
        }
        free(raw);
        if (g_main_dev && g_main_pc) save_pso_atomic(g_main_dev, g_main_pc);
        if (ctx) { void** cv = *(void***)ctx; ((PFN_Rel)*(cv + 2))(ctx); }
        void** dv = *(void***)dev; ((PFN_Rel)*(dv + 2))(dev);
        mkdir(kCacheDir, 0777);
        FILE* sf = fopen(kStampFile, "wb");
        if (sf) { fwrite(g_pending_stamp.data(), 1, g_pending_stamp.size(), sf); fclose(sf); }
        unsetenv("ARKHAM_HEADLESS_BAKE");
        setenv("DXVK_CONFIG", "dxgi.maxDeviceMemory=1792;dxvk.enableGraphicsPipelineLibrary=True;dxvk.numCompilerThreads=3;dxvk.maxChunkSize=16;d3d11.maxFrameLatency=2", 1);
        mallopt(-100, 1);
        g_bake_done.store(cnt);
        g_bake_fin.store(1);
    }).detach();
}
