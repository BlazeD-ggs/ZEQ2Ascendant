package com.n0n3m4.DIII4A;

import android.app.*;
import android.content.*;
import android.graphics.Color;
import android.net.Uri;
import android.os.*;
import android.preference.PreferenceManager;
import android.view.*;
import android.widget.*;
import android.content.res.Configuration;
import android.app.UiModeManager;
import android.content.pm.PackageManager;
import com.n0n3m4.q3e.*;
import java.io.*;
import java.util.Locale;

/** Public entry point. Advanced engine settings remain available separately. */
public class AscendantHome extends Activity {
    private static final int IMPORT = 71;
    private static final int IMPORT_MOD = 72;
    private static final String BUNDLED_DATA = "ascendant-base.zip";
    private SharedPreferences prefs;
    private TextView status;
    private LinearLayout panel;
    private boolean busy;
    private boolean autoPending;
    private boolean television;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Runnable autoStart = () -> { if (autoPending && !busy) launch(); };
    private boolean es() { return Locale.getDefault().getLanguage().equals("es"); }
    private String t(String es, String en) { return es() ? es : en; }
    private File root() { return new File(prefs.getString("q3e_datapath", new File(getExternalFilesDir(null), "ascendant").getPath())); }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        television = isTelevision();
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setNavigationBarColor(Color.rgb(5, 14, 26));
        if (television) getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,
                WindowManager.LayoutParams.FLAG_FULLSCREEN);
        prefs = PreferenceManager.getDefaultSharedPreferences(this);
        try { AscendantProfile.apply(this, false); }
        catch (Exception e) { Toast.makeText(this, e.getMessage(), Toast.LENGTH_LONG).show(); }
        SharedPreferences.Editor defaults = prefs.edit();
        if (!prefs.contains("q3e_harm_game")) defaults.putString("q3e_harm_game", "quake3");
        if (!prefs.contains("harm_game_standalone_directory")) defaults.putBoolean("harm_game_standalone_directory", true);
        if (!prefs.contains("q3e_datapath")) defaults.putString("q3e_datapath", root().getPath());
        if (!prefs.contains("harm_function_key_toolbar")) defaults.putBoolean("harm_function_key_toolbar", false);
        defaults.apply();
        if (getActionBar() != null) getActionBar().hide();
        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(Color.rgb(5, 14, 26));
        panel = new LinearLayout(this); panel.setOrientation(LinearLayout.VERTICAL);
        int pad = (int)((television ? 34 : 24) * getResources().getDisplayMetrics().density);
        panel.setPadding(pad, pad, pad, pad); scroll.addView(panel); setContentView(scroll);
        TextView title = new TextView(this); title.setText("ZEQ2: ASCENDANT");
        title.setTextSize(television ? 34 : 28); title.setTextColor(Color.rgb(54, 201, 255)); panel.addView(title);
        status = new TextView(this); status.setTextColor(Color.WHITE); status.setTextSize(17);
        status.setPadding(0, pad, 0, pad); panel.addView(status);
        Button play = button(t("Jugar", "Play"), this::launch);
        play.requestFocus();
        button(t("Importar datos (.zip)", "Import data (.zip)"), () -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*")
                .addCategory(Intent.CATEGORY_OPENABLE);
            startActivityForResult(intent, IMPORT);
        });
        button(t("Mods — instalar ZIP", "Mods — install ZIP"), () -> {
            if (!AscendantData.ready(root())) { refresh(); return; }
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*")
                .addCategory(Intent.CATEGORY_OPENABLE);
            startActivityForResult(intent, IMPORT_MOD);
        });
        button(t("Mover controles", "Arrange controls"), () -> {
            Q3EKeyCodes.InitD3Keycodes();
            Q3E.q3ei = new Q3EInterface(); Q3E.q3ei.standalone = true;
            Q3E.q3ei.InitD3(); Q3E.q3ei.SetupGame("quake3"); Q3E.q3ei.InitUIDefaultLayout(this);
            startActivity(new Intent(this, Q3EUiConfig.class).putExtra("game", "quake3"));
        });
        button(t("Restaurar controles oficiales", "Restore official controls"), () ->
            new AlertDialog.Builder(this).setMessage(t("¿Restaurar posiciones y botones oficiales?", "Restore official positions and buttons?"))
                .setNegativeButton(android.R.string.cancel, null).setPositiveButton(android.R.string.ok, (d,w) -> {
                    try { AscendantProfile.apply(this, true); refresh(); }
                    catch (Exception e) { status.setText(e.getMessage()); }
                }).show());
        button(t("Ajustes avanzados y créditos", "Advanced settings and credits"), () ->
            startActivity(new Intent(this, GameLauncher.class)));
        CheckBox automatic = new CheckBox(this); automatic.setTextColor(Color.WHITE);
        automatic.setText(t("Abrir el juego automáticamente", "Open game automatically"));
        automatic.setChecked(prefs.getBoolean("ascendant_auto_start", true)); panel.addView(automatic);
        automatic.setOnCheckedChangeListener((v, checked) -> {
            cancelAuto(); prefs.edit().putBoolean("ascendant_auto_start", checked).apply();
        });
        if (android.os.Build.VERSION.SDK_INT >= 26 && checkSelfPermission("android.permission.RECORD_AUDIO") != android.content.pm.PackageManager.PERMISSION_GRANTED)
            button(t("Permitir micr\u00f3fono para el chat de voz", "Allow microphone for voice chat"), () ->
                requestPermissions(new String[]{"android.permission.RECORD_AUDIO"}, 541));
        button(t("Permanecer en esta pantalla", "Stay on this screen"), this::refresh);
        TextView version = new TextView(this); version.setTextColor(Color.LTGRAY);
        version.setText("1.0.0 • Android r10\nPS4/Xbox Bluetooth or USB • By BlazeD_ggs"); panel.addView(version);
        refresh();
        if (state == null && (!AscendantData.ready(root()) || prefs.getInt("ascendant_data_version",0) < 1008)) {
            try {
                InputStream data = getAssets().open(BUNDLED_DATA);
                installBase(data, true);
                return;
            } catch (IOException ignored) {
                // Development APKs can still install data from the file picker.
            }
        }
        if (state == null && AscendantData.ready(root()) && automatic.isChecked()) {
            autoPending = true;
            status.setText(t("Datos listos. Abriendo el juego en 3 segundos…", "Data ready. Opening game in 3 seconds…"));
            handler.postDelayed(autoStart, 3000);
        }
    }
    private Button button(String label, Runnable action) {
        Button b = new Button(this); b.setText(label); panel.addView(b);
        if (television) {
            b.setMinHeight((int)(58 * getResources().getDisplayMetrics().density));
            b.setTextSize(18);
            b.setFocusable(true); b.setFocusableInTouchMode(true);
            b.setOnFocusChangeListener((v, focused) -> v.setAlpha(focused ? 1.0f : 0.82f));
        }
        b.setOnClickListener(v -> { cancelAuto(); if (!busy) action.run(); });
        return b;
    }
    private boolean isTelevision() {
        PackageManager pm = getPackageManager();
        if (pm.hasSystemFeature(PackageManager.FEATURE_LEANBACK)) return true;
        UiModeManager ui = (UiModeManager)getSystemService(UI_MODE_SERVICE);
        return ui != null && (ui.getCurrentModeType() == Configuration.UI_MODE_TYPE_TELEVISION);
    }
    private void cancelAuto() { autoPending = false; handler.removeCallbacks(autoStart); }
    private void refresh() {
        status.setText(AscendantData.ready(root()) ?
            (television ? t("Listo. Usa el mando PS4/Xbox para navegar y jugar.", "Ready. Use a PS4/Xbox controller to navigate and play.") : t("Listo para jugar.", "Ready to play.")) :
            t("Los archivos del juego se preparan desde este APK la primera vez que lo abres.",
              "Game files are prepared from this APK the first time you open it."));
    }
    private void launch() {
        cancelAuto();
        if (!AscendantData.ready(root())) { refresh(); return; }
        try { AscendantPatch.apply(this, root(), false); }
        catch (IOException e) { status.setText(t("No se pudo actualizar: ", "Update failed: ") + e.getMessage()); return; }
        int cap = 900;
        File profile = new File(root(),"quake3/.zeq2ascendant/ZEQ2/zeq2config.cfg");
        if (profile.isFile()) {
            try (BufferedReader reader = new BufferedReader(new FileReader(profile))) {
                String line;
                while ((line = reader.readLine()) != null) {
                    String[] fields = line.trim().replace("\"","").split("\\s+");
                    if (fields.length == 3 && "seta".equalsIgnoreCase(fields[0])
                            && "r_mobileHeight".equalsIgnoreCase(fields[1])) {
                        switch (fields[2]) {
                            case "480": cap = 480; break;
                            case "720": cap = 720; break;
                            case "1080": cap = 1080; break;
                            default: cap = 900;
                        }
                    }
                }
            } catch (IOException ignored) { /* Default to balanced. */ }
        }
        prefs.edit().putInt("ascendant_render_cap",cap).apply();
        startActivity(new Intent(this, Q3EMain.class).putExtra("game", "quake3"));
        finish();
    }
    @Override protected void onPause() { cancelAuto(); super.onPause(); }
    @Override protected void onDestroy() { cancelAuto(); super.onDestroy(); }
    @Override public void onBackPressed() { if (!busy) super.onBackPressed(); }
    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if ((request != IMPORT && request != IMPORT_MOD) || result != RESULT_OK || data == null || data.getData() == null) return;
        final Uri uri = data.getData();
        try {
            InputStream source = getContentResolver().openInputStream(uri);
            if (source == null) throw new IOException("Cannot open ZIP");
            if (request == IMPORT_MOD) installMod(source);
            else installBase(source, false);
        } catch (IOException e) {
            status.setText(t("No se pudo abrir el ZIP: ", "Could not open ZIP: ") + e.getMessage());
        }
    }

    private void installMod(InputStream source) {
        busy = true;
        setRequestedOrientation(android.content.pm.ActivityInfo.SCREEN_ORIENTATION_LOCKED);
        status.setText(t("Validando el pack…", "Validating pack…"));
        new Thread(() -> {
            try {
                AscendantMods.Result result = AscendantMods.install(source, root());
                runOnUiThread(() -> {
                    busy = false;
                    boolean portuguese = Locale.getDefault().getLanguage().equals("pt");
                    String summary = portuguese
                        ? "Arquivos novos: " + result.added + ". Existentes preservados: " + result.kept + "."
                        : t("Archivos nuevos: ", "New files: ") + result.added +
                          t(". Existentes conservados: ", ". Existing files kept: ") + result.kept + ".";
                    status.setText(summary);
                });
            } catch (IOException e) {
                runOnUiThread(() -> {
                    busy = false;
                    status.setText(t("No se pudo instalar: ", "Install failed: ") + e.getMessage());
                });
            } finally {
                try { source.close(); } catch (IOException ignored) {}
            }
        }, "AscendantModImport").start();
    }

    private void copyUserFiles(File src, File dest) throws IOException {
        if (!src.exists() || !src.getCanonicalFile().equals(src.getAbsoluteFile())) return;
        if (src.isDirectory()) {
            String name = src.getName();
            if ("vm".equalsIgnoreCase(name)) return;
            File[] entries = src.listFiles();
            if (entries == null) throw new IOException("Could not read previous profile");
            for (File child : entries) copyUserFiles(child,new File(dest,child.getName()));
            return;
        }
        String name = src.getName();
        if (name.endsWith(".log") || name.endsWith(".pid") || name.endsWith(".tmp")) return;
        if (!dest.getParentFile().isDirectory() && !dest.getParentFile().mkdirs()) throw new IOException("Profile directory");
        try (FileInputStream in = new FileInputStream(src); FileOutputStream out = new FileOutputStream(dest)) {
            byte[] buffer = new byte[65536];
            int read;
            while ((read = in.read(buffer)) != -1) out.write(buffer,0,read);
        }
    }

    private void installBase(InputStream source, boolean bundled) {
        busy = true;
        // Keep this Activity stable while extraction runs; rotation must not start a second import.
        setRequestedOrientation(android.content.pm.ActivityInfo.SCREEN_ORIENTATION_LOCKED);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        status.setText(t("Preparando datos…", "Preparing data…"));
        new Thread(() -> {
            try {
                File installed = AscendantData.install(source, new File(getExternalFilesDir(null), "ascendant"), bytes ->
                    runOnUiThread(() -> status.setText(t("Importando: ", "Importing: ") + bytes / (1024 * 1024) + " MB")), bundled ? getAssets().open("ascendant-copies.tsv") : null);
                if (bundled && AscendantData.ready(root())) {
                    File old = new File(root(), "quake3");
                    copyUserFiles(new File(old, ".zeq2ascendant"), new File(installed, "quake3/.zeq2ascendant"));
                    File[] mods = new File(old, "ZEQ2").listFiles((dir, name) -> name.startsWith("asc_mod_") && name.endsWith(".pk3"));
                    if (mods != null) for (File mod : mods)
                        copyUserFiles(mod, new File(installed, "quake3/ZEQ2/" + mod.getName()));
                }
                AscendantPatch.apply(this, installed, true);
                if(!prefs.edit().putString("q3e_datapath", installed.getPath()).putBoolean("harm_game_standalone_directory", true)
                    .putInt("ascendant_data_version",1008).commit()) throw new IOException("Cannot save data path");
                runOnUiThread(() -> { busy = false; getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); refresh(); });
            } catch (Exception e) {
                runOnUiThread(() -> { busy = false; getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                    status.setText(t("No se pudo importar: ", "Import failed: ") + e.getMessage()); });
            }
        }, "AscendantImport").start();
    }
}
