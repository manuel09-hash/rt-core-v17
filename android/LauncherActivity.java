package com.arkhamrecomp.android;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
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
    private static final String PREFS = "arkham_launcher";
    private static final String KEY_DRIVER = "selected_driver_id";

    private static class DriverItem {
        String id;
        String label;
        String dir;
        String libName;
        DriverItem(String id, String label, String dir, String libName) {
            this.id = id; this.label = label; this.dir = dir; this.libName = libName;
        }
        @Override public String toString() { return label; }
    }

    private Spinner driverSpinner;
    private TextView statusText;
    private List<DriverItem> drivers = new ArrayList<>();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(Color.parseColor("#0D1117"));

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(48, 64, 48, 64);
        scroll.addView(root);

        TextView title = new TextView(this);
        title.setText("BATMAN: ARKHAM KNIGHT RECOMP");
        title.setTextColor(Color.parseColor("#E6EDF3"));
        title.setTextSize(22);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        root.addView(title);

        TextView sub = new TextView(this);
        sub.setText("Native Android ARM64 + DXVK Vulkan Launcher");
        sub.setTextColor(Color.parseColor("#8B949E"));
        sub.setTextSize(13);
        sub.setPadding(0, 8, 0, 36);
        root.addView(sub);

        TextView drvLabel = new TextView(this);
        drvLabel.setText("GPU Vulkan Driver (Adreno / Turnip)");
        drvLabel.setTextColor(Color.parseColor("#C9D1D9"));
        drvLabel.setTextSize(15);
        drvLabel.setTypeface(Typeface.DEFAULT_BOLD);
        drvLabel.setPadding(0, 0, 0, 12);
        root.addView(drvLabel);

        driverSpinner = new Spinner(this);
        driverSpinner.setBackgroundColor(Color.parseColor("#161B22"));
        driverSpinner.setPadding(16, 16, 16, 16);
        root.addView(driverSpinner);

        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setPadding(0, 20, 0, 20);
        root.addView(row);

        Button importBtn = makeButton("+ Import Turnip (.zip)", "#238636");
        LinearLayout.LayoutParams lp1 = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        lp1.setMargins(0, 0, 12, 0);
        importBtn.setLayoutParams(lp1);
        importBtn.setOnClickListener(v -> pickDriverZip());
        row.addView(importBtn);

        Button delBtn = makeButton("Remove", "#DA3633");
        LinearLayout.LayoutParams lp2 = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 0.5f);
        delBtn.setLayoutParams(lp2);
        delBtn.setOnClickListener(v -> removeSelectedDriver());
        row.addView(delBtn);

        statusText = new TextView(this);
        statusText.setTextColor(Color.parseColor("#8B949E"));
        statusText.setTextSize(13);
        statusText.setPadding(0, 12, 0, 32);
        root.addView(statusText);

        Button launchBtn = makeButton("LAUNCH GAME", "#1F6FEB");
        launchBtn.setTextSize(17);
        launchBtn.setPadding(24, 36, 24, 36);
        launchBtn.setOnClickListener(v -> launchGame());
        root.addView(launchBtn);

        setContentView(scroll);

        driverSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override
            public void onItemSelected(AdapterView<?> parent, View view, int pos, long id) {
                if (view instanceof TextView) {
                    ((TextView) view).setTextColor(Color.parseColor("#E6EDF3"));
                }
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

    private Button makeButton(String text, String hexColor) {
        Button b = new Button(this);
        b.setText(text);
        b.setTextColor(Color.WHITE);
        b.setBackgroundColor(Color.parseColor(hexColor));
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
                String name = d.getName();
                String libName = null;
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
                    if (files != null) {
                        for (File f : files) {
                            if (f.getName().endsWith(".so")) { libName = f.getName(); break; }
                        }
                    }
                }
                if (libName != null) {
                    drivers.add(new DriverItem(d.getName(), name, d.getAbsolutePath() + "/", libName));
                }
            }
        }

        ArrayAdapter<DriverItem> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, drivers);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        driverSpinner.setAdapter(adapter);

        String saved = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_DRIVER, "system");
        for (int i = 0; i < drivers.size(); i++) {
            if (drivers.get(i).id.equals(saved)) {
                driverSpinner.setSelection(i);
                break;
            }
        }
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
            ZipEntry entry;
            byte[] buf = new byte[16384];
            while ((entry = zis.getNextEntry()) != null) {
                if (entry.isDirectory()) continue;
                String baseName = new File(entry.getName()).getName();
                if (baseName.isEmpty()) continue;
                File out = new File(targetDir, baseName);
                try (FileOutputStream fos = new FileOutputStream(out)) {
                    int n;
                    while ((n = zis.read(buf)) > 0) fos.write(buf, 0, n);
                }
                if (baseName.endsWith(".so")) {
                    out.setReadable(true, false);
                    out.setExecutable(true, false);
                    foundSo = true;
                }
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
        if (pos <= 0 || pos >= drivers.size()) {
            Toast.makeText(this, "Cannot remove System Default", Toast.LENGTH_SHORT).show();
            return;
        }
        DriverItem d = drivers.get(pos);
        deleteRecursive(new File(getDriversRoot(), d.id));
        getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString(KEY_DRIVER, "system").apply();
        refreshDrivers();
        Toast.makeText(this, "Removed " + d.label, Toast.LENGTH_SHORT).show();
    }

    private void launchGame() {
        if (!checkStoragePermission()) return;
        int pos = driverSpinner.getSelectedItemPosition();
        DriverItem d = (pos >= 0 && pos < drivers.size()) ? drivers.get(pos) : drivers.get(0);
        Intent intent = new Intent(this, ArkhamActivity.class);
        if (d.dir != null && d.libName != null) {
            intent.putExtra("driver_dir", d.dir);
            intent.putExtra("driver_name", d.libName);
        }
        startActivity(intent);
    }

    private static String readText(File f) throws Exception {
        ByteArrayOutputStream bos = new ByteArrayOutputStream();
        try (FileInputStream fis = new FileInputStream(f)) {
            byte[] buf = new byte[4096];
            int n;
            while ((n = fis.read(buf)) > 0) bos.write(buf, 0, n);
        }
        return bos.toString("UTF-8");
    }

    private static void deleteRecursive(File f) {
        if (f == null || !f.exists()) return;
        if (f.isDirectory()) {
            File[] c = f.listFiles();
            if (c != null) for (File x : c) deleteRecursive(x);
        }
        f.delete();
    }
}
