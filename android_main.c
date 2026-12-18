#include <SDL3/SDL.h>
#include <android/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "ArkhamRecomp", __VA_ARGS__)

// Defined in libarkham_knight.so (win64/runtime/boot.c)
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
    const char *ext = SDL_GetAndroidExternalStoragePath();
    if (!ext || !*ext) ext = SDL_GetAndroidInternalStoragePath();
    if (!ext || !*ext) ext = "/data/local/tmp";

    setenv("HOME", ext, 1);

    char p[1024];
    snprintf(p, sizeof p, "%s/Library/Logs", ext);
    mkdirs(p);
    snprintf(p, sizeof p, "%s/Library/Application Support/ArkhamKnightRecomp", ext);
    mkdirs(p);

    // Search common locations for the game folder
    char game_dir[1024];
    char exe_path[1024];
    const char *candidates[] = {
        NULL, // filled with <ext>/game
        "/sdcard/BatmanArkhamKnight",
        "/sdcard/Games/BatmanArkhamKnight",
        "/sdcard/Download/BatmanArkhamKnight",
    };
    char ext_game[1024];
    snprintf(ext_game, sizeof ext_game, "%s/game", ext);
    candidates[0] = ext_game;

    int found = 0;
    for (int i = 0; i < 4; i++) {
        snprintf(exe_path, sizeof exe_path, "%s/Binaries/Win64/BatmanAK.exe", candidates[i]);
        if (access(exe_path, R_OK) == 0) {
            snprintf(game_dir, sizeof game_dir, "%s", candidates[i]);
            found = 1;
            break;
        }
    }

    if (!found) {
        LOGI("BatmanAK.exe not found! Put game files in: %s", ext_game);
        SDL_ShowSimpleMessageBox(
            SDL_MESSAGEBOX_INFORMATION,
            "Batman: Arkham Knight Recomp",
            "Place your Batman: Arkham Knight PC files in:
Android/data/com.arkhamrecomp.android/files/game/
(so Binaries/Win64/BatmanAK.exe exists)",
            NULL
        );
        return 0;
    }

    LOGI("Booting Batman: Arkham Knight from: %s", game_dir);
    char *boot_argv[4] = { exe_path, exe_path, game_dir, NULL };
    int rc = main(3, boot_argv);
    LOGI("BatmanAK main() exited with code %d", rc);
    return rc;
}
