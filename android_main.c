#include <SDL3/SDL.h>
#include <android/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "ArkhamRecomp", __VA_ARGS__)

extern int main(int argc, char **argv);

static void mkdirs(const char *path) {
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') { *p = 0; mkdir(tmp, 0755); *p = '/'; }
    }
    mkdir(tmp, 0755);
}

int SDL_main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    const char *home = "/storage/emulated/0/Download/ArkhamKnightRecomp";
    setenv("HOME", home, 1);

    char p[1024];
    snprintf(p, sizeof p, "%s/Library/Logs", home);
    mkdirs(p);
    snprintf(p, sizeof p, "%s/Library/Application Support/ArkhamKnightRecomp", home);
    mkdirs(p);

    const char *env_dir = getenv("ARKHAM_GAME_DIR");
    const char *candidates[] = {
        (env_dir && *env_dir) ? env_dir : "",
        "/storage/emulated/0/Download/1DM/Compressed/Batman-AK-SteamRIP.com/game",
        "/storage/emulated/0/BatmanArkhamKnight",
        "/storage/emulated/0/Games/BatmanArkhamKnight",
    };

    char game_dir[1024];
    char exe_path[1024];
    int found = 0;
    for (int i = 0; i < 4; i++) {
        if (!candidates[i] || !*candidates[i]) continue;
        snprintf(exe_path, sizeof exe_path, "%s/Binaries/Win64/BatmanAK.exe", candidates[i]);
        if (access(exe_path, R_OK) == 0) {
            snprintf(game_dir, sizeof game_dir, "%s", candidates[i]);
            found = 1;
            break;
        }
    }

    if (!found) {
        LOGI("BatmanAK.exe not found! Grant All Files Access or check game folder.");
        SDL_ShowSimpleMessageBox(
            SDL_MESSAGEBOX_INFORMATION,
            "Batman: Arkham Knight Recomp",
            "Could not read BatmanAK.exe. Make sure All Files Access permission is enabled in Android Settings.",
            NULL
        );
        return 0;
    }

    char mod_dir[1024];
    snprintf(mod_dir, sizeof mod_dir, "%s/Binaries/Win64", game_dir);
    setenv("RT_MODULE_DIR", mod_dir, 1);
    LOGI("Booting Batman: Arkham Knight from: %s", game_dir);
    char *boot_argv[4] = { exe_path, exe_path, game_dir, NULL };
    int rc = main(3, boot_argv);
    LOGI("BatmanAK main() exited with code %d", rc);
    return rc;
}
