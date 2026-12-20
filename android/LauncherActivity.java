package com.arkhamrecomp.android;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.LayerDrawable;
import android.graphics.drawable.Drawable;
import android.net.Uri;
import android.provider.DocumentsContract;
import java.io.FileOutputStream;
import java.io.InputStream;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.text.InputType;
import android.util.DisplayMetrics;
import android.view.Gravity;
import android.view.View;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;
import org.json.JSONObject;
import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

public class LauncherActivity extends Activity {
    private static final int REQ_PICK_DRIVER = 1001;
    private static final int REQ_PICK_GAME_DIR = 1002;
    private static final int REQ_PICK_BG = 1003;
    private static final String KEY_GAME_DIR = "selected_game_dir";
    private static final String DEFAULT_GAME_DIR = "/storage/emulated/0/Download/1DM/Compressed/Batman-AK-SteamRIP.com/game";
    private static final String BG_PATH = "/storage/emulated/0/Download/ArkhamKnightRecomp/bg.jpg";
    private TextView gameDirStatus;
    private ScrollView mainScroll;
    private static final String PREFS = "arkham_launcher";
    private static final String KEY_DRIVER = "selected_driver_id";
    private static final String KEY_RES = "selected_res_idx";
    private static final String KEY_FPS = "selected_fps_idx";
    private static final String KEY_ENV = "custom_env_vars";

    private static class DriverItem {
        String id, label, dir, libName;
        DriverItem(String id, String label, String dir, String libName) {
            this.id = id; this.label = label; this.dir = dir; this.libName = libName;
        }
        @Override public String toString() { return label; }
    }

    private static class ResItem {
        String label; int w, h;
        ResItem(String label, int w, int h) { this.label = label; this.w = w; this.h = h; }
        @Override public String toString() { return label; }
    }

    private static class FpsItem {
        String label; int fps;
        FpsItem(String label, int fps) { this.label = label; this.fps = fps; }
        @Override public String toString() { return label; }
    }

    private Spinner driverSpinner, resSpinner, fpsSpinner;
    private EditText envEdit;
    private TextView statusText;
    private List<DriverItem> drivers = new ArrayList<>();
    private List<ResItem> resList = new ArrayList<>();
    private List<FpsItem> fpsList = new ArrayList<>();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        ScrollView scroll = new ScrollView(this);
        mainScroll = scroll;
        applyBatcomputerBg();

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(48, 56, 48, 64);
        scroll.addView(root);

        TextView title = new TextView(this);
        title.setText("BATMAN: ARKHAM KNIGHT RECOMP");
        title.setTextColor(Color.parseColor("#E6EDF3"));
        title.setTextSize(21);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        root.addView(title);

        TextView sub = new TextView(this);
        sub.setText("Native Android ARM64 + DXVK Vulkan Launcher");
        sub.setTextColor(Color.parseColor("#8B949E"));
        sub.setTextSize(13);
        sub.setPadding(0, 6, 0, 28);
        root.addView(sub);

        // --- GPU Driver ---
        root.addView(makeLabel("GPU Vulkan Driver (Adreno / Turnip)"));
        driverSpinner = makeSpinner();
        root.addView(driverSpinner);

        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setPadding(0, 16, 0, 8);
        root.addView(row);

        Button importBtn = makeButton("+ Import Turnip (.zip)", "#238636");
        LinearLayout.LayoutParams lp1 = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        lp1.setMargins(0, 0, 12, 0);
        importBtn.setLayoutParams(lp1);
        importBtn.setOnClickListener(v -> pickDriverZip());
        row.addView(importBtn);

        Button delBtn = makeButton("Remove", "#DA3633");
        delBtn.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 0.5f));
        delBtn.setOnClickListener(v -> removeSelectedDriver());
        row.addView(delBtn);

        statusText = new TextView(this);
        statusText.setTextColor(Color.parseColor("#8B949E"));
        statusText.setTextSize(12);
        statusText.setPadding(0, 6, 0, 20);
        root.addView(statusText);

        // --- Virtual Resolution ---
        root.addView(makeLabel("Virtual Resolution (No .ini edit)"));
        buildResList();
        resSpinner = makeSpinner();
        ArrayAdapter<ResItem> resAd = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, resList);
        resAd.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        resSpinner.setAdapter(resAd);
        int savedRes = getSharedPreferences(PREFS, MODE_PRIVATE).getInt(KEY_RES, 4); // default 540p
        if (savedRes >= 0 && savedRes < resList.size()) resSpinner.setSelection(savedRes);
        styleSpinner(resSpinner, KEY_RES);
        root.addView(resSpinner);

        // --- Game Folder Picker & Custom Wallpaper ---
        root.addView(makeLabel("STORAGE // GAME DIRECTORY"));
        gameDirStatus = new TextView(this);
        gameDirStatus.setTextSize(12);
        gameDirStatus.setPadding(24, 18, 24, 18);
        gameDirStatus.setBackground(makeMetallicBox(0xCC0A1018, 0xFF1E3246, 10));
        root.addView(gameDirStatus);
        updateGameDirLabel();

        Button pickDirBtn = makeButton("CHOOSE GAME FOLDER", "#1F6FEB");
        pickDirBtn.setOnClickListener(v -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            startActivityForResult(i, REQ_PICK_GAME_DIR);
        });
        root.addView(pickDirBtn);

        Button pickBgBtn = makeButton("SET BATMAN WALLPAPER", "#1F6FEB");
        pickBgBtn.setOnClickListener(v -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("image/*");
            startActivityForResult(i, REQ_PICK_BG);
        });
        root.addView(pickBgBtn);

        // --- FPS Cap ---
        root.addView(makeLabel("FPS Limit (DXVK_FRAME_RATE)"));
        int[] caps = {0, 20, 30, 40, 45, 60, 90, 120, 240};
        for (int c : caps) fpsList.add(new FpsItem(c == 0 ? "Unlimited" : c + " FPS", c));
        fpsSpinner = makeSpinner();
        ArrayAdapter<FpsItem> fpsAd = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, fpsList);
        fpsAd.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        fpsSpinner.setAdapter(fpsAd);
        int savedFps = getSharedPreferences(PREFS, MODE_PRIVATE).getInt(KEY_FPS, 0);
        if (savedFps >= 0 && savedFps < fpsList.size()) fpsSpinner.setSelection(savedFps);
        styleSpinner(fpsSpinner, KEY_FPS);
        root.addView(fpsSpinner);

        // --- Custom Env Vars ---
        root.addView(makeLabel("Custom Env Variables (DXVK / Turnip, KEY=VALUE)"));
        envEdit = new EditText(this);
        envEdit.setBackground(makeMetallicBox(0xCC0C121B, 0xFF23384D, 10));
        envEdit.setTextColor(Color.parseColor("#E6EDF3"));
        envEdit.setHintTextColor(Color.parseColor("#484F58"));
        envEdit.setHint("KEY=VALUE (one per line), e.g. TU_DEBUG=noconform");
        envEdit.setTextSize(13);
        envEdit.setTypeface(Typeface.MONOSPACE);
        envEdit.setMinLines(3);
        envEdit.setGravity(Gravity.TOP | Gravity.START);
        envEdit.setPadding(20, 18, 20, 18);
        envEdit.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        envEdit.setText(getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_ENV, ""));
        LinearLayout.LayoutParams envLp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        envLp.setMargins(0, 0, 0, 28);
        envEdit.setLayoutParams(envLp);
        root.addView(envEdit);

        Button launchBtn = makeButton("LAUNCH GAME", "#1F6FEB");
        launchBtn.setTextSize(17);
        launchBtn.setPadding(24, 34, 24, 34);
        launchBtn.setOnClickListener(v -> launchGame());
        root.addView(launchBtn);

        setContentView(scroll);

        driverSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override
            public void onItemSelected(AdapterView<?> parent, View view, int pos, long id) {
                if (view instanceof TextView) ((TextView) view).setTextColor(Color.parseColor("#E6EDF3"));
                if (pos >= 0 && pos < drivers.size()) {
                    DriverItem d = drivers.get(pos);
                    getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_DRIVER, d.id).apply();
                    statusText.setText(d.dir == null ? "Active: System Default libvulkan.so" : "Active: " + d.label + " (" + d.libName + ")");
                }
            }
            @Override public void onNothingSelected(AdapterView<?> parent) {}
        });

        refreshDrivers();
        checkStoragePermission();
    }

    private void buildResList() {
        DisplayMetrics dm = new DisplayMetrics();
        getWindowManager().getDefaultDisplay().getRealMetrics(dm);
        int natW = Math.max(dm.widthPixels, dm.heightPixels);
        int natH = Math.min(dm.widthPixels, dm.heightPixels);
        if (natW < 640 || natH < 360) { natW = 2400; natH = 1080; }
        double aspect = (double) natW / (double) natH;

        int[] heights = {240, 272, 360, 480, 540, 600, 720, 900, 1080};
        for (int h : heights) {
            int ah = ((h + 8) / 16) * 16;
            int aw = (((int) Math.round(ah * aspect) + 8) / 16) * 16;
            resList.add(new ResItem(h + "p  (" + aw + "x" + ah + ")", aw, ah));
        }
        resList.add(new ResItem("Native  (" + natW + "x" + natH + ")", natW, natH));
        int[] hi = {1440, 2160};
        for (int h : hi) {
            int aw = (((int) Math.round(h * aspect) + 8) / 16) * 16;
            String tag = h == 2160 ? "4K (2160p)" : "1440p";
            resList.add(new ResItem(tag + "  (" + aw + "x" + h + ")", aw, h));
        }
    }

    private TextView makeLabel(String txt) {
        TextView tv = new TextView(this);
        tv.setText(txt);
        tv.setTextColor(Color.parseColor("#C9D1D9"));
        tv.setTextSize(14);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setPadding(0, 12, 0, 10);
        return tv;
    }

    private Spinner makeSpinner() {
        Spinner sp = new Spinner(this);
        sp.setBackground(makeMetallicBox(0xCC0C121B, 0xFF23384D, 10));
        sp.setPadding(16, 16, 16, 16);
        return sp;
    }

    private void styleSpinner(Spinner sp, final String prefKey) {
        sp.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                if (v instanceof TextView) ((TextView) v).setTextColor(Color.parseColor("#E6EDF3"));
                getSharedPreferences(PREFS, MODE_PRIVATE).edit().putInt(prefKey, pos).apply();
            }
            @Override public void onNothingSelected(AdapterView<?> p) {}
        });
    }

    private Button makeButton(String text, String hexColor) {
        Button b = new Button(this);
        b.setText(text);
        b.setTextColor(Color.WHITE);
        int fill = Color.parseColor(hexColor);
        int border = 0xFF38BDF8;
        if (hexColor.equalsIgnoreCase("#238636")) { fill = 0xE60B2938; border = 0xFF38BDF8; }
        else if (hexColor.equalsIgnoreCase("#1F6FEB")) { fill = 0xCC111926; border = 0xFF38BDF8; }
        else if (hexColor.equalsIgnoreCase("#DA3633")) { fill = 0xCC241218; border = 0xFFEF4444; }
        b.setBackground(makeMetallicBox(fill, border, 10));
        b.setGravity(Gravity.CENTER);
        b.setAllCaps(false);
        return b;
    }

    private boolean checkStoragePermission() {
        if (Build.VERSION.SDK_INT >= 30 && !Environment.isExternalStorageManager()) {
            Toast.makeText(this, "Please grant All Files Access for BatmanAK game files", Toast.LENGTH_LONG).show();
            Intent intent = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
            intent.setData(Uri.parse("package:" + getPackageName()));
            startActivity(intent);
            return false;
        }
        return true;
    }

    private File getDriversRoot() {
        File dir = new File(getFilesDir(), "drivers");
        if (!dir.exists()) dir.mkdirs();
        return dir;
    }

    private void refreshDrivers() {
        drivers.clear();
        drivers.add(new DriverItem("system", "System Default (Qualcomm / Stock)", null, null));
        File[] subdirs = getDriversRoot().listFiles();
        if (subdirs != null) {
            for (File d : subdirs) {
                if (!d.isDirectory()) continue;
                String name = d.getName(), libName = null;
                File meta = new File(d, "meta.json");
                if (meta.exists()) {
                    try {
                        JSONObject j = new JSONObject(readText(meta));
                        if (j.has("name")) name = j.getString("name");
                        if (j.has("libraryName")) libName = j.getString("libraryName");
                    } catch (Exception ignored) {}
                }
                if (libName == null) {
                    File[] files = d.listFiles();
                    if (files != null) for (File f : files) if (f.getName().endsWith(".so")) { libName = f.getName(); break; }
                }
                if (libName != null) drivers.add(new DriverItem(d.getName(), name, d.getAbsolutePath() + "/", libName));
            }
        }
        ArrayAdapter<DriverItem> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, drivers);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        driverSpinner.setAdapter(adapter);
        String saved = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_DRIVER, "system");
        for (int i = 0; i < drivers.size(); i++) if (drivers.get(i).id.equals(saved)) { driverSpinner.setSelection(i); break; }
    }

    private void pickDriverZip() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        startActivityForResult(intent, REQ_PICK_DRIVER);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_GAME_DIR && resultCode == RESULT_OK && data != null && data.getData() != null) {
            String p = treeUriToPath(data.getData());
            if (p != null && !p.isEmpty()) {
                getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_GAME_DIR, p).apply();
                updateGameDirLabel();
            }
            return;
        }
        if (requestCode == REQ_PICK_BG && resultCode == RESULT_OK && data != null && data.getData() != null) {
            try {
                java.io.File out = new java.io.File(BG_PATH);
                if (out.getParentFile() != null) out.getParentFile().mkdirs();
                try (InputStream in = getContentResolver().openInputStream(data.getData());
                     FileOutputStream fos = new FileOutputStream(out)) {
                    byte[] buf = new byte[16384]; int n;
                    while ((n = in.read(buf)) > 0) fos.write(buf, 0, n);
                }
                applyBatcomputerBg();
            } catch (Exception ignored) {}
            return;
        }
        if (requestCode == REQ_PICK_DRIVER && resultCode == RESULT_OK && data != null && data.getData() != null) {
            importDriverZip(data.getData());
        }
    }

    private void importDriverZip(Uri uri) {
        String id = "drv_" + System.currentTimeMillis();
        File targetDir = new File(getDriversRoot(), id);
        targetDir.mkdirs();
        boolean foundSo = false;
        try (InputStream is = getContentResolver().openInputStream(uri);
             ZipInputStream zis = new ZipInputStream(new BufferedInputStream(is))) {
            ZipEntry entry; byte[] buf = new byte[16384];
            while ((entry = zis.getNextEntry()) != null) {
                if (entry.isDirectory()) continue;
                String baseName = new File(entry.getName()).getName();
                if (baseName.isEmpty()) continue;
                File out = new File(targetDir, baseName);
                try (FileOutputStream fos = new FileOutputStream(out)) {
                    int n; while ((n = zis.read(buf)) > 0) fos.write(buf, 0, n);
                }
                if (baseName.endsWith(".so")) { out.setReadable(true, false); out.setExecutable(true, false); foundSo = true; }
            }
        } catch (Exception e) {
            deleteRecursive(targetDir);
            Toast.makeText(this, "Import failed: " + e.getMessage(), Toast.LENGTH_LONG).show();
            return;
        }
        if (!foundSo) {
            deleteRecursive(targetDir);
            Toast.makeText(this, "No .so driver found inside zip!", Toast.LENGTH_LONG).show();
            return;
        }
        getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_DRIVER, id).apply();
        refreshDrivers();
        Toast.makeText(this, "Turnip driver imported!", Toast.LENGTH_SHORT).show();
    }

    private void removeSelectedDriver() {
        int pos = driverSpinner.getSelectedItemPosition();
        if (pos <= 0 || pos >= drivers.size()) { Toast.makeText(this, "Cannot remove System Default", Toast.LENGTH_SHORT).show(); return; }
        DriverItem d = drivers.get(pos);
        deleteRecursive(new File(getDriversRoot(), d.id));
        getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_DRIVER, "system").apply();
        refreshDrivers();
        Toast.makeText(this, "Removed " + d.label, Toast.LENGTH_SHORT).show();
    }

    private void launchGame() {
        if (!checkStoragePermission()) return;
        String envTxt = envEdit.getText().toString();
        getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_ENV, envTxt).apply();

        int pos = driverSpinner.getSelectedItemPosition();
        DriverItem d = (pos >= 0 && pos < drivers.size()) ? drivers.get(pos) : drivers.get(0);
        int rPos = resSpinner.getSelectedItemPosition();
        ResItem r = (rPos >= 0 && rPos < resList.size()) ? resList.get(rPos) : resList.get(4);
        int fPos = fpsSpinner.getSelectedItemPosition();
        FpsItem f = (fPos >= 0 && fPos < fpsList.size()) ? fpsList.get(fPos) : fpsList.get(0);

        Intent intent = new Intent(this, ArkhamActivity.class);
        intent.putExtra("game_dir", getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_GAME_DIR, DEFAULT_GAME_DIR));
        if (d.dir != null && d.libName != null) {
            intent.putExtra("driver_dir", d.dir);
            intent.putExtra("driver_name", d.libName);
        }
        intent.putExtra("res_w", r.w);
        intent.putExtra("res_h", r.h);
        intent.putExtra("fps_cap", f.fps);
        intent.putExtra("custom_env", envTxt);
        startActivity(intent);
    }

    private static String readText(File f) throws Exception {
        ByteArrayOutputStream bos = new ByteArrayOutputStream();
        try (FileInputStream fis = new FileInputStream(f)) {
            byte[] buf = new byte[4096]; int n;
            while ((n = fis.read(buf)) > 0) bos.write(buf, 0, n);
        }
        return bos.toString("UTF-8");
    }

    private static void deleteRecursive(File f) {
        if (f == null || !f.exists()) return;
        if (f.isDirectory()) { File[] c = f.listFiles(); if (c != null) for (File x : c) deleteRecursive(x); }
        f.delete();
    }

    private GradientDrawable makeMetallicBox(int fillArgb, int strokeArgb, int radiusDp) {
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(fillArgb);
        gd.setCornerRadius(radiusDp * getResources().getDisplayMetrics().density);
        gd.setStroke((int) Math.max(1, getResources().getDisplayMetrics().density), strokeArgb);
        return gd;
    }

    private void applyBatcomputerBg() {
        if (mainScroll == null) return;
        java.io.File f = new java.io.File(BG_PATH);
        if (f.exists()) {
            try {
                Bitmap bmp = BitmapFactory.decodeFile(f.getAbsolutePath());
                if (bmp != null) {
                    BitmapDrawable bd = new BitmapDrawable(getResources(), bmp);
                    GradientDrawable scrim = new GradientDrawable(
                        GradientDrawable.Orientation.TOP_BOTTOM,
                        new int[]{0xC805080E, 0xE6060A12}
                    );
                    mainScroll.setBackground(new LayerDrawable(new Drawable[]{bd, scrim}));
                    return;
                }
            } catch (Exception ignored) {}
        }
        GradientDrawable grad = new GradientDrawable(
            GradientDrawable.Orientation.TOP_BOTTOM,
            new int[]{0xFF060A12, 0xFF0B1320, 0xFF05080E}
        );
        mainScroll.setBackground(grad);
    }

    private void updateGameDirLabel() {
        if (gameDirStatus == null) return;
        String dir = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_GAME_DIR, DEFAULT_GAME_DIR);
        boolean ok = new java.io.File(dir, "Binaries/Win64/BatmanAK.exe").exists();
        gameDirStatus.setText((ok ? "FOUND: " : "MISSING BatmanAK.exe: ") + dir);
        gameDirStatus.setTextColor(ok ? 0xFF38BDF8 : 0xFFF59E0B);
    }

    private String treeUriToPath(Uri uri) {
        try {
            String docId = DocumentsContract.getTreeDocumentId(uri);
            int colon = docId.indexOf(':');
            String vol = colon >= 0 ? docId.substring(0, colon) : docId;
            String rel = colon >= 0 ? docId.substring(colon + 1) : "";
            if ("primary".equalsIgnoreCase(vol)) {
                return rel.isEmpty() ? "/storage/emulated/0" : "/storage/emulated/0/" + rel;
            }
            return rel.isEmpty() ? "/storage/" + vol : "/storage/" + vol + "/" + rel;
        } catch (Exception e) {
            return null;
        }
    }
}
