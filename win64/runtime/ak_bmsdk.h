#pragma once
#include <dirent.h>
#include <sys/stat.h>

/* Verified Epic 0x6508B1CE Offsets from XeTrinityz/BmSDK-AK */
#define AK_BMSDK_GOBJECTS_DATA  0x14347ACA4ull
#define AK_BMSDK_GOBJECTS_NUM   0x143A76368ull
#define AK_BMSDK_GNAMES_ARRAY   0x143A8E978ull

static volatile uint32_t g_bmsdk_inited = 0;
static uint32_t g_bmsdk_tick_cnt = 0;

static void ak_bmsdk_log(const char *fmt, ...) {
    FILE *f = fopen("/sdcard/Download/ArkhamKnightRecomp/bmsdk.log", "a");
    if (!f) return;
    va_list ap; va_start(ap, fmt);
    vfprintf(f, fmt, ap); fputc(10, f);
    va_end(ap);
    fclose(f);
}

static void ak_bmsdk_write_lines(const char *fp, const char **lines, int n) {
    FILE *chk = fopen(fp, "r");
    if (chk) { fclose(chk); return; }
    char off_fp[540];
    snprintf(off_fp, sizeof(off_fp), "%s.off", fp);
    chk = fopen(off_fp, "r");
    if (chk) { fclose(chk); return; }
    FILE *out = fopen(fp, "w");
    if (!out) return;
    for (int i = 0; i < n; i++) { fputs(*(lines + i), out); fputc(10, out); }
    fclose(out);
}

static void ak_bmsdk_seed_starter_scripts(void) {
    const char *dir = "/sdcard/Download/ArkhamKnightRecomp/Scripts";
    mkdir("/sdcard/Download/ArkhamKnightRecomp", 0777);
    mkdir(dir, 0777);
    const char *s1[] = {
        "// BmSDK-AK Starter Mod: Grapple Boost & Fast Glide",
        "using BmSDK.Framework;",
        "[Script(\"GrappleSwing\")]",
        "public class GrappleSwing : Script {",
        "    public override void OnEnterGame() {",
        "        ConsoleCommand(\"set BmGame.RPlayerController bInfiniteGrapple true\");",
        "        ConsoleCommand(\"set BmGame.RGrappleGun ReelInSpeed 2500\");",
        "    }",
        "}"
    };
    const char *s2[] = {
        "// BmSDK-AK Starter Mod: Custom Wide FOV 105 (enable in Launcher or Sidebar)",
        "using BmSDK.Framework;",
        "[Script(\"WideFOV105\")]",
        "public class WideFOV105 : Script {",
        "    public override void OnEnterGame() {",
        "        ConsoleCommand(\"FOV 105\");",
        "    }",
        "}"
    };
    ak_bmsdk_write_lines("/sdcard/Download/ArkhamKnightRecomp/Scripts/GrappleSwing.cs.off", s1, 9);
    ak_bmsdk_write_lines("/sdcard/Download/ArkhamKnightRecomp/Scripts/WideFOV105.cs.off", s2, 8);
}

void ak_bmsdk_tick(CPU *c) {
    (void)c;
    uint32_t t = ++g_bmsdk_tick_cnt;
    if (__builtin_expect(!g_bmsdk_inited, 0)) {
        g_bmsdk_inited = 1;
        ak_bmsdk_seed_starter_scripts();
        int32_t gobj_n = *(const int32_t *)(uintptr_t)AK_BMSDK_GOBJECTS_NUM;
        int32_t gnam_n = *(const int32_t *)(uintptr_t)(AK_BMSDK_GNAMES_ARRAY + 8ull);
        ak_bmsdk_log("[BmSDK-AK] Attached to Epic 0x6508B1CE EngineTick! GObjects=%d GNames=%d", gobj_n, gnam_n);
    }
    if ((t & 2047u) == 0u) {
        int32_t gobj_n = *(const int32_t *)(uintptr_t)AK_BMSDK_GOBJECTS_NUM;
        if (gobj_n < 0) ak_bmsdk_log("[BmSDK-AK] tick=%u", t);
    }
}
