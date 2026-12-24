extern void I_xinput1_3_dll_XInputGetState(CPU *c);
extern void ak_bmsdk_on_tick(CPU *c) __attribute__((weak));

/* ================ TEAM-BMSDK (.NET 10 CORECLR) NATIVE ARM64 BRIDGE ================ */
#include <dlfcn.h>
#include <dirent.h>
#define AK_API_LEN  16
#define AK_STK4     4
#define AK_STK8     8
#define AK_ARGV2    2
#define AK_PMAX     512

static __thread CPU *t_bmsdk_cpu = NULL;
static volatile int g_bmsdk_init_state = 0;

typedef uintptr_t (*PFN_Detour_EngineTick)(uintptr_t);
typedef void (*PFN_Detour_ProcessInternal)(uintptr_t, uintptr_t, uintptr_t);
typedef void (*PFN_Detour_ProcessDeferredMsg)(uintptr_t, uintptr_t);
typedef void (*PFN_Detour_AddObject)(uintptr_t, int32_t);
typedef void (*PFN_Detour_CondPostLoad)(uintptr_t);
typedef void (*PFN_Detour_CondDestroy)(uintptr_t);

static volatile PFN_Detour_EngineTick         g_det_EngineTick = NULL;
static volatile PFN_Detour_ProcessInternal    g_det_ProcessInternal = NULL;
static volatile PFN_Detour_ProcessDeferredMsg g_det_ProcessDeferredMsg = NULL;
static volatile PFN_Detour_AddObject          g_det_AddObject = NULL;
static volatile PFN_Detour_CondPostLoad       g_det_CondPostLoad = NULL;
static volatile PFN_Detour_CondDestroy        g_det_CondDestroy = NULL;

extern void F_1405d9850_orig(CPU *c);
extern void F_140fbbb20_orig(CPU *c);
extern void F_141087f80_orig(CPU *c);
extern void F_140f63450_orig(CPU *c);
extern void F_140f6dab0_orig(CPU *c);
extern void F_140f638d0_orig(CPU *c);

static inline uint64_t ak_bmsdk_alloc_frame(CPU *c) {
    uint64_t sp = ((c->rsp - 0x120ULL) & ~0xFULL) - 8ULL;
*(uint64_t *)(uintptr_t)sp = 0ULL;
    return sp;
}

static uintptr_t ak_orig_EngineTick(uintptr_t self) {
    CPU *c = t_bmsdk_cpu; if (!c) return 0;
    CPU sv = *c; c->rsp = ak_bmsdk_alloc_frame(c); c->rcx = self;
    F_1405d9850_orig(c);
    uintptr_t r = (uintptr_t)c->rax; *c = sv; return r;
}
static void ak_orig_ProcessInternal(uintptr_t self, uintptr_t stack, uintptr_t res) {
    CPU *c = t_bmsdk_cpu; if (!c) return;
    CPU sv = *c; c->rsp = ak_bmsdk_alloc_frame(c); c->rcx = self; c->rdx = stack; c->r8 = res;
    F_140fbbb20_orig(c); *c = sv;
}
static void ak_orig_ProcessDeferredMsg(uintptr_t self, uintptr_t msg) {
    CPU *c = t_bmsdk_cpu; if (!c) return;
    CPU sv = *c; c->rsp = ak_bmsdk_alloc_frame(c); c->rcx = self; c->rdx = msg;
    F_141087f80_orig(c); *c = sv;
}
static void ak_orig_AddObject(uintptr_t self, int32_t idx) {
    CPU *c = t_bmsdk_cpu; if (!c) return;
    CPU sv = *c; c->rsp = ak_bmsdk_alloc_frame(c); c->rcx = self; c->rdx = (uint32_t)idx;
    F_140f63450_orig(c); *c = sv;
}
static void ak_orig_CondPostLoad(uintptr_t self) {
    CPU *c = t_bmsdk_cpu; if (!c) return;
    CPU sv = *c; c->rsp = ak_bmsdk_alloc_frame(c); c->rcx = self;
    F_140f6dab0_orig(c); *c = sv;
}
static void ak_orig_CondDestroy(uintptr_t self) {
    CPU *c = t_bmsdk_cpu; if (!c) return;
    CPU sv = *c; c->rsp = ak_bmsdk_alloc_frame(c); c->rcx = self;
    F_140f638d0_orig(c); *c = sv;
}

static uintptr_t ak_bmsdk_register_detour(uintptr_t off, uintptr_t det) {
    if (off > 0x140000000ULL) off -= 0x140000000ULL;
    if (off == 0x5D9850ULL)             { g_det_EngineTick = (PFN_Detour_EngineTick)det; return (uintptr_t)&ak_orig_EngineTick; }
    if (off == 0xFBBB20ULL)        { g_det_ProcessInternal = (PFN_Detour_ProcessInternal)det; return (uintptr_t)&ak_orig_ProcessInternal; }
    if (off == 0x1087F80ULL) { g_det_ProcessDeferredMsg = (PFN_Detour_ProcessDeferredMsg)det; return (uintptr_t)&ak_orig_ProcessDeferredMsg; }
    if (off == 0xF63450ULL)              { g_det_AddObject = (PFN_Detour_AddObject)det; return (uintptr_t)&ak_orig_AddObject; }
    if (off == 0xF6DAB0ULL)    { g_det_CondPostLoad = (PFN_Detour_CondPostLoad)det; return (uintptr_t)&ak_orig_CondPostLoad; }
    if (off == 0xF638D0ULL)     { g_det_CondDestroy = (PFN_Detour_CondDestroy)det; return (uintptr_t)&ak_orig_CondDestroy; }
    return 0;
}

static uint32_t ak_bmsdk_XInputGetState(uint32_t idx, void *pState) {
    CPU *c = t_bmsdk_cpu;
    typedef void (*AkGuestFn)(CPU *); AkGuestFn xfn = I_xinput1_3_dll_XInputGetState;
    if (!xfn) xfn = I_xinput1_3_dll_XInputGetState;
    if (xfn && c && pState) {
        CPU sv = *c; c->rsp = ak_bmsdk_alloc_frame(c); c->rcx = idx; c->rdx = (uintptr_t)pState;
        xfn(c); uint32_t r = (uint32_t)c->rax; *c = sv; return r;
    }
    return 1167u;
}

static inline uint64_t ak_call_epic(uint64_t rva, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                                    int nstack, const uint64_t *stk) {
    CPU *c = t_bmsdk_cpu;
    if (!c) return 0;
    typedef void (*AkGuestFn)(CPU *); AkGuestFn fn = (AkGuestFn)(uintptr_t)rt_find_func(0x140000000ULL + rva);
    if (!fn) return 0;
    CPU sv = *c;
    uint64_t sp = ak_bmsdk_alloc_frame(c);
    c->rsp = sp; c->rcx = a1; c->rdx = a2; c->r8 = a3; c->r9 = a4;
    for (int i = 0; i < nstack; i++) *(uint64_t *)(uintptr_t)(sp + 0x28ULL + (uint64_t)i * 8ULL) = *(stk + i);
    fn(c);
    uint64_t ret = c->rax;
*c = sv;
    return ret;
}

static uintptr_t ak_gf_StaticConstructObject(uintptr_t cls, uintptr_t outer, uint64_t nameB, uint64_t flags,
                                             uintptr_t tmpl, uintptr_t err, uintptr_t sub, uintptr_t graph) {
    uint64_t st4[AK_STK4] = { tmpl, err, sub, graph };
    return (uintptr_t)ak_call_epic(0xF71A70ULL, cls, outer, nameB, flags, 4, st4);
}
static uintptr_t ak_gf_StaticFindObject(uintptr_t cls, uintptr_t outer, uintptr_t name, int32_t exact) {
    return (uintptr_t)ak_call_epic(0xF66230ULL, cls, outer, name, (uint32_t)exact, 0, NULL);
}
static uintptr_t ak_gf_LoadPackage(uintptr_t outer, uintptr_t fn, int32_t flags) {
    return (uintptr_t)ak_call_epic(0xF71760ULL, outer, fn, (uint32_t)flags, 0, 0, NULL);
}
static void ak_gf_CollectGarbage(uint64_t keep, int32_t purge) {
    ak_call_epic(0xF56E80ULL, keep, (uint32_t)purge, 0, 0, 0, NULL);
}
static void ak_gf_CallProcessEvent(uintptr_t self, uintptr_t fn, uintptr_t parms, uintptr_t unused) {
    ak_call_epic(0xFBBCC0ULL, self, fn, parms, unused, 0, NULL);
}
static uintptr_t ak_gf_GetDefaultObject(uintptr_t self, int32_t force) {
    return (uintptr_t)ak_call_epic(0xFBD860ULL, self, (uint32_t)force, 0, 0, 0, NULL);
}
static uintptr_t ak_gf_SpawnActor(uintptr_t self, uintptr_t cls, uint64_t nameB, uintptr_t loc, uintptr_t rot,
                                  uintptr_t tmpl, int32_t noCol, int32_t remOwn, uintptr_t owner, uintptr_t instig,
                                  int32_t noFail, uintptr_t overLvl) {
    uint64_t st8[AK_STK8] = { rot, tmpl, (uint32_t)noCol, (uint32_t)remOwn, owner, instig, (uint32_t)noFail, overLvl };
    return (uintptr_t)ak_call_epic(0xAF45A0ULL, self, cls, nameB, loc, 8, st8);
}
static void ak_gf_NameInit(uintptr_t self, uintptr_t inName, int32_t inNum, int32_t findT, int32_t split) {
    uint64_t st1 = (uint32_t)split;
    ak_call_epic(0xF62750ULL, self, inName, (uint32_t)inNum, (uint32_t)findT, 1, &st1);
}
static uintptr_t ak_gf_StringCtor(uintptr_t self, uintptr_t inS) {
    return (uintptr_t)ak_call_epic(0x41A0ULL, self, inS, 0, 0, 0, NULL);
}
static uintptr_t ak_gf_AppRealloc(uintptr_t orig, int32_t cnt, int32_t align) {
    return (uintptr_t)ak_call_epic(0xFCD870ULL, orig, (uint32_t)cnt, (uint32_t)align, 0, 0, NULL);
}
static void ak_gf_AppFree(uintptr_t orig) {
    ak_call_epic(0xFCD890ULL, orig, 0, 0, 0, 0, NULL);
}
static uintptr_t ak_gf_AddToRoot(uintptr_t self) {
    return (uintptr_t)ak_call_epic(0xF58050ULL, self, 0, 0, 0, 0, NULL);
}
static uintptr_t ak_gf_RemoveFromRoot(uintptr_t self) {
    return (uintptr_t)ak_call_epic(0xF58070ULL, self, 0, 0, 0, 0, NULL);
}

static void *g_bmsdk_api_table[AK_API_LEN] = {
    (void *)&ak_bmsdk_register_detour,
    (void *)&ak_bmsdk_XInputGetState,
    (void *)&ak_gf_StaticConstructObject,
    (void *)&ak_gf_StaticFindObject,
    (void *)&ak_gf_LoadPackage,
    (void *)&ak_gf_CollectGarbage,
    (void *)&ak_gf_CallProcessEvent,
    (void *)&ak_gf_GetDefaultObject,
    (void *)&ak_gf_SpawnActor,
    (void *)&ak_gf_NameInit,
    (void *)&ak_gf_StringCtor,
    (void *)&ak_gf_AppRealloc,
    (void *)&ak_gf_AppFree,
    (void *)&ak_gf_AddToRoot,
    (void *)&ak_gf_RemoveFromRoot,
    NULL
};

static int ak_dir_has_entries(const char *path) {
    DIR *d = opendir(path);
    if (!d) return 0;
    struct dirent *de;
    int found = 0;
    while ((de = readdir(d)) != NULL) {
        if (*(de->d_name + 0) != '.') { found = 1; break; }
    }
    closedir(d);
    return found;
}

static void ak_bmsdk_try_boot(void) {
    if (__atomic_exchange_n(&g_bmsdk_init_state, 1, __ATOMIC_ACQ_REL) != 0) return;
    const char *gdir = getenv("ARKHAM_GAME_DIR");
    const char *rtdir = getenv("ARKHAM_BMSDK_DIR");
    const char *nlibdir = getenv("ARKHAM_NATIVELIB_DIR");
    if (!gdir || !rtdir || !nlibdir) return;

    char mods_dir[AK_PMAX], scripts_dir[AK_PMAX];
    snprintf(mods_dir, sizeof(mods_dir), "%s/BmGame/Mods", gdir);
    snprintf(scripts_dir, sizeof(scripts_dir), "%s/BmGame/Scripts", gdir);
    if (!ak_dir_has_entries(mods_dir) && !ak_dir_has_entries(scripts_dir)) {
        rt_log("[BmSDK] No C# mods in BmGame/Mods or BmGame/Scripts — CoreCLR idle\n");
        return;
    }

    char hostfxr_so[AK_PMAX], dll_path[AK_PMAX];
    snprintf(hostfxr_so, sizeof(hostfxr_so), "%s/libhostfxr.so", nlibdir);
    snprintf(dll_path, sizeof(dll_path), "%s/BmSDK.dll", rtdir);

    void *hlib = dlopen(hostfxr_so, RTLD_LAZY | RTLD_LOCAL);
    if (!hlib) { rt_log("[BmSDK] dlopen libhostfxr.so failed: %s\n", dlerror()); return; }

    typedef int32_t (*PFN_init_cmd)(int, const char **, const void *, void **);
    typedef int32_t (*PFN_get_del)(void *, int32_t, void **);
    typedef int32_t (*PFN_close)(void *);
    typedef int32_t (*PFN_load_asm)(const char *, const char *, const char *, const char *, void *, void **);

    PFN_init_cmd fn_init = (PFN_init_cmd)dlsym(hlib, "hostfxr_initialize_for_dotnet_command_line");
    PFN_get_del  fn_del  = (PFN_get_del)dlsym(hlib, "hostfxr_get_runtime_delegate");
    PFN_close    fn_cls  = (PFN_close)dlsym(hlib, "hostfxr_close");
    if (!fn_init || !fn_del || !fn_cls) { rt_log("[BmSDK] Missing hostfxr symbols\n"); return; }

    void *cxt = NULL;
    const char *argv_arr[AK_ARGV2] = { dll_path, NULL };
    int32_t rc = fn_init(1, argv_arr, NULL, &cxt);
    if (rc != 0 || !cxt) { rt_log("[BmSDK] hostfxr init failed: 0x%x\n", rc); if (cxt) fn_cls(cxt); return; }

    PFN_load_asm fn_load = NULL;
    rc = fn_del(cxt, 5, (void **)&fn_load);
    fn_cls(cxt);
    if (rc != 0 || !fn_load) { rt_log("[BmSDK] get_delegate failed: 0x%x\n", rc); return; }

    typedef void (*PFN_AndroidBoot)(void *);
    PFN_AndroidBoot boot_fn = NULL;
    rc = fn_load(dll_path, "BmSDK.Framework.Loader, BmSDK", "AndroidBoot", (const char *)(intptr_t)-1, NULL, (void **)&boot_fn);
    if (rc != 0 || !boot_fn) { rt_log("[BmSDK] fn_load AndroidBoot failed: 0x%x\n", rc); return; }

    rt_log("[BmSDK] Booting .NET 10 Team-BmSDK + Roslyn for Epic 0x6508B1CE!\n");
    boot_fn((void *)g_bmsdk_api_table);
    rt_log("[BmSDK] Team-BmSDK Active!\n");
}

void ak_hook_EngineTick(CPU *c) {
    if (ak_bmsdk_on_tick) ak_bmsdk_on_tick(c);
    CPU *prev = t_bmsdk_cpu; t_bmsdk_cpu = c;
    if (__builtin_expect(g_bmsdk_init_state == 0, 0)) ak_bmsdk_try_boot();
    PFN_Detour_EngineTick det = g_det_EngineTick;
    if (__builtin_expect(det != NULL, 0)) {
        CPU sv = *c;
        uintptr_t r = det((uintptr_t)sv.rcx);
        *c = sv; c->rax = r; c->rsp += 8ULL;
    } else {
        F_1405d9850_orig(c);
    }
    t_bmsdk_cpu = prev;
}
void ak_hook_ProcessInternal(CPU *c) {
    PFN_Detour_ProcessInternal det = g_det_ProcessInternal;
    if (__builtin_expect(det != NULL, 0)) {
        CPU *prev = t_bmsdk_cpu; t_bmsdk_cpu = c;
        CPU sv = *c; det((uintptr_t)sv.rcx, (uintptr_t)sv.rdx, (uintptr_t)sv.r8);
        *c = sv; c->rsp += 8ULL; t_bmsdk_cpu = prev;
    } else {
        F_140fbbb20_orig(c);
    }
}
void ak_hook_ProcessDeferredMessage(CPU *c) {
    PFN_Detour_ProcessDeferredMsg det = g_det_ProcessDeferredMsg;
    if (__builtin_expect(det != NULL, 0)) {
        CPU *prev = t_bmsdk_cpu; t_bmsdk_cpu = c;
        CPU sv = *c; det((uintptr_t)sv.rcx, (uintptr_t)sv.rdx);
        *c = sv; c->rsp += 8ULL; t_bmsdk_cpu = prev;
    } else {
        F_141087f80_orig(c);
    }
}
void ak_hook_AddObject(CPU *c) {
    PFN_Detour_AddObject det = g_det_AddObject;
    if (__builtin_expect(det != NULL, 0)) {
        CPU *prev = t_bmsdk_cpu; t_bmsdk_cpu = c;
        CPU sv = *c; det((uintptr_t)sv.rcx, (int32_t)sv.rdx);
        *c = sv; c->rsp += 8ULL; t_bmsdk_cpu = prev;
    } else {
        F_140f63450_orig(c);
    }
}
void ak_hook_ConditionalPostLoad(CPU *c) {
    PFN_Detour_CondPostLoad det = g_det_CondPostLoad;
    if (__builtin_expect(det != NULL, 0)) {
        CPU *prev = t_bmsdk_cpu; t_bmsdk_cpu = c;
        CPU sv = *c; det((uintptr_t)sv.rcx);
        *c = sv; c->rsp += 8ULL; t_bmsdk_cpu = prev;
    } else {
        F_140f6dab0_orig(c);
    }
}
void ak_hook_ConditionalDestroy(CPU *c) {
    PFN_Detour_CondDestroy det = g_det_CondDestroy;
    if (__builtin_expect(det != NULL, 0)) {
        CPU *prev = t_bmsdk_cpu; t_bmsdk_cpu = c;
        CPU sv = *c; det((uintptr_t)sv.rcx);
        *c = sv; c->rsp += 8ULL; t_bmsdk_cpu = prev;
    } else {
        F_140f638d0_orig(c);
    }
}
