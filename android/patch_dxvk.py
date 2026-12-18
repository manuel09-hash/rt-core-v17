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

s = s.replace('#include "vulkan_loader.h"', '#include "vulkan_loader.h"' + helper, 1)
s = s.replace("libvulkan.so.1", "libvulkan.so")

if "env::loadLibrary(" in s:
    s = s.replace("env::loadLibrary(", "arkham_load_vulkan(")
elif "loadLibrary(" in s:
    s = s.replace("loadLibrary(", "arkham_load_vulkan(")
else:
    raise RuntimeError("Could not find loadLibrary call in vulkan_loader.cpp")

open(p, "w").write(s)
print("Patched", p)
