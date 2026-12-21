package com.arkhamrecomp.android;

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

    private OverlayView overlay;
    private BatSidebar sidebar;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        try {
            String hookDir = getApplicationInfo().nativeLibraryDir + "/";
            Os.setenv("ARKHAM_VK_HOOK_DIR", hookDir, true);
            Os.setenv("FD_DEV_FEATURES", "enable_tp_ubwc_flag_hint=1", true);
            Os.unsetenv("DXVK_HUD"); // Replaced by our native Perf HUD
            Os.setenv("ARKHAM_POSTFX_CFG", new java.io.File(getFilesDir(), "arkham_postfx.cfg").getAbsolutePath(), true);
            String cacheDir = getCacheDir().getAbsolutePath();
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
            Os.setenv("DXVK_CONFIG", "dxvk.tilerMode=True;d3d11.relaxedGraphicsBarriers=True;dxvk.enableMemoryDefrag=False;d3d11.maxFrameLatency=1;dxvk.numCompilerThreads=2", true);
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
            final int akW = getIntent() != null ? getIntent().getIntExtra("res_w", 0) : 0;
            final int akH = getIntent() != null ? getIntent().getIntExtra("res_h", 0) : 0;
            if (akW > 0 && akH > 0) {
                mSurface.post(() -> {
                    try {
                        android.util.DisplayMetrics dm = new android.util.DisplayMetrics();
                        getWindowManager().getDefaultDisplay().getRealMetrics(dm);
                        int sw = Math.max(dm.widthPixels, dm.heightPixels);
                        int sh = Math.min(dm.widthPixels, dm.heightPixels);
                        float akTargetAspect = (float) akW / (float) akH;
                        float scrAspect = (float) sw / (float) sh;
                        if (Math.abs(akTargetAspect - scrAspect) > 0.04f) {
                            int fitW, fitH;
                            if (akTargetAspect < scrAspect) {
                                fitH = sh;
                                fitW = Math.round(sh * akTargetAspect);
                            } else {
                                fitW = sw;
                                fitH = Math.round(sw / akTargetAspect);
                            }
                            if (mSurface.getParent() instanceof android.view.View) {
                                ((android.view.View) mSurface.getParent()).setBackgroundColor(android.graphics.Color.BLACK);
                            }
                            android.view.ViewGroup.LayoutParams lp = mSurface.getLayoutParams();
                            lp.width = fitW;
                            lp.height = fitH;
                            if (lp instanceof android.widget.RelativeLayout.LayoutParams) {
                                ((android.widget.RelativeLayout.LayoutParams) lp).addRule(android.widget.RelativeLayout.CENTER_IN_PARENT, android.widget.RelativeLayout.TRUE);
                            } else if (lp instanceof android.widget.FrameLayout.LayoutParams) {
                                ((android.widget.FrameLayout.LayoutParams) lp).gravity = android.view.Gravity.CENTER;
                            }
                            mSurface.setLayoutParams(lp);
                        }
                    } catch (Exception ignored) {}
                });
            }
        }
        overlay = new OverlayView(this);
        addContentView(overlay, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        sidebar = new BatSidebar(this, overlay);
        addContentView(sidebar, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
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
            hudLine1 = tempC > 0f ? String.format(Locale.US, "FPS: %.1f | %.1f\u00B0C", fps, tempC) : String.format(Locale.US, "FPS: %.1f", fps);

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
    static class BatSidebar extends android.widget.FrameLayout {
        static final String FX_PREFS = "arkham_postfx_prefs";
        final ArkhamActivity act;
        final OverlayView ov;
        final View scrim;
        final android.widget.LinearLayout panel;
        final int panelW;
        boolean isOpen = false;
        float edgeStartX = -1f;

        int upscaler = 0; // 0=Off, 1=SGSR 1.0, 2=FSR 1.0
        int zerofg = 0;   // 0=Off, 1=2x, 2=3x, 3=4x
        float brightness = 0f, contrast = 1f, saturation = 1f, gamma = 1f;
        float vibrance = 0f, colorTemp = 0f, shadowLift = 0f, sharpness = 0f, fakeHdr = 0f;

        android.widget.Button bHud, bCtrl;
        android.widget.Button[] upBtns = new android.widget.Button[3];
        android.widget.Button[] fgBtns = new android.widget.Button[4];
        android.widget.SeekBar[] bars = new android.widget.SeekBar[9];
        android.widget.TextView[] vals = new android.widget.TextView[9];
        boolean updatingUI = false;

        int dp(int v) { return Math.round(v * getResources().getDisplayMetrics().density); }

        android.graphics.drawable.GradientDrawable pill(int bg, int stroke, int rad) {
            android.graphics.drawable.GradientDrawable d = new android.graphics.drawable.GradientDrawable();
            d.setColor(bg);
            d.setCornerRadius(dp(rad));
            if (stroke != 0) d.setStroke(dp(1), stroke);
            return d;
        }

        BatSidebar(ArkhamActivity a, OverlayView o) {
            super(a);
            this.act = a;
            this.ov = o;
            this.panelW = dp(310);
            loadPrefs();
            writeCfg();

            View edge = new View(a);
            edge.setOnTouchListener((v, e) -> {
                if (isOpen) return false;
                if (e.getActionMasked() == MotionEvent.ACTION_DOWN) {
                    edgeStartX = e.getRawX();
                    return true;
                } else if (e.getActionMasked() == MotionEvent.ACTION_MOVE && edgeStartX >= 0f) {
                    if (e.getRawX() - edgeStartX > dp(42)) {
                        edgeStartX = -1f;
                        open();
                        return true;
                    }
                } else if (e.getActionMasked() == MotionEvent.ACTION_UP || e.getActionMasked() == MotionEvent.ACTION_CANCEL) {
                    edgeStartX = -1f;
                }
                return false;
            });
            addView(edge, new LayoutParams(dp(22), LayoutParams.MATCH_PARENT, android.view.Gravity.START));

            scrim = new View(a);
            scrim.setBackgroundColor(Color.argb(145, 2, 6, 14));
            scrim.setVisibility(GONE);
            scrim.setOnClickListener(v -> close());
            addView(scrim, new LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT));

            panel = new android.widget.LinearLayout(a);
            panel.setOrientation(android.widget.LinearLayout.VERTICAL);
            panel.setBackground(pill(Color.argb(238, 7, 12, 22), Color.argb(170, 56, 189, 248), 0));
            panel.setPadding(dp(14), dp(14), dp(14), dp(14));
            panel.setTranslationX(-panelW);
            panel.setVisibility(GONE);

            android.widget.LinearLayout hdr = new android.widget.LinearLayout(a);
            hdr.setGravity(android.view.Gravity.CENTER_VERTICAL);
            android.widget.TextView title = new android.widget.TextView(a);
            title.setText("BATCOMPUTER // LIVE FX");
            title.setTextColor(Color.rgb(56, 189, 248));
            title.setTextSize(14f);
            title.setTypeface(android.graphics.Typeface.MONOSPACE, android.graphics.Typeface.BOLD);
            hdr.addView(title, new android.widget.LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f));
            android.widget.Button bClose = mkBtn("X", false);
            bClose.setOnClickListener(v -> close());
            hdr.addView(bClose, new android.widget.LinearLayout.LayoutParams(dp(38), dp(32)));
            panel.addView(hdr);

            android.widget.ScrollView sv = new android.widget.ScrollView(a);
            android.widget.LinearLayout body = new android.widget.LinearLayout(a);
            body.setOrientation(android.widget.LinearLayout.VERTICAL);
            body.setPadding(0, dp(8), 0, dp(16));
            sv.addView(body);
            panel.addView(sv, new android.widget.LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f));

            addSection(body, "OVERLAY & HUD");
            android.widget.LinearLayout r1 = mkRow();
            bHud = mkBtn("HUD: ON", true);
            bHud.setOnClickListener(v -> { ov.showHud = !ov.showHud; ov.invalidate(); syncToggles(); });
            bCtrl = mkBtn("Controls: ON", true);
            bCtrl.setOnClickListener(v -> { ov.showControls = !ov.showControls; ov.invalidate(); syncToggles(); });
            addFlex(r1, bHud); addFlex(r1, bCtrl);
            body.addView(r1);

            android.widget.Button bEdit = mkBtn("Edit Touch Layout (Add / Drag / Resize)", false);
            bEdit.setOnClickListener(v -> { close(); ov.editMode = true; ov.showControls = true; ov.selected = null; ov.invalidate(); });
            android.widget.LinearLayout.LayoutParams ep = new android.widget.LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, dp(36));
            ep.topMargin = dp(6);
            body.addView(bEdit, ep);

            addSection(body, "SPATIAL UPSCALER");
            android.widget.LinearLayout rUp = mkRow();
            String[] upNames = {"Off", "SGSR 1.0", "FSR 1.0"};
            for (int i = 0; i < 3; i++) {
                final int idx = i;
                upBtns[i] = mkBtn(upNames[i], upscaler == i);
                upBtns[i].setOnClickListener(v -> { upscaler = idx; saveAndSync(); });
                addFlex(rUp, upBtns[i]);
            }
            body.addView(rUp);

            addSection(body, "ZEROFG FRAME GENERATION");
            android.widget.LinearLayout rFg = mkRow();
            String[] fgNames = {"Off", "2x", "3x", "4x"};
            for (int i = 0; i < 4; i++) {
                final int idx = i;
                fgBtns[i] = mkBtn(fgNames[i], zerofg == i);
                fgBtns[i].setOnClickListener(v -> { zerofg = idx; saveAndSync(); });
                addFlex(rFg, fgBtns[i]);
            }
            body.addView(rFg);

            addSection(body, "BATMAN COLOR PRESETS");
            android.widget.LinearLayout rPr1 = mkRow();
            String[] pNames1 = {"Default", "Gotham Noir", "The Batman '22"};
            for (int i = 0; i < 3; i++) {
                final int idx = i;
                android.widget.Button pb = mkBtn(pNames1[i], false);
                pb.setOnClickListener(v -> applyPreset(idx));
                addFlex(rPr1, pb);
            }
            body.addView(rPr1);

            android.widget.LinearLayout rPr2 = mkRow();
            android.widget.LinearLayout.LayoutParams r2p = new android.widget.LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            r2p.topMargin = dp(4);
            String[] pNames2 = {"Detective Mode", "OLED Punch"};
            for (int i = 0; i < 2; i++) {
                final int idx = i + 3;
                android.widget.Button pb = mkBtn(pNames2[i], false);
                pb.setOnClickListener(v -> applyPreset(idx));
                addFlex(rPr2, pb);
            }
            body.addView(rPr2, r2p);

            addSection(body, "TV COLOR FILTERS, CAS & FAKE HDR");
            String[] sNames = {"Brightness", "Contrast", "Saturation", "Gamma", "Vibrance", "Color Temp", "Shadow Lift", "CAS Sharpness", "Fake HDR"};
            for (int i = 0; i < 9; i++) addSlider(body, i, sNames[i]);

            addView(panel, new LayoutParams(panelW, LayoutParams.MATCH_PARENT, android.view.Gravity.START));
            syncToggles();
            syncSliders();
        }

        void addSection(android.widget.LinearLayout parent, String text) {
            android.widget.TextView tv = new android.widget.TextView(act);
            tv.setText(text);
            tv.setTextColor(Color.argb(200, 125, 211, 252));
            tv.setTextSize(11f);
            tv.setTypeface(android.graphics.Typeface.MONOSPACE, android.graphics.Typeface.BOLD);
            android.widget.LinearLayout.LayoutParams lp = new android.widget.LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            lp.topMargin = dp(12); lp.bottomMargin = dp(4);
            parent.addView(tv, lp);
        }

        android.widget.LinearLayout mkRow() {
            android.widget.LinearLayout r = new android.widget.LinearLayout(act);
            r.setOrientation(android.widget.LinearLayout.HORIZONTAL);
            return r;
        }

        void addFlex(android.widget.LinearLayout row, View v) {
            android.widget.LinearLayout.LayoutParams lp = new android.widget.LinearLayout.LayoutParams(0, dp(34), 1f);
            lp.setMargins(dp(2), 0, dp(2), 0);
            row.addView(v, lp);
        }

        android.widget.Button mkBtn(String label, boolean active) {
            android.widget.Button b = new android.widget.Button(act);
            b.setText(label);
            b.setAllCaps(false);
            b.setTextSize(11f);
            b.setPadding(dp(4), 0, dp(4), 0);
            styleBtn(b, active);
            return b;
        }

        void styleBtn(android.widget.Button b, boolean active) {
            if (active) {
                b.setBackground(pill(Color.argb(180, 14, 116, 144), Color.rgb(56, 189, 248), 8));
                b.setTextColor(Color.WHITE);
            } else {
                b.setBackground(pill(Color.argb(160, 15, 23, 42), Color.argb(100, 56, 189, 248), 8));
                b.setTextColor(Color.rgb(203, 213, 225));
            }
        }

        void addSlider(android.widget.LinearLayout parent, final int idx, String name) {
            android.widget.LinearLayout r = mkRow();
            android.widget.TextView tv = new android.widget.TextView(act);
            tv.setText(name);
            tv.setTextColor(Color.rgb(226, 232, 240));
            tv.setTextSize(11f);
            r.addView(tv, new android.widget.LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f));
            vals[idx] = new android.widget.TextView(act);
            vals[idx].setTextColor(Color.rgb(56, 189, 248));
            vals[idx].setTextSize(11f);
            vals[idx].setTypeface(android.graphics.Typeface.MONOSPACE);
            r.addView(vals[idx]);
            android.widget.LinearLayout.LayoutParams rp = new android.widget.LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
            rp.topMargin = dp(4);
            parent.addView(r, rp);

            android.widget.SeekBar sb = new android.widget.SeekBar(act);
            sb.setMax(100);
            sb.getProgressDrawable().setTint(Color.rgb(56, 189, 248));
            sb.getThumb().setTint(Color.rgb(125, 211, 252));
            sb.setOnSeekBarChangeListener(new android.widget.SeekBar.OnSeekBarChangeListener() {
                public void onProgressChanged(android.widget.SeekBar s, int p, boolean user) {
                    if (updatingUI) return;
                    setFromProgress(idx, p);
                    vals[idx].setText(fmtVal(idx));
                    saveAndSync();
                }
                public void onStartTrackingTouch(android.widget.SeekBar s) {}
                public void onStopTrackingTouch(android.widget.SeekBar s) {}
            });
            bars[idx] = sb;
            parent.addView(sb, new android.widget.LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, dp(26)));
        }

        void setFromProgress(int idx, int p) {
            float t = p / 100f;
            if (idx == 0) brightness = -0.50f + t * 1.00f;
            else if (idx == 1) contrast = 0.50f + t * 1.30f;
            else if (idx == 2) saturation = t * 2.00f;
            else if (idx == 3) gamma = 0.60f + t * 1.00f;
            else if (idx == 4) vibrance = -1.00f + t * 2.00f;
            else if (idx == 5) colorTemp = -0.50f + t * 1.00f;
            else if (idx == 6) shadowLift = t * 0.50f;
            else if (idx == 7) sharpness = t * 1.00f;
            else fakeHdr = t * 1.00f;
        }

        int toProgress(int idx) {
            float t = 0.5f;
            if (idx == 0) t = (brightness + 0.50f) / 1.00f;
            else if (idx == 1) t = (contrast - 0.50f) / 1.30f;
            else if (idx == 2) t = saturation / 2.00f;
            else if (idx == 3) t = (gamma - 0.60f) / 1.00f;
            else if (idx == 4) t = (vibrance + 1.00f) / 2.00f;
            else if (idx == 5) t = (colorTemp + 0.50f) / 1.00f;
            else if (idx == 6) t = shadowLift / 0.50f;
            else if (idx == 7) t = sharpness / 1.00f;
            else t = fakeHdr / 1.00f;
            return Math.max(0, Math.min(100, Math.round(t * 100f)));
        }

        String fmtVal(int idx) {
            if (idx == 0) return String.format(java.util.Locale.US, "%+.0f", brightness * 100f);
            if (idx == 1) return String.format(java.util.Locale.US, "%.2f", contrast);
            if (idx == 2) return String.format(java.util.Locale.US, "%.2f", saturation);
            if (idx == 3) return String.format(java.util.Locale.US, "%.2f", gamma);
            if (idx == 4) return String.format(java.util.Locale.US, "%+.2f", vibrance);
            if (idx == 5) return String.format(java.util.Locale.US, "%+.0f", colorTemp * 100f);
            if (idx == 6) return String.format(java.util.Locale.US, "%.2f", shadowLift);
            if (idx == 7) return String.format(java.util.Locale.US, "%.0f%%", sharpness * 100f);
            return String.format(java.util.Locale.US, "%.0f%%", fakeHdr * 100f);
        }

        void applyPreset(int id) {
            if (id == 0) { brightness=0f; contrast=1f; saturation=1f; gamma=1f; vibrance=0f; colorTemp=0f; shadowLift=0f; sharpness=0f; fakeHdr=0f; } // Default
            else if (id == 1) { brightness=-0.03f; contrast=1.28f; saturation=0.20f; gamma=0.95f; vibrance=-0.10f; colorTemp=-0.12f; shadowLift=0.02f; sharpness=0.45f; fakeHdr=0.20f; } // Gotham Noir
            else if (id == 2) { brightness=-0.04f; contrast=1.26f; saturation=0.88f; gamma=0.90f; vibrance=0.18f; colorTemp=0.24f; shadowLift=0.02f; sharpness=0.50f; fakeHdr=0.35f; } // The Batman '22
            else if (id == 3) { brightness=0.04f; contrast=1.18f; saturation=0.95f; gamma=1.08f; vibrance=0.20f; colorTemp=-0.34f; shadowLift=0.16f; sharpness=0.70f; fakeHdr=0.15f; } // Detective Mode
            else { brightness=0.01f; contrast=1.22f; saturation=1.24f; gamma=0.96f; vibrance=0.32f; colorTemp=-0.04f; shadowLift=0.06f; sharpness=0.50f; fakeHdr=0.45f; } // OLED Punch
            syncSliders();
            saveAndSync();
        }

        void syncToggles() {
            bHud.setText("HUD: " + (ov.showHud ? "ON" : "OFF")); styleBtn(bHud, ov.showHud);
            bCtrl.setText("Controls: " + (ov.showControls ? "ON" : "OFF")); styleBtn(bCtrl, ov.showControls);
            for (int i = 0; i < 3; i++) styleBtn(upBtns[i], upscaler == i);
            for (int i = 0; i < 4; i++) styleBtn(fgBtns[i], zerofg == i);
        }

        void syncSliders() {
            updatingUI = true;
            for (int i = 0; i < 9; i++) {
                bars[i].setProgress(toProgress(i));
                vals[i].setText(fmtVal(i));
            }
            updatingUI = false;
        }

        void saveAndSync() {
            syncToggles();
            SharedPreferences.Editor e = act.getSharedPreferences(FX_PREFS, Context.MODE_PRIVATE).edit();
            e.putInt("up", upscaler).putInt("fg", zerofg)
             .putFloat("br", brightness).putFloat("co", contrast).putFloat("sa", saturation).putFloat("ga", gamma)
             .putFloat("vi", vibrance).putFloat("ct", colorTemp).putFloat("sl", shadowLift).putFloat("sh", sharpness).putFloat("hdr", fakeHdr)
             .apply();
            writeCfg();
        }

        void loadPrefs() {
            SharedPreferences sp = act.getSharedPreferences(FX_PREFS, Context.MODE_PRIVATE);
            upscaler = sp.getInt("up", 0); zerofg = sp.getInt("fg", 0);
            brightness = sp.getFloat("br", 0f); contrast = sp.getFloat("co", 1f);
            saturation = sp.getFloat("sa", 1f); gamma = sp.getFloat("ga", 1f);
            vibrance = sp.getFloat("vi", 0f); colorTemp = sp.getFloat("ct", 0f);
            shadowLift = sp.getFloat("sl", 0f); sharpness = sp.getFloat("sh", 0f);
            fakeHdr = sp.getFloat("hdr", 0f);
        }

        void writeCfg() {
            try {
                java.io.File f = new java.io.File(act.getFilesDir(), "arkham_postfx.cfg");
                String line = String.format(java.util.Locale.US, "%d %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f",
                    upscaler, zerofg, brightness, contrast, saturation, gamma, vibrance, colorTemp, shadowLift, sharpness, fakeHdr);
                java.io.FileOutputStream fos = new java.io.FileOutputStream(f);
                fos.write(line.getBytes());
                fos.close();
            } catch (Exception ignored) {}
        }

        void open() {
            if (isOpen) return;
            isOpen = true;
            syncToggles();
            scrim.setVisibility(VISIBLE);
            panel.setVisibility(VISIBLE);
            panel.animate().translationX(0f).setDuration(190).start();
        }

        void close() {
            if (!isOpen) return;
            isOpen = false;
            panel.animate().translationX(-panelW).setDuration(160).withEndAction(() -> {
                panel.setVisibility(GONE);
                scrim.setVisibility(GONE);
            }).start();
        }
    }

}
