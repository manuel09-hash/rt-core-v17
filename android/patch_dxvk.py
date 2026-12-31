p = "src/vulkan/vulkan_loader.cpp"
s = open(p).read()

helper = """
#include <dlfcn.h>
static HMODULE arkham_load_vulkan(const char* name) {
  (void)name;
  void* a = dlopen("libarkham_vk.so", RTLD_NOW);
  if (a) {
    auto fn = (void*(*)())dlsym(a, "arkham_open_vulkan");
    if (fn) {
      void* h = fn();
      if (h) return (HMODULE)h;
    }
  }
  return (HMODULE)dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
}
"""

anchor = '#include "../util/util_win32_compat.h"'
assert anchor in s, "missing util_win32_compat.h"
assert "LoadLibraryA(dllName)" in s, "missing LoadLibraryA(dllName)"

s = s.replace(anchor, anchor + helper, 1)
s = s.replace("LoadLibraryA(dllName)", "arkham_load_vulkan(dllName)", 1)
open(p, "w").write(s)
print("Patched", p)

# Ignore VK_SUBOPTIMAL_KHR on Android landscape surfaces
pp = 'src/dxvk/dxvk_presenter.cpp'
ps = open(pp).read()
a1 = 'acquire, VK_NULL_HANDLE, &m_imageIndex);'
a2 = 'm_device->queues().graphics.queueHandle, &info);'
assert a1 in ps and a2 in ps, 'presenter anchors missing'
ps = ps.replace(a1, a1 + ' if (m_acquireStatus == VK_SUBOPTIMAL_KHR) m_acquireStatus = VK_SUCCESS;')
ps = ps.replace(a2, a2 + ' if (status == VK_SUBOPTIMAL_KHR) status = VK_SUCCESS;')
open(pp, 'w').write(ps)
print('Patched src/dxvk/dxvk_presenter.cpp (4 sites)')

# Create Android VkSurfaceKHR directly via DXVK/Turnip loader (dlsym SDL3 to avoid link dep)
wp = 'src/wsi/sdl3/wsi_window_sdl3.cpp'
ws = open(wp).read()
if '<dlfcn.h>' not in ws: ws = '#include <dlfcn.h>' + chr(10) + ws
old = 'return SDL_Vulkan_CreateSurface(window, instance, nullptr, pSurface)'
assert old in ws, 'SDL_Vulkan_CreateSurface anchor not found'
new = (
    '#ifdef __ANDROID__' + chr(10) +
    '    void* sdlLib = dlopen("libSDL3.so", RTLD_LAZY | RTLD_NOLOAD);' + chr(10) +
    '    if (!sdlLib) sdlLib = dlopen("libSDL3.so", RTLD_LAZY);' + chr(10) +
    '    auto pfnGetProps = sdlLib ? reinterpret_cast<uint32_t(*)(SDL_Window*)>(dlsym(sdlLib, "SDL_GetWindowProperties")) : nullptr;' + chr(10) +
    '    auto pfnGetPtr = sdlLib ? reinterpret_cast<void*(*)(uint32_t, const char*, void*)>(dlsym(sdlLib, "SDL_GetPointerProperty")) : nullptr;' + chr(10) +
    '    void* nativeWin = (pfnGetProps && pfnGetPtr) ? pfnGetPtr(pfnGetProps(window), "SDL.window.android.window", nullptr) : nullptr;' + chr(10) +
    '    if (nativeWin && pfnVkGetInstanceProcAddr) {' + chr(10) +
    '      typedef struct { VkStructureType sType; const void* pNext; uint32_t flags; void* window; } VkAndroidSurfCI;' + chr(10) +
    '      typedef VkResult (VKAPI_PTR *PFN_vkCreateAndroidSurf)(VkInstance, const VkAndroidSurfCI*, const VkAllocationCallbacks*, VkSurfaceKHR*);' + chr(10) +
    '      auto pfnCreate = reinterpret_cast<PFN_vkCreateAndroidSurf>(pfnVkGetInstanceProcAddr(instance, "vkCreateAndroidSurfaceKHR"));' + chr(10) +
    '      if (pfnCreate) {' + chr(10) +
    '        VkAndroidSurfCI ci = {}; ci.sType = (VkStructureType)1000008000; ci.window = nativeWin;' + chr(10) +
    '        VkResult vr = pfnCreate(instance, &ci, nullptr, pSurface);' + chr(10) +
    '        Logger::info(str::format("SDL3 WSI: direct vkCreateAndroidSurfaceKHR -> ", int(vr)));' + chr(10) +
    '        return vr;' + chr(10) +
    '      }' + chr(10) +
    '    }' + chr(10) +
    '#endif' + chr(10) +
    '    return SDL_Vulkan_CreateSurface(window, instance, nullptr, pSurface)'
)
ws = ws.replace(old, new, 1)
open(wp, 'w').write(ws)
print('Patched src/wsi/sdl3/wsi_window_sdl3.cpp (dlsym)')

# ---- diag: present status + ANativeWindow info ----
ps = open(pp).read()
m = 'if (status == VK_SUBOPTIMAL_KHR) status = VK_SUCCESS;'
assert m in ps
ps = ps.replace(m, '{ static int n = 0; if (status != VK_SUCCESS || n++ < 3) Logger::warn(str::format("PRESENT status=", int(status))); } ' + m)
open(pp, 'w').write(ps)

ws = open(wp).read()
if '<android/native_window.h>' not in ws:
    ws = '#include <android/native_window.h>' + chr(10) + ws
k = 'Logger::info(str::format("SDL3 WSI: direct vkCreateAndroidSurfaceKHR -> ", int(vr)));'
assert k in ws
ws = ws.replace(k, k + ' Logger::info(str::format("ANW ", ANativeWindow_getWidth((ANativeWindow*)nativeWin), "x", ANativeWindow_getHeight((ANativeWindow*)nativeWin), " fmt=", ANativeWindow_getFormat((ANativeWindow*)nativeWin)));', 1)
open(wp, 'w').write(ws)
print('diag patched')

# ---- diag: present status + ANativeWindow info ----
ps = open(pp).read()
m = 'if (status == VK_SUBOPTIMAL_KHR) status = VK_SUCCESS;'
assert m in ps
ps = ps.replace(m, '{ static int n = 0; if (status != VK_SUCCESS || n++ < 3) Logger::warn(str::format("PRESENT status=", int(status))); } ' + m)
open(pp, 'w').write(ps)
ws = open(wp).read()
k = 'Logger::info(str::format("SDL3 WSI: direct vkCreateAndroidSurfaceKHR -> ", int(vr)));'
assert k in ws
anw = ' { void* al = dlopen("libandroid.so", RTLD_LAZY); auto gw = al ? (int32_t(*)(void*))dlsym(al, "ANativeWindow_getWidth") : nullptr; auto gh = al ? (int32_t(*)(void*))dlsym(al, "ANativeWindow_getHeight") : nullptr; auto gf = al ? (int32_t(*)(void*))dlsym(al, "ANativeWindow_getFormat") : nullptr; if (gw && gh && gf) Logger::info(str::format("ANW ", gw(nativeWin), "x", gh(nativeWin), " fmt=", gf(nativeWin))); }'
ws = ws.replace(k, k + anw, 1)
open(wp, 'w').write(ws)
print('diag patched')

import os, runpy
runpy.run_path(os.path.join(os.path.dirname(__file__), 'patch_dxvk_postfx.py'))

wpt = open(wsi_plat).read()
if '<cstdlib>' not in wpt: wpt = '#include <cstdlib>' + chr(10) + wpt
wpt = wpt.replace('SDL_InitSubSystem(SDL_INIT_VIDEO))', 'SDL_InitSubSystem(SDL_INIT_VIDEO)))')
wpt = wpt.replace('SDL_Init(SDL_INIT_VIDEO))', 'SDL_Init(SDL_INIT_VIDEO)))')
open(wsi_plat, 'w').write(wpt)

uf_p = 'src/util/util_file.cpp'
uf = open(uf_p).read()
uf = uf.replace('StlFile(const std::string& path, FileFlags flags) {', 'StlFile(const std::string& path, FileFlags flags) : m_flags(flags) {', 1)
open(uf_p, 'w').write(uf)
sc_p = 'src/dxvk/dxvk_shader_cache.cpp'
if __import__('os').path.isfile(sc_p):
    sc = open(sc_p).read()
    sc = sc.replace('std::string exePath = env::getExePath();', 'std::string exePath = "/arkham/BatmanAK.exe";', 1)
    open(sc_p, 'w').write(sc)
print('Patched DXVK StlFile m_flags + Android DxvkShaderCache!')

uf_p = 'src/util/util_file.cpp'
if __import__('os').path.isfile(uf_p):
    uf = open(uf_p).read()
    uf = uf.replace('StlFile(const std::string& path, FileFlags flags) {', 'StlFile(const std::string& path, FileFlags flags) : m_flags(flags) {', 1)
    open(uf_p, 'w').write(uf)
sc_p = 'src/dxvk/dxvk_shader_cache.cpp'
if __import__('os').path.isfile(sc_p):
    sc = open(sc_p).read()
    sc = sc.replace('std::string exePath = env::getExePath();', 'std::string exePath = ' + chr(34) + '/arkham/BatmanAK.exe' + chr(34) + ';', 1)
    open(sc_p, 'w').write(sc)
print('OK Patched DXVK StlFile m_flags + Android DxvkShaderCache!')
