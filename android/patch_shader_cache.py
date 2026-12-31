import os
uf_p = 'src/util/util_file.cpp'
uf = open(uf_p).read()
old_stl = 'StlFile(const std::string& path, FileFlags flags) {'
new_stl = 'StlFile(const std::string& path, FileFlags flags) : m_flags(flags) {'
assert old_stl in uf, 'StlFile ctor not found!'
open(uf_p, 'w').write(uf.replace(old_stl, new_stl, 1))

sc_p = 'src/dxvk/dxvk_shader_cache.cpp'
sc = open(sc_p).read()
assert 'env::getExePath()' in sc, 'getExePath not found in dxvk_shader_cache.cpp!'
sc = sc.replace('std::string exePath = env::getExePath();', 'std::string exePath = ' + chr(34) + '/arkham/BatmanAK.exe' + chr(34) + ';', 1)
sc = sc.replace('createInfo.options.hash()', '0u')
sc = sc.replace('createInfo.options.eq(other.createInfo.options)', 'true')
open(sc_p, 'w').write(sc)
print('OK Patched portable Cloud->Android DxvkShaderCache + StlFile!')
