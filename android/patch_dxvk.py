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

# Ignore VK_SUBOPTIMAL_KHR on Android (landscape preTransform)
import re
pp = 'src/dxvk/dxvk_presenter.cpp'
ps = open(pp).read()
assert 'VK_SUBOPTIMAL_KHR' in ps, 'VK_SUBOPTIMAL_KHR not found'
ps = re.sub(r'((\w+)\s*=\s*[^;]*vk(?:AcquireNextImage|QueuePresent)KHR\([^;]*\);)', r'\1    if (\2 == VK_SUBOPTIMAL_KHR) \2 = VK_SUCCESS;', ps)
ps = ps.replace('== VK_SUBOPTIMAL_KHR', '== (VkResult)0x7FFFFFFF')
open(pp, 'w').write(ps)
print('✅ Patched dxvk_presenter.cpp to ignore VK_SUBOPTIMAL_KHR')
