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
import os, re
patched = 0
for root, _, files in os.walk('src'):
    for fn in files:
        if not fn.endswith('.cpp'): continue
        fp = os.path.join(root, fn)
        ps = open(fp).read()
        if 'VK_SUBOPTIMAL_KHR' not in ps: continue
        ns, n = re.subn(
            r'((\w+)\s*=\s*[^;]*vk(?:AcquireNextImage|QueuePresent)KHR\([^;]*\);)',
            r'\1    if (\2 == VK_SUBOPTIMAL_KHR) \2 = VK_SUCCESS;',
            ps)
        if n > 0:
            open(fp, 'w').write(ns)
            print(f'Patched {fp} ({n} sites)')
            patched += n
assert patched > 0, 'No acquire/present sites patched!'
