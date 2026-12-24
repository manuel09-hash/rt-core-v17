package com.arkhamrecomp.android;

import android.widget.*;
import android.view.Gravity;
import android.graphics.drawable.GradientDrawable;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.os.Build;
import android.os.Bundle;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.os.Handler;
import android.os.Looper;
import android.system.Os;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import java.io.BufferedReader;
import java.io.FileReader;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import org.json.JSONArray;
import org.json.JSONObject;
import org.libsdl.app.SDLActivity;

public class ArkhamActivity extends SDLActivity {
    public static native void nativeSetPad(int btns, int lt, int rt, int lx, int ly, int rx, int ry);
    public static native void nativeSendKey(int scancode, boolean down);
    public static native long nativeGetPresentFrames();
    public static native void nativeSetReflexParams(int mode, int extra, float strength, float drawAhead, float shield, int edgeFill, int invertY);
    static java.nio.MappedByteBuffer sWarpShm = null; static long lastGenFrames = 0L;
    static int awFlags = 29, awGpuTiming = 0;
    void syncAsterwakeShm() {
        if (sWarpShm != null) { sWarpShm.putInt(80, awFlags); sWarpShm.putInt(84, awGpuTiming); }
        getSharedPreferences("arkham_prefs", MODE_PRIVATE).edit()
            .putInt("aw_flags_v2", awFlags)
            .putInt("aw_gpu_timing", awGpuTiming)
            .putBoolean("aw_fp16", (awFlags & 16) != 0)
            .apply();
    }
    static int sBmSdkMask = 0;
    static String readActiveBmSdkCmds() {
        StringBuilder sb = new StringBuilder();
        java.io.File dir = new java.io.File("/sdcard/Download/ArkhamKnightRecomp/Scripts");
        java.io.File[] list = dir.listFiles();
        if (list != null) {
            for (java.io.File f : list) {
                if (!f.isFile() || !f.getName().endsWith(".cs")) continue;
                try (java.io.BufferedReader br = new java.io.BufferedReader(new java.io.FileReader(f))) {
                    String ln;
                    while ((ln = br.readLine()) != null) {
                        String tr = ln.trim();
                        if (tr.startsWith("//")) continue;
                        int idx = tr.indexOf("ConsoleCommand(" + (char)34);
                        if (idx >= 0) {
                            int st = idx + 16;
                            int en = tr.indexOf((char)34, st);
                            if (en > st) { sb.append(tr.substring(st, en)).append((char)10); }
                        }
                    }
                } catch (Exception ignored) {}
            }
        }
        return sb.toString().trim();
    }

    private OverlayView overlay;
    private BatSidebar sidebar;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        try {
            String hookDir = getApplicationInfo().nativeLibraryDir + "/";
            Os.setenv("ARKHAM_VK_HOOK_DIR", hookDir, true);
            Os.setenv("FD_DEV_FEATURES", "enable_tp_ubwc_flag_hint=1", true);
            Os.unsetenv("DXVK_HUD"); // Replaced by our native Perf HUD
            boolean awFp16Boot = getSharedPreferences("arkham_prefs", MODE_PRIVATE).getBoolean("aw_fp16", true);
            Os.setenv("TU_DEBUG", awFp16Boot ? "noconform,fp16" : "noconform", true);
            if (awFp16Boot) Os.setenv("FD_MESA_DEBUG", "fp16", true);
            Os.setenv("ARKHAM_POSTFX_CFG", new java.io.File(getFilesDir(), "arkham_postfx.cfg").getAbsolutePath(), true);
            int pwMode = getIntent().getIntExtra("prewarm_mode", 0);
            if (pwMode > 0) {
                Os.setenv("DXVK_CONFIG", "d3d11.maxFrameLatency=3;dxvk.numCompilerThreads=4;dxvk.trackPipelineLifetime=False;dxvk.enableGraphicsPipelineLibrary=True;d3d11.relaxedBarriers=True", true);
            }
            try {
                java.io.File shmF = new java.io.File(getFilesDir(), "ak_warp.shm");
                java.io.RandomAccessFile raf = new java.io.RandomAccessFile(shmF, "rw");
                if (raf.length() < 128) raf.setLength(128);
                sWarpShm = raf.getChannel().map(java.nio.channels.FileChannel.MapMode.READ_WRITE, 0, 128);
                sWarpShm.order(java.nio.ByteOrder.LITTLE_ENDIAN);
                sWarpShm.putLong(8, 0L);
                sWarpShm.putLong(16, 0x5741594E45523230L);
            Os.setenv("ARKHAM_WARP_SHM", shmF.getAbsolutePath(), true);
            android.content.SharedPreferences awSp = getSharedPreferences("arkham_prefs", MODE_PRIVATE);
            awFlags = awSp.getInt("aw_flags_v2", 29);
            awGpuTiming = awSp.getInt("aw_gpu_timing", 0);
            sWarpShm.putInt(80, awFlags);
            sWarpShm.putInt(84, awGpuTiming);
            try {
                java.io.File rtDir = new java.io.File(getFilesDir(), "bmsdk_rt");
                java.io.File stamp = new java.io.File(rtDir, ".v10_1");
                if (!stamp.exists()) {
                    rtDir.mkdirs();
                    try (java.util.zip.ZipInputStream zin = new java.util.zip.ZipInputStream(getAssets().open("bmsdk_managed.zip"))) {
                        java.util.zip.ZipEntry ze; byte[] zb = new byte[32768];
                        while ((ze = zin.getNextEntry()) != null) {
                            if (ze.isDirectory()) continue;
                            java.io.File outF = new java.io.File(rtDir, ze.getName());
                            outF.getParentFile().mkdirs();
                            try (java.io.FileOutputStream fos = new java.io.FileOutputStream(outF)) {
                                int n; while ((n = zin.read(zb)) > 0) fos.write(zb, 0, n);
                            }
                        }
                    }
                    stamp.createNewFile();
                }
                String nlib = getApplicationInfo().nativeLibraryDir;
                java.io.File[] sos = new java.io.File(nlib).listFiles();
                if (sos != null) {
                    for (java.io.File so : sos) {
                        java.io.File link = new java.io.File(rtDir, so.getName());
                        if (!link.exists()) { try { Os.symlink(so.getAbsolutePath(), link.getAbsolutePath()); } catch (Throwable ignored) {} }
                    }
                }
                Os.setenv("ARKHAM_BMSDK_DIR", rtDir.getAbsolutePath(), true);
                Os.setenv("ARKHAM_NATIVELIB_DIR", nlib, true);
                Os.setenv("DOTNET_SYSTEM_GLOBALIZATION_INVARIANT", "1", true);
            } catch (Throwable ignored) {}
                raf.close();
                Os.setenv("ARKHAM_WARP_SHM", shmF.getAbsolutePath(), true);
            } catch (Exception ignored) {}
            String cacheDir = getCacheDir().getAbsolutePath();
            int akTier = getIntent().getIntExtra("ARKHAM_TIER", 2);
            Os.setenv("ARKHAM_TIER", String.valueOf(akTier), true);
            try {
                android.content.SharedPreferences ep = getSharedPreferences("arkham_engine_prefs", MODE_PRIVATE);
                int es = ep.getInt("shadows", akTier);
                int el = ep.getInt("lod", akTier);
                int eli = ep.getInt("lighting", akTier);
                int epc = ep.getInt("particles", akTier);
                int erain = ep.getInt("rain", 1);
                int efog = ep.getInt("fog", 1);
                int eao = ep.getInt("ao", akTier >= 2 ? 1 : 0);
                int ebloom = ep.getInt("bloom", 1);
                int edof = ep.getInt("dof", akTier >= 2 ? 1 : 0);
                int emb = ep.getInt("mblur", 0);
                int epfx = ep.getInt("postfx", 1);
                java.io.File ef = new java.io.File("/sdcard/Download/ArkhamKnightRecomp/arkham_engine.cfg");
                ef.getParentFile().mkdirs();
                java.io.FileWriter fw = new java.io.FileWriter(ef);
                fw.write(es+","+el+","+eli+","+epc+","+erain+","+efog+","+eao+","+ebloom+","+edof+","+emb+","+epfx);
                fw.close();
            } catch (Throwable ignored) {}
            Os.setenv("DXVK_STATE_CACHE", "1", true);
            Os.setenv("DXVK_STATE_CACHE_PATH", cacheDir, true);
            Os.setenv("MESA_SHADER_CACHE_DIR", cacheDir, true);
            Os.setenv("MESA_SHADER_CACHE_MAX_SIZE", "2G", true);
            if (BuildConfig.IS_DEBUG_BUILD) {
                Os.setenv("DXVK_LOG_LEVEL", "info", true);
                Os.setenv("DXVK_HUD", "fps,devinfo,drawcalls,pipelines,scale=2", true);
            } else {
                Os.setenv("DXVK_LOG_LEVEL", "none", true);
                Os.setenv("DXVK_LOG_PATH", "none", true);
                Os.unsetenv("DXVK_HUD");
                Os.setenv("TU_DEBUG", "noconform", true);
            }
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
            int resW = it != null ? it.getIntExtra("res_w", 0) : 0;
            int resH = it != null ? it.getIntExtra("res_h", 0) : 0;
            if (resW >= 160 && resH >= 120) {
                Os.setenv("ARKHAM_RES_W", String.valueOf(resW), true);
                Os.setenv("ARKHAM_RES_H", String.valueOf(resH), true);
            } else {
                Os.unsetenv("ARKHAM_RES_W");
                Os.unsetenv("ARKHAM_RES_H");
            }
            int fpsCap = it != null ? it.getIntExtra("fps_cap", 0) : 0;
            if (fpsCap > 0) {
                Os.setenv("DXVK_FRAME_RATE", String.valueOf(fpsCap), true);
            } else {
                Os.unsetenv("DXVK_FRAME_RATE");
            }
            String gameDir = it != null ? it.getStringExtra("game_dir") : null;
            if (gameDir != null && !gameDir.isEmpty()) Os.setenv("ARKHAM_GAME_DIR", gameDir, true);
            else Os.unsetenv("ARKHAM_GAME_DIR");
            Os.setenv("DXVK_CONFIG", "dxvk.tilerMode=True;dxvk.enableGraphicsPipelineLibrary=True;dxvk.numCompilerThreads=3;dxvk.enableMemoryDefrag=True;dxvk.trackPipelineLifetime=True;d3d11.dcSingleUseMode=True;d3d11.relaxedGraphicsBarriers=True;d3d11.maxFrameLatency=3;d3d11.relaxedBarriers=True;d3d11.constantBufferRangeCheck=False;d3d11.invariantPosition=False;dxgi.syncInterval=0;dxgi.tearFree=False", true);
            String customEnv = it != null ? it.getStringExtra("custom_env") : null;
            if (customEnv != null && !customEnv.trim().isEmpty()) {
                for (String rawLine : customEnv.split("\n")) {
                    String line = rawLine.replace("\r", "").trim();
                    if (line.isEmpty() || line.startsWith("#")) continue;
                    int eq = line.indexOf('=');
                    if (eq > 0) {
                        String k = line.substring(0, eq).trim();
                        String v = line.substring(eq + 1).trim();
                        if (!k.isEmpty()) Os.setenv(k, v, true);
                    }
                }
            }
        } catch (Exception ignored) {
        }
        super.onCreate(savedInstanceState);

        applyImmersiveFullscreen();
        if (mSurface != null) mSurface.getHolder().setFormat(android.graphics.PixelFormat.OPAQUE);
        if (mSurface != null) {
            int tmpW = getIntent() != null ? getIntent().getIntExtra("res_w", 0) : 0;
            int tmpH = getIntent() != null ? getIntent().getIntExtra("res_h", 0) : 0;
            if (tmpW <= 0 || tmpH <= 0) {
                android.content.SharedPreferences sp = getSharedPreferences("arkham_prefs", MODE_PRIVATE);
                tmpW = sp.getInt("res_w", 0);
                tmpH = sp.getInt("res_h", 0);
            }
            final int akW = tmpW;
            final int akH = tmpH;
            mSurface.post(() -> {
                try {
                    android.util.DisplayMetrics dm = new android.util.DisplayMetrics();
                    getWindowManager().getDefaultDisplay().getRealMetrics(dm);
                    int sw = Math.max(dm.widthPixels, dm.heightPixels);
                    int sh = Math.min(dm.widthPixels, dm.heightPixels);
                    int fitW = sw, fitH = sh;
                    if (akW > 0 && akH > 0) {
                        float akTargetAspect = (float) akW / (float) akH;
                        float scrAspect = (float) sw / (float) sh;
                        if (Math.abs(akTargetAspect - scrAspect) > 0.04f) {
                            if (akTargetAspect < scrAspect) {
                                fitH = sh;
                                fitW = Math.round(sh * akTargetAspect);
                            } else {
                                fitW = sw;
                                fitH = Math.round(sw / akTargetAspect);
                            }
                        }
                    }
                    if (akW >= 160 && akH >= 120) {
                        mSurface.getHolder().setFixedSize(akW, akH);
                    } else {
                        mSurface.getHolder().setFixedSize(fitW, fitH);
                    }
                    baseSurfaceW = fitW;
                    baseSurfaceH = fitH;
                    currentScreenZoom = getSharedPreferences("arkham_prefs", MODE_PRIVATE).getFloat("screen_zoom", 100f);
                    applyScreenZoom(currentScreenZoom);
                } catch (Exception ignored) {}
            });
        }
        overlay = new OverlayView(this);
        addContentView(overlay, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        sidebar = new BatSidebar(this, overlay);
        addContentView(sidebar, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        if (android.os.Build.VERSION.SDK_INT >= 33) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT,
                () -> { if (sidebar != null) { if (sidebar.isOpen) sidebar.close(); else sidebar.open(); } });
        }

    }

    int baseSurfaceW = 0, baseSurfaceH = 0;
    float currentScreenZoom = 100f;
    void applyScreenZoom(float pct) {
        currentScreenZoom = Math.max(10f, Math.min(100f, pct));
        try {
            getSharedPreferences("arkham_prefs", MODE_PRIVATE).edit().putFloat("screen_zoom", currentScreenZoom).apply();
        } catch (Throwable ignored) {}
        if (mSurface == null || baseSurfaceW <= 0 || baseSurfaceH <= 0) return;
        mSurface.post(() -> {
            try {
                float scale = currentScreenZoom / 100f;
                int zw = Math.max(64, Math.round(baseSurfaceW * scale));
                int zh = Math.max(64, Math.round(baseSurfaceH * scale));
                if (mSurface.getParent() instanceof android.view.View) {
                    ((android.view.View) mSurface.getParent()).setBackgroundColor(android.graphics.Color.BLACK);
                }
                android.view.ViewGroup.LayoutParams lp = mSurface.getLayoutParams();
                lp.width = zw;
                lp.height = zh;
                if (lp instanceof android.widget.RelativeLayout.LayoutParams) {
                    ((android.widget.RelativeLayout.LayoutParams) lp).addRule(android.widget.RelativeLayout.CENTER_IN_PARENT, android.widget.RelativeLayout.TRUE);
                } else if (lp instanceof android.widget.FrameLayout.LayoutParams) {
                    ((android.widget.FrameLayout.LayoutParams) lp).gravity = android.view.Gravity.CENTER;
                }
                mSurface.setLayoutParams(lp);
                mSurface.requestLayout();
            } catch (Exception ignored) {}
        });
    }

    private void applyImmersiveFullscreen() {
        try {
            if (Build.VERSION.SDK_INT >= 28) {
                WindowManager.LayoutParams lp = getWindow().getAttributes();
                lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
                getWindow().setAttributes(lp);
            }
            if (Build.VERSION.SDK_INT >= 30) {
                getWindow().setDecorFitsSystemWindows(false);
                WindowInsetsController c = getWindow().getInsetsController();
                if (c != null) {
                    c.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                    c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                }
            }
        } catch (Exception ignored) {}
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) applyImmersiveFullscreen();
    }

    @Override
    public void onBackPressed() {
        if (sidebar != null) { if (sidebar.isOpen) sidebar.close(); else sidebar.open(); }
    }

    @Override
    protected void onDestroy() {
        if (overlay != null) overlay.stopHud();
        super.onDestroy();
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", "arkham_knight", "main" };
    }

    static class OverlayView extends View {
        static final String PREFS = "arkham_overlay_prefs";
        static final String KEY_LAYOUT = "controls_json_v1";

        // Control types
        static final int TYPE_PAD = 0, TYPE_KEY = 1, TYPE_LSTICK = 2, TYPE_RSTICK = 3;

        // XInput bitmasks
        static final int DPAD_UP = 0x0001, DPAD_DOWN = 0x0002, DPAD_LEFT = 0x0004, DPAD_RIGHT = 0x0008;
        static final int START = 0x0010, BACK = 0x0020, L3 = 0x0040, R3 = 0x0080;
        static final int LB = 0x0100, RB = 0x0200, BTN_A = 0x1000, BTN_B = 0x2000, BTN_X = 0x4000, BTN_Y = 0x8000;

        static class Ctrl {
            String label;
            int type;       // TYPE_PAD, TYPE_KEY, TYPE_LSTICK, TYPE_RSTICK
            int code;       // XInput mask (-1=LT, -2=RT) or SDL_Scancode
            float cx, cy;   // normalized center 0..1
            float w, h;     // normalized size 0..1
            boolean circle;
            int pointerId = -1;
            float kx, ky;   // stick knob normalized offset -1..1
            RectF rect = new RectF();

            Ctrl(String l, int t, int c, float cx, float cy, float w, float h, boolean circ) {
                this.label = l; this.type = t; this.code = c;
                this.cx = cx; this.cy = cy; this.w = w; this.h = h; this.circle = circ;
            }
        }

        // Available PC keys for "+ Add Key" (Label -> SDL3 Scancode)
        static final String[] KEY_LABELS = {
            "ESC", "ENTER", "SPACE", "TAB", "SHIFT", "CTRL", "ALT",
            "F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12",
            "NP0","NP1","NP2","NP3","NP4","NP5","NP6","NP7","NP8","NP9",
            "0","1","2","3","4","5","6","7","8","9",
            "Q","W","E","R","T","Y","U","I","O","P",
            "A","S","D","F","G","H","J","K","L",
            "Z","X","C","V","B","N","M"
        };
        static final int[] KEY_CODES = {
            41, 40, 44, 43, 225, 224, 226,
            58,59,60,61,62,63,64,65,66,67,68,69,
            98,89,90,91,92,93,94,95,96,97,
            39,30,31,32,33,34,35,36,37,38,
            20,26,8,21,23,28,24,12,18,19,
            4,22,7,9,10,11,13,14,15,
            29,27,6,25,5,17,16
        };

        final ArkhamActivity act;
        final List<Ctrl> ctrls = new ArrayList<>();
        boolean showControls = true;
        boolean showHud = true;
        boolean editMode = false;
        Ctrl selected = null;
        int dragPid = -1;
        float dragOffX, dragOffY;

        // Top menu & edit toolbar buttons
        RectF menuRect = new RectF();
        RectF[] editBtns = new RectF[6];
        String[] editLabels = { "+ KEY", "SIZE -", "SIZE +", "DEL", "RESET", "SAVE" };

        // Perf HUD state
        final Handler hudHandler = new Handler(Looper.getMainLooper());
        long lastFrames = 0, lastHudMs = 0;
        String hudLine1 = "FPS: 0";
        String hudLine2 = "CPU: -- / -- MHz";
        String hudLine3 = "GPU: -- / -- MHz";
        String hudLine4 = "RAM: -- / -- GB";

        Paint pBg = new Paint(Paint.ANTI_ALIAS_FLAG);
        Paint pActive = new Paint(Paint.ANTI_ALIAS_FLAG);
        Paint pSel = new Paint(Paint.ANTI_ALIAS_FLAG);
        Paint pStroke = new Paint(Paint.ANTI_ALIAS_FLAG);
        Paint pText = new Paint(Paint.ANTI_ALIAS_FLAG);
        Paint pHudBg = new Paint(Paint.ANTI_ALIAS_FLAG);
        Paint pHudTxt = new Paint(Paint.ANTI_ALIAS_FLAG);

        final Runnable hudTick = new Runnable() {
            @Override
            public void run() {
                updateHudStats();
                if (showHud) invalidate();
                hudHandler.postDelayed(this, 500);
            }
        };

        OverlayView(ArkhamActivity act) {
            super(act);
            this.act = act;
            for (int i = 0; i < editBtns.length; i++) editBtns[i] = new RectF();

            pBg.setColor(Color.argb(60, 15, 20, 30));
            pActive.setColor(Color.argb(65, 255, 255, 255));
            pSel.setColor(Color.argb(130, 0, 210, 190));
            pStroke.setColor(Color.argb(170, 230, 240, 255));
            pStroke.setStyle(Paint.Style.STROKE);
            pStroke.setStrokeWidth(2.6f);
            pText.setColor(Color.argb(235, 245, 248, 255));
            pText.setTextAlign(Paint.Align.CENTER);
            pText.setFakeBoldText(true);

            pHudBg.setColor(Color.argb(135, 10, 12, 18));
            pHudTxt.setColor(Color.argb(245, 56, 189, 248));
            pHudTxt.setFakeBoldText(true);

            loadLayout();
            lastHudMs = System.currentTimeMillis();
            hudHandler.postDelayed(hudTick, 500);
        }

        void stopHud() {
            hudHandler.removeCallbacks(hudTick);
        }

        void loadDefaultGamepad() {
            ctrls.clear();
            // Clean Virtual Gamepad ONLY (no PC keys by default)
            ctrls.add(new Ctrl("L2", TYPE_PAD, -1, 0.14f, 0.25f, 0.095f, 0.10f, false));
            ctrls.add(new Ctrl("L1", TYPE_PAD, LB, 0.14f, 0.37f, 0.095f, 0.10f, false));
            ctrls.add(new Ctrl("L3", TYPE_PAD, L3, 0.25f, 0.42f, 0.055f, 0.11f, true));
            ctrls.add(new Ctrl("LS", TYPE_LSTICK, 0, 0.14f, 0.72f, 0.16f, 0.34f, true));
            ctrls.add(new Ctrl("▲", TYPE_PAD, DPAD_UP, 0.31f, 0.62f, 0.048f, 0.095f, false));
            ctrls.add(new Ctrl("▼", TYPE_PAD, DPAD_DOWN, 0.31f, 0.82f, 0.048f, 0.095f, false));
            ctrls.add(new Ctrl("◀", TYPE_PAD, DPAD_LEFT, 0.26f, 0.72f, 0.048f, 0.095f, false));
            ctrls.add(new Ctrl("▶", TYPE_PAD, DPAD_RIGHT, 0.36f, 0.72f, 0.048f, 0.095f, false));

            ctrls.add(new Ctrl("R2", TYPE_PAD, -2, 0.86f, 0.25f, 0.095f, 0.10f, false));
            ctrls.add(new Ctrl("R1", TYPE_PAD, RB, 0.86f, 0.37f, 0.095f, 0.10f, false));
            ctrls.add(new Ctrl("R3", TYPE_PAD, R3, 0.75f, 0.42f, 0.055f, 0.11f, true));
            ctrls.add(new Ctrl("RS", TYPE_RSTICK, 0, 0.68f, 0.72f, 0.15f, 0.32f, true));

            ctrls.add(new Ctrl("Y", TYPE_PAD, BTN_Y, 0.86f, 0.56f, 0.062f, 0.13f, true));
            ctrls.add(new Ctrl("X", TYPE_PAD, BTN_X, 0.80f, 0.69f, 0.062f, 0.13f, true));
            ctrls.add(new Ctrl("B", TYPE_PAD, BTN_B, 0.92f, 0.69f, 0.062f, 0.13f, true));
            ctrls.add(new Ctrl("A", TYPE_PAD, BTN_A, 0.86f, 0.82f, 0.072f, 0.15f, true));

            ctrls.add(new Ctrl("BACK", TYPE_PAD, BACK, 0.45f, 0.91f, 0.08f, 0.085f, false));
            ctrls.add(new Ctrl("START", TYPE_PAD, START, 0.55f, 0.91f, 0.08f, 0.085f, false));
            updateRects();
        }

        void loadLayout() {
            SharedPreferences sp = act.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
            String raw = sp.getString(KEY_LAYOUT, null);
            if (raw == null) { loadDefaultGamepad(); return; }
            try {
                JSONArray arr = new JSONArray(raw);
                ctrls.clear();
                for (int i = 0; i < arr.length(); i++) {
                    JSONObject o = arr.getJSONObject(i);
                    ctrls.add(new Ctrl(
                        o.getString("l"), o.getInt("t"), o.getInt("c"),
                        (float)o.getDouble("cx"), (float)o.getDouble("cy"),
                        (float)o.getDouble("w"), (float)o.getDouble("h"),
                        o.getBoolean("circ")));
                }
                if (ctrls.isEmpty()) loadDefaultGamepad();
                updateRects();
            } catch (Exception e) {
                loadDefaultGamepad();
            }
        }

        void saveLayout() {
            try {
                JSONArray arr = new JSONArray();
                for (Ctrl c : ctrls) {
                    JSONObject o = new JSONObject();
                    o.put("l", c.label); o.put("t", c.type); o.put("c", c.code);
                    o.put("cx", c.cx); o.put("cy", c.cy);
                    o.put("w", c.w); o.put("h", c.h); o.put("circ", c.circle);
                    arr.put(o);
                }
                act.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
                   .edit().putString(KEY_LAYOUT, arr.toString()).apply();
            } catch (Exception ignored) {}
        }

        void updateRects() {
            int vw = getWidth(), vh = getHeight();
            if (vw <= 0 || vh <= 0) return;
            menuRect.set(vw * 0.475f, vh * 0.012f, vw * 0.525f, vh * 0.075f);
            float bw = vw * 0.095f, gap = vw * 0.01f;
            float startX = (vw - (bw * editBtns.length + gap * (editBtns.length - 1))) * 0.5f;
            for (int i = 0; i < editBtns.length; i++) {
                float x0 = startX + i * (bw + gap);
                editBtns[i].set(x0, vh * 0.015f, x0 + bw, vh * 0.095f);
            }
            for (Ctrl c : ctrls) {
                float halfW = c.w * vw * 0.5f, halfH = c.h * vh * 0.5f;
                c.rect.set(c.cx * vw - halfW, c.cy * vh - halfH, c.cx * vw + halfW, c.cy * vh + halfH);
            }
            pText.setTextSize(vh * 0.028f);
            pHudTxt.setTextSize(vh * 0.026f);
        }

        @Override
        protected void onSizeChanged(int w, int h, int ow, int oh) {
            super.onSizeChanged(w, h, ow, oh);
            updateRects();
        }

        static String readOneLine(String path) {
            try (BufferedReader br = new BufferedReader(new FileReader(path))) {
                return br.readLine();
            } catch (Exception e) { return null; }
        }

        static long readLong(String path) {
            String s = readOneLine(path);
            if (s == null) return -1;
            try { return Long.parseLong(s.trim().split("\\s+")[0]); } catch (Exception e) { return -1; }
        }

        void updateHudStats() {
            // 1. Real DXVK Present() FPS
            long now = System.currentTimeMillis();
            long dt = Math.max(1, now - lastHudMs);
            long frames = lastFrames;
            try { frames = nativeGetPresentFrames(); } catch (UnsatisfiedLinkError ignored) {}
            float fps = ((frames - lastFrames) * 1000f) / dt;
            lastFrames = frames;
            lastHudMs = now;
            float tempC = 0f;
            try {
                Intent bi = act.registerReceiver(null, new android.content.IntentFilter(Intent.ACTION_BATTERY_CHANGED));
                if (bi != null) tempC = bi.getIntExtra(android.os.BatteryManager.EXTRA_TEMPERATURE, 0) / 10f;
            } catch (Exception ignored) {}
            long genNow = (sWarpShm != null) ? sWarpShm.getLong(8) : 0L;
            float genFps = ((genNow - lastGenFrames) * 1000f) / dt;
            lastGenFrames = genNow;
            if (genFps < 0f || genFps > 500f) genFps = 0f;
            int rModeNow = (sWarpShm != null) ? sWarpShm.getInt(48) : 0;
            float r2Ms = (sWarpShm != null) ? sWarpShm.getFloat(76) : 0f;
                    int awTsMode = (sWarpShm != null) ? sWarpShm.getInt(84) : 0;
                    float gpuSubMs = (sWarpShm != null) ? sWarpShm.getFloat(88) : 0f;
                    float gpuSegA  = (sWarpShm != null) ? sWarpShm.getFloat(92) : 0f;
                    float gpuSegB  = (sWarpShm != null) ? sWarpShm.getFloat(96) : 0f;
            String fpsPart = (genFps >= 1.5f)
                ? String.format(Locale.US, "FPS: %d > %d", Math.round(fps), Math.round(fps + genFps))
                : String.format(Locale.US, "FPS: %.1f", fps);
            String r2Part = (rModeNow != 0 && r2Ms > 0.05f) ? String.format(Locale.US, " | R2: %.1fms", r2Ms) : "";
                    if (awTsMode == 1 && gpuSubMs > 0.01f) {
                        hudLine1 += String.format(Locale.US, " | GPU: %.1fms", gpuSubMs);
                    } else if (awTsMode == 2 && gpuSubMs > 0.01f) {
                        hudLine1 += String.format(Locale.US, " | GPU: %.1f+%.1fms", gpuSegA, gpuSegB + r2Ms);
                    }
            String tmpPart = (tempC > 0f) ? String.format(Locale.US, " | %.1f°C", tempC) : "";
            hudLine1 = fpsPart + r2Part + tmpPart;

            // 2. CPU Frequency (peak active / max total MHz across cores)
            long curMax = 0, totMax = 0;
            for (int i = 0; i < 8; i++) {
                long cur = readLong("/sys/devices/system/cpu/cpu" + i + "/cpufreq/scaling_cur_freq");
                long max = readLong("/sys/devices/system/cpu/cpu" + i + "/cpufreq/cpuinfo_max_freq");
                if (cur > curMax) curMax = cur;
                if (max > totMax) totMax = max;
            }
            if (totMax > 0) {
                hudLine2 = String.format(Locale.US, "CPU: %d / %d MHz", curMax / 1000, totMax / 1000);
            } else {
                hudLine2 = "CPU: N/A";
            }

            // 3. Adreno GPU Frequency (used / total MHz) + GPU %
            long gpuCur = readLong("/sys/class/kgsl/kgsl-3d0/gpuclk");
            if (gpuCur <= 0) gpuCur = readLong("/sys/class/kgsl/kgsl-3d0/devfreq/cur_freq");
            long gpuMax = readLong("/sys/class/kgsl/kgsl-3d0/max_gpuclk");
            if (gpuMax <= 0) gpuMax = readLong("/sys/class/kgsl/kgsl-3d0/devfreq/max_freq");
            String busyLine = readOneLine("/sys/class/kgsl/kgsl-3d0/gpubusy");
            int gpuPct = -1;
            if (busyLine != null) {
                String[] parts = busyLine.trim().split("\\s+");
                if (parts.length >= 2) {
                    try {
                        int sec = 1; long b = Long.parseLong(parts[0]), t = Long.parseLong(parts[sec]);
                        if (t > 0) gpuPct = (int) Math.min(100, (b * 100) / t);
                    } catch (Exception ignored) {}
                }
            }
            if (gpuMax > 0) {
                long curM = gpuCur > 1000000 ? gpuCur / 1000000 : gpuCur / 1000;
                long maxM = gpuMax > 1000000 ? gpuMax / 1000000 : gpuMax / 1000;
                hudLine3 = (gpuPct >= 0)
                    ? String.format(Locale.US, "GPU: %d%% | %d / %d MHz", gpuPct, curM, maxM)
                    : String.format(Locale.US, "GPU: %d / %d MHz", curM, maxM);
            } else {
                hudLine3 = "GPU: N/A (SELinux)";
            }

            // 4. RAM (used / total GB)
            long memTot = 0, memAvail = 0;
            try (BufferedReader br = new BufferedReader(new FileReader("/proc/meminfo"))) {
                String line;
                while ((line = br.readLine()) != null) {
                    if (line.startsWith("MemTotal:")) memTot = Long.parseLong(line.replaceAll("[^0-9]", ""));
                    else if (line.startsWith("MemAvailable:")) memAvail = Long.parseLong(line.replaceAll("[^0-9]", ""));
                    if (memTot > 0 && memAvail > 0) break;
                }
            } catch (Exception ignored) {}
            if (memTot > 0) {
                float usedGb = (memTot - memAvail) / 1048576f;
                float totGb = memTot / 1048576f;
                hudLine4 = String.format(Locale.US, "RAM: %.1f / %.1f GB", usedGb, totGb);
            }
        }

        @Override
        protected void onDraw(Canvas c) {
            // 1. Performance HUD (top-left)
            if (showHud) {
                float pad = 14f, lh = pHudTxt.getTextSize() * 1.25f;
                float boxW = Math.max(pHudTxt.measureText(hudLine1), pHudTxt.measureText(hudLine2)) + pad * 2.5f;
                boxW = Math.max(boxW, Math.max(pHudTxt.measureText(hudLine3), pHudTxt.measureText(hudLine4)) + pad * 2.5f);
                RectF box = new RectF(16f, 16f, 16f + boxW, 16f + pad + lh * 4f);
                c.drawRoundRect(box, 14f, 14f, pHudBg);
                Paint pB = new Paint(Paint.ANTI_ALIAS_FLAG); pB.setStyle(Paint.Style.STROKE); pB.setStrokeWidth(2f); pB.setColor(Color.argb(150, 56, 189, 248));
                c.drawRoundRect(box, 14f, 14f, pB);
                float y = 16f + pad * 0.5f + pHudTxt.getTextSize();
                c.drawText(hudLine1, 16f + pad, y, pHudTxt);
                c.drawText(hudLine2, 16f + pad, y + lh, pHudTxt);
                c.drawText(hudLine3, 16f + pad, y + lh * 2, pHudTxt);
                c.drawText(hudLine4, 16f + pad, y + lh * 3, pHudTxt);
            }

            // 2. Controls
            if (showControls || editMode) {
                for (Ctrl ct : ctrls) drawCtrl(c, ct);
            }

            // 3. Top-center menu gear OR Edit Mode toolbar
            if (editMode) {
                for (int i = 0; i < editBtns.length; i++) {
                    c.drawRoundRect(editBtns[i], 14f, 14f, i == 5 ? pActive : pHudBg);
                    c.drawRoundRect(editBtns[i], 14f, 14f, pStroke);
                    float ty = editBtns[i].centerY() - (pText.descent() + pText.ascent()) * 0.5f;
                    c.drawText(editLabels[i], editBtns[i].centerX(), ty, pText);
                }
            } else {
                c.drawRoundRect(menuRect, 14f, 14f, pBg);
                c.drawRoundRect(menuRect, 14f, 14f, pStroke);
                float ty = menuRect.centerY() - (pText.descent() + pText.ascent()) * 0.5f;
                c.drawText("⚙", menuRect.centerX(), ty, pText);
            }
        }

        void drawCtrl(Canvas c, Ctrl ct) {
            Paint fill = (editMode && ct == selected) ? pSel : (ct.pointerId != -1 ? pActive : pBg);
            if (ct.type == TYPE_LSTICK || ct.type == TYPE_RSTICK) {
                float r = Math.min(ct.rect.width(), ct.rect.height()) * 0.5f;
                float cx = ct.rect.centerX(), cy = ct.rect.centerY();
                c.drawCircle(cx, cy, r, fill);
                c.drawCircle(cx, cy, r, pStroke);
                c.drawCircle(cx + ct.kx * r * 0.55f, cy + ct.ky * r * 0.55f, r * 0.40f,
                        ct.pointerId != -1 ? pActive : pStroke);
            } else if (ct.circle) {
                float r = Math.min(ct.rect.width(), ct.rect.height()) * 0.5f;
                c.drawCircle(ct.rect.centerX(), ct.rect.centerY(), r, fill);
                c.drawCircle(ct.rect.centerX(), ct.rect.centerY(), r, pStroke);
                float ty = ct.rect.centerY() - (pText.descent() + pText.ascent()) * 0.5f;
                c.drawText(ct.label, ct.rect.centerX(), ty, pText);
            } else {
                c.drawRoundRect(ct.rect, 16f, 16f, fill);
                c.drawRoundRect(ct.rect, 16f, 16f, pStroke);
                float ty = ct.rect.centerY() - (pText.descent() + pText.ascent()) * 0.5f;
                c.drawText(ct.label, ct.rect.centerX(), ty, pText);
            }
        }

        void openQuickMenu() {
            if (act.sidebar != null) act.sidebar.open();
        }

        void openAddKeyDialog() {
            new AlertDialog.Builder(act)
                .setTitle("Add PC Key")
                .setItems(KEY_LABELS, (d, which) -> {
                    Ctrl k = new Ctrl(KEY_LABELS[which], TYPE_KEY, KEY_CODES[which],
                            0.50f, 0.50f, 0.065f, 0.11f, false);
                    ctrls.add(k);
                    selected = k;
                    updateRects();
                    invalidate();
                })
                .setNegativeButton("Cancel", null)
                .show();
        }

        void pushPadState() {
            int mask = 0, lt = 0, rt = 0, lx = 0, ly = 0, rx = 0, ry = 0;
            for (Ctrl c : ctrls) {
                if (c.type == TYPE_PAD && c.pointerId != -1) {
                    if (c.code == -1) lt = 255;
                    else if (c.code == -2) rt = 255;
                    else mask |= c.code;
                } else if (c.type == TYPE_LSTICK) {
                    lx = (int)(c.kx * 32767f);
                    ly = (int)(-c.ky * 32767f);
                } else if (c.type == TYPE_RSTICK) {
                    rx = (int)(c.kx * 32767f);
                    ry = (int)(-c.ky * 32767f);
                }
            }
            try { nativeSetPad(mask, lt, rt, lx, ly, rx, ry); } catch (UnsatisfiedLinkError ignored) {}
        }

        void sendKeySafe(int scancode, boolean down) {
            try { nativeSendKey(scancode, down); } catch (UnsatisfiedLinkError ignored) {}
        }

        @Override
        public boolean onTouchEvent(MotionEvent ev) {
            int action = ev.getActionMasked();
            int idx = ev.getActionIndex();
            int pid = ev.getPointerId(idx);
            float x = ev.getX(idx), y = ev.getY(idx);

            if (editMode) {
                if (action == MotionEvent.ACTION_DOWN) {
                    for (int i = 0; i < editBtns.length; i++) {
                        if (editBtns[i].contains(x, y)) {
                            if (i == 0) openAddKeyDialog();
                            else if (i == 1 && selected != null) {
                                selected.w = Math.max(0.03f, selected.w * 0.88f);
                                selected.h = Math.max(0.05f, selected.h * 0.88f);
                                updateRects();
                            } else if (i == 2 && selected != null) {
                                selected.w = Math.min(0.30f, selected.w * 1.14f);
                                selected.h = Math.min(0.55f, selected.h * 1.14f);
                                updateRects();
                            } else if (i == 3 && selected != null) {
                                ctrls.remove(selected);
                                selected = null;
                            } else if (i == 4) {
                                loadDefaultGamepad();
                                selected = null;
                            } else if (i == 5) {
                                saveLayout();
                                editMode = false;
                                selected = null;
                            }
                            invalidate();
                            return true;
                        }
                    }
                    for (int i = ctrls.size() - 1; i >= 0; i--) {
                        Ctrl ct = ctrls.get(i);
                        if (ct.rect.contains(x, y)) {
                            selected = ct;
                            dragPid = pid;
                            dragOffX = x - ct.rect.centerX();
                            dragOffY = y - ct.rect.centerY();
                            invalidate();
                            return true;
                        }
                    }
                    selected = null;
                    invalidate();
                    return true;
                } else if (action == MotionEvent.ACTION_MOVE && dragPid == pid && selected != null) {
                    selected.cx = Math.max(0.03f, Math.min(0.97f, (x - dragOffX) / getWidth()));
                    selected.cy = Math.max(0.06f, Math.min(0.96f, (y - dragOffY) / getHeight()));
                    updateRects();
                    invalidate();
                    return true;
                } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                    dragPid = -1;
                    return true;
                }
                return true;
            }

            // Play Mode
            if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
                if (menuRect.contains(x, y)) {
                    openQuickMenu();
                    return true;
                }
                if (!showControls) return false;
                for (int i = ctrls.size() - 1; i >= 0; i--) {
                    Ctrl ct = ctrls.get(i);
                    if (ct.rect.contains(x, y)) {
                        ct.pointerId = pid;
                        if (ct.type == TYPE_KEY) sendKeySafe(ct.code, true);
                        else if (ct.type == TYPE_LSTICK || ct.type == TYPE_RSTICK) updateStick(ct, x, y);
                        else pushPadState();
                        invalidate();
                        return true;
                    }
                }
                return false;
            } else if (action == MotionEvent.ACTION_MOVE) {
                boolean handled = false;
                for (int i = 0; i < ev.getPointerCount(); i++) {
                    int id = ev.getPointerId(i);
                    for (Ctrl ct : ctrls) {
                        if (ct.pointerId == id && (ct.type == TYPE_LSTICK || ct.type == TYPE_RSTICK)) {
                            updateStick(ct, ev.getX(i), ev.getY(i));
                            handled = true;
                        }
                    }
                }
                if (handled) invalidate();
                return handled;
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP || action == MotionEvent.ACTION_CANCEL) {
                boolean handled = false;
                for (Ctrl ct : ctrls) {
                    if (ct.pointerId == pid || action == MotionEvent.ACTION_CANCEL) {
                        ct.pointerId = -1;
                        if (ct.type == TYPE_KEY) sendKeySafe(ct.code, false);
                        else {
                            if (ct.type == TYPE_LSTICK || ct.type == TYPE_RSTICK) { ct.kx = 0; ct.ky = 0; }
                            pushPadState();
                        }
                        handled = true;
                    }
                }
                if (handled) invalidate();
                return handled;
            }
            return false;
        }

        void updateStick(Ctrl ct, float x, float y) {
            float r = Math.min(ct.rect.width(), ct.rect.height()) * 0.5f;
            float dx = x - ct.rect.centerX(), dy = y - ct.rect.centerY();
            float dist = (float) Math.hypot(dx, dy);
            if (dist > r) { dx = dx * r / dist; dy = dy * r / dist; }
            ct.kx = dx / r;
            ct.ky = dy / r;
            pushPadState();
        }
    }

    // === PHASE 3A: ICE-CYAN BATCOMPUTER SWIPE-IN SIDEBAR ===
    static class NeonIconView extends View {
        final int kind; // 0=Display, 1=Perf, 2=Controls, 3=Power
        boolean active = false;
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final Paint glow = new Paint(Paint.ANTI_ALIAS_FLAG);

        NeonIconView(Context c, int k) {
            super(c);
            kind = k;
            setLayerType(LAYER_TYPE_SOFTWARE, null);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeCap(Paint.Cap.ROUND);
            p.setStrokeJoin(Paint.Join.ROUND);
            glow.setStyle(Paint.Style.STROKE);
            glow.setStrokeCap(Paint.Cap.ROUND);
            glow.setStrokeJoin(Paint.Join.ROUND);
        }

        void setActive(boolean a) { active = a; invalidate(); }

        @Override
        protected void onDraw(Canvas cv) {
            float w = getWidth(), h = getHeight();
            float cx = w * 0.5f, cy = h * 0.5f, r = Math.min(w, h) * 0.30f;
            int col = active ? 0xFF38BDF8 : 0xFF64748B;
            if (kind == 4 && active) col = 0xFF38BDF8;
            p.setColor(col);
            p.setStrokeWidth(Math.max(3.5f, w * 0.055f));
            if (active) {
                p.setShadowLayer(12f, 0f, 0f, 0xFF38BDF8);
                Paint bg = new Paint(Paint.ANTI_ALIAS_FLAG);
                bg.setColor(0x2838BDF8);
                cv.drawRoundRect(new android.graphics.RectF(w*0.10f, h*0.10f, w*0.90f, h*0.90f), 16f, 16f, bg);
            } else {
                p.clearShadowLayer();
            }

            if (kind == 0) {
                // Futuristic Display Monitor
                cv.drawRoundRect(new android.graphics.RectF(cx - r*1.15f, cy - r*0.85f, cx + r*1.15f, cy + r*0.50f), 6f, 6f, p);
                cv.drawLine(cx, cy + r*0.50f, cx, cy + r*0.90f, p);
                cv.drawLine(cx - r*0.55f, cy + r*0.90f, cx + r*0.55f, cy + r*0.90f, p);
            } else if (kind == 1) {
                // Performance Speedometer Gauge
                cv.drawArc(new android.graphics.RectF(cx - r*1.05f, cy - r*0.90f, cx + r*1.05f, cy + r*1.20f), 195f, 150f, false, p);
                cv.drawLine(cx, cy + r*0.45f, cx + r*0.62f, cy - r*0.30f, p);
                p.setStyle(Paint.Style.FILL);
                cv.drawCircle(cx, cy + r*0.45f, r*0.16f, p);
                p.setStyle(Paint.Style.STROKE);
            } else if (kind == 2) {
                // Gamepad Controller
                cv.drawRoundRect(new android.graphics.RectF(cx - r*1.18f, cy - r*0.62f, cx + r*1.18f, cy + r*0.68f), r*0.55f, r*0.55f, p);
                cv.drawLine(cx - r*0.68f, cy + r*0.03f, cx - r*0.24f, cy + r*0.03f, p);
                cv.drawLine(cx - r*0.46f, cy - r*0.19f, cx - r*0.46f, cy + r*0.25f, p);
                p.setStyle(Paint.Style.FILL);
                cv.drawCircle(cx + r*0.40f, cy - r*0.12f, r*0.12f, p);
                cv.drawCircle(cx + r*0.68f, cy + r*0.14f, r*0.12f, p);
                p.setStyle(Paint.Style.STROKE);
            } else if (kind == 3) {
                // Futuristic Neon Wrench Icon (Cheats & Mods)
                cv.drawArc(new android.graphics.RectF(cx + r*0.05f, cy - r*1.05f, cx + r*1.05f, cy - r*0.05f), 35f, 270f, false, p);
                cv.drawLine(cx + r*0.22f, cy - r*0.22f, cx - r*0.88f, cy + r*0.88f, p);
                cv.drawCircle(cx - r*0.88f, cy + r*0.88f, r*0.16f, p);
            } else {
                // Classic Power Icon: Open Circle + Top Middle Vertical Line
                cv.drawArc(new android.graphics.RectF(cx - r*0.95f, cy - r*0.95f, cx + r*0.95f, cy + r*0.95f), -58f, 296f, false, p);
                cv.drawLine(cx, cy - r*1.18f, cx, cy - r*0.10f, p);
            }
        }
    }

    static class BatSidebar extends FrameLayout {
        static final String FX_PREFS = "arkham_postfx_prefs";
        final ArkhamActivity act;
        final OverlayView ov;
        final SharedPreferences fxPrefs;
        final View scrim;
        final LinearLayout panel;
        final LinearLayout contentArea;
        final NeonIconView[] tabIcons = new NeonIconView[5];
        boolean isOpen = false;
        int curTab = 0;

        int upscaler = 0, zerofg = 0, aaMode = 0, toneFx = 0, backend = 0, fgEngine = 0;
        int reflexMode = 0, reflexExtra = 0, reflexEdge = 0, reflexInvertY = 0;
        float reflexStrength = 1.00f, reflexDrawAhead = 0.55f, reflexShield = 0.45f;
        void syncShm() {
            if (sWarpShm != null) {
                sWarpShm.putInt(48, reflexMode);
                sWarpShm.putInt(52, reflexExtra);
                sWarpShm.putFloat(56, reflexStrength);
                sWarpShm.putFloat(60, reflexDrawAhead);
                sWarpShm.putFloat(64, reflexShield);
                sWarpShm.putInt(68, reflexEdge);
                sWarpShm.putInt(72, reflexInvertY);
            }
            try { nativeSetReflexParams(reflexMode, reflexExtra, reflexStrength, reflexDrawAhead, reflexShield, reflexEdge, reflexInvertY); } catch (UnsatisfiedLinkError ignored) {}
        }
        float brightness = 0f, contrast = 1f, saturation = 1f, gamma = 1f, vibrance = 0f, colorTemp = 0f, shadowLift = 0f, sharpness = 0f, fakeHdr = 0f, upSharpness = 0.50f;
        float touchAlpha = 1.0f;
        String npuStatus = "Tap 'Test Hexagon NPU' to probe device";

        BatSidebar(ArkhamActivity a, OverlayView o) {
            super(a);
            act = a; ov = o;
            fxPrefs = a.getSharedPreferences(FX_PREFS, Context.MODE_PRIVATE);
            loadFx();
            setVisibility(GONE);

            scrim = new View(a);
            scrim.setBackgroundColor(0x99020610);
            scrim.setOnClickListener(v -> close());
            addView(scrim, new LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT));

            int pw = Math.min((int)(a.getResources().getDisplayMetrics().widthPixels * 0.56f), dp(420));
            panel = new LinearLayout(a);
            panel.setOrientation(LinearLayout.HORIZONTAL);
            GradientDrawable pBg = new GradientDrawable();
            pBg.setColor(0xEE060D1A);
            pBg.setStroke(dp(1), 0xAA38BDF8);
            pBg.setCornerRadii(new float[]{0,0, dp(16),dp(16), dp(16),dp(16), 0,0});
            panel.setBackground(pBg);
            panel.setClickable(true);
            addView(panel, new LayoutParams(pw, LayoutParams.MATCH_PARENT, Gravity.START));

            // Left Neon Icon Rail (4 futuristic glowing Ice-Cyan icons)
            LinearLayout rail = new LinearLayout(a);
            rail.setOrientation(LinearLayout.VERTICAL);
            rail.setGravity(Gravity.CENTER_HORIZONTAL);
            rail.setBackgroundColor(0xFF040914);
            rail.setPadding(dp(4), dp(14), dp(4), dp(14));
            ensureLiveCmdBind();
            for (int i = 0; i < 5; i++) {
                final int idx = i;
                tabIcons[i] = new NeonIconView(a, i);
                tabIcons[i].setOnClickListener(v -> selectTab(idx));
                LinearLayout.LayoutParams ilp = new LinearLayout.LayoutParams(dp(42), dp(42));
                ilp.bottomMargin = dp(8);
                rail.addView(tabIcons[i], ilp);
            }
            panel.addView(rail, new LinearLayout.LayoutParams(dp(56), LayoutParams.MATCH_PARENT));

            // Divider line
            View div = new View(a);
            div.setBackgroundColor(0x5538BDF8);
            panel.addView(div, new LinearLayout.LayoutParams(dp(1), LayoutParams.MATCH_PARENT));

            // Scrollable right content area
            ScrollView sv = new ScrollView(a);
            contentArea = new LinearLayout(a);
            contentArea.setOrientation(LinearLayout.VERTICAL);
            contentArea.setPadding(dp(12), dp(12), dp(12), dp(20));
            sv.addView(contentArea, new LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT));
            panel.addView(sv, new LinearLayout.LayoutParams(0, LayoutParams.MATCH_PARENT, 1f));

            selectTab(0);
            writeCfg();
        }

        int dp(int v) { return (int)(v * act.getResources().getDisplayMetrics().density); }

        void open() {
            isOpen = true;
            setVisibility(VISIBLE);
            panel.setTranslationX(-panel.getWidth() - 400);
            panel.animate().translationX(0f).setDuration(180).start();
            selectTab(curTab);
        }

        void close() {
            isOpen = false; android.view.View _cf = act.getCurrentFocus(); if (_cf instanceof android.widget.EditText) _cf.clearFocus();
            panel.animate().translationX(-panel.getWidth() - 60).setDuration(150)
                .withEndAction(() -> setVisibility(GONE)).start();
        }

        boolean cmGod = false, cmCombat = false, cmGrapple = false, cmGadgets = false, cmBatmobile = false, cmCleanVfx = false, cmWalkCam = false, cmSaveConfirm = false, cmHideHud = false;
        int cmSpeedIdx = 2;
        String cmStatus = "Ready — tap any mod/cheat while in-game";

        String getGameRootPath() {
            SharedPreferences lp = act.getSharedPreferences("arkham_prefs", Context.MODE_PRIVATE);
            return lp.getString("game_dir", "/storage/emulated/0/Download/1DM/Compressed/Batman-AK-SteamRIP.com/game");
        }

        void ensureLiveCmdBind() {
            try {
                java.io.File root = new java.io.File(getGameRootPath());
                if (!root.exists()) return;
                String bindLine = ".Bindings=(Name=" + (char)34 + "F12" + (char)34 + ",Command=" + (char)34 + "exec ak_live.txt" + (char)34 + ")";

                // Ensure Binaries/ak_live.txt exists upfront so UE3 FileSize() check succeeds
                java.io.File binFile = new java.io.File(root, "Binaries/ak_live.txt");
                if (binFile.getParentFile() != null) binFile.getParentFile().mkdirs();
                if (!binFile.exists()) {
                    java.io.FileWriter bfw = new java.io.FileWriter(binFile, false);
                    bfw.write("" + (char)10);
                    bfw.close();
                }

                // Scan ONLY DLC/**/BmInput.ini — NEVER touch base BmGame/Config/BmInput.ini and NEVER add [BmGame.RPlayerInput]!
                java.util.List<java.io.File> dlcInis = new java.util.ArrayList<>();
                scanBmInputInis(new java.io.File(root, "DLC"), dlcInis, 0);
                if (dlcInis.isEmpty()) {
                    java.io.File modIni = new java.io.File(root, "DLC/356474/Content/BmGame/WayneTechLiveMods/Config/BmInput.ini");
                    modIni.getParentFile().mkdirs();
                    java.io.FileWriter fw = new java.io.FileWriter(modIni, false);
                    fw.write("[Engine.PlayerInput]" + (char)10 + bindLine + (char)10);
                    fw.close();
                } else {
                    for (java.io.File f : dlcInis) {
                        byte[] raw = java.nio.file.Files.readAllBytes(f.toPath());
                        String txt = new String(raw, java.nio.charset.StandardCharsets.UTF_8);
                        if (!txt.contains("exec ak_live.txt")) {
                            java.io.FileWriter fw = new java.io.FileWriter(f, true);
                            fw.write("" + (char)10 + bindLine + (char)10);
                            fw.close();
                        }
                    }
                }
            } catch (Exception ignored) {}
        }

        void scanBmInputInis(java.io.File dir, java.util.List<java.io.File> out, int depth) {
            if (dir == null || !dir.exists() || depth > 7) return;
            java.io.File[] list = dir.listFiles();
            if (list == null) return;
            for (java.io.File f : list) {
                if (f.isDirectory()) scanBmInputInis(f, out, depth + 1);
                else if (f.getName().equalsIgnoreCase("BmInput.ini")) out.add(f);
            }
        }

        void runUe3Cmd(String rawCmd, String label) {
            try {
                String[] parts = rawCmd.split("\\|");
                StringBuilder sb = new StringBuilder();
                for (String p : parts) {
                    String c = p.trim();
                    if (c.isEmpty() || c.equalsIgnoreCase("savegamehere")) continue;
                    sb.append(c).append((char)10);
                }
                if (cmSaveConfirm && label != null) {
                    sb.append("savegamehere").append((char)10);
                }
                String payload = sb.toString();

                java.io.File root = new java.io.File(getGameRootPath());
                java.io.File[] targets = new java.io.File[]{
                    new java.io.File(root, "Binaries/ak_live.txt"),
                    new java.io.File(root, "Binaries/Win64/ak_live.txt"),
                    new java.io.File("/sdcard/Download/ArkhamKnightRecomp/ak_live.txt")
                };
                for (java.io.File tf : targets) {
                    try {
                        if (tf.getParentFile() != null) tf.getParentFile().mkdirs();
                        java.io.FileOutputStream fos = new java.io.FileOutputStream(tf, false);
                        fos.write(payload.getBytes(java.nio.charset.StandardCharsets.UTF_8));
                        fos.getFD().sync();
                        fos.close();
                    } catch (Exception ignored) {}
                }

                android.view.View _cf = act.getCurrentFocus(); if (_cf instanceof android.widget.EditText) _cf.clearFocus();
                ArkhamActivity.nativeSendKey(69, true);
                postDelayed(() -> ArkhamActivity.nativeSendKey(69, false), 95);
                if (label != null) {
                    cmStatus = "Executed: " + label;
                    android.widget.Toast.makeText(act, "Applied: " + label, android.widget.Toast.LENGTH_SHORT).show();
                }
            } catch (Exception e) {
                cmStatus = "Error: " + e.getMessage();
            }
        }

        void selectTab(int t) {
            curTab = t;
            for (int i = 0; i < 5; i++) tabIcons[i].setActive(i == t);
            contentArea.removeAllViews();
            if (t == 0) buildDisplayTab();
            else if (t == 1) buildPerfTab();
            else if (t == 2) buildControlsTab();
            else if (t == 3) buildCheatsModsTab();
            else buildPowerTab();
        }

        void addTitle(String title, String sub) {
            LinearLayout top = new LinearLayout(act);
            top.setOrientation(LinearLayout.HORIZONTAL);
            top.setGravity(Gravity.CENTER_VERTICAL);
            LinearLayout txts = new LinearLayout(act);
            txts.setOrientation(LinearLayout.VERTICAL);
            TextView tv = new TextView(act);
            tv.setText(title);
            tv.setTextColor(0xFF38BDF8);
            tv.setTextSize(15);
            tv.setTypeface(null, android.graphics.Typeface.BOLD);
            txts.addView(tv);
            TextView st = new TextView(act);
            st.setText(sub);
            st.setTextColor(0xFF94A3B8);
            st.setTextSize(10);
            txts.addView(st);
            top.addView(txts, new LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f));
            TextView bx = makeChip("X", false, v -> close());
            top.addView(bx);
            contentArea.addView(top);
            View sp = new View(act); sp.setBackgroundColor(0x3338BDF8);
            LinearLayout.LayoutParams slp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, dp(1));
            slp.topMargin = dp(8); slp.bottomMargin = dp(8);
            contentArea.addView(sp, slp);
        }

        void addSection(String label) {
            TextView tv = new TextView(act);
            tv.setText(label);
            tv.setTextColor(0xFF7DD3FC);
            tv.setTextSize(11);
            tv.setTypeface(null, android.graphics.Typeface.BOLD);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            lp.topMargin = dp(8); lp.bottomMargin = dp(4);
            contentArea.addView(tv, lp);
        }

        TextView makeChip(String text, boolean active, View.OnClickListener l) {
            TextView b = new TextView(act);
            b.setText(text);
            b.setTextSize(11);
            b.setGravity(Gravity.CENTER);
            b.setPadding(dp(8), dp(6), dp(8), dp(6));
            b.setTextColor(active ? 0xFF020610 : 0xFFE2E8F0);
            b.setTypeface(null, active ? android.graphics.Typeface.BOLD : android.graphics.Typeface.NORMAL);
            GradientDrawable gd = new GradientDrawable();
            gd.setCornerRadius(dp(8));
            gd.setColor(active ? 0xFF38BDF8 : 0xFF0F1D33);
            gd.setStroke(dp(1), active ? 0xFF7DD3FC : 0x4438BDF8);
            b.setBackground(gd);
            b.setOnClickListener(l);
            return b;
        }

        void addRow(String[] labels, int[] vals, int curVal, java.util.function.IntConsumer onPick) {
            LinearLayout row = new LinearLayout(act);
            row.setOrientation(LinearLayout.HORIZONTAL);
            for (int i = 0; i < labels.length; i++) {
                final int v = vals[i];
                TextView ch = makeChip(labels[i], curVal == v, x -> { onPick.accept(v); saveFx(); writeCfg(); selectTab(curTab); });
                LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f);
                if (i > 0) lp.leftMargin = dp(4);
                row.addView(ch, lp);
            }
            LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            rlp.bottomMargin = dp(5);
            contentArea.addView(row, rlp);
        }

        void addSlider(String name, float min, float max, float val, java.util.function.Consumer<Float> onCh) {
            LinearLayout box = new LinearLayout(act);
            box.setOrientation(LinearLayout.VERTICAL);
            LinearLayout head = new LinearLayout(act);
            head.setOrientation(LinearLayout.HORIZONTAL);
            TextView l = new TextView(act); l.setText(name); l.setTextColor(0xFFE2E8F0); l.setTextSize(11);
            TextView rv = new TextView(act); rv.setText(String.format("%.2f", val)); rv.setTextColor(0xFF38BDF8); rv.setTextSize(11);
            head.addView(l, new LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f));
            head.addView(rv);
            box.addView(head);
            SeekBar sb = new SeekBar(act);
            float d = act.getResources().getDisplayMetrics().density;
            sb.setProgressTintList(android.content.res.ColorStateList.valueOf(0xFFFFC83D));
            sb.setProgressBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF1E293B));
            android.graphics.drawable.GradientDrawable th = new android.graphics.drawable.GradientDrawable();
            th.setShape(android.graphics.drawable.GradientDrawable.OVAL);
            th.setSize((int)(16 * d), (int)(16 * d));
            th.setColor(0xFFFFD54F);
            th.setStroke((int)(2 * d), 0xFFFF9F00);
            sb.setThumb(th);
            sb.setSplitTrack(false);
            sb.setMax(200);
            sb.setProgress(Math.max(0, Math.min(200, (int)((val - min) / (max - min) * 200f))));
            sb.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onProgressChanged(SeekBar s, int pr, boolean u) {
                    if (!u) return;
                    float nv = min + (pr / 200f) * (max - min);
                    rv.setText(String.format("%.2f", nv));
                    onCh.accept(nv);
                    saveFx(); writeCfg();
                }
                public void onStartTrackingTouch(SeekBar s) {}
                public void onStopTrackingTouch(SeekBar s) {}
            });
            box.addView(sb);
            contentArea.addView(box);
        }

        void applyPreset(int id) {
            brightness=0f; contrast=1f; saturation=1f; gamma=1f; vibrance=0f; colorTemp=0f; shadowLift=0f; sharpness=0f; fakeHdr=0f; toneFx=0;
            if (id == 1) { saturation=0.12f; contrast=1.35f; shadowLift=0.05f; sharpness=0.35f; toneFx=1; } // Gotham Noir
            else if (id == 2) { contrast=1.22f; saturation=0.88f; colorTemp=0.35f; fakeHdr=0.45f; toneFx=1; } // The Batman '22
            else if (id == 3) { colorTemp=-0.65f; contrast=1.25f; vibrance=0.35f; shadowLift=0.18f; sharpness=0.45f; } // Detective Mode
            else if (id == 4) { contrast=1.18f; saturation=1.15f; vibrance=0.30f; fakeHdr=0.65f; sharpness=0.30f; toneFx=2; } // OLED Punch
            saveFx(); writeCfg(); selectTab(0);
        }

        void buildDisplayTab() {
            addTitle("WAYNETECH DISPLAY", "Presets, Tone FX & 9 TV Color Filters");
            addSection("BATMAN PRESETS");
            LinearLayout r1 = new LinearLayout(act);
            String[] p1 = {"Default", "Gotham Noir", "Batman '22"};
            for (int i = 0; i < 3; i++) {
                final int id = i;
                TextView c = makeChip(p1[i], false, v -> applyPreset(id));
                LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f);
                if (i > 0) lp.leftMargin = dp(4);
                r1.addView(c, lp);
            }
            contentArea.addView(r1);
            LinearLayout r2 = new LinearLayout(act);
            LinearLayout.LayoutParams r2p = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            r2p.topMargin = dp(4);
            TextView c3 = makeChip("Detective Mode", false, v -> applyPreset(3));
            TextView c4 = makeChip("OLED Punch", false, v -> applyPreset(4));
            LinearLayout.LayoutParams lp1 = new LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f);
            LinearLayout.LayoutParams lp2 = new LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f); lp2.leftMargin = dp(4);
            r2.addView(c3, lp1); r2.addView(c4, lp2);
            contentArea.addView(r2, r2p);

            addSection("TONE & EXTRA FX");
            addRow(new String[]{"Off", "Filmic", "Bloom HDR", "Gotham LUT"}, new int[]{0,1,2,3}, toneFx, v -> toneFx = v);

            addSection("9 TV COLOR FILTERS");
            addSlider("Screen Zoom %", 10f, 100f, act.currentScreenZoom, v -> act.applyScreenZoom(v));
            addSlider("Brightness", -0.35f, 0.35f, brightness, v -> brightness = v);
            addSlider("Contrast", 0.50f, 1.80f, contrast, v -> contrast = v);
            addSlider("Saturation", 0.00f, 2.00f, saturation, v -> saturation = v);
            addSlider("Gamma", 0.50f, 1.80f, gamma, v -> gamma = v);
            addSlider("Vibrance", -0.50f, 0.80f, vibrance, v -> vibrance = v);
            addSlider("Color Temp", -0.80f, 0.80f, colorTemp, v -> colorTemp = v);
            addSlider("Shadow Lift", 0.00f, 0.60f, shadowLift, v -> shadowLift = v);
            addSlider("CAS Sharpness", 0.00f, 1.00f, sharpness, v -> sharpness = v);
            addSlider("Fake HDR", 0.00f, 1.00f, fakeHdr, v -> fakeHdr = v);
        }

        void runNpuProbe() {
            boolean hasQnn = new java.io.File("/vendor/lib64/libQnnHtp.so").exists() || new java.io.File("/vendor/lib64/libQnnSystem.so").exists();
            boolean hasCdsprpc = new java.io.File("/vendor/lib64/libcdsprpc.so").exists() || new java.io.File("/system/vendor/lib64/libcdsprpc.so").exists();
            boolean hasDev = new java.io.File("/dev/adsprpc-smd").exists() || new java.io.File("/dev/fastrpc-cdsp").exists();
            String soc = android.os.Build.HARDWARE;
            if (android.os.Build.VERSION.SDK_INT >= 31) soc = android.os.Build.SOC_MODEL;
            if (hasQnn || hasCdsprpc || hasDev) {
                npuStatus = "PASS: Hexagon DSP/NPU detected (" + soc + ") | QNN:" + (hasQnn?"YES":"NO") + " CDSP:" + (hasCdsprpc?"YES":"NO") + " Dev:" + (hasDev?"YES":"NO");
            } else {
                npuStatus = "FALLBACK: Hexagon NPU restricted by SELinux (" + soc + ") -> Using Adreno GPU";
            }
            selectTab(1);
        }

        boolean engLoaded = false;
        int engShadows = 1, engLod = 2, engLighting = 2, engParticles = 1;
        int fxRain = 1, fxFog = 1, fxAo = 1, fxBloom = 1, fxDof = 1, fxMblur = 0, fxPost = 1;
        void saveEngineCfg() {
            try {
                act.getSharedPreferences("arkham_engine_prefs", android.content.Context.MODE_PRIVATE).edit()
                    .putInt("shadows", engShadows).putInt("lod", engLod)
                    .putInt("lighting", engLighting).putInt("particles", engParticles)
                    .putInt("rain", fxRain).putInt("fog", fxFog).putInt("ao", fxAo)
                    .putInt("bloom", fxBloom).putInt("dof", fxDof).putInt("mblur", fxMblur).putInt("postfx", fxPost)
                    .apply();
                java.io.FileWriter fw = new java.io.FileWriter("/sdcard/Download/ArkhamKnightRecomp/arkham_engine.cfg");
                fw.write(engShadows+","+engLod+","+engLighting+","+engParticles+","+fxRain+","+fxFog+","+fxAo+","+fxBloom+","+fxDof+","+fxMblur+","+fxPost);
                fw.close();
            } catch (Exception ignored) {}
        }
        void buildPerfTab() {
            if (!engLoaded) {
                engLoaded = true;
                try {
                    int defT = 2;
                    String _t = System.getenv("ARKHAM_TIER");
                    if (_t != null) defT = Integer.parseInt(_t.trim());
                    android.content.SharedPreferences ep = act.getSharedPreferences("arkham_engine_prefs", android.content.Context.MODE_PRIVATE);
                    engShadows = ep.getInt("shadows", defT);
                    engLod = ep.getInt("lod", defT);
                    engLighting = ep.getInt("lighting", defT);
                    engParticles = ep.getInt("particles", defT);
                    fxRain = ep.getInt("rain", 1);
                    fxFog = ep.getInt("fog", 1);
                    fxAo = ep.getInt("ao", defT >= 2 ? 1 : 0);
                    fxBloom = ep.getInt("bloom", 1);
                    fxDof = ep.getInt("dof", defT >= 2 ? 1 : 0);
                    fxMblur = ep.getInt("mblur", 0);
                    fxPost = ep.getInt("postfx", 1);
                } catch (Exception ignored) {}
            }
            addTitle("WAYNETECH ENGINE & PERFORMANCE", "Per-Category Live UE3 Controls, Upscalers & ZeroFG");
            String[] tierNames = new String[]{"POTATO", "LOW", "MED", "HIGH", "ULTRA"};
            int[] tierVals = new int[]{0,1,2,3,4};
            String[] onOffNames = new String[]{"OFF", "ON"};
            int[] onOffVals = new int[]{0,1};

            TextView preNote = new TextView(act);
            preNote.setText("Note: Potato -> Ultra tiers (Shadows, World LOD, Lighting & Particles) are configured pre-launch in the Launcher so UE3 never crashes detaching live meshes.");
            preNote.setTextColor(0xFF94A3B8);
            preNote.setTextSize(10);
            preNote.setPadding(0, dp(4), 0, dp(6));
            contentArea.addView(preNote);

            addSection("RAIN FX (LIVE RRAINCOMPONENT INTERCEPT)");
            addRow(onOffNames, onOffVals, fxRain, v -> {
                fxRain = v; saveEngineCfg();
                if (v == 0) runUe3Cmd("set Engine.RRainComponent bHidden true | set Engine.RRainComponent ParticleCount 0 | set Engine.RRainComponent CameraCullingDistance 1 | set Engine.RRainComponent RockRainSettings.Density 0 | set Engine.RainMapComponent bHidden 1 | set SnowMapComponent bHidden true", null);
                else runUe3Cmd("set Engine.RRainComponent bHidden false | set Engine.RRainComponent ParticleCount 2500 | set Engine.RRainComponent CameraCullingDistance 6000 | set Engine.RRainComponent RockRainSettings.Density 1 | set Engine.RainMapComponent bHidden 0", null);
            });

            addSection("VOLUMETRIC & FOG (LIVE)");
            addRow(onOffNames, onOffVals, fxFog, v -> {
                fxFog = v; saveEngineCfg();
                if (v == 0) runUe3Cmd("set Engine.ExponentialHeightFogComponent bEnabled false | set Engine.HeightFogComponent bEnabled false", null);
                else runUe3Cmd("set Engine.ExponentialHeightFogComponent bEnabled true | set Engine.HeightFogComponent bEnabled true", null);
            });

            addSection("BLOOM (LIVE)");
            addRow(onOffNames, onOffVals, fxBloom, v -> {
                fxBloom = v; saveEngineCfg();
                runUe3Cmd(v == 0 ? "set Engine.PostProcessVolume Settings.bEnableBloom false" : "set Engine.PostProcessVolume Settings.bEnableBloom true", null);
            });

            addSection("DEPTH OF FIELD (DOF - LIVE)");
            addRow(onOffNames, onOffVals, fxDof, v -> {
                fxDof = v; saveEngineCfg();
                runUe3Cmd(v == 0 ? "set BmGame.R3rdPersonCamera Debug_TurnOffZoomDof 1" : "set BmGame.R3rdPersonCamera Debug_TurnOffZoomDof 0", null);
            });

            addSection("MOTION BLUR (LIVE)");
            addRow(onOffNames, onOffVals, fxMblur, v -> { fxMblur = v; saveEngineCfg(); });

            addSection("WORLD POSTFX & COLOR GRADING (LIVE)");
            addRow(onOffNames, onOffVals, fxPost, v -> {
                fxPost = v; saveEngineCfg();
                if (v == 0) runUe3Cmd("set Engine.PostProcessEffect bUseWorldSettings false | set Materialeffect bShowInGame false | set PostProcessVolume bEnabled false | set Engine.PostProcessEffect bShowInGame true | set Engine.PostProcessEffect bAffectsLightingOnly false", null);
                else runUe3Cmd("set Engine.PostProcessEffect bUseWorldSettings true | set Materialeffect bShowInGame true | set PostProcessVolume bEnabled true | set Engine.PostProcessEffect bShowInGame true | set Engine.PostProcessEffect bAffectsLightingOnly false", null);
            });

            addSection("ASTERWAKE VULKAN & TURNIP SUITE");
            addRow(new String[]{"Bg Pool Release: OFF", "🧹 Release Pools in Background [Turnip]"}, new int[]{0,1}, (awFlags & 1), v -> {
                if (v != 0) awFlags |= 1; else awFlags &= ~1; syncAsterwakeShm();
            });
            addRow(new String[]{"Reuse Freed Tex: OFF", "♻️ Reuse Freed Textures (4-Frame Safe)"}, new int[]{0,1}, ((awFlags >> 1) & 1), v -> {
                if (v != 0) awFlags |= 2; else awFlags &= ~2; syncAsterwakeShm();
            });
            addRow(new String[]{"GPU Occlusion: OFF", "👁️ GPU Occlusion Culling (Skip Waits)"}, new int[]{0,1}, ((awFlags >> 2) & 1), v -> {
                if (v != 0) awFlags |= 4; else awFlags &= ~4; syncAsterwakeShm();
            });
            addRow(new String[]{"Instance Draw: OFF", "🧩 Instance Draw (Repeated Mesh)"}, new int[]{0,1}, ((awFlags >> 3) & 1), v -> {
                if (v != 0) awFlags |= 8; else awFlags &= ~8; syncAsterwakeShm();
            });
            addRow(new String[]{"FP16 Math: OFF (FP32)", "⚡ Fast FP16 Shader Math [Turnip]"}, new int[]{0,1}, ((awFlags >> 4) & 1), v -> {
                if (v != 0) awFlags |= 16; else awFlags &= ~16; syncAsterwakeShm();
            });
            addRow(new String[]{"GPU Timing: OFF", "⏱️ Per Submission", "⏱️ Per Segment"}, new int[]{0,1,2}, awGpuTiming, v -> {
                awGpuTiming = v; syncAsterwakeShm();
            });
            addSection("UPSCALER (NORMAL PHONES)");
            addRow(new String[]{"Off", "SGSR 1.0", "FSR 1.0", "NIS"}, new int[]{0,1,2,3}, upscaler, v -> upscaler = v);

            addSection("UPSCALER (FLAGSHIP PHONES - EXPERIMENTAL)");

            addSlider("Upscaler / FSR Sharpness", 0.00f, 1.00f, upSharpness, v -> upSharpness = v);

            addSection("ANTI-ALIASING");
            addRow(new String[]{"Off", "FXAA", "SMAA"}, new int[]{0,1,2}, aaMode, v -> aaMode = v);

            addSection("ZEROFG FRAME GENERATION");
            addRow(new String[]{"Off", "2x", "3x", "4x"}, new int[]{0,1,2,3}, zerofg, v -> zerofg = v);
            addSection("REFLEX 2 FRAME WARP (WAYNEWARP ASYNC)");
            addRow(new String[]{"Off", "On (Reflex 2)"}, new int[]{0,1}, reflexMode, v -> { reflexMode = v; syncShm(); });
            addSection("REFLEX 2 EXTRA WARP FRAMES (0.1ms GPU)");
            addRow(new String[]{"Off", "+1 (2x)", "+2 (3x)", "+3 (4x)"}, new int[]{0,1,2,3}, reflexExtra, v -> { reflexExtra = v; syncShm(); });
            addSlider("Warp Strength / FOV", 0.00f, 2.00f, reflexStrength, v -> { reflexStrength = v; syncShm(); });
            addSlider("Draw Ahead (Stick Lead)", 0.00f, 1.00f, reflexDrawAhead, v -> { reflexDrawAhead = v; syncShm(); });
            addSlider("3rd-Person Batman Shield", 0.00f, 1.00f, reflexShield, v -> { reflexShield = v; syncShm(); });
            addSection("REFLEX 2 EDGE FILL & CAMERA AXIS");
            addRow(new String[]{"Mirror", "Clamp (Raw)", "Dither"}, new int[]{0,1,2}, reflexEdge, v -> { reflexEdge = v; syncShm(); });
            addRow(new String[]{"Normal Y", "Invert Y"}, new int[]{0,1}, reflexInvertY, v -> { reflexInvertY = v; syncShm(); });
            addSection("ZEROFG MOTION ENGINE");
            addRow(new String[]{"GPU Optical Flow", "Hexagon DSP"}, new int[]{0,1}, fgEngine, v -> fgEngine = v);

            addSection("COMPUTE BACKEND & HEXAGON NPU");
            addRow(new String[]{"GPU", "NPU Burst", "Auto"}, new int[]{0,1,2}, backend, v -> backend = v);
            TextView bTest = makeChip("Test Hexagon NPU / DSP", true, v -> runNpuProbe());
            LinearLayout.LayoutParams tlp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            tlp.topMargin = dp(4); tlp.bottomMargin = dp(4);
            contentArea.addView(bTest, tlp);
            TextView st = new TextView(act);
            st.setText(npuStatus);
            st.setTextColor(npuStatus.startsWith("PASS") ? 0xFF34D399 : 0xFF94A3B8);
            st.setTextSize(10);
            contentArea.addView(st);

            TextView bRes = makeChip("Reset Performance Defaults", false, v -> {
                upscaler=0; zerofg=0; aaMode=0; backend=0; fgEngine=0; upSharpness=0.50f; reflexMode=0; reflexExtra=0; reflexEdge=0; reflexInvertY=0; reflexStrength=1.00f; reflexDrawAhead=0.55f; reflexShield=0.45f; syncShm();
                saveFx(); writeCfg(); selectTab(1);
            });
            LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            rlp.topMargin = dp(8);
            contentArea.addView(bRes, rlp);
        }

        void addActionBtn(String label, boolean hi, Runnable actRun) {
            TextView b = makeChip(label, hi, v -> { actRun.run(); selectTab(3); });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            lp.topMargin = dp(4);
            contentArea.addView(b, lp);
        }

        void buildCheatsModsTab() {
            addTitle("CHEATS & MODS", "Live UE3 Gameplay Mods & Console (100% Save-Safe)");
            TextView st = new TextView(act);
            st.setText(cmStatus);
            st.setTextColor(0xFF34D399);
            st.setTextSize(10);
            contentArea.addView(st);

            String[] oo = new String[]{"OFF", "ON"};
            int[] ovs = new int[]{0, 1};

            addSection("BMSDK-AK NATIVE SCRIPT MODS (.CS)");
            addRow(new String[]{"Grapple Swing: OFF", "🕸️ Grapple Swing: ON"}, new int[]{0,1}, (sBmSdkMask & 1), v -> {
                if (v != 0) {
                    sBmSdkMask |= 1;
                    runUe3Cmd("set BmGame.RPlayerController bInfiniteGrapple true" + (char)10 + "set BmGame.RGrappleGun ReelInSpeed 2600" + (char)10 + "set BmGame.RPawnPlayerBm GlideMaxSpeed 2900", "BmSDK Grapple Swing ON");
                } else {
                    sBmSdkMask &= ~1;
                    runUe3Cmd("set BmGame.RGrappleGun ReelInSpeed 1600" + (char)10 + "set BmGame.RPawnPlayerBm GlideMaxSpeed 1900", "BmSDK Grapple Swing OFF");
                }
            });
            addRow(new String[]{"Super Flight: OFF", "🚀 Super Flight: ON"}, new int[]{0,1}, ((sBmSdkMask >> 1) & 1), v -> {
                if (v != 0) {
                    sBmSdkMask |= 2;
                    runUe3Cmd("Fly" + (char)10 + "set Engine.PlayerController CheatFlySpeed 3200", "BmSDK Super Flight ON");
                } else {
                    sBmSdkMask &= ~2;
                    runUe3Cmd("Walk", "BmSDK Super Flight OFF");
                }
            });
            addRow(new String[]{"FOV: Default", "🎥 Lock Wide FOV 105"}, new int[]{0,1}, ((sBmSdkMask >> 3) & 1), v -> {
                if (v != 0) { sBmSdkMask |= 8; runUe3Cmd("FOV 105", "BmSDK FOV 105 ON"); }
                else { sBmSdkMask &= ~8; runUe3Cmd("FOV 0", "BmSDK FOV Reset"); }
            });
            addRow(new String[]{"📂 Run Active BmSDK-AK Scripts (*.cs)"}, new int[]{1}, 0, v -> {
                String csCmds = readActiveBmSdkCmds();
                if (!csCmds.isEmpty()) runUe3Cmd(csCmds, "BmSDK-AK: Executed active .cs mods!");
                else runUe3Cmd("FOV 95", "No active .cs commands found (enable mods in Launcher)");
            });
            addSection("BAT-SAVE ICON CONFIRMATION (SAVEGAMEHERE)");
            addRow(oo, ovs, cmSaveConfirm ? 1 : 0, v -> { cmSaveConfirm = (v == 1); selectTab(3); });

            addSection("HIDE IN-GAME HUD (NUMPAD 6)");
            addRow(oo, ovs, cmHideHud ? 1 : 0, v -> {
                if ((v == 1) != cmHideHud) {
                    cmHideHud = (v == 1);
                    runUe3Cmd("ToggleHUD", "Hide HUD " + (cmHideHud ? "ON" : "OFF"));
                }
                selectTab(3);
            });

            addSection("GOD MODE (INVINCIBLE)");
            addRow(oo, ovs, cmGod ? 1 : 0, v -> {
                cmGod = (v == 1);
                runUe3Cmd(cmGod ? "set engine.playercontroller bgodmode true" : "set engine.playercontroller bgodmode false", "God Mode " + (cmGod ? "ON" : "OFF"));
                selectTab(3);
            });

            addSection("LETHAL / ONE-HIT COMBAT & INSTANT TAKEDOWN");
            addRow(oo, ovs, cmCombat ? 1 : 0, v -> {
                cmCombat = (v == 1);
                if (cmCombat) {
                    runUe3Cmd("set BmGame.RPawnPlayerCombat bIncreasedCombatPower true | set BmGame.RPersistentDebugData Debug_Combat_CanAlwaysTakedown 1 | set BmGame.RBMPawnAI bBatarangCanKill true | set BmGame.RCombatMove_BatmanCounter bShouldKill true | set BmScript.RSpecialMoveConfig_ShockwaveLand bTriggerSecondaryShockwave true | set BmGame.RPawnPlayerCombat bCanDoComboTakedownOnPredator true | set BmGame.RDestructibleProp_FractureWall IsTakeDownWall 1", "Lethal Combat ON");
                } else {
                    runUe3Cmd("set BmGame.RPawnPlayerCombat bIncreasedCombatPower false | set BmGame.RPersistentDebugData Debug_Combat_CanAlwaysTakedown 0 | set BmGame.RBMPawnAI bBatarangCanKill false | set BmGame.RCombatMove_BatmanCounter bShouldKill false", "Lethal Combat OFF");
                }
                selectTab(3);
            });

            addSection("INFINITE GRAPPLE RANGE & FAST GLIDE");
            addRow(oo, ovs, cmGrapple ? 1 : 0, v -> {
                cmGrapple = (v == 1);
                if (cmGrapple) runUe3Cmd("set bmgame.rlevelvolume overridebatclawrange 999999999 | set bmgame.rgrapplegun maxgrappleheight 999999999 | set RPlayerController CapeGlideMinSpeed 99", "Infinite Grapple ON");
                else runUe3Cmd("set bmgame.rlevelvolume overridebatclawrange 0 | set bmgame.rgrapplegun maxgrappleheight 10000 | set RPlayerController CapeGlideMinSpeed 10", "Infinite Grapple OFF");
                selectTab(3);
            });

            addSection("NO-COOLDOWN & VANTAGE/CRAWLSPACE GADGETS");
            addRow(oo, ovs, cmGadgets ? 1 : 0, v -> {
                cmGadgets = (v == 1);
                if (cmGadgets) runUe3Cmd("set BmGame.RInventoryGadget bCanEquipWhileRecharging true | set BmGame.RInventoryGadget bUsableFromCrawlSpace true | set BmGame.RInventoryGadget bUsableFromVantagePoints true | set BmGame.RSmokeBomb bCanToggleDetectiveMode false", "Anywhere Gadgets ON");
                else runUe3Cmd("set BmGame.RInventoryGadget bCanEquipWhileRecharging false", "Anywhere Gadgets OFF");
                selectTab(3);
            });

            addSection("BATMOBILE INFINITE BOOST & INSTANT SPECIAL");
            addRow(oo, ovs, cmBatmobile ? 1 : 0, v -> {
                cmBatmobile = (v == 1);
                runUe3Cmd(cmBatmobile ? "set BmGame.RVehicleBatmobileBase InfiniteBoost true | set BmGame.RVehicleBatmobileBase CheatBatmobilePower 1" : "set BmGame.RVehicleBatmobileBase InfiniteBoost false | set BmGame.RVehicleBatmobileBase CheatBatmobilePower 0", "Batmobile Boost " + (cmBatmobile ? "ON" : "OFF"));
                selectTab(3);
            });

            addSection("CLEAN COMBAT (HIDE STRIKE TRAILS & IMPACT VFX)");
            addRow(oo, ovs, cmCleanVfx ? 1 : 0, v -> {
                cmCleanVfx = (v == 1);
                runUe3Cmd(cmCleanVfx ? "set BmGame.RPersistentDebugData Debug_Combat_DisableStrikeTrails true | set BmGame.RPersistentDebugData Debug_Combat_DisableImpactVFX 1" : "set BmGame.RPersistentDebugData Debug_Combat_DisableStrikeTrails false | set BmGame.RPersistentDebugData Debug_Combat_DisableImpactVFX 0", "Clean Combat VFX " + (cmCleanVfx ? "ON" : "OFF"));
                selectTab(3);
            });

            addSection("CLOSER WALK CAMERA (CINEMATIC OFFSET)");
            addRow(oo, ovs, cmWalkCam ? 1 : 0, v -> {
                cmWalkCam = (v == 1);
                if (cmWalkCam) runUe3Cmd("set R3rdPersonCamera WalkCamConfig (StateFreeCameraSitOffsetMin=(X=0.000000,Y=0.000000,Z=0.000000),StateFreeCameraSitOffsetMax=(X=0.000000,Y=0.000000,Z=0.000000),StateFreeCameraPullOffset=(X=-18.000000,Y=0.000000,Z=0.000000),CameraPivotOffset=(X=0.000000,Y=0.000000,Z=37.000000),ZoomedOffset=(X=0.000000,Y=0.000000,Z=100.000000),maxPitch=10500.000000,MinPitch=-16200.000000,MinFreeCameraDistance=250.000000,MaxFreeCameraDistance=300.000000)", "Closer Walk Cam ON");
                else runUe3Cmd("FOV 0", "Camera Reset");
                selectTab(3);
            });

            addSection("GAME SPEED (SLOMO)");
            addRow(new String[]{"0.25x", "0.5x", "1.0x", "1.5x"}, new int[]{0,1,2,3}, cmSpeedIdx, v -> {
                cmSpeedIdx = v;
                String spd = (v == 0) ? "0.25" : (v == 1) ? "0.5" : (v == 2) ? "1.0" : "1.5";
                runUe3Cmd("Slomo " + spd, "Game Speed " + spd + "x");
                selectTab(3);
            });

            addSection("ONE-TAP WORLD, STEALTH & UPGRADE ACTIONS");
            addActionBtn("Predator Jammer: Jam All Guns, Mines & Turrets", true, () ->
                runUe3Cmd("set BmGame.RAIBrain_Pred bHasDiscoveredJammedGun true | set BmGame.RBMWeapon bWeaponDoubleJammed 1 | set BmGame.RPredatorGunLockerBase bJammed true | set BmGame.RBMRoomAIState bVoiceSynthUseDetected 0 | set RDisruptorSniper iAntiEquipmentMaximumAmmo 999999999 | set RDisruptorSniper iAntiEquipmentRemainingAmmo 999999999 | set BmGame.RThugMineBase bHasExploded true | set BmGame.RTurretBase bDisruptionTimerPaused true | set BmGame.RSentryGunBase bBeenHitByBMBL true | set BmGame.RBMCombatManager bDisableMedicRevives true | set BmGame.RBMRoomAIState bNoDMD true | Set BmGame.RSentryGunBase bDisabled true", "Predator Jammer"));
            addActionBtn("Drone Stealth & Hack All Tanks Friendly", true, () ->
                runUe3Cmd("set BmGame.RPawnPlayer bInvisibleToDrones true | set BmGame.RVehicleNPC bDisrupted true | set BmGame.RVehicle IsHackedFriendly 1 | set BmGame.RVehicleHeavyTank bNoScanLasers true | set BmGame.RVehicleHeavyTank DisallowEngageTarget true", "Drones Hacked Friendly"));
            addActionBtn("Toggle Ghost / NoClip (Fly Through Walls)", false, () -> runUe3Cmd("ToggleGhost", "Toggle Ghost"));
            addActionBtn("Teleport to Camera Crosshair", false, () -> runUe3Cmd("Teleport", "Teleport"));
            addActionBtn("Toggle HUD Visibility", false, () -> runUe3Cmd("ToggleHUD", "Toggle HUD"));
            addActionBtn("Toggle Free Debug Camera", false, () -> runUe3Cmd("ToggleDebugCamera true", "Free Camera"));
            addActionBtn("Add +999 WayneTech Upgrade Points", true, () -> runUe3Cmd("Set RPersistentShared UpgradePointsAvailable 999", "+999 Upgrade Points"));
            addActionBtn("Reveal All Riddler & Map Icons", false, () -> runUe3Cmd("set BmGame.RPersistentDebugData Debug_ShowAllMapIcons true", "Show All Map Icons"));
            addActionBtn("Suppress Level-Up Banner", false, () -> runUe3Cmd("set BmGame.RHudModuleTargets LevelUpSuppressed true", "Suppress Level-Up"));
            addActionBtn("Unlock All Gadgets", false, () -> runUe3Cmd("DebugGiveAllGadgets", "Give All Gadgets"));
            addActionBtn("Destroy Nearby Enemies & Tanks", false, () -> runUe3Cmd("DebugKillAllEnemies | KillVehicles", "Kill Nearby Enemies"));
            addActionBtn("Gotham Hurricane StormFX (Max Rain & Wind)", false, () ->
                runUe3Cmd("set Engine.RRainComponent bHidden false | set Engine.RainMapComponent bHidden 0 | set engine.RRainComponent ParticleCount 222222 | set Engine.RRainComponent RockRainVolumeSettings.VolumeWind 999999 | set Engine.RRainComponent RockRainSettings.Density 999999 | set Engine.SkeletalMesh ClothWindStrengthScale 999999 | set Engine.SpeedTree WindStrength 999999 | set RGameInfo RWindState.WindVelocity 999999 | set RCapeComponent CapeParam_WindStrength 999999 | set Engine.RRainComponent CameraCullingDistance 99999", "Hurricane StormFX"));
            addActionBtn("Clear Gotham Sky (Kill All Rain & Snow)", false, () -> {
                fxRain = 0; saveEngineCfg();
                runUe3Cmd("set Engine.RRainComponent bHidden true | set Engine.RRainComponent ParticleCount 0 | set Engine.RRainComponent CameraCullingDistance 1 | set Engine.RRainComponent RockRainSettings.Density 0 | set Engine.RainMapComponent bHidden 1 | set SnowMapComponent bHidden true", "Clear Gotham Sky");
            });

            addSection("LIVE UE3 CONSOLE COMMAND");
            android.widget.EditText et = new android.widget.EditText(act);
            et.setHint("e.g. FOV 105  or  set Engine.RainMapComponent bHidden 1");
            et.setHintTextColor(0xFF64748B);
            et.setTextColor(0xFFE2E8F0);
            et.setTextSize(11);
            et.setSingleLine(true); contentArea.setFocusable(true); contentArea.setFocusableInTouchMode(true);
            GradientDrawable ebg = new GradientDrawable();
            ebg.setColor(0xFF0A1424);
            ebg.setStroke(dp(1), 0x6638BDF8);
            ebg.setCornerRadius(dp(8));
            et.setBackground(ebg);
            et.setPadding(dp(10), dp(8), dp(10), dp(8));
            LinearLayout.LayoutParams elp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            elp.topMargin = dp(4);
            contentArea.addView(et, elp);

            TextView bRun = makeChip("RUN CONSOLE COMMAND", true, v -> {
                String cmd = et.getText().toString().trim();
                if (!cmd.isEmpty()) {
                    runUe3Cmd(cmd, cmd);
                    selectTab(3);
                }
            });
            LinearLayout.LayoutParams rlp2 = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            rlp2.topMargin = dp(6);
            contentArea.addView(bRun, rlp2);
        }

        void buildControlsTab() {
            addTitle("CONTROLS & OVERLAY", "Touch Layout, Opacity & Custom Keys");
            addSection("TOUCH OVERLAY");
            TextView bEdit = makeChip("Edit Touch Layout (Drag / Resize / Add Key)", true, v -> {
                close(); ov.editMode = true; ov.showControls = true; ov.selected = null; ov.invalidate();
            });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            lp.bottomMargin = dp(8);
            contentArea.addView(bEdit, lp);

            TextView bToggle = makeChip(ov.showControls ? "Hide Touch Controls" : "Show Touch Controls", false, v -> {
                ov.showControls = !ov.showControls; ov.invalidate(); selectTab(2);
            });
            contentArea.addView(bToggle, lp);

            addSection("OVERLAY OPACITY");
            addSlider("Touch Opacity", 0.15f, 1.00f, touchAlpha, v -> { touchAlpha = v; ov.setAlpha(v); });

            addSection("MAINTENANCE");
            TextView bReset = makeChip("Reset Touch Layout to Default", false, v -> {
                act.getSharedPreferences(OverlayView.PREFS, Context.MODE_PRIVATE).edit().clear().apply();
                ov.invalidate();
                close();
            });
            contentArea.addView(bReset, lp);
        }

        void buildPowerTab() {
            addTitle("SYSTEM & POWER", "Pause, Restart & Safe Exit");
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            lp.bottomMargin = dp(10);

            TextView bPause = makeChip("Pause / Resume Game (ESC)", true, v -> {
                close();
                try {
                    ArkhamActivity.nativeSendKey(41, true);
                    postDelayed(() -> ArkhamActivity.nativeSendKey(41, false), 70);
                } catch (Throwable ignored) {}
            });
            contentArea.addView(bPause, lp);

            TextView bRestart = makeChip("Restart Game Session", false, v -> {
                new android.app.AlertDialog.Builder(act)
                    .setTitle("Restart Arkham Knight?")
                    .setMessage("Unsaved progress will be lost.")
                    .setPositiveButton("Restart", (d, w) -> {
                        android.content.Intent i = act.getIntent();
                        act.finish();
                        act.startActivity(i);
                        System.exit(0);
                    })
                    .setNegativeButton("Cancel", null).show();
            });
            contentArea.addView(bRestart, lp);

            TextView bExit = makeChip("Exit to Launcher", false, v -> {
                new android.app.AlertDialog.Builder(act)
                    .setTitle("Exit to Launcher?")
                    .setMessage("Return to Batcomputer Launcher? Unsaved progress will be lost.")
                    .setPositiveButton("Exit", (d, w) -> { act.finish(); System.exit(0); })
                    .setNegativeButton("Cancel", null).show();
            });
            contentArea.addView(bExit, lp);

            TextView tip = new TextView(act);
            tip.setText("Tip: System Back-Swipe now safely toggles this sidebar instead of closing the game!");
            tip.setTextColor(0xFF7DD3FC);
            tip.setTextSize(10);
            contentArea.addView(tip);
        }

        void loadFx() {
            upscaler = fxPrefs.getInt("upscaler", 0);
            zerofg = fxPrefs.getInt("zerofg", 0);
            aaMode = fxPrefs.getInt("aaMode", 0);
            toneFx = fxPrefs.getInt("toneFx", 0);
            backend = fxPrefs.getInt("backend", 0);
            fgEngine = fxPrefs.getInt("fgEngine", 0);
            brightness = fxPrefs.getFloat("brightness", 0f);
            contrast = fxPrefs.getFloat("contrast", 1f);
            saturation = fxPrefs.getFloat("saturation", 1f);
            gamma = fxPrefs.getFloat("gamma", 1f);
            vibrance = fxPrefs.getFloat("vibrance", 0f);
            colorTemp = fxPrefs.getFloat("colorTemp", 0f);
            shadowLift = fxPrefs.getFloat("shadowLift", 0f);
            sharpness = fxPrefs.getFloat("sharpness", 0f);
            fakeHdr = fxPrefs.getFloat("fakeHdr", 0f);
            upSharpness = fxPrefs.getFloat("upSharpness", 0.50f);
            reflexMode = fxPrefs.getInt("reflexMode", 0);
            reflexExtra = fxPrefs.getInt("reflexExtra", 0);
            reflexEdge = fxPrefs.getInt("reflexEdge", 0);
            reflexInvertY = fxPrefs.getInt("reflexInvertY", 0);
            reflexStrength = fxPrefs.getFloat("reflexStrength", 1.00f);
            reflexDrawAhead = fxPrefs.getFloat("reflexDrawAhead", 0.55f);
            reflexShield = fxPrefs.getFloat("reflexShield", 0.45f);
            syncShm();
        }

        void saveFx() {
            fxPrefs.edit()
                .putInt("upscaler", upscaler).putInt("zerofg", zerofg)
                .putInt("aaMode", aaMode).putInt("toneFx", toneFx)
                .putInt("backend", backend).putInt("fgEngine", fgEngine)
                .putFloat("brightness", brightness).putFloat("contrast", contrast)
                .putFloat("saturation", saturation).putFloat("gamma", gamma)
                .putFloat("vibrance", vibrance).putFloat("colorTemp", colorTemp)
                .putFloat("shadowLift", shadowLift).putFloat("sharpness", sharpness)
                .putFloat("fakeHdr", fakeHdr).putFloat("upSharpness", upSharpness)
                .putInt("reflexMode", reflexMode).putInt("reflexExtra", reflexExtra)
                .putInt("reflexEdge", reflexEdge).putInt("reflexInvertY", reflexInvertY)
                .putFloat("reflexStrength", reflexStrength).putFloat("reflexDrawAhead", reflexDrawAhead)
                .putFloat("reflexShield", reflexShield).apply();
        }

        void writeCfg() {
            try {
                java.io.File f = new java.io.File(act.getFilesDir(), "arkham_postfx.cfg");
                java.io.FileWriter fw = new java.io.FileWriter(f, false);
                fw.write(String.format(java.util.Locale.US,
                    "%d %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %d %d %d %d %.4f %d %d %.4f %.4f %.4f %d %d",
                    upscaler, zerofg, brightness, contrast, saturation, gamma,
                    vibrance, colorTemp, shadowLift, sharpness, fakeHdr,
                    aaMode, toneFx, backend, fgEngine, upSharpness,
                    reflexMode, reflexExtra, reflexStrength, reflexDrawAhead, reflexShield, reflexEdge, reflexInvertY));
                syncShm();
                fw.close();
            } catch (Exception ignored) {}
        }
    }

}
