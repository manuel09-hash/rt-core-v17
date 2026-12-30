#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>
#include <vkd3d_shader.h>

typedef struct { uint64_t hash; const uint8_t *dxbc; uint32_t dxbc_len; uint8_t *spv; uint32_t spv_len; } Job;
static Job *g_jobs = NULL;
static uint32_t g_total = 0;
static atomic_uint g_next = 0, g_ok = 0, g_fail = 0;
static struct vkd3d_shader_resource_binding *g_bind = NULL;
static struct vkd3d_shader_uav_counter_binding *g_uav_ctr = NULL;
static uint32_t g_nbind = 0;

static void init_layout(void) {
    g_bind = calloc(448, sizeof(*g_bind));
    g_uav_ctr = calloc(16, sizeof(*g_uav_ctr));
    uint32_t n = 0;
    for (uint32_t i = 0; i < 16; i++) {
        g_bind[n].type = VKD3D_SHADER_DESCRIPTOR_TYPE_CBV;
        g_bind[n].register_index = i;
        g_bind[n].shader_visibility = VKD3D_SHADER_VISIBILITY_ALL;
        g_bind[n].flags = VKD3D_SHADER_BINDING_FLAG_BUFFER | VKD3D_SHADER_BINDING_FLAG_IMAGE;
        g_bind[n].binding.set = 0; g_bind[n].binding.binding = i; g_bind[n].binding.count = 1; n++;
    }
    for (uint32_t i = 0; i < 16; i++) {
        g_bind[n].type = VKD3D_SHADER_DESCRIPTOR_TYPE_SAMPLER;
        g_bind[n].register_index = i;
        g_bind[n].shader_visibility = VKD3D_SHADER_VISIBILITY_ALL;
        g_bind[n].flags = VKD3D_SHADER_BINDING_FLAG_BUFFER | VKD3D_SHADER_BINDING_FLAG_IMAGE;
        g_bind[n].binding.set = 0; g_bind[n].binding.binding = 16 + i; g_bind[n].binding.count = 1; n++;
    }
    for (uint32_t i = 0; i < 128; i++) {
        g_bind[n].type = VKD3D_SHADER_DESCRIPTOR_TYPE_SRV;
        g_bind[n].register_index = i;
        g_bind[n].shader_visibility = VKD3D_SHADER_VISIBILITY_ALL;
        g_bind[n].flags = VKD3D_SHADER_BINDING_FLAG_IMAGE;
        g_bind[n].binding.set = 1; g_bind[n].binding.binding = i; g_bind[n].binding.count = 1; n++;
        g_bind[n].type = VKD3D_SHADER_DESCRIPTOR_TYPE_SRV;
        g_bind[n].register_index = i;
        g_bind[n].shader_visibility = VKD3D_SHADER_VISIBILITY_ALL;
        g_bind[n].flags = VKD3D_SHADER_BINDING_FLAG_BUFFER;
        g_bind[n].binding.set = 1; g_bind[n].binding.binding = 128 + i; g_bind[n].binding.count = 1; n++;
    }
    for (uint32_t i = 0; i < 64; i++) {
        g_bind[n].type = VKD3D_SHADER_DESCRIPTOR_TYPE_UAV;
        g_bind[n].register_index = i;
        g_bind[n].shader_visibility = VKD3D_SHADER_VISIBILITY_ALL;
        g_bind[n].flags = VKD3D_SHADER_BINDING_FLAG_IMAGE;
        g_bind[n].binding.set = 2; g_bind[n].binding.binding = i; g_bind[n].binding.count = 1; n++;
        g_bind[n].type = VKD3D_SHADER_DESCRIPTOR_TYPE_UAV;
        g_bind[n].register_index = i;
        g_bind[n].shader_visibility = VKD3D_SHADER_VISIBILITY_ALL;
        g_bind[n].flags = VKD3D_SHADER_BINDING_FLAG_BUFFER;
        g_bind[n].binding.set = 2; g_bind[n].binding.binding = 64 + i; g_bind[n].binding.count = 1; n++;
    }
    for (uint32_t i = 0; i < 16; i++) {
        g_uav_ctr[i].register_index = i;
        g_uav_ctr[i].binding.set = 2; g_uav_ctr[i].binding.binding = 128 + i; g_uav_ctr[i].binding.count = 1;
    }
    g_nbind = n;
}

static void *worker(void *arg) {
    (void)arg;
    struct vkd3d_shader_spirv_target_info spv_tgt;
    memset(&spv_tgt, 0, sizeof(spv_tgt));
    spv_tgt.type = VKD3D_SHADER_STRUCTURE_TYPE_SPIRV_TARGET_INFO;
    spv_tgt.environment = VKD3D_SHADER_SPIRV_ENVIRONMENT_VULKAN_1_0;

    struct vkd3d_shader_interface_info iface;
    memset(&iface, 0, sizeof(iface));
    iface.type = VKD3D_SHADER_STRUCTURE_TYPE_INTERFACE_INFO;
    iface.next = &spv_tgt;
    iface.bindings = g_bind;
    iface.binding_count = g_nbind;
    iface.uav_counters = g_uav_ctr;
    iface.uav_counter_count = 16;

    for (;;) {
        uint32_t idx = atomic_fetch_add(&g_next, 1);
        if (idx >= g_total) break;
        Job *jb = g_jobs + idx;
        struct vkd3d_shader_compile_info ci;
        memset(&ci, 0, sizeof(ci));
        ci.type = VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO;
        ci.next = &iface;
        ci.source.code = jb->dxbc;
        ci.source.size = jb->dxbc_len;
        ci.source_type = VKD3D_SHADER_SOURCE_DXBC_TPF;
        ci.target_type = VKD3D_SHADER_TARGET_SPIRV_BINARY;
        ci.log_level = VKD3D_SHADER_LOG_WARNING;
        struct vkd3d_shader_code out_code = {0};
        char *msgs = NULL;
        int ret = vkd3d_shader_compile(&ci, &out_code, &msgs);
        if (ret >= 0 && out_code.code && out_code.size > 0) {
            jb->spv = (uint8_t *)malloc(out_code.size);
            memcpy(jb->spv, out_code.code, out_code.size);
            jb->spv_len = (uint32_t)out_code.size;
            vkd3d_shader_free_shader_code(&out_code);
            atomic_fetch_add(&g_ok, 1);
        } else {
            uint32_t fc = atomic_fetch_add(&g_fail, 1);
            if (fc < 5 && msgs) fprintf(stderr, "WARN shader %u: %s\n", idx, msgs);
        }
        if (msgs) vkd3d_shader_free_messages(msgs);
    }
    return NULL;
}

int main(int argc, char **argv) {
    if (argc < 3) return 1;
    FILE *f = fopen(*(argv + 1), "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END); size_t fsz = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(fsz);
    if (fread(buf, 1, fsz, f) != fsz) return 3;
    fclose(f);
    uint32_t cnt = 0; memcpy(&cnt, buf + 4, 4);
    g_total = cnt;
    g_jobs = (Job *)calloc(cnt, sizeof(Job));
    size_t pos = 8;
    for (uint32_t i = 0; i < cnt; i++) {
        memcpy(&g_jobs[i].hash, buf + pos, 8);
        memcpy(&g_jobs[i].dxbc_len, buf + pos + 8, 4);
        pos += 12;
        g_jobs[i].dxbc = buf + pos;
        pos += g_jobs[i].dxbc_len;
    }
    init_layout();
    pthread_t *th = calloc(8, sizeof(pthread_t));
    for (int t = 0; t < 8; t++) pthread_create(th + t, NULL, worker, NULL);
    for (int t = 0; t < 8; t++) pthread_join(*(th + t), NULL);
    uint32_t ok_cnt = 0;
    for (uint32_t i = 0; i < cnt; i++) if (g_jobs[i].spv) ok_cnt++;
    printf("BAKED OK=%u FAIL=%u TOTAL=%u\n", ok_cnt, (uint32_t)g_fail, cnt);
    FILE *o = fopen(*(argv + 2), "wb");
    uint32_t ver = 1, rsv = 0;
    fwrite("AKSV", 1, 4, o);
    fwrite(&ver, 4, 1, o); fwrite(&ok_cnt, 4, 1, o); fwrite(&rsv, 4, 1, o);
    uint32_t cur_off = 16u + ok_cnt * 16u;
    for (uint32_t i = 0; i < cnt; i++) {
        if (!g_jobs[i].spv) continue;
        uint32_t al_sz = (g_jobs[i].spv_len + 3u) & ~3u;
        fwrite(&g_jobs[i].hash, 8, 1, o);
        fwrite(&cur_off, 4, 1, o);
        fwrite(&g_jobs[i].spv_len, 4, 1, o);
        cur_off += al_sz;
    }
    uint32_t zero = 0;
    for (uint32_t i = 0; i < cnt; i++) {
        if (!g_jobs[i].spv) continue;
        fwrite(g_jobs[i].spv, 1, g_jobs[i].spv_len, o);
        uint32_t pad = ((g_jobs[i].spv_len + 3u) & ~3u) - g_jobs[i].spv_len;
        if (pad) fwrite(&zero, 1, pad, o);
    }
    fclose(o);
    return 0;
}
