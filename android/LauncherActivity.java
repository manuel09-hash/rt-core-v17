package com.arkhamrecomp.android;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.LayerDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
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
    private static final int REQ_PICK_MOD = 1004;
    private LinearLayout bmsdkModsList;
    private TextView bmsdkModsCountTv;

    private static final String PREFS = "arkham_launcher";
    private static final String KEY_DRIVER = "selected_driver_id";
    private static final String KEY_RES = "selected_res_idx";
    private static final String KEY_ASPECT = "selected_aspect_idx";
    private static final String KEY_FPS = "selected_fps_idx";
    private static final String KEY_TIER = "selected_tier_idx";
    private static final String KEY_ENV = "custom_env_vars";
    private static final String KEY_GAME_DIR = "selected_game_dir";

    private static final String DEFAULT_GAME_DIR = "/storage/emulated/0/Download/1DM/Compressed/Batman-AK-SteamRIP.com/game";
    private static final String BG_PATH = "/storage/emulated/0/Download/ArkhamKnightRecomp/bg.jpg";

    private static class DriverItem {
        final String id, label, dir, lib;
        DriverItem(String id, String label, String dir, String lib) {
            this.id = id; this.label = label; this.dir = dir; this.lib = lib;
        }
        @Override public String toString() { return label; }
    }

    private static class ResItem {
        final String label; final int w, h;
        ResItem(String label, int w, int h) { this.label = label; this.w = w; this.h = h; }
        @Override public String toString() { return label; }
    }

    private static class FpsItem {
        final String label; final int cap;
        FpsItem(String label, int cap) { this.label = label; this.cap = cap; }
        @Override public String toString() { return label; }
    }

    private ScrollView mainScroll;
    private Spinner driverSpinner, aspectSpinner, resSpinner, fpsSpinner, tierSpinner;
    private TextView pillExe, pillDriver, gameDirShort, envToggle;
    private EditText envEdit;
    private boolean envExpanded = false, tierDetailExpanded = false, tierUserReady = false;
    private Spinner shSpinner, lodSpinner, litSpinner, partSpinner;

    private final List<DriverItem> drivers = new ArrayList<>();
    private final List<ResItem> resList = new ArrayList<>();
    private final List<FpsItem> fpsList = new ArrayList<>();

    private int dp(int v) {
        return (int) (v * getResources().getDisplayMetrics().density);
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN, WindowManager.LayoutParams.FLAG_FULLSCREEN);

        if (Build.VERSION.SDK_INT >= 30 && !Environment.isExternalStorageManager()) {
            try {
                Intent i = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                        Uri.parse("package:" + getPackageName()));
                startActivity(i);
            } catch (Exception ignored) {}
        }

        mainScroll = new ScrollView(this);
        mainScroll.setFillViewport(true);
        applyBatcomputerBg();

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(18), dp(26), dp(18), dp(22));
        mainScroll.addView(root);

        // --- Header: Arkham Knight Recomp (White) + by ManV Project (Cyan) ---
        TextView title = new TextView(this);
        title.setText("Arkham Knight Recomp");
        title.setTextColor(Color.WHITE);
        title.setTextSize(26);
        title.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        title.setShadowLayer(8, 0, 2, 0xCC000000);
        root.addView(title);

        TextView sub = new TextView(this);
        sub.setText("by ManV Project");
        sub.setTextColor(0xFF38BDF8);
        sub.setTextSize(12);
        sub.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        sub.setPadding(0, dp(2), 0, dp(12));
        root.addView(sub);

        // --- Compact Status Pills ---
        LinearLayout pillRow = new LinearLayout(this);
        pillRow.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams pillRowLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        pillRowLp.bottomMargin = dp(14);
        root.addView(pillRow, pillRowLp);

        pillExe = makePill("EXE: CHECKING", 0xFF38BDF8);
        pillDriver = makePill("DRV: SYSTEM", 0xFF38BDF8);
        LinearLayout.LayoutParams pLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        pLp.rightMargin = dp(8);
        pillRow.addView(pillExe, pLp);
        pillRow.addView(pillDriver);

        // --- Card 1: GPU Driver ---
        LinearLayout drvCard = makeGlassCard();
        drvCard.addView(makeSectionLabel("GPU DRIVER"));
        driverSpinner = makeGlassSpinner();
        drvCard.addView(driverSpinner);

        LinearLayout drvBtns = new LinearLayout(this);
        drvBtns.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams dbLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        dbLp.topMargin = dp(8);
        drvCard.addView(drvBtns, dbLp);

        Button impBtn = makeGlassButton("+ IMPORT TURNIP ZIP", 0x3338BDF8, 0xCC38BDF8, Color.WHITE);
        impBtn.setOnClickListener(v -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("application/zip");
            startActivityForResult(i, REQ_PICK_DRIVER);
        });
        LinearLayout.LayoutParams halfL = new LinearLayout.LayoutParams(0, dp(38), 1.4f);
        halfL.rightMargin = dp(6);
        drvBtns.addView(impBtn, halfL);

        Button remBtn = makeGlassButton("REMOVE", 0x33EF4444, 0xBBEf4444, 0xFFFCA5A5);
        remBtn.setOnClickListener(v -> removeSelectedDriver());
        LinearLayout.LayoutParams halfR = new LinearLayout.LayoutParams(0, dp(38), 0.8f);
        drvBtns.addView(remBtn, halfR);
        root.addView(drvCard);

        // --- Row 2 (2-Column Grid): Resolution | FPS Limit ---
        LinearLayout grid1 = new LinearLayout(this);
        grid1.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams gLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        gLp.bottomMargin = dp(10);
        root.addView(grid1, gLp);

        LinearLayout resCard = makeGlassCardNoMargin();
        resCard.addView(makeSectionLabel("ASPECT & RESOLUTION"));
        aspectSpinner = makeGlassSpinner();
        List<String> aspectModes = new ArrayList<>();
        aspectModes.add("20:9 (Ultrawide)");
        aspectModes.add("16:9 (Standard)");
        aspectModes.add("1:1 (Square)");
        setupSpinner(aspectSpinner, aspectModes, KEY_ASPECT, 0);
        resCard.addView(aspectSpinner);

        resSpinner = makeGlassSpinner();
        LinearLayout.LayoutParams rsLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        rsLp.topMargin = dp(6);
        resCard.addView(resSpinner, rsLp);
        populateResolutions(getSharedPreferences(PREFS, MODE_PRIVATE).getInt(KEY_ASPECT, 0));
        aspectSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                getSharedPreferences(PREFS, MODE_PRIVATE).edit().putInt(KEY_ASPECT, pos).apply();
                populateResolutions(pos);
            }
            @Override public void onNothingSelected(AdapterView<?> p) {}
        });

        LinearLayout fpsCard = makeGlassCardNoMargin();
        fpsCard.addView(makeSectionLabel("FPS LIMIT"));
        int[] caps = {0, 20, 30, 40, 45, 60, 90, 120};
        for (int c : caps) fpsList.add(new FpsItem(c == 0 ? "Unlimited" : c + " FPS", c));
        fpsSpinner = makeGlassSpinner();
        setupSpinner(fpsSpinner, fpsList, KEY_FPS, 0);
        fpsCard.addView(fpsSpinner);
        TextView tierLbl = makeSectionLabel("MOBILE ENGINE TIER");
        LinearLayout.LayoutParams tlp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        tlp.topMargin = dp(10);
        fpsCard.addView(tierLbl, tlp);
        List<String> tierModes = java.util.Arrays.asList("Potato (Max FPS)", "Low (Handheld)", "Medium (Balanced)", "High (Console)", "Ultra (PC Full)");
        tierSpinner = makeGlassSpinner();
        setupSpinner(tierSpinner, tierModes, KEY_TIER, 2);
        fpsCard.addView(tierSpinner);

        LinearLayout.LayoutParams colL = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        colL.rightMargin = dp(8);
        LinearLayout.LayoutParams colR = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        grid1.addView(resCard, colL);
        grid1.addView(fpsCard, colR);

        // --- Row 3 (2-Column Grid): Game Folder | Wallpaper ---
        LinearLayout grid2 = new LinearLayout(this);
        grid2.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams g2Lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        g2Lp.bottomMargin = dp(10);
        root.addView(grid2, g2Lp);

        LinearLayout dirCard = makeGlassCardNoMargin();
        dirCard.addView(makeSectionLabel("GAME FOLDER"));
        gameDirShort = new TextView(this);
        gameDirShort.setTextSize(10);
        gameDirShort.setTextColor(0xFFBAE6FD);
        gameDirShort.setSingleLine(true);
        gameDirShort.setPadding(0, 0, 0, dp(6));
        dirCard.addView(gameDirShort);
        Button dirBtn = makeGlassButton("BROWSE FOLDER", 0x2B38BDF8, 0xAA38BDF8, Color.WHITE);
        dirBtn.setOnClickListener(v -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            startActivityForResult(i, REQ_PICK_GAME_DIR);
        });
        dirCard.addView(dirBtn, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(36)));

        LinearLayout bgCard = makeGlassCardNoMargin();
        bgCard.addView(makeSectionLabel("BACKGROUND"));
        TextView bgHint = new TextView(this);
        bgHint.setText("Custom Wallpaper");
        bgHint.setTextSize(10);
        bgHint.setTextColor(0xFFBAE6FD);
        bgHint.setPadding(0, 0, 0, dp(6));
        bgCard.addView(bgHint);
        Button bgBtn = makeGlassButton("SET WALLPAPER", 0x2B38BDF8, 0xAA38BDF8, Color.WHITE);
        bgBtn.setOnClickListener(v -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("image/*");
            startActivityForResult(i, REQ_PICK_BG);
        });
        bgCard.addView(bgBtn, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(36)));

        grid2.addView(dirCard, colL);
        grid2.addView(bgCard, colR);

        // --- Collapsible Per-Category Engine Tiers (Writes BmSystemSettings.ini Pre-Boot) ---
        LinearLayout tierDetailCard = makeGlassCard();
        TextView tdToggle = new TextView(this);
        tdToggle.setText("CUSTOMIZE ENGINE TIERS (SHADOWS / LOD / LIGHT / FX)  ▸");
        tdToggle.setTextColor(0xFF38BDF8);
        tdToggle.setTextSize(11);
        tdToggle.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        tdToggle.setPadding(0, dp(2), 0, dp(2));
        tierDetailCard.addView(tdToggle);

        LinearLayout tdBody = new LinearLayout(this);
        tdBody.setOrientation(LinearLayout.VERTICAL);
        tdBody.setVisibility(View.GONE);
        LinearLayout.LayoutParams tdbLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        tdbLp.topMargin = dp(8);

        List<String> catModes = java.util.Arrays.asList("Potato (Max FPS)", "Low", "Medium", "High", "Ultra");
        int defMaster = getSharedPreferences(PREFS, MODE_PRIVATE).getInt(KEY_TIER, 2);

        tdBody.addView(makeSectionLabel("SHADOWS QUALITY (BIGGEST FPS IMPACT)"));
        shSpinner = makeGlassSpinner();
        setupSpinner(shSpinner, catModes, "ak_cat_shadows", defMaster);
        tdBody.addView(shSpinner);

        TextView lLbl = makeSectionLabel("WORLD LOD & DRAW DISTANCE (CPU HEAVY)");
        lLbl.setPadding(0, dp(8), 0, dp(4));
        tdBody.addView(lLbl);
        lodSpinner = makeGlassSpinner();
        setupSpinner(lodSpinner, catModes, "ak_cat_lod", defMaster);
        tdBody.addView(lodSpinner);

        TextView liLbl = makeSectionLabel("LIGHTING & AMBIENT OCCLUSION");
        liLbl.setPadding(0, dp(8), 0, dp(4));
        tdBody.addView(liLbl);
        litSpinner = makeGlassSpinner();
        setupSpinner(litSpinner, catModes, "ak_cat_lit", defMaster);
        tdBody.addView(litSpinner);

        TextView pLbl = makeSectionLabel("PARTICLES, DECALS & FOG");
        pLbl.setPadding(0, dp(8), 0, dp(4));
        tdBody.addView(pLbl);
        partSpinner = makeGlassSpinner();
        setupSpinner(partSpinner, catModes, "ak_cat_part", defMaster);
        tdBody.addView(partSpinner);

        tierDetailCard.addView(tdBody, tdbLp);
        tdToggle.setOnClickListener(v -> {
            tierDetailExpanded = !tierDetailExpanded;
            tdBody.setVisibility(tierDetailExpanded ? View.VISIBLE : View.GONE);
            tdToggle.setText(tierDetailExpanded
                    ? "CUSTOMIZE ENGINE TIERS (SHADOWS / LOD / LIGHT / FX)  ▾"
                    : "CUSTOMIZE ENGINE TIERS (SHADOWS / LOD / LIGHT / FX)  ▸");
        });
        root.addView(tierDetailCard);

        tierSpinner.post(() -> tierUserReady = true);
        tierSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                getSharedPreferences(PREFS, MODE_PRIVATE).edit().putInt(KEY_TIER, pos).apply();
                if (!tierUserReady) return;
                if (shSpinner != null) shSpinner.setSelection(pos);
                if (lodSpinner != null) lodSpinner.setSelection(pos);
                if (litSpinner != null) litSpinner.setSelection(pos);
                if (partSpinner != null) partSpinner.setSelection(pos);
            }
            @Override public void onNothingSelected(AdapterView<?> p) {}
        });

        // --- Collapsible Custom Env Vars Card ---
        LinearLayout envCard = makeGlassCard();
        envToggle = new TextView(this);
        envToggle.setText("ENV VARS (OPTIONAL)  ▸");
        envToggle.setTextColor(0xFF38BDF8);
        envToggle.setTextSize(11);
        envToggle.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        envToggle.setPadding(0, dp(2), 0, dp(2));
        envCard.addView(envToggle);

        envEdit = new EditText(this);
        envEdit.setHint("KEY=VALUE (one per line)");
        envEdit.setHintTextColor(0x8894A3B8);
        envEdit.setTextColor(Color.WHITE);
        envEdit.setTextSize(12);
        envEdit.setTypeface(Typeface.MONOSPACE);
        envEdit.setMinLines(3);
        envEdit.setGravity(Gravity.TOP | Gravity.START);
        envEdit.setPadding(dp(10), dp(8), dp(10), dp(8));
        envEdit.setBackground(makeGlassBox(0x44060D18, 0x6638BDF8, 8));
        String savedEnv = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_ENV, "");
        envEdit.setText(savedEnv);
        envEdit.setVisibility(View.GONE);
        LinearLayout.LayoutParams evLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        evLp.topMargin = dp(8);
        envCard.addView(envEdit, evLp);

        envToggle.setOnClickListener(v -> {
            envExpanded = !envExpanded;
            envEdit.setVisibility(envExpanded ? View.VISIBLE : View.GONE);
            envToggle.setText(envExpanded ? "ENV VARS (OPTIONAL)  ▾" : "ENV VARS (OPTIONAL)  ▸");
        });
        root.addView(envCard);

        // --- BmSDK-AK Mods Manager Card ---
        LinearLayout modCard = makeGlassCard();
        LinearLayout modHdr = new LinearLayout(this);
        modHdr.setOrientation(LinearLayout.HORIZONTAL);
        modHdr.setGravity(android.view.Gravity.CENTER_VERTICAL);
        TextView modTitle = new TextView(this);
        modTitle.setText("BMSDK-AK MODS");
        modTitle.setTextColor(0xFF38BDF8);
        modTitle.setTextSize(13);
        modTitle.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        LinearLayout.LayoutParams mtLp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        modHdr.addView(modTitle, mtLp);

        bmsdkModsCountTv = new TextView(this);
        bmsdkModsCountTv.setTextColor(0xFF94A3B8);
        bmsdkModsCountTv.setTextSize(11);
        bmsdkModsCountTv.setPadding(0, 0, dp(8), 0);
        modHdr.addView(bmsdkModsCountTv);

        Button addModBtn = makeGlassButton("+ ADD MODS", 0x550284C7, 0xFF38BDF8, Color.WHITE);
        addModBtn.setTextSize(11);
        addModBtn.setPadding(dp(12), dp(6), dp(12), dp(6));
        addModBtn.setOnClickListener(v -> {
            Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            pick.addCategory(Intent.CATEGORY_OPENABLE);
            pick.setType("*/*");
            pick.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
            startActivityForResult(pick, REQ_PICK_MOD);
        });
        modHdr.addView(addModBtn);
        modCard.addView(modHdr);

        TextView modSub = new TextView(this);
        modSub.setText("Import .cs scripts or .zip mods directly (tap mod to enable/disable, ✕ to remove):");
        modSub.setTextColor(0xFF94A3B8);
        modSub.setTextSize(11);
        modSub.setPadding(0, dp(4), 0, dp(6));
        modCard.addView(modSub);

        bmsdkModsList = new LinearLayout(this);
        bmsdkModsList.setOrientation(LinearLayout.VERTICAL);
        modCard.addView(bmsdkModsList);
        root.addView(modCard);

        // --- Clear DXVK & Driver Cache Button ---
        Button clrCacheBtn = makeGlassButton("🧹  CLEAR DXVK & DRIVER CACHE (if you change driver)", 0x441E293B, 0xFF64748B, 0xFFE2E8F0);
        clrCacheBtn.setTextSize(12);
        clrCacheBtn.setOnClickListener(v -> clearDxvkAndDriverCache());
        LinearLayout.LayoutParams ccLp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(42));
        ccLp.bottomMargin = dp(8);
        root.addView(clrCacheBtn, ccLp);

        // --- Glowing Launch Button ---
        Button launchBtn = makeGlassButton("▶  LAUNCH ARKHAM KNIGHT", 0x660EA5E9, 0xFF38BDF8, Color.WHITE);
        launchBtn.setTextSize(15);
        launchBtn.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        launchBtn.setOnClickListener(v -> showPrewarmDialog());
        LinearLayout.LayoutParams lLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(52));
        lLp.topMargin = dp(6);
        root.addView(launchBtn, lLp);

        setContentView(mainScroll);
        refreshDrivers();
        updateGameDirStatus();
        refreshBmSdkMods();
    }

    private GradientDrawable makeGlassBox(int fillArgb, int strokeArgb, int radiusDp) {
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(fillArgb);
        gd.setCornerRadius(dp(radiusDp));
        gd.setStroke(Math.max(1, dp(1)), strokeArgb);
        return gd;
    }

    private LinearLayout makeGlassCard() {
        LinearLayout ll = makeGlassCardNoMargin();
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(10);
        ll.setLayoutParams(lp);
        return ll;
    }

    private LinearLayout makeGlassCardNoMargin() {
        LinearLayout ll = new LinearLayout(this);
        ll.setOrientation(LinearLayout.VERTICAL);
        ll.setPadding(dp(12), dp(10), dp(12), dp(10));
        ll.setBackground(makeGlassBox(0x380A192F, 0x7738BDF8, 12));
        return ll;
    }

    private TextView makeSectionLabel(String txt) {
        TextView tv = new TextView(this);
        tv.setText(txt);
        tv.setTextColor(0xFF38BDF8);
        tv.setTextSize(10);
        tv.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        tv.setPadding(0, 0, 0, dp(6));
        return tv;
    }

    private TextView makePill(String txt, int strokeColor) {
        TextView tv = new TextView(this);
        tv.setText(txt);
        tv.setTextColor(Color.WHITE);
        tv.setTextSize(10);
        tv.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        tv.setPadding(dp(10), dp(4), dp(10), dp(4));
        tv.setBackground(makeGlassBox(0x440A192F, strokeColor, 20));
        return tv;
    }

    private Spinner makeGlassSpinner() {
        Spinner sp = new Spinner(this);
        sp.setBackground(makeGlassBox(0x3338BDF8, 0x8838BDF8, 8));
        sp.setPadding(dp(6), dp(2), dp(6), dp(2));
        return sp;
    }

    private Button makeGlassButton(String text, int fillArgb, int strokeArgb, int textColor) {
        Button b = new Button(this);
        b.setText(text);
        b.setTextColor(textColor);
        b.setTextSize(11);
        b.setAllCaps(false);
        b.setPadding(dp(10), 0, dp(10), 0);
        b.setBackground(makeGlassBox(fillArgb, strokeArgb, 9));
        return b;
    }

    private <T> void setupSpinner(Spinner sp, List<T> list, String prefKey, int defIdx) {
        ArrayAdapter<T> ad = new ArrayAdapter<T>(this, android.R.layout.simple_spinner_item, list) {
            @Override
            public View getView(int position, View convertView, android.view.ViewGroup parent) {
                TextView tv = (TextView) super.getView(position, convertView, parent);
                tv.setTextColor(Color.WHITE);
                tv.setTextSize(12);
                return tv;
            }
            @Override
            public View getDropDownView(int position, View convertView, android.view.ViewGroup parent) {
                TextView tv = (TextView) super.getDropDownView(position, convertView, parent);
                tv.setTextColor(Color.WHITE);
                tv.setBackgroundColor(0xFF0A1424);
                tv.setPadding(dp(12), dp(10), dp(12), dp(10));
                return tv;
            }
        };
        sp.setAdapter(ad);
        int saved = getSharedPreferences(PREFS, MODE_PRIVATE).getInt(prefKey, defIdx);
        if (saved >= 0 && saved < list.size()) sp.setSelection(saved);
        sp.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                getSharedPreferences(PREFS, MODE_PRIVATE).edit().putInt(prefKey, pos).apply();
            }
            @Override public void onNothingSelected(AdapterView<?> p) {}
        });
    }

    private void applyBatcomputerBg() {
        if (mainScroll == null) return;
        File f = new File(BG_PATH);
        if (f.exists()) {
            try {
                Bitmap bmp = BitmapFactory.decodeFile(f.getAbsolutePath());
                if (bmp != null) {
                    BitmapDrawable bd = new BitmapDrawable(getResources(), bmp);
                    // Light subtle gradient so wallpaper stays clearly visible!
                    GradientDrawable scrim = new GradientDrawable(
                            GradientDrawable.Orientation.TOP_BOTTOM,
                            new int[]{0x44040810, 0x77040810}
                    );
                    mainScroll.setBackground(new LayerDrawable(new Drawable[]{bd, scrim}));
                    return;
                }
            } catch (Exception ignored) {}
        }
        GradientDrawable grad = new GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{0xFF050A14, 0xFF0B192C, 0xFF040810}
        );
        mainScroll.setBackground(grad);
    }

    private void updateGameDirStatus() {
        String dir = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_GAME_DIR, DEFAULT_GAME_DIR);
        boolean ok = new File(dir, "Binaries/Win64/BatmanAK.exe").exists();
        pillExe.setText(ok ? "EXE: FOUND" : "EXE: MISSING");
        pillExe.setBackground(makeGlassBox(ok ? 0x440B2938 : 0x443B1F0B, ok ? 0xFF38BDF8 : 0xFFF59E0B, 20));
        int slash = dir.lastIndexOf('/');
        gameDirShort.setText(slash >= 0 ? ".../" + dir.substring(slash + 1) : dir);
    }

    private void refreshDrivers() {
        drivers.clear();
        drivers.add(new DriverItem("system", "System Default (Qualcomm)", null, null));
        File dir = new File(getFilesDir(), "drivers");
        File[] list = dir.listFiles();
        if (list != null) {
            for (File d : list) {
                if (!d.isDirectory()) continue;
                String name = d.getName();
                String libName = null;
                File meta = new File(d, "meta.json");
                if (meta.exists()) {
                    try {
                        JSONObject o = new JSONObject(readFileStr(meta));
                        if (o.has("name")) name = o.getString("name");
                        if (o.has("libraryName")) libName = o.getString("libraryName");
                    } catch (Exception ignored) {}
                }
                if (libName == null) {
                    File[] files = d.listFiles();
                    if (files != null) for (File f : files) if (f.getName().endsWith(".so")) { libName = f.getName(); break; }
                }
                if (libName != null) drivers.add(new DriverItem(d.getName(), name, d.getAbsolutePath() + "/", libName));
            }
        }
        ArrayAdapter<DriverItem> adapter = new ArrayAdapter<DriverItem>(this, android.R.layout.simple_spinner_item, drivers) {
            @Override
            public View getView(int position, View convertView, android.view.ViewGroup parent) {
                TextView tv = (TextView) super.getView(position, convertView, parent);
                tv.setTextColor(Color.WHITE);
                tv.setTextSize(12);
                return tv;
            }
            @Override
            public View getDropDownView(int position, View convertView, android.view.ViewGroup parent) {
                TextView tv = (TextView) super.getDropDownView(position, convertView, parent);
                tv.setTextColor(Color.WHITE);
                tv.setBackgroundColor(0xFF0A1424);
                tv.setPadding(dp(12), dp(10), dp(12), dp(10));
                return tv;
            }
        };
        driverSpinner.setAdapter(adapter);
        String saved = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_DRIVER, "system");
        for (int i = 0; i < drivers.size(); i++) {
            if (drivers.get(i).id.equals(saved)) { driverSpinner.setSelection(i); break; }
        }
        driverSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                if (pos >= 0 && pos < drivers.size()) {
                    DriverItem d = drivers.get(pos);
                    getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_DRIVER, d.id).apply();
                    String shortLbl = d.label.length() > 18 ? d.label.substring(0, 18) + "…" : d.label;
                    pillDriver.setText("DRV: " + shortLbl);
                }
            }
            @Override public void onNothingSelected(AdapterView<?> p) {}
        });
    }

    private void removeSelectedDriver() {
        int pos = driverSpinner.getSelectedItemPosition();
        if (pos <= 0 || pos >= drivers.size()) {
            Toast.makeText(this, "Cannot remove System Default", Toast.LENGTH_SHORT).show();
            return;
        }
        DriverItem d = drivers.get(pos);
        deleteRec(new File(getFilesDir(), "drivers/" + d.id));
        getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_DRIVER, "system").apply();
        refreshDrivers();
    }

    private void deleteRec(File f) {
        if (f.isDirectory()) {
            File[] c = f.listFiles();
            if (c != null) for (File x : c) deleteRec(x);
        }
        f.delete();
    }

    private String readFileStr(File f) throws Exception {
        ByteArrayOutputStream bos = new ByteArrayOutputStream();
        try (FileInputStream fis = new FileInputStream(f)) {
            byte[] buf = new byte[4096]; int n;
            while ((n = fis.read(buf)) > 0) bos.write(buf, 0, n);
        }
        return bos.toString("UTF-8");
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_MOD && resultCode == RESULT_OK && data != null) {
            handleAddModsResult(data);
            return;
        }
        if (resultCode != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();

        if (requestCode == REQ_PICK_GAME_DIR) {
            String p = treeUriToPath(uri);
            if (p != null && !p.isEmpty()) {
                getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_GAME_DIR, p).apply();
                updateGameDirStatus();
            }
        } else if (requestCode == REQ_PICK_BG) {
            try {
                File out = new File(BG_PATH);
                if (out.getParentFile() != null) out.getParentFile().mkdirs();
                try (InputStream in = getContentResolver().openInputStream(uri);
                     FileOutputStream fos = new FileOutputStream(out)) {
                    byte[] buf = new byte[16384]; int n;
                    while ((n = in.read(buf)) > 0) fos.write(buf, 0, n);
                }
                applyBatcomputerBg();
            } catch (Exception e) {
                Toast.makeText(this, "Wallpaper error: " + e.getMessage(), Toast.LENGTH_SHORT).show();
            }
        } else if (requestCode == REQ_PICK_DRIVER) {
            try {
                String id = "drv_" + System.currentTimeMillis();
                File outDir = new File(getFilesDir(), "drivers/" + id);
                outDir.mkdirs();
                try (InputStream in = getContentResolver().openInputStream(uri);
                     ZipInputStream zis = new ZipInputStream(in)) {
                    ZipEntry ze;
                    byte[] buf = new byte[16384];
                    while ((ze = zis.getNextEntry()) != null) {
                        if (ze.isDirectory()) continue;
                        File out = new File(outDir, new File(ze.getName()).getName());
                        try (FileOutputStream fos = new FileOutputStream(out)) {
                            int n;
                            while ((n = zis.read(buf)) > 0) fos.write(buf, 0, n);
                        }
                    }
                }
                getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_DRIVER, id).apply();
                refreshDrivers();
                Toast.makeText(this, "Driver imported!", Toast.LENGTH_SHORT).show();
            } catch (Exception e) {
                Toast.makeText(this, "Import failed: " + e.getMessage(), Toast.LENGTH_SHORT).show();
            }
        }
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

    private void applyPreBootSystemSettings(String gameDir, int shT, int lodT, int litT, int partT) {
        try {
            // 1. Write arkham_engine.cfg initial toggles (keep Fog & Bloom ON so sky never pixelates!)
            java.io.File cfgDir = new java.io.File("/sdcard/Download/ArkhamKnightRecomp");
            cfgDir.mkdirs();
            int aoOn = (litT <= 1) ? 0 : 1;
            int dofOn = (litT <= 2) ? 0 : 1;
            int mbOn = (litT <= 2) ? 0 : 1;
            String ecfg = shT + "," + lodT + "," + litT + "," + partT + ",1,1," + aoOn + ",1," + dofOn + "," + mbOn + ",1" + (char)10;
            java.io.FileOutputStream efos = new java.io.FileOutputStream(new java.io.File(cfgDir, "arkham_engine.cfg"), false);
            efos.write(ecfg.getBytes(java.nio.charset.StandardCharsets.UTF_8));
            efos.getFD().sync();
            efos.close();

            // Detect 8GB vs 12GB+ RAM so 8GB phones save ~1.1GB while 12GB+ phones keep crisp signboards
            android.app.ActivityManager am = (android.app.ActivityManager) getSystemService(ACTIVITY_SERVICE);
            android.app.ActivityManager.MemoryInfo mi = new android.app.ActivityManager.MemoryInfo();
            if (am != null) am.getMemoryInfo(mi);
            boolean lowRam8GB = (mi.totalMem > 0 && mi.totalMem < 9200000000L);

            // 2. Update [SystemSettings] in BOTH PC/PCSystemSettings.ini AND BmSystemSettings.ini!
            java.util.Map<String, String> kv = new java.util.LinkedHashMap<>();
            // Rocksteady PC master draw-call & shadow buckets (PCSystemSettings.ini overrides BmSystemSettings.ini!)
            kv.put("ShadowQuality", (shT <= 1) ? "0" : (shT == 2 ? "1" : "2"));
            kv.put("LevelOfDetail", (lodT <= 1) ? "0" : (lodT == 2 ? "1" : "2"));
            kv.put("TextureResolution", (lowRam8GB && lodT <= 1) ? "0" : (lodT >= 3 ? "2" : "1"));
            kv.put("Antialiasing", (litT == 0) ? "0" : "1");

            // Shadows + UE3 CSM CPU screen-radius culler
            kv.put("DynamicShadows", (shT == 0) ? "False" : "True");
            kv.put("LightEnvironmentShadows", (shT <= 1) ? "False" : "True");
            kv.put("CompositeDynamicLights", (shT <= 2) ? "True" : "False");
            kv.put("MinShadowResolution", "32");
            kv.put("MaxShadowResolution", (shT == 0) ? "256" : (shT == 1 ? "512" : (shT == 2 ? "1024" : "2048")));
            kv.put("MaxWholeSceneDominantShadowResolution", (shT == 0) ? "256" : (shT == 1 ? "512" : (shT == 2 ? "1024" : "2048")));
            kv.put("ShadowFadeResolution", (shT <= 1) ? "160" : (shT == 2 ? "96" : "64"));
            kv.put("MinScreenRadiusForCSMDepth", (shT == 0) ? "0.200000" : (shT == 1 ? "0.120000" : (shT == 2 ? "0.070000" : "0.040000")));

            // World Draw-Call Culling + Crisp Signboards
            kv.put("MaxDrawDistanceScale", (lodT == 0) ? "0.420000" : (lodT == 1 ? "0.600000" : (lodT == 2 ? "0.800000" : (lodT == 3 ? "0.920000" : "1.000000"))));
            kv.put("SkeletalMeshLODBias", (lodT == 0) ? "2" : (lodT == 1 ? "1" : "0"));
            kv.put("DetailMode", (lodT == 0) ? "0" : (lodT == 1 ? "1" : "2"));
            kv.put("MaxAnisotropy", (lodT <= 1) ? "4" : (lodT == 2 ? "8" : "16"));
            kv.put("PoolSize", lowRam8GB ? ((lodT == 0) ? "384" : (lodT == 1 ? "512" : "768")) : ((lodT <= 1) ? "768" : (lodT == 2 ? "1024" : "1536")));
            kv.put("OnlyStreamInTextures", lowRam8GB ? "True" : "False");

            // Lighting + UE3 Point/Spot Light CPU screen-radius culler (keeps FogVolumes & Bloom True for smooth sky!)
            kv.put("DynamicLights", "True");
            kv.put("MinScreenRadiusForLights", (litT == 0) ? "0.140000" : (litT == 1 ? "0.090000" : (litT == 2 ? "0.050000" : "0.030000")));
            kv.put("AmbientOcclusion", (litT <= 1) ? "False" : "True");
            kv.put("bAllowLightShafts", (litT <= 1) ? "False" : "True");
            kv.put("FogVolumes", "True");
            kv.put("Bloom", "True");
            kv.put("MotionBlur", (litT >= 3) ? "True" : "False");
            kv.put("DepthOfField", (litT >= 3) ? "True" : "False");
            kv.put("Distortion", (litT == 0) ? "False" : "True");

            // Particles / Debris / Cloth
            kv.put("ParticleLODBias", (partT == 0) ? "3" : (partT == 1 ? "2" : (partT == 2 ? "1" : "0")));
            kv.put("StaticDecals", (partT == 0) ? "False" : "True");
            kv.put("DynamicDecals", (partT <= 1) ? "False" : "True");
            kv.put("ApexClothingAvgSimFrequencyWindow", (partT <= 1) ? "30" : "60");
            kv.put("bEnableInteractivePaperDebris", "False");
            kv.put("bEnableInteractiveSmoke", "False");

            String[] relTargets = new String[] {
                "BmGame/Config/PC/PCSystemSettings.ini",
                "BmGame/Config/BmSystemSettings.ini"
            };
            for (String rel : relTargets) {
                java.io.File iniFile = new java.io.File(gameDir, rel);
                if (!iniFile.exists()) continue;
                iniFile.setWritable(true);
                java.util.List<String> lines = new java.util.ArrayList<>();
                java.io.BufferedReader br = new java.io.BufferedReader(new java.io.FileReader(iniFile));
                String ln;
                while ((ln = br.readLine()) != null) lines.add(ln);
                br.close();

                boolean inMainSys = false;
                java.util.HashSet<String> written = new java.util.HashSet<>();
                int insertIdx = -1;
                for (int i = 0; i < lines.size(); i++) {
                    String tr = lines.get(i).trim();
                    if (tr.startsWith("[") && tr.endsWith("]")) {
                        if (inMainSys && insertIdx < 0) insertIdx = i;
                        inMainSys = tr.equalsIgnoreCase("[SystemSettings]");
                        continue;
                    }
                    if (!inMainSys) continue;
                    int eq = tr.indexOf('=');
                    if (eq > 0 && !tr.startsWith(";")) {
                        String k = tr.substring(0, eq).trim();
                        if (kv.containsKey(k)) {
                            lines.set(i, k + "=" + kv.get(k));
                            written.add(k);
                        }
                    }
                }
                if (insertIdx < 0) insertIdx = lines.size();
                for (java.util.Map.Entry<String, String> e : kv.entrySet()) {
                    if (!written.contains(e.getKey())) {
                        lines.add(insertIdx++, e.getKey() + "=" + e.getValue());
                    }
                }
                java.io.BufferedWriter bw = new java.io.BufferedWriter(new java.io.FileWriter(iniFile, false));
                for (String outLn : lines) {
                    bw.write(outLn);
                    bw.write(10);
                }
                bw.close();
            }
        } catch (Exception ignored) {}
    }

    private java.io.File getBmSdkScriptsDir() {
        java.io.File dir = new java.io.File("/sdcard/Download/ArkhamKnightRecomp/Scripts");
        if (!dir.exists()) {
            dir.mkdirs();
        }
        java.io.File gOn = new java.io.File(dir, "GrappleSwing.cs");
        java.io.File gOff = new java.io.File(dir, "GrappleSwing.cs.off");
        if (!gOn.exists() && !gOff.exists()) {
            try (java.io.FileWriter fw = new java.io.FileWriter(gOff)) {
                fw.write("// BmSDK-AK Starter Script: Grapple Swing + Fast Glide" + (char)10);
                fw.write("ConsoleCommand(" + (char)34 + "set BmGame.RPlayerController bInfiniteGrapple true" + (char)34 + ");" + (char)10);
                fw.write("ConsoleCommand(" + (char)34 + "set BmGame.RGrappleGun ReelInSpeed 2600" + (char)34 + ");" + (char)10);
                fw.write("ConsoleCommand(" + (char)34 + "set BmGame.RPawnPlayerBm GlideMaxSpeed 2900" + (char)34 + ");" + (char)10);
            } catch (Exception ignored) {}
        }
        return dir;
    }

    private void refreshBmSdkMods() {
        if (bmsdkModsList == null) return;
        bmsdkModsList.removeAllViews();
        java.io.File dir = getBmSdkScriptsDir();
        java.io.File[] files = dir.listFiles();
        List<java.io.File> mods = new ArrayList<>();
        int activeCnt = 0;
        if (files != null) {
            java.util.Arrays.sort(files, (a, b) -> a.getName().compareToIgnoreCase(b.getName()));
            for (java.io.File f : files) {
                String nm = f.getName();
                if (f.isFile() && (nm.endsWith(".cs") || nm.endsWith(".cs.off"))) {
                    mods.add(f);
                    if (nm.endsWith(".cs")) activeCnt++;
                }
            }
        }
        if (bmsdkModsCountTv != null) {
            bmsdkModsCountTv.setText(activeCnt + " active / " + mods.size() + " installed");
        }
        if (mods.isEmpty()) {
            TextView emptyTv = new TextView(this);
            emptyTv.setText("No mods added yet — tap '+ ADD MODS' to import .cs or .zip mods.");
            emptyTv.setTextColor(0xFF64748B);
            emptyTv.setTextSize(11);
            emptyTv.setPadding(0, dp(2), 0, dp(2));
            bmsdkModsList.addView(emptyTv);
            return;
        }
        for (final java.io.File mf : mods) {
            final boolean isOn = mf.getName().endsWith(".cs");
            final String dispName = isOn ? mf.getName() : mf.getName().substring(0, mf.getName().length() - 4);
            LinearLayout row = new LinearLayout(this);
            row.setOrientation(LinearLayout.HORIZONTAL);
            row.setGravity(android.view.Gravity.CENTER_VERTICAL);
            row.setPadding(dp(10), dp(6), dp(8), dp(6));
            row.setBackground(makeGlassBox(isOn ? 0x330284C7 : 0x220F172A, isOn ? 0x8838BDF8 : 0x44475569, 8));
            LinearLayout.LayoutParams rLp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            rLp.topMargin = dp(5);

            TextView label = new TextView(this);
            label.setText((isOn ? "✅  " : "⏸  ") + dispName);
            label.setTextColor(isOn ? Color.WHITE : 0xFF94A3B8);
            label.setTextSize(12);
            LinearLayout.LayoutParams lbLp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            label.setOnClickListener(v -> {
                java.io.File dst = new java.io.File(mf.getParentFile(), isOn ? (dispName + ".off") : dispName);
                mf.renameTo(dst);
                refreshBmSdkMods();
            });
            row.addView(label, lbLp);

            TextView delBtn = new TextView(this);
            delBtn.setText(" ✕ ");
            delBtn.setTextColor(0xFFF87171);
            delBtn.setTextSize(13);
            delBtn.setPadding(dp(8), dp(2), dp(4), dp(2));
            delBtn.setOnClickListener(v -> {
                mf.delete();
                refreshBmSdkMods();
                android.widget.Toast.makeText(this, "Removed " + dispName, android.widget.Toast.LENGTH_SHORT).show();
            });
            row.addView(delBtn);
            bmsdkModsList.addView(row, rLp);
        }
    }

    private String queryUriName(android.net.Uri uri) {
        try (android.database.Cursor c = getContentResolver().query(uri, null, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int idx = c.getColumnIndex("_display_name");
                if (idx >= 0) {
                    String n = c.getString(idx);
                    if (n != null && !n.isEmpty()) return n;
                }
            }
        } catch (Exception ignored) {}
        String p = uri.getLastPathSegment();
        return (p != null && !p.isEmpty()) ? p : "UserMod.cs";
    }

    private int importSingleModUri(android.net.Uri uri, java.io.File scriptsDir, String gameDir) {
        int count = 0;
        String rawName = queryUriName(uri);
        int slash = Math.max(rawName.lastIndexOf('/'), rawName.lastIndexOf(':'));
        if (slash >= 0 && slash + 1 < rawName.length()) rawName = rawName.substring(slash + 1);
        String low = rawName.toLowerCase();
        byte[] buf = new byte[65536];
        try {
            if (low.endsWith(".zip")) {
                try (InputStream is = getContentResolver().openInputStream(uri);
                     ZipInputStream zis = new ZipInputStream(is)) {
                    ZipEntry ze;
                    while ((ze = zis.getNextEntry()) != null) {
                        if (ze.isDirectory()) continue;
                        String zn = ze.getName().replace((char) 92, '/');
                        while (zn.startsWith("/")) zn = zn.substring(1);
                        if (zn.contains("..")) continue;
                        String zlow = zn.toLowerCase();
                        java.io.File outFile = null;
                        if (zlow.endsWith(".cs")) {
                            String base = new java.io.File(zn).getName();
                            outFile = new java.io.File(scriptsDir, base);
                        } else if (zlow.contains("dlc/") || zlow.contains("bmgame/")) {
                            int pIdx = zlow.indexOf("dlc/");
                            if (pIdx < 0) pIdx = zlow.indexOf("bmgame/");
                            String rel = zn.substring(pIdx);
                            if (rel.toLowerCase().startsWith("dlc/")) rel = "BmGame/" + rel;
                            outFile = new java.io.File(gameDir, rel);
                        } else if (zlow.endsWith(".upk")) {
                            String modFolder = rawName.substring(0, rawName.length() - 4).replaceAll("[^a-zA-Z0-9_-]", "_");
                            outFile = new java.io.File(gameDir, "BmGame/DLC/356474/Content/BmGame/CookedPCConsole/" + modFolder + "_" + new java.io.File(zn).getName());
                        }
                        if (outFile != null) {
                            java.io.File parent = outFile.getParentFile();
                            if (parent != null && !parent.exists()) parent.mkdirs();
                            try (FileOutputStream fos = new FileOutputStream(outFile)) {
                                int r;
                                while ((r = zis.read(buf)) > 0) fos.write(buf, 0, r);
                            }
                            count++;
                        }
                    }
                }
            } else {
                String outName = low.endsWith(".cs") ? rawName : (rawName + ".cs");
                java.io.File outFile = new java.io.File(scriptsDir, outName);
                try (InputStream is = getContentResolver().openInputStream(uri);
                     FileOutputStream fos = new FileOutputStream(outFile)) {
                    int r;
                    while (is != null && (r = is.read(buf)) > 0) fos.write(buf, 0, r);
                    count++;
                }
            }
        } catch (Exception ignored) {}
        return count;
    }

    private void handleAddModsResult(Intent data) {
        java.io.File scriptsDir = getBmSdkScriptsDir();
        String gameDir = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_GAME_DIR, DEFAULT_GAME_DIR);
        int imported = 0;
        if (data.getClipData() != null) {
            int n = data.getClipData().getItemCount();
            for (int i = 0; i < n; i++) {
                android.net.Uri u = data.getClipData().getItemAt(i).getUri();
                if (u != null) imported += importSingleModUri(u, scriptsDir, gameDir);
            }
        } else if (data.getData() != null) {
            imported += importSingleModUri(data.getData(), scriptsDir, gameDir);
        }
        refreshBmSdkMods();
        android.widget.Toast.makeText(this,
            imported > 0 ? ("Installed " + imported + " BmSDK-AK mod file(s)!") : "No .cs or .upk mod files found in selection.",
            android.widget.Toast.LENGTH_LONG).show();
    }

    private long wipeShaderTree(java.io.File dir, boolean insideCacheFolder) {
        if (dir == null || !dir.exists()) return 0L;
        long freed = 0L;
        java.io.File[] list = dir.listFiles();
        if (list == null) return 0L;
        for (java.io.File f : list) {
            String nm = f.getName().toLowerCase();
            if (f.isDirectory()) {
                if (nm.equals("drivers") || nm.equals("scripts") || nm.equals("logs")) continue;
                boolean isShaderSub = insideCacheFolder || nm.contains("mesa") || nm.contains("shader") || nm.contains("dxvk") || nm.contains("vulkan") || nm.contains("gpucache");
                freed += wipeShaderTree(f, isShaderSub);
                if (isShaderSub) f.delete();
            } else {
                boolean isCacheFile = insideCacheFolder || nm.endsWith(".dxvk-cache") || nm.contains("shader_cache") || nm.contains("mesa_shader") || nm.endsWith(".toc") || nm.endsWith(".foz");
                if (isCacheFile && !nm.endsWith(".cfg") && !nm.endsWith(".shm") && !nm.endsWith(".jpg") && !nm.endsWith(".png")) {
                    long len = f.length();
                    if (f.delete()) freed += len;
                }
            }
        }
        return freed;
    }

    private void clearDxvkAndDriverCache() {
        long freed = 0L;
        freed += wipeShaderTree(getCacheDir(), true);
        freed += wipeShaderTree(getCodeCacheDir(), true);
        freed += wipeShaderTree(getFilesDir(), false);
        freed += wipeShaderTree(new java.io.File("/sdcard/Download/ArkhamKnightRecomp"), false);
        String mb = String.format(java.util.Locale.US, "%.2f", freed / (1024.0 * 1024.0));
        android.widget.Toast.makeText(this,
            freed > 0 ? ("Cleared " + mb + " MB of DXVK & Driver shader cache!") : "DXVK & Driver cache is already clean!",
            android.widget.Toast.LENGTH_LONG).show();
    }

    private void showPrewarmDialog() {
        String chosenGameDir = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_GAME_DIR, DEFAULT_GAME_DIR);
        android.app.ActivityManager am = (android.app.ActivityManager) getSystemService(ACTIVITY_SERVICE);
        android.app.ActivityManager.MemoryInfo mi = new android.app.ActivityManager.MemoryInfo();
        if (am != null) am.getMemoryInfo(mi);
        final long freeMb = mi.availMem / (1024L * 1024L);
        final long capMb = Math.max(512L, Math.min(3600L, (freeMb * 60L) / 100L));

        LinearLayout box = makeGlassCardNoMargin();
        box.setPadding(dp(18), dp(16), dp(18), dp(16));
        box.setBackground(makeGlassBox(0xF20B1120, 0xFF38BDF8, 16));

        TextView title = new TextView(this);
        title.setText("WAYNETECH PREWARM & RAM PRECACHE");
        title.setTextColor(0xFF38BDF8);
        title.setTextSize(15);
        title.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        box.addView(title);

        TextView sub = new TextView(this);
        sub.setText("Eliminates gliding freezes & blurry .TFC texture delays (Free OS RAM: " + freeMb + " MB):");
        sub.setTextColor(0xFFCBD5E1);
        sub.setTextSize(12);
        sub.setPadding(0, dp(6), 0, dp(12));
        box.addView(sub);

        final android.app.AlertDialog dlg = new android.app.AlertDialog.Builder(this).setView(box).create();
        if (dlg.getWindow() != null) dlg.getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(0));

        LinearLayout.LayoutParams bLp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(46));
        bLp.topMargin = dp(8);

        Button b0 = makeGlassButton("⚡  INSTANT LAUNCH (No Prewarm - 0 MB)", 0x441E293B, 0xFF64748B, Color.WHITE);
        b0.setOnClickListener(v -> { dlg.dismiss(); launchGameWithMode(0); });
        box.addView(b0, bLp);

        Button b1 = makeGlassButton("🔥  PREWARM SHADERS & PIPELINES (~3s)", 0x550284C7, 0xFF38BDF8, Color.WHITE);
        b1.setOnClickListener(v -> { dlg.dismiss(); runRamPrewarmThenLaunch(chosenGameDir, 1, 384L); });
        box.addView(b1, bLp);

        Button b2 = makeGlassButton("🚀  ULTRA PRECACHE: SHADERS + .TFC (" + capMb + " MB RAM)", 0x660EA5E9, 0xFFFACC15, Color.WHITE);
        b2.setOnClickListener(v -> { dlg.dismiss(); runRamPrewarmThenLaunch(chosenGameDir, 2, capMb); });
        box.addView(b2, bLp);

        dlg.show();
    }

    private void runRamPrewarmThenLaunch(final String gameDir, final int mode, final long maxMb) {
        LinearLayout pBox = makeGlassCardNoMargin();
        pBox.setPadding(dp(20), dp(18), dp(20), dp(18));
        pBox.setBackground(makeGlassBox(0xF50B1120, 0xFF38BDF8, 16));

        final TextView tvTitle = new TextView(this);
        tvTitle.setText(mode == 2 ? "🚀 PREWARMING SHADERS & .TFC TEXTURES..." : "🔥 PREWARMING SHADER CACHES...");
        tvTitle.setTextColor(0xFF38BDF8);
        tvTitle.setTextSize(14);
        tvTitle.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        pBox.addView(tvTitle);

        final android.widget.ProgressBar bar = new android.widget.ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(100);
        bar.setProgress(2);
        bar.setPadding(0, dp(12), 0, dp(8));
        pBox.addView(bar);

        final TextView tvStat = new TextView(this);
        tvStat.setText("Scanning CookedPCConsole & DXVK pipeline caches...");
        tvStat.setTextColor(0xFFE2E8F0);
        tvStat.setTextSize(12);
        pBox.addView(tvStat);

        final java.util.concurrent.atomic.AtomicBoolean cancelled = new java.util.concurrent.atomic.AtomicBoolean(false);
        Button skipBtn = makeGlassButton("SKIP & LAUNCH NOW ▸", 0x441E293B, 0xFF38BDF8, Color.WHITE);
        LinearLayout.LayoutParams sLp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(40));
        sLp.topMargin = dp(10);
        pBox.addView(skipBtn, sLp);

        final android.app.AlertDialog pd = new android.app.AlertDialog.Builder(this).setView(pBox).setCancelable(false).create();
        if (pd.getWindow() != null) pd.getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(0));
        skipBtn.setOnClickListener(v -> cancelled.set(true));
        pd.show();

        final android.os.Handler ui = new android.os.Handler(android.os.Looper.getMainLooper());
        new Thread(() -> {
            final List<java.io.File> targets = new ArrayList<>();
            java.io.File[] cacheDirs = new java.io.File[]{ getFilesDir(), getCacheDir(), new java.io.File("/sdcard/Download/ArkhamKnightRecomp") };
            for (java.io.File cd : cacheDirs) {
                if (cd != null && cd.exists()) {
                    java.io.File[] sub = cd.listFiles();
                    if (sub != null) {
                        for (java.io.File f : sub) {
                            if (f.isFile() && f.length() > 0 && f.length() < 300L * 1024L * 1024L) targets.add(f);
                        }
                    }
                }
            }
            java.io.File cooked = new java.io.File(gameDir, "BmGame/CookedPCConsole");
            if (cooked.exists()) {
                String[] prioNames = new String[]{
                    "GlobalShaderCache-PC-D3D-SM5.bin", "RefShaderCache-PC-D3D-SM5.upk",
                    "Startup.upk", "Engine.upk", "BmGame.upk", "GuidCache.upk",
                    "Textures.tfc", "CharTextures.tfc", "Lighting.tfc"
                };
                for (String pn : prioNames) {
                    if (mode == 1 && pn.endsWith(".tfc")) continue;
                    java.io.File pf = new java.io.File(cooked, pn);
                    if (pf.exists() && pf.isFile()) targets.add(pf);
                }
                if (mode == 2) {
                    java.io.File[] allCooked = cooked.listFiles();
                    if (allCooked != null) {
                        java.util.Arrays.sort(allCooked, (a, b) -> Long.compare(b.length(), a.length()));
                        int addedUpk = 0;
                        for (java.io.File cf : allCooked) {
                            String nm = cf.getName().toLowerCase();
                            if (cf.isFile() && (nm.endsWith(".tfc") || (nm.endsWith(".upk") && addedUpk < 28))) {
                                if (!targets.contains(cf)) {
                                    targets.add(cf);
                                    if (nm.endsWith(".upk")) addedUpk++;
                                }
                            }
                        }
                    }
                }
            }

            final long byteBudget = maxMb * 1024L * 1024L;
            long planned = 0L;
            for (java.io.File f : targets) planned += Math.min(f.length(), byteBudget);
            final long totalGoal = Math.max(1L, Math.min(byteBudget, planned));
            final java.util.concurrent.atomic.AtomicLong doneBytes = new java.util.concurrent.atomic.AtomicLong(0L);
            final java.util.concurrent.atomic.AtomicInteger nextIdx = new java.util.concurrent.atomic.AtomicInteger(0);

            int nThreads = 4;
            Thread[] workers = new Thread[nThreads];
            for (int ti = 0; ti < nThreads; ti++) {
                Thread wt = new Thread(() -> {
                    byte[] buf = new byte[256 * 1024];
                    while (!cancelled.get() && doneBytes.get() < byteBudget) {
                        int idx = nextIdx.getAndIncrement();
                        if (idx >= targets.size()) break;
                        java.io.File tf = targets.get(idx);
                        final String fnLabel = tf.getName();
                        try (java.io.FileInputStream fis = new java.io.FileInputStream(tf)) {
                            int r;
                            while (!cancelled.get() && doneBytes.get() < byteBudget && (r = fis.read(buf)) > 0) {
                                long cur = doneBytes.addAndGet(r);
                                if ((cur & 0x3FFFFFL) < (long)r) {
                                    final int pct = (int) Math.min(99L, (cur * 100L) / totalGoal);
                                    final long mbDone = cur / (1024L * 1024L);
                                    ui.post(() -> {
                                        bar.setProgress(pct);
                                        tvStat.setText("Caching " + fnLabel + " (" + mbDone + " MB in RAM)...");
                                    });
                                }
                            }
                        } catch (Exception ignored) {}
                    }
                });
                wt.start();
                java.lang.reflect.Array.set(workers, ti, wt);
            }
            for (int ti = 0; ti < nThreads; ti++) {
                try { ((Thread) java.lang.reflect.Array.get(workers, ti)).join(); } catch (Exception ignored) {}
            }
            ui.post(() -> {
                try { pd.dismiss(); } catch (Exception ignored) {}
                launchGameWithMode(mode);
            });
        }).start();
    }

    private void launchGame() { launchGameWithMode(0); }
    private void launchGameWithMode(int prewarmMode) {
        String envTxt = envEdit.getText().toString();
        getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_ENV, envTxt).apply();

        int dPos = driverSpinner.getSelectedItemPosition();
        DriverItem d = (dPos >= 0 && dPos < drivers.size()) ? drivers.get(dPos) : drivers.get(0);
        int rPos = resSpinner.getSelectedItemPosition();
        ResItem r = (rPos >= 0 && rPos < resList.size()) ? resList.get(rPos) : resList.get(0);
        int fPos = fpsSpinner.getSelectedItemPosition();
        FpsItem f = (fPos >= 0 && fPos < fpsList.size()) ? fpsList.get(fPos) : fpsList.get(0);

        int shT = shSpinner != null ? shSpinner.getSelectedItemPosition() : 2;
        int lodT = lodSpinner != null ? lodSpinner.getSelectedItemPosition() : 2;
        int litT = litSpinner != null ? litSpinner.getSelectedItemPosition() : 2;
        int partT = partSpinner != null ? partSpinner.getSelectedItemPosition() : 2;
        getSharedPreferences(PREFS, MODE_PRIVATE).edit()
            .putInt("ak_cat_shadows", shT)
            .putInt("ak_cat_lod", lodT)
            .putInt("ak_cat_lit", litT)
            .putInt("ak_cat_part", partT)
            .apply();
        String chosenGameDir = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_GAME_DIR, DEFAULT_GAME_DIR);
        applyPreBootSystemSettings(chosenGameDir, shT, lodT, litT, partT);

        Intent intent = new Intent(this, ArkhamActivity.class);
        intent.putExtra("ARKHAM_TIER", tierSpinner != null ? tierSpinner.getSelectedItemPosition() : 2);
        intent.putExtra("game_dir", getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_GAME_DIR, DEFAULT_GAME_DIR));
        if (d.dir != null) {
            intent.putExtra("driver_dir", d.dir);
            intent.putExtra("driver_name", d.lib);
        }
        intent.putExtra("res_w", r.w);
        intent.putExtra("res_h", r.h);
        intent.putExtra("fps_cap", f.cap);
        intent.putExtra("custom_env", envTxt);
        intent.putExtra("prewarm_mode", prewarmMode);
        startActivity(intent);
    }

    private void populateResolutions(int aspectMode) {
        resList.clear();
        int[] heights = {240, 360, 480, 540, 720, 900, 1080};
        for (int h : heights) {
            int w;
            if (aspectMode == 0) {
                w = (((int) Math.round(h * (20.0 / 9.0))) + 15) & ~15;
            } else if (aspectMode == 2) {
                w = h;
            } else {
                w = (((int) Math.round(h * (16.0 / 9.0))) + 1) & ~1;
            }
            resList.add(new ResItem(h + "p (" + w + "x" + h + ")", w, h));
        }
        resList.add(new ResItem("Native (Device)", 0, 0));
        setupSpinner(resSpinner, resList, KEY_RES, 3);
    }
}
