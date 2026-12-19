package com.arkhamrecomp.android;

import android.content.Intent;
import android.os.Bundle;
import android.system.Os;
import org.libsdl.app.SDLActivity;

public class ArkhamActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        try {
            String hookDir = getApplicationInfo().nativeLibraryDir + "/";
            Os.setenv("ARKHAM_VK_HOOK_DIR", hookDir, true);
            Os.setenv("FD_DEV_FEATURES", "enable_tp_ubwc_flag_hint=1", true);
            Os.setenv("DXVK_HUD", "fps,devinfo,drawcalls,pipelines,scale=2", true);
            Intent it = getIntent();
            String drvDir = it != null ? it.getStringExtra("driver_dir") : null;
            String drvName = it != null ? it.getStringExtra("driver_name") : null;
            if (drvDir != null && !drvDir.isEmpty() && drvName != null && !drvName.isEmpty()) {
                Os.setenv("ARKHAM_VK_DRIVER_DIR", drvDir, true);
                Os.setenv("ARKHAM_VK_DRIVER_NAME", drvName, true);
            } else {
                Os.unsetenv("ARKHAM_VK_DRIVER_DIR");
                Os.unsetenv("ARKHAM_VK_DRIVER_NAME");
            }
        } catch (Exception ignored) {
        }
        super.onCreate(savedInstanceState);
        if (mSurface != null) mSurface.getHolder().setFormat(android.graphics.PixelFormat.OPAQUE);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", "arkham_knight", "main" };
    }
}
