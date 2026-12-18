p = "src/vulkan/vulkan_loader.cpp"
s = open(p).read()
helper = """
static void* arkham_dlopen_vk(const char* name, int flags) {
  void* a = dlopen("libarkham_vk.so", RTLD_NOW);
  if (a) {
    auto fn = (void*(*)())dlsym(a, "arkham_open_vulkan");
    if (fn) {
      void* h = fn();
      if (h) return h;
    }
  }
  return dlopen("libvulkan.so", flags);
}
"""
s = s.replace("#include <dlfcn.h>", "#include <dlfcn.h>" + helper, 1)
s = s.replace('dlopen("libvulkan.so.1"', 'arkham_dlopen_vk("libvulkan.so"')
open(p, "w").write(s)
print("Patched", p)
