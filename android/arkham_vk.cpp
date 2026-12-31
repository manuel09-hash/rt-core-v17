#include <adrenotools/driver.h>
#include <android/log.h>
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

static const char* kCacheDir = "/sdcard/Download/ArkhamKnightRecomp";
static const char* kPsoFile  = "/sdcard/Download/ArkhamKnightRecomp/mirage_turnip_pso.bin";
static const char* kLiveFile = "/sdcard/Download/ak_v19_mirage_live.txt";

static void* g_real_vk = nullptr;
static PFN_vkGetInstanceProcAddr g_real_gipa = nullptr;
static PFN_vkGetDeviceProcAddr g_real_gdpa = nullptr;
static PFN_vkCreateInstance g_real_create_inst = nullptr;
static PFN_vkCreateDevice g_real_create_dev = nullptr;
static PFN_vkDestroyDevice g_real_destroy_dev = nullptr;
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
static VkDevice g_main_dev = VK_NULL_HANDLE;
static VkPipelineCache g_main_pc = VK_NULL_HANDLE;
static uint32_t g_present_cnt = 0;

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

static VkPipelineCache create_or_load_pso(VkDevice dev) {
    if (!dev || !g_real_create_pc) return VK_NULL_HANDLE;
    VkPipelineCache pc = VK_NULL_HANDLE;
    VkPipelineCacheCreateInfo ci{}; ci.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    FILE* f = fopen(kPsoFile, "rb");
    if (f) {
        fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
        if (sz > 64 && sz < (384L << 20)) {
            std::vector<uint8_t> d((size_t)sz);
            if (fread(d.data(), 1, (size_t)sz, f) == (size_t)sz) {
                ci.initialDataSize = (size_t)sz; ci.pInitialData = d.data();
                if (g_real_create_pc(dev, &ci, nullptr, &pc) == VK_SUCCESS && pc) {
                    g_pso_loaded_kb.store((uint64_t)sz >> 10);
                    fclose(f); return pc;
                }
            }
        }
        fclose(f);
    }
    ci.initialDataSize = 0; ci.pInitialData = nullptr;
    g_real_create_pc(dev, &ci, nullptr, &pc);
    return pc;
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

static VKAPI_ATTR VkResult VKAPI_CALL hook_cgp(VkDevice dev, VkPipelineCache pc, uint32_t cnt, const VkGraphicsPipelineCreateInfo* cis, const VkAllocationCallbacks* ac, VkPipeline* pipes) {
    VkResult r = g_real_cgp(dev, pc ? pc : g_main_pc, cnt, cis, ac, pipes);
    if (r == VK_SUCCESS) g_vk_pipes_built.fetch_add(cnt, std::memory_order_relaxed);
    return r;
}
static VKAPI_ATTR VkResult VKAPI_CALL hook_ccp(VkDevice dev, VkPipelineCache pc, uint32_t cnt, const VkComputePipelineCreateInfo* cis, const VkAllocationCallbacks* ac, VkPipeline* pipes) {
    VkResult r = g_real_ccp(dev, pc ? pc : g_main_pc, cnt, cis, ac, pipes);
    if (r == VK_SUCCESS) g_vk_pipes_built.fetch_add(cnt, std::memory_order_relaxed);
    return r;
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_present(VkQueue q, const VkPresentInfoKHR* pi) {
    uint32_t fn = ++g_present_cnt;
    if ((fn % 180u) == 0u) {
        struct stat st{}; long cloudMb = (stat("/sdcard/Download/ArkhamKnightRecomp/BatmanAK.dxvk.bin", &st) == 0) ? (long)(st.st_size >> 20) : 0L;
        FILE* lf = fopen(kLiveFile, "w");
        if (lf) {
            fprintf(lf, "Frame=%u VRAM_Live=%lluMB Budget=1650MB CloudDXVKBin=%ldMB PSO_Loaded=%lluMB Pipes=%u Ops=%llu\n",
                fn, (unsigned long long)(g_live_vram.load() >> 20), cloudMb, (unsigned long long)(g_pso_loaded_kb.load() >> 10),
                g_vk_pipes_built.load(), (unsigned long long)g_alloc_ops.load());
            fclose(lf);
        }
    }
    if ((fn % 900u) == 0u && g_main_dev && g_main_pc) save_pso_atomic(g_main_dev, g_main_pc);
    return g_real_present(q, pi);
}

static void init_dev_ptrs(VkDevice dev) {
    if (!dev || !g_real_gdpa) return;
    g_real_destroy_dev = (PFN_vkDestroyDevice)g_real_gdpa(dev, "vkDestroyDevice");
    g_real_alloc = (PFN_vkAllocateMemory)g_real_gdpa(dev, "vkAllocateMemory");
    g_real_free = (PFN_vkFreeMemory)g_real_gdpa(dev, "vkFreeMemory");
    g_real_create_pc = (PFN_vkCreatePipelineCache)g_real_gdpa(dev, "vkCreatePipelineCache");
    g_real_destroy_pc = (PFN_vkDestroyPipelineCache)g_real_gdpa(dev, "vkDestroyPipelineCache");
    g_real_get_pc = (PFN_vkGetPipelineCacheData)g_real_gdpa(dev, "vkGetPipelineCacheData");
    g_real_cgp = (PFN_vkCreateGraphicsPipelines)g_real_gdpa(dev, "vkCreateGraphicsPipelines");
    g_real_ccp = (PFN_vkCreateComputePipelines)g_real_gdpa(dev, "vkCreateComputePipelines");
    g_real_present = (PFN_vkQueuePresentKHR)g_real_gdpa(dev, "vkQueuePresentKHR");
}

static VKAPI_ATTR void VKAPI_CALL hook_destroy_dev(VkDevice dev, const VkAllocationCallbacks* ac) {
    if (dev && dev == g_main_dev && g_main_pc) {
        save_pso_atomic(dev, g_main_pc);
        if (g_real_destroy_pc) g_real_destroy_pc(dev, g_main_pc, nullptr);
        g_main_pc = VK_NULL_HANDLE; g_main_dev = VK_NULL_HANDLE;
    }
    if (g_real_destroy_dev) g_real_destroy_dev(dev, ac);
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_create_dev(VkPhysicalDevice pd, const VkDeviceCreateInfo* ci, const VkAllocationCallbacks* ac, VkDevice* pDev) {
    VkResult r = g_real_create_dev(pd, ci, ac, pDev);
    if (r == VK_SUCCESS && pDev && *pDev) { init_dev_ptrs(*pDev); g_main_dev = *pDev; g_main_pc = create_or_load_pso(*pDev); }
    return r;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL hook_gdpa(VkDevice dev, const char* nm) {
    if (!nm || !g_real_gdpa) return nullptr;
    if (dev && !g_real_alloc) init_dev_ptrs(dev);
    if (!strcmp(nm, "vkDestroyDevice") && g_real_destroy_dev) return (PFN_vkVoidFunction)hook_destroy_dev;
    if (!strcmp(nm, "vkAllocateMemory") && g_real_alloc) return (PFN_vkVoidFunction)hook_alloc;
    if (!strcmp(nm, "vkFreeMemory") && g_real_free) return (PFN_vkVoidFunction)hook_free;
    if (!strcmp(nm, "vkCreateGraphicsPipelines") && g_real_cgp) return (PFN_vkVoidFunction)hook_cgp;
    if (!strcmp(nm, "vkCreateComputePipelines") && g_real_ccp) return (PFN_vkVoidFunction)hook_ccp;
    if (!strcmp(nm, "vkQueuePresentKHR") && g_real_present) return (PFN_vkVoidFunction)hook_present;
    return g_real_gdpa(dev, nm);
}

static VKAPI_ATTR VkResult VKAPI_CALL hook_create_inst(const VkInstanceCreateInfo* ci, const VkAllocationCallbacks* ac, VkInstance* inst) {
    VkResult r = g_real_create_inst(ci, ac, inst);
    if (r == VK_SUCCESS && inst && *inst) {
        g_real_create_dev = (PFN_vkCreateDevice)g_real_gipa(*inst, "vkCreateDevice");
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
    if (!strcmp(nm, "vkCreateInstance")) { g_real_create_inst = (PFN_vkCreateInstance)g_real_gipa(inst, nm); return g_real_create_inst ? (PFN_vkVoidFunction)hook_create_inst : nullptr; }
    if (inst) {
        if (!strcmp(nm, "vkCreateDevice")) { if (!g_real_create_dev) g_real_create_dev = (PFN_vkCreateDevice)g_real_gipa(inst, nm); return (PFN_vkVoidFunction)hook_create_dev; }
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
