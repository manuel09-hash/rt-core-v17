#include <SDL.h>
#include <d3d11.h>
#include <zlib.h>
#include <dlfcn.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <thread>
#include <vector>

struct ShItem { int stage; std::vector<uint64_t> words; uint32_t blen; };
static int parse_stage(const uint8_t* bc, uint32_t len) {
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

int main(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "Usage: cloud_baker <pack> <dxgi.so> <d3d11.so>\n"); return 1; }
    SDL_Init(SDL_INIT_VIDEO);
    FILE* pf = fopen(argv[1], "rb");
    if (!pf) { perror("fopen pack"); return 1; }
    fseek(pf, 0, SEEK_END); size_t csz = (size_t)ftell(pf); fseek(pf, 0, SEEK_SET);
    std::vector<uint8_t> cbuf(csz);
    if (fread(cbuf.data(), 1, csz, pf) != csz) return 1;
    fclose(pf);
    uLongf usz = 140UL << 20;
    std::vector<uint8_t> raw(usz);
    if (uncompress(raw.data(), &usz, cbuf.data(), csz) != Z_OK || memcmp(raw.data(), "AKDX", 4) != 0) return 1;
    uint32_t cnt = 0; memcpy(&cnt, raw.data() + 4, 4);
    std::vector<ShItem> items; items.reserve(cnt);
    size_t pos = 8;
    for (uint32_t i = 0; i < cnt; i++) {
        if (pos + 12 > usz) break;
        uint32_t blen = 0; memcpy(&blen, raw.data() + pos + 8, 4); pos += 12;
        if (pos + blen > usz) break;
        ShItem it; it.blen = blen;
        it.words.resize((blen + 7u) >> 3, 0ull);
        memcpy(it.words.data(), raw.data() + pos, blen);
        it.stage = parse_stage((const uint8_t*)it.words.data(), blen);
        items.push_back(std::move(it));
        pos += blen;
    }
    raw.clear(); raw.shrink_to_fit(); cbuf.clear(); cbuf.shrink_to_fit();
    printf("Unpacked %zu unique DXBC shaders. Initializing Cloud DXVK...\n", items.size());
    fflush(stdout);
    void* dxgi = dlopen(argv[2], RTLD_NOW | RTLD_GLOBAL);
    void* d3d  = dlopen(argv[3], RTLD_NOW | RTLD_GLOBAL);
    if (!dxgi || !d3d) { fprintf(stderr, "dlopen failed: %s\n", dlerror()); return 1; }
    typedef HRESULT (*PFN_Create)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
    auto fnCreate = (PFN_Create)dlsym(d3d, "D3D11CreateDevice");
    ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr; D3D_FEATURE_LEVEL fl;
    HRESULT hr = fnCreate ? fnCreate(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, &fl, &ctx) : E_FAIL;
    if (FAILED(hr) || !dev) { fprintf(stderr, "D3D11CreateDevice failed hr=0x%x\n", (unsigned)hr); return 1; }
    printf("D3D11Device READY! Baking %zu shaders on 8 threads...\n", items.size());
    fflush(stdout);
    std::atomic<size_t> nextIdx{0}; std::atomic<size_t> okCnt{0};
    unsigned nth = std::thread::hardware_concurrency(); if (nth < 4) nth = 4; if (nth > 8) nth = 8;
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < nth; t++) {
        pool.emplace_back([&]() {
            while (true) {
                size_t idx = nextIdx.fetch_add(1, std::memory_order_relaxed);
                if (idx >= items.size()) break;
                const auto& it = items[idx];
                if (it.stage == 0) { ID3D11PixelShader* s = nullptr; if (SUCCEEDED(dev->CreatePixelShader(it.words.data(), it.blen, nullptr, &s)) && s) { okCnt.fetch_add(1, std::memory_order_relaxed); s->Release(); } }
                else if (it.stage == 1) { ID3D11VertexShader* s = nullptr; if (SUCCEEDED(dev->CreateVertexShader(it.words.data(), it.blen, nullptr, &s)) && s) { okCnt.fetch_add(1, std::memory_order_relaxed); s->Release(); } }
                else if (it.stage == 2) { ID3D11GeometryShader* s = nullptr; if (SUCCEEDED(dev->CreateGeometryShader(it.words.data(), it.blen, nullptr, &s)) && s) { okCnt.fetch_add(1, std::memory_order_relaxed); s->Release(); } }
                else if (it.stage == 3) { ID3D11HullShader* s = nullptr; if (SUCCEEDED(dev->CreateHullShader(it.words.data(), it.blen, nullptr, &s)) && s) { okCnt.fetch_add(1, std::memory_order_relaxed); s->Release(); } }
                else if (it.stage == 4) { ID3D11DomainShader* s = nullptr; if (SUCCEEDED(dev->CreateDomainShader(it.words.data(), it.blen, nullptr, &s)) && s) { okCnt.fetch_add(1, std::memory_order_relaxed); s->Release(); } }
                else if (it.stage == 5) { ID3D11ComputeShader* s = nullptr; if (SUCCEEDED(dev->CreateComputeShader(it.words.data(), it.blen, nullptr, &s)) && s) { okCnt.fetch_add(1, std::memory_order_relaxed); s->Release(); } }
            }
        });
    }
    for (auto& th : pool) th.join();
    printf("SUCCESS: Baked %zu / %zu shaders! Flushing BatmanAK.dxvk.bin + .lut...\n", okCnt.load(), items.size());
    fflush(stdout);
    if (ctx) ctx->Release();
    dev->Release();
    SDL_Quit();
    return okCnt.load() > 30000 ? 0 : 1;
}
