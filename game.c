#include "win64/runtime/game.h"

const RtGame rt_game = {
    .name = "Batman: Arkham Knight",
    .exe = "Binaries\\Win64\\BatmanAK.exe",
    .win_dir = "C:\\Games\\BatmanArkhamKnight",
    .data_name = "ArkhamKnightRecomp",
    .log_name = "ArkhamKnightRecomp",
    .env_prefix = "BAK",
    .computer_name = "BATCOMPUTER",
    .steam_app_id = 208650,
    .windows_env = 1,
    .guest_cwd = 1,
    .offline_no_http = 1,
    .steam_offline_logged_off = 0,
    .exit_thread_signals_handle = 1,
    .vk_keep_attachment_contents = 1,
};
