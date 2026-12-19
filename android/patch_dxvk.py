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
