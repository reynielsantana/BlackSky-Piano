package com.blacksky.piano;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.AlertDialog;
import android.app.admin.DevicePolicyManager;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ActivityInfo;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.media.midi.MidiDevice;
import android.media.midi.MidiDeviceInfo;
import android.media.midi.MidiManager;
import android.media.midi.MidiOutputPort;
import android.media.midi.MidiReceiver;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.text.InputType;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.GridLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

public class MainActivity extends Activity {
    static final int BG = Color.rgb(10, 16, 28), PANEL = Color.rgb(18, 28, 46),
            PANEL2 = Color.rgb(24, 38, 62), CYAN = Color.rgb(47, 212, 255),
            TEXT = Color.rgb(238, 246, 255), MUTED = Color.rgb(154, 178, 205),
            AMBER = Color.rgb(255, 176, 32), RED = Color.rgb(255, 82, 82);
    static final String[] CATEGORIES = {"Piano", "Piano eléctrico", "Órgano", "Cuerdas", "Pad", "Bajo", "Sample", "Favoritos"};
    static final String[] MODES = {"Interpretar", "Capas", "Setlist", "Biblioteca", "Grabadora", "Metrónomo", "Ajustes"};
    static final int REQ_BSPIANO = 1, REQ_SETLIST_IN = 2, REQ_SETLIST_OUT = 3, REQ_WAV_OUT = 4;

    SharedPreferences prefs;
    FrameLayout content;
    TextView patchTitle, patchSub, statusLine, clockView;
    Button favButton, recordButton, metroButton;
    KnobView[] knobs = new KnobView[5];
    KeyboardView keyboard;
    LayerBarsView layerBars;
    LinearLayout categoryRow;
    String mode = "Interpretar", category = "Piano";
    int octave = 0;
    boolean kioskLocked = false;
    final Handler handler = new Handler(Looper.getMainLooper());
    MidiManager midiManager;
    final List<MidiDevice> openMidi = new ArrayList<>();
    String midiStatus = "MIDI: sin controlador";
    long lastMidiAt = 0;

    int dp(float v) { return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics()); }

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        prefs = getSharedPreferences("blacksky", MODE_PRIVATE);
        try { KioskPolicy.applyPolicies(this); } catch (Throwable t) { logError("kiosco", t); }
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (!Native.loaded()) { showFatalError("No se pudo cargar el motor de sonido.", Native.loadError); return; }
        try { Native.nativeInit(); }
        catch (Throwable t) { showFatalError("El motor de sonido no pudo iniciar.", t.toString()); return; }
        try {
            String savedSetlist = prefs.getString("setlistJson", null);
            if (savedSetlist != null) Native.nativeLoadSetlistJson(savedSetlist);
        } catch (Throwable t) { logError("setlist", t); }
        try {
            String samplePath = prefs.getString("samplePath", null);
            if (samplePath != null && new File(samplePath).exists()) Native.nativeLoadBspiano(samplePath);
        } catch (Throwable t) { logError("bspiano", t); }
        try {
            buildUi();
            showMode("Interpretar");
        } catch (Throwable t) { showFatalError("La pantalla principal no pudo abrir.", t.toString()); return; }
        try { startMidi(); } catch (Throwable t) { midiStatus = "MIDI: no disponible"; logError("midi", t); }
        handler.post(ticker);
    }

    @Override protected void onResume() {
        super.onResume();
        immersive();
        try { ensureKioskLock(); } catch (Throwable t) { logError("kiosco", t); }
        if (!Native.loaded()) return;
        try {
            boolean ok = Native.nativeStartAudio();
            if (!ok) toast("Audio no disponible: revisa Ajustes y toca Reintentar audio");
        } catch (Throwable t) { logError("audio", t); toast("Audio no disponible en esta tablet"); }
        try { refreshHeader(); } catch (Throwable t) { logError("header", t); }
    }
    @Override protected void onPause() {
        saveState();
        super.onPause();
    }
    @Override protected void onDestroy() {
        saveState();
        if (Native.loaded()) try { Native.nativeAllNotesOff(); Native.nativeStopAudio(); } catch (Throwable ignored) {}
        for (MidiDevice d : openMidi) { try { d.close(); } catch (Exception ignored) {} }
        super.onDestroy();
    }
    @Override public void onBackPressed() {
        if (!"Interpretar".equals(mode)) { showMode("Interpretar"); return; }
        if (kioskLocked) { toast("Modo kiosco: sal con PIN en Ajustes"); return; }
        super.onBackPressed();
    }
    void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }
    void saveState() {
        if (prefs == null || !Native.loaded()) return;
        try { prefs.edit().putString("setlistJson", Native.nativeSetlistJson()).apply(); } catch (Throwable ignored) {}
    }
    void logError(String where, Throwable t) {
        android.util.Log.e("BlackSky", where, t);
        try { prefs.edit().putString("ultimoError", where + ": " + t).apply(); } catch (Throwable ignored) {}
    }
    void showFatalError(String title, String detail) {
        logError("arranque", new RuntimeException(title + " " + detail));
        LinearLayout root = col(); root.setBackgroundColor(BG); root.setPadding(dp(40), dp(40), dp(40), dp(40));
        root.addView(tv("BlackSky Piano", 34, CYAN, true), lp(-1, -2, 0));
        root.addView(tv(title, 26, TEXT, true), lp(-1, -2, 0));
        root.addView(tv("La aplicación no se cerró: este es el motivo. Si se repite, mándale este texto a Elvis/Ayudin.", 18, MUTED, false), lp(-1, -2, 0));
        TextView d = tv(detail == null ? "" : detail, 15, AMBER, false); d.setTextIsSelectable(true);
        root.addView(d, lp(-1, 0, 1));
        root.addView(btn("Reintentar", v -> recreate()), lp(-1, dp(64), 0));
        setContentView(root);
    }
    void toast(String s) { Toast.makeText(this, s, Toast.LENGTH_LONG).show(); }

    TextView tv(String text, float sp, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setText(text); t.setTextSize(sp); t.setTextColor(color);
        t.setGravity(Gravity.CENTER_VERTICAL);
        if (bold) t.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        return t;
    }
    Button btn(String text, View.OnClickListener click) {
        Button b = new Button(this);
        b.setText(text); b.setTextSize(16); b.setTextColor(TEXT);
        b.setBackgroundColor(PANEL2); b.setAllCaps(false);
        b.setMinHeight(dp(52)); b.setPadding(dp(14), dp(6), dp(14), dp(6));
        if (click != null) b.setOnClickListener(click);
        return b;
    }
    LinearLayout row() { LinearLayout l = new LinearLayout(this); l.setOrientation(LinearLayout.HORIZONTAL); return l; }
    LinearLayout col() { LinearLayout l = new LinearLayout(this); l.setOrientation(LinearLayout.VERTICAL); return l; }
    LinearLayout.LayoutParams lp(int w, int h, float weight) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(w, h, weight);
        p.setMargins(dp(4), dp(4), dp(4), dp(4)); return p;
    }

    void buildUi() {
        LinearLayout root = col();
        root.setBackgroundColor(BG);
        // Barra superior
        LinearLayout top = row(); top.setBackgroundColor(PANEL); top.setPadding(dp(10), dp(4), dp(10), dp(4));
        TextView logo = tv("BlackSky Piano OS", 20, CYAN, true);
        logo.setOnLongClickListener(v -> { askExitKiosk(); return true; });
        top.addView(logo, lp(-2, -2, 0));
        clockView = tv("", 16, MUTED, false); clockView.setGravity(Gravity.CENTER);
        top.addView(clockView, lp(0, -2, 1));
        statusLine = tv("", 14, MUTED, false); statusLine.setGravity(Gravity.END | Gravity.CENTER_VERTICAL);
        top.addView(statusLine, lp(0, -2, 2));
        root.addView(top, lp(-1, -2, 0));
        // Categorias
        categoryRow = row();
        HorizontalScrollView catScroll = new HorizontalScrollView(this);
        catScroll.addView(categoryRow);
        root.addView(catScroll, lp(-1, -2, 0));
        buildCategories();
        // Contenido
        content = new FrameLayout(this);
        root.addView(content, lp(-1, 0, 1));
        // Barra inferior de modos
        LinearLayout modes = row(); modes.setBackgroundColor(PANEL);
        for (String m : MODES) {
            Button b = btn(m, v -> showMode(m));
            b.setTag("mode:" + m);
            modes.addView(b, lp(0, dp(58), 1));
        }
        root.addView(modes, lp(-1, -2, 0));
        setContentView(root);
    }
    void buildCategories() {
        categoryRow.removeAllViews();
        for (String c : CATEGORIES) {
            Button b = btn(c, v -> { category = c; buildCategories(); showSounds(); });
            if (c.equals(category)) { b.setBackgroundColor(CYAN); b.setTextColor(Color.BLACK); }
            categoryRow.addView(b, lp(-2, dp(52), 0));
        }
    }
    void refreshHeader() {
        if (patchTitle == null) return;
        int idx = Native.nativeCurrentPatch();
        patchTitle.setText(String.format(Locale.US, "%03d  %s", idx + 1, Native.nativePatchName(idx)));
        int tr = Native.nativeTranspose();
        patchSub.setText(categoryOfCurrent() + "   ·   Transposición " + (tr >= 0 ? "+" : "") + tr
                + "   ·   Octava " + (octave >= 0 ? "+" : "") + octave
                + "   ·   " + Native.nativeSampleStatus());
        if (favButton != null) favButton.setText(isFavorite(Native.nativePatchName(idx)) ? "★" : "☆");
        if (layerBars != null) layerBars.invalidate();
    }
    String categoryOfCurrent() {
        String name = Native.nativePatchName(Native.nativeCurrentPatch());
        for (int i = 0; i < Native.nativeBankCount(); i++)
            if (Native.nativeBankName(i).equals(name)) return Native.nativeBankCategory(i);
        return "Setlist";
    }
    Set<String> favorites() { return new HashSet<>(prefs.getStringSet("favoritos", new HashSet<>())); }
    boolean isFavorite(String name) { return favorites().contains(name); }
    void toggleFavorite() {
        String name = Native.nativePatchName(Native.nativeCurrentPatch());
        Set<String> f = favorites();
        if (f.contains(name)) f.remove(name); else f.add(name);
        prefs.edit().putStringSet("favoritos", f).apply();
        refreshHeader();
    }

    void showMode(String m) {
        mode = m;
        content.removeAllViews();
        patchTitle = null; layerBars = null; keyboard = null;
        switch (m) {
            case "Capas": content.addView(layersView()); break;
            case "Setlist": content.addView(setlistView()); break;
            case "Biblioteca": content.addView(libraryView()); break;
            case "Grabadora": content.addView(recorderView()); break;
            case "Metrónomo": content.addView(metronomeView()); break;
            case "Ajustes": content.addView(settingsView()); break;
            default: content.addView(playView()); break;
        }
        refreshHeader();
    }

    View playView() {
        LinearLayout root = col(); root.setPadding(dp(10), dp(4), dp(10), dp(4));
        LinearLayout head = row();
        Button prev = btn("◀ Anterior", v -> { Native.nativeSelectPatch(Native.nativeCurrentPatch() - 1); afterPatchChange(); });
        Button next = btn("Siguiente ▶", v -> { Native.nativeSelectPatch(Native.nativeCurrentPatch() + 1); afterPatchChange(); });
        LinearLayout titles = col();
        patchTitle = tv("", 44, TEXT, true);
        patchSub = tv("", 16, MUTED, false);
        titles.addView(patchTitle); titles.addView(patchSub);
        favButton = btn("☆", v -> toggleFavorite()); favButton.setTextSize(28);
        head.addView(prev, lp(dp(150), dp(76), 0));
        head.addView(titles, lp(0, -2, 1));
        head.addView(favButton, lp(dp(76), dp(76), 0));
        head.addView(next, lp(dp(150), dp(76), 0));
        root.addView(head, lp(-1, -2, 0));
        layerBars = new LayerBarsView(this);
        root.addView(layerBars, lp(-1, dp(96), 0));
        LinearLayout controls = row();
        String[] knobNames = {"Volumen", "Brillo", "Reverb", "Chorus", "Delay"};
        float[] fx = Native.nativeFxValues();
        for (int i = 0; i < 5; i++) {
            knobs[i] = new KnobView(this, knobNames[i], i);
            knobs[i].setFromFx(fx[i]);
            controls.addView(knobs[i], lp(0, dp(128), 1));
        }
        LinearLayout side = col();
        recordButton = btn(Native.nativeIsRecording() ? "■ Grabando" : "● Grabar", v -> toggleRecord());
        recordButton.setTextColor(Native.nativeIsRecording() ? RED : TEXT);
        metroButton = btn("Metrónomo", v -> showMode("Metrónomo"));
        LinearLayout oct = row();
        oct.addView(btn("Oct −", v -> { octave = Math.max(-3, octave - 1); refreshHeader(); }), lp(0, dp(52), 1));
        oct.addView(btn("Oct +", v -> { octave = Math.min(3, octave + 1); refreshHeader(); }), lp(0, dp(52), 1));
        side.addView(recordButton, lp(-1, dp(56), 0));
        side.addView(metroButton, lp(-1, dp(56), 0));
        side.addView(oct, lp(-1, -2, 0));
        controls.addView(side, lp(0, -2, 1.4f));
        root.addView(controls, lp(-1, -2, 0));
        keyboard = new KeyboardView(this);
        root.addView(keyboard, lp(-1, 0, 1));
        return root;
    }
    void afterPatchChange() {
        float[] fx = Native.nativeFxValues();
        for (int i = 0; i < 5; i++) if (knobs[i] != null) knobs[i].setFromFx(fx[i]);
        refreshHeader(); saveState();
    }
    void applyKnobs() {
        float[] v = new float[5];
        for (int i = 0; i < 5; i++) v[i] = knobs[i].fxValue();
        Native.nativeSetFx(v[0], v[1], v[2], v[3], v[4]);
    }
    void toggleRecord() {
        boolean on = !Native.nativeIsRecording();
        Native.nativeRecord(on);
        if (recordButton != null) {
            recordButton.setText(on ? "■ Grabando" : "● Grabar");
            recordButton.setTextColor(on ? RED : TEXT);
        }
        toast(on ? "Grabando…" : "Grabación detenida: " + String.format(Locale.US, "%.1f", Native.nativeRecordSeconds()) + " s");
    }

    void showSounds() {
        mode = "Sonidos";
        content.removeAllViews();
        ScrollView scroll = new ScrollView(this);
        LinearLayout root = col(); root.setPadding(dp(10), dp(6), dp(10), dp(6));
        root.addView(tv(category, 32, TEXT, true), lp(-1, -2, 0));
        GridLayout grid = new GridLayout(this);
        grid.setColumnCount(3);
        if ("Favoritos".equals(category)) {
            Set<String> favs = favorites();
            boolean any = false;
            for (int i = 0; i < Native.nativePatchCount(); i++) {
                String name = Native.nativePatchName(i);
                if (!favs.contains(name)) continue;
                any = true;
                final int idx = i;
                Button b = btn("★ " + name, v -> { Native.nativeSelectPatch(idx); showMode("Interpretar"); });
                b.setTextSize(20);
                GridLayout.LayoutParams gp = new GridLayout.LayoutParams();
                gp.width = 0; gp.height = dp(84); gp.columnSpec = GridLayout.spec(GridLayout.UNDEFINED, 1f);
                gp.setMargins(dp(5), dp(5), dp(5), dp(5));
                grid.addView(b, gp);
            }
            if (!any) root.addView(tv("Sin favoritos todavía. Marca ★ en Interpretar.", 18, MUTED, false), lp(-1, -2, 0));
        } else {
            for (int i = 0; i < Native.nativeBankCount(); i++) {
                if (!Native.nativeBankCategory(i).equals(category)) continue;
                final int idx = i;
                Button b = btn(Native.nativeBankName(i), v -> {
                    Native.nativeLoadBank(idx); saveState(); showMode("Interpretar");
                });
                b.setTextSize(20);
                GridLayout.LayoutParams gp = new GridLayout.LayoutParams();
                gp.width = 0; gp.height = dp(84); gp.columnSpec = GridLayout.spec(GridLayout.UNDEFINED, 1f);
                gp.setMargins(dp(5), dp(5), dp(5), dp(5));
                grid.addView(b, gp);
            }
        }
        root.addView(grid, lp(-1, -2, 0));
        scroll.addView(root);
        content.addView(scroll);
    }

    JSONArray layers() {
        try { return new JSONArray(Native.nativeLayersJson()); }
        catch (Exception e) { return new JSONArray(); }
    }
    View layersView() {
        ScrollView scroll = new ScrollView(this);
        LinearLayout root = col(); root.setPadding(dp(12), dp(8), dp(12), dp(8));
        root.addView(tv("Capas y splits — " + Native.nativePatchName(Native.nativeCurrentPatch()), 30, TEXT, true), lp(-1, -2, 0));
        layerBars = new LayerBarsView(this);
        root.addView(layerBars, lp(-1, dp(130), 0));
        JSONArray ls = layers();
        for (int i = 0; i < ls.length(); i++) {
            JSONObject l = ls.optJSONObject(i); if (l == null) continue;
            final int idx = i;
            LinearLayout card = col(); card.setBackgroundColor(PANEL); card.setPadding(dp(10), dp(6), dp(10), dp(6));
            String range = noteName(l.optInt("keyLow")) + " – " + noteName(l.optInt("keyHigh"));
            card.addView(tv((i + 1) + ". " + l.optString("name") + "    " + range, 20, TEXT, true), lp(-1, -2, 0));
            LinearLayout controls = row();
            TextView volLabel = tv(String.format(Locale.US, "%.0f dB", l.optDouble("volumeDb")), 16, MUTED, false);
            SeekBar vol = new SeekBar(this);
            vol.setMax(36); vol.setProgress((int) Math.round(l.optDouble("volumeDb") + 24));
            final boolean[] mute = {l.optBoolean("mute")}, solo = {l.optBoolean("solo")};
            vol.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onProgressChanged(SeekBar s, int p, boolean user) {
                    float db = p - 24;
                    volLabel.setText(String.format(Locale.US, "%.0f dB", db));
                    Native.nativeSetLayer(idx, db, mute[0], solo[0]);
                    if (layerBars != null) layerBars.invalidate();
                }
                public void onStartTrackingTouch(SeekBar s) {}
                public void onStopTrackingTouch(SeekBar s) { saveState(); }
            });
            Button muteB = btn(mute[0] ? "M ✓" : "M", v -> {
                mute[0] = !mute[0]; ((Button) v).setText(mute[0] ? "M ✓" : "M");
                Native.nativeSetLayer(idx, vol.getProgress() - 24, mute[0], solo[0]); saveState();
                if (layerBars != null) layerBars.invalidate();
            });
            Button soloB = btn(solo[0] ? "S ✓" : "S", v -> {
                solo[0] = !solo[0]; ((Button) v).setText(solo[0] ? "S ✓" : "S");
                Native.nativeSetLayer(idx, vol.getProgress() - 24, mute[0], solo[0]); saveState();
                if (layerBars != null) layerBars.invalidate();
            });
            Button del = btn("Quitar", v -> { Native.nativeRemoveLayer(idx); saveState(); showMode("Capas"); });
            controls.addView(tv("Volumen", 16, MUTED, false), lp(-2, -2, 0));
            controls.addView(vol, lp(0, dp(52), 1));
            controls.addView(volLabel, lp(dp(70), -2, 0));
            controls.addView(muteB, lp(dp(80), dp(52), 0));
            controls.addView(soloB, lp(dp(80), dp(52), 0));
            controls.addView(del, lp(dp(110), dp(52), 0));
            card.addView(controls, lp(-1, -2, 0));
            root.addView(card, lp(-1, -2, 0));
        }
        LinearLayout actions = row();
        actions.addView(btn("Split en Do central", v -> { Native.nativeSplitAt(60); saveState(); showMode("Capas"); }), lp(0, dp(56), 1));
        String[] instNames = {"Piano de cola", "Piano brillante", "Rhodes", "Pad", "Cuerdas", "Órgano", "Bajo", "Sample"};
        actions.addView(btn("Añadir capa…", v -> new AlertDialog.Builder(this)
                .setTitle("Añadir capa").setItems(instNames, (d, w) -> {
                    Native.nativeAddLayer(w); saveState(); showMode("Capas");
                }).show()), lp(0, dp(56), 1));
        root.addView(actions, lp(-1, -2, 0));
        scroll.addView(root);
        return scroll;
    }
    static String noteName(int midi) {
        String[] n = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};
        return n[((midi % 12) + 12) % 12] + (midi / 12 - 1);
    }

    View setlistView() {
        ScrollView scroll = new ScrollView(this);
        LinearLayout root = col(); root.setPadding(dp(12), dp(8), dp(12), dp(8));
        root.addView(tv("Setlist", 30, TEXT, true), lp(-1, -2, 0));
        for (int i = 0; i < Native.nativePatchCount(); i++) {
            final int idx = i;
            Button b = btn(String.format(Locale.US, "%03d  %s", i + 1, Native.nativePatchName(i)),
                    v -> { Native.nativeSelectPatch(idx); saveState(); showMode("Interpretar"); });
            b.setTextSize(20); b.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
            if (i == Native.nativeCurrentPatch()) { b.setBackgroundColor(CYAN); b.setTextColor(Color.BLACK); }
            root.addView(b, lp(-1, dp(60), 0));
        }
        LinearLayout a1 = row();
        a1.addView(btn("Duplicar", v -> { Native.nativeDuplicatePatch(); saveState(); showMode("Setlist"); }), lp(0, dp(56), 1));
        a1.addView(btn("Renombrar", v -> renamePatch()), lp(0, dp(56), 1));
        a1.addView(btn("Subir", v -> { Native.nativeMovePatch(-1); saveState(); showMode("Setlist"); }), lp(0, dp(56), 1));
        a1.addView(btn("Bajar", v -> { Native.nativeMovePatch(1); saveState(); showMode("Setlist"); }), lp(0, dp(56), 1));
        a1.addView(btn("Borrar", v -> { Native.nativeDeletePatch(); saveState(); showMode("Setlist"); }), lp(0, dp(56), 1));
        root.addView(a1, lp(-1, -2, 0));
        LinearLayout a2 = row();
        a2.addView(btn("Importar setlist JSON", v -> openDocument(REQ_SETLIST_IN, "application/json")), lp(0, dp(56), 1));
        a2.addView(btn("Exportar setlist JSON", v -> createDocument(REQ_SETLIST_OUT, "blacksky-setlist.json", "application/json")), lp(0, dp(56), 1));
        root.addView(a2, lp(-1, -2, 0));
        scroll.addView(root);
        return scroll;
    }
    void renamePatch() {
        EditText input = new EditText(this);
        input.setText(Native.nativePatchName(Native.nativeCurrentPatch()));
        new AlertDialog.Builder(this).setTitle("Renombrar patch").setView(input)
                .setPositiveButton("Guardar", (d, w) -> {
                    Native.nativeRenamePatch(input.getText().toString().trim()); saveState(); showMode("Setlist");
                }).setNegativeButton("Cancelar", null).show();
    }

    View libraryView() {
        LinearLayout root = col(); root.setPadding(dp(16), dp(10), dp(16), dp(10));
        root.addView(tv("Biblioteca .bspiano", 30, TEXT, true), lp(-1, -2, 0));
        root.addView(tv("Instrumento cargado: " + Native.nativeSampleStatus(), 20, CYAN, false), lp(-1, -2, 0));
        root.addView(tv("Importa un instrumento creado con BlackSky Sample. Se copia a la tablet y queda cargado al encender. "
                + "Para tocarlo elige la categoría Sample.", 18, MUTED, false), lp(-1, -2, 0));
        root.addView(btn("Importar instrumento .bspiano", v -> openDocument(REQ_BSPIANO, "*/*")), lp(-1, dp(72), 0));
        File dir = new File(getFilesDir(), "instruments");
        File[] files = dir.listFiles();
        if (files != null) for (File f : files) {
            Button b = btn(f.getName(), v -> loadSampleFile(f));
            b.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
            root.addView(b, lp(-1, dp(56), 0));
        }
        return root;
    }
    void loadSampleFile(File f) {
        String result = Native.nativeLoadBspiano(f.getAbsolutePath());
        prefs.edit().putString("samplePath", f.getAbsolutePath()).apply();
        toast(result);
        showMode("Biblioteca");
    }

    View recorderView() {
        LinearLayout root = col(); root.setPadding(dp(16), dp(10), dp(16), dp(10));
        root.addView(tv("Grabadora", 30, TEXT, true), lp(-1, -2, 0));
        TextView info = tv("", 20, MUTED, false); info.setTag("recInfo");
        root.addView(info, lp(-1, -2, 0));
        Button rec = btn(Native.nativeIsRecording() ? "■ Detener" : "● Grabar", v -> { toggleRecord(); showMode("Grabadora"); });
        rec.setTextSize(24);
        root.addView(rec, lp(-1, dp(84), 0));
        root.addView(btn("▶ Reproducir", v -> Native.nativePlayRecording()), lp(-1, dp(64), 0));
        root.addView(btn("Exportar WAV 24-bit", v -> createDocument(REQ_WAV_OUT, "blacksky-grabacion.wav", "audio/wav")), lp(-1, dp(64), 0));
        keyboard = new KeyboardView(this);
        root.addView(keyboard, lp(-1, 0, 1));
        return root;
    }

    double bpm = 72; int beats = 4; long lastTap = 0;
    View metronomeView() {
        LinearLayout root = col(); root.setPadding(dp(16), dp(10), dp(16), dp(10));
        root.addView(tv("Metrónomo", 30, TEXT, true), lp(-1, -2, 0));
        TextView bpmView = tv(String.format(Locale.US, "%.0f BPM · %d/4", bpm, beats), 40, CYAN, true);
        bpmView.setGravity(Gravity.CENTER);
        root.addView(bpmView, lp(-1, -2, 0));
        TextView beatView = tv("● ○ ○ ○", 36, MUTED, false);
        beatView.setGravity(Gravity.CENTER); beatView.setTag("beatView");
        root.addView(beatView, lp(-1, -2, 0));
        SeekBar slider = new SeekBar(this);
        slider.setMax(210); slider.setProgress((int) bpm - 30);
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar s, int p, boolean user) {
                bpm = p + 30;
                bpmView.setText(String.format(Locale.US, "%.0f BPM · %d/4", bpm, beats));
                Native.nativeMetronome(metroRunning, bpm, beats);
            }
            public void onStartTrackingTouch(SeekBar s) {}
            public void onStopTrackingTouch(SeekBar s) {}
        });
        root.addView(slider, lp(-1, dp(64), 0));
        LinearLayout a = row();
        a.addView(btn(metroRunning ? "■ Detener" : "▶ Iniciar", v -> {
            metroRunning = !metroRunning;
            Native.nativeMetronome(metroRunning, bpm, beats);
            showMode("Metrónomo");
        }), lp(0, dp(72), 1));
        a.addView(btn("Tap tempo", v -> {
            long now = System.currentTimeMillis();
            if (lastTap > 0 && now - lastTap < 3000) {
                bpm = Math.max(30, Math.min(240, 60000.0 / (now - lastTap)));
                slider.setProgress((int) bpm - 30);
            }
            lastTap = now;
        }), lp(0, dp(72), 1));
        a.addView(btn("Compás: " + beats + "/4", v -> {
            beats = beats >= 6 ? 2 : beats + 1;
            Native.nativeMetronome(metroRunning, bpm, beats);
            showMode("Metrónomo");
        }), lp(0, dp(72), 1));
        root.addView(a, lp(-1, -2, 0));
        keyboard = new KeyboardView(this);
        root.addView(keyboard, lp(-1, 0, 1));
        return root;
    }
    boolean metroRunning = false;

    View settingsView() {
        ScrollView scroll = new ScrollView(this);
        LinearLayout root = col(); root.setPadding(dp(16), dp(10), dp(16), dp(10));
        root.addView(tv("Ajustes", 30, TEXT, true), lp(-1, -2, 0));
        int sr = Native.nativeSampleRate(), buf = Native.nativeBufferFrames();
        root.addView(tv("Audio AAudio baja latencia: " + sr + " Hz · buffer " + buf + " frames"
                + (sr > 0 ? String.format(Locale.US, " (%.1f ms de buffer)", buf * 1000.0 / sr) : ""), 18, MUTED, false), lp(-1, -2, 0));
        root.addView(tv(midiStatus, 18, MUTED, false), lp(-1, -2, 0));
        LinearLayout tr = row();
        tr.addView(tv("Transposición: " + Native.nativeTranspose(), 20, TEXT, false), lp(0, -2, 1));
        tr.addView(btn("−", v -> { Native.nativeSetTranspose(Native.nativeTranspose() - 1); showMode("Ajustes"); }), lp(dp(90), dp(56), 0));
        tr.addView(btn("+", v -> { Native.nativeSetTranspose(Native.nativeTranspose() + 1); showMode("Ajustes"); }), lp(dp(90), dp(56), 0));
        root.addView(tr, lp(-1, -2, 0));
        root.addView(tv("Modo kiosco / sistema operativo", 24, CYAN, true), lp(-1, -2, 0));
        boolean deviceOwner = KioskPolicy.isDeviceOwner(this);
        if (deviceOwner) {
            root.addView(tv("Kiosco fuerte ACTIVO: BlackSky es dueño del dispositivo. "
                    + "Sube solo al encender, bloqueado en pantalla completa, sin barra de estado "
                    + "ni notificaciones, sin pantalla de bloqueo y sin poder desinstalarse. "
                    + "La pantalla se mantiene encendida mientras carga.", 18, CYAN, false), lp(-1, -2, 0));
            root.addView(tv("Salir temporalmente: «Salir del kiosco» con PIN (por defecto 1234, cámbialo abajo) "
                    + "o mantén presionado el logo BlackSky arriba. Al reiniciar la tablet el kiosco se rearma solo.\n"
                    + "Revertir del todo: «Quitar dueño del dispositivo y revertir» con PIN; Android queda normal "
                    + "y ya puedes desinstalar BlackSky.\n"
                    + "Actualizar BlackSky: sal con PIN, instala el APK nuevo encima y vuelve a bloquear.", 18, MUTED, false), lp(-1, -2, 0));
        } else {
            root.addView(tv("Estado: kiosco normal (pantalla de inicio + fijar pantalla). "
                    + "BlackSky todavía NO es dueño del dispositivo.", 18, AMBER, false), lp(-1, -2, 0));
            root.addView(tv("1) Pon BlackSky como pantalla de inicio: botón siguiente y elige BlackSky Piano.\n"
                    + "2) Al encender la tablet subirá directo en BlackSky (arranque automático).\n"
                    + "3) Para salir: «Salir del kiosco» con PIN (por defecto 1234, cámbialo abajo) "
                    + "o mantén presionado el logo BlackSky arriba.\n"
                    + "Revertir: elige otra pantalla de inicio en Ajustes de Android o desinstala BlackSky; "
                    + "Android vuelve a la normalidad, sin root y sin ROM.", 18, MUTED, false), lp(-1, -2, 0));
            root.addView(tv("Kiosco fuerte (dueño del dispositivo): bloquea de verdad la salida, la barra de "
                    + "estado, las notificaciones y la desinstalación. Se activa una sola vez desde una computadora:\n"
                    + "• La tablet debe estar sin cuentas (recién restablecida o sin cuenta Google añadida); "
                    + "si tiene cuentas, Android rechaza el comando.\n"
                    + "• Activa Depuración USB en Opciones de desarrollador, conecta por USB e instala BlackSky.\n"
                    + "• Ábrelo una vez, cambia el PIN de salida y ejecuta en la computadora el comando de abajo.\n"
                    + "• Al reiniciar, BlackSky sube bloqueado como sistema operativo. Se revierte con PIN "
                    + "desde aquí mismo, sin computadora.", 18, MUTED, false), lp(-1, -2, 0));
            TextView adb = tv("adb shell dpm set-device-owner com.blacksky.piano/.BlackSkyDeviceAdminReceiver",
                    16, CYAN, true);
            adb.setTextIsSelectable(true);
            root.addView(adb, lp(-1, -2, 0));
        }
        root.addView(btn("Poner BlackSky como pantalla de inicio", v -> guarded(() -> chooseHome())), lp(-1, dp(64), 0));
        boolean auto = prefs.getBoolean("arranqueAutomatico", true);
        root.addView(btn("Arranque automático al encender: " + (auto ? "SÍ" : "NO"), v -> {
            prefs.edit().putBoolean("arranqueAutomatico", !auto).apply(); showMode("Ajustes");
        }), lp(-1, dp(56), 0));
        root.addView(btn(kioskLocked ? "Kiosco bloqueado ✓" : "Bloquear en kiosco", v -> lockKiosk()), lp(-1, dp(64), 0));
        root.addView(btn("Salir del kiosco (PIN)", v -> askExitKiosk()), lp(-1, dp(64), 0));
        root.addView(btn("Cambiar PIN de salida", v -> changePin()), lp(-1, dp(56), 0));
        if (deviceOwner)
            root.addView(btn("Quitar dueño del dispositivo y revertir (PIN)", v -> askRevertDeviceOwner()), lp(-1, dp(64), 0));
        root.addView(btn("Abrir ajustes de Android", v ->
                guarded(() -> startActivity(new Intent(Settings.ACTION_SETTINGS)))), lp(-1, dp(56), 0));
        root.addView(tv("Si olvidas el PIN: conecta la tablet a una computadora con depuración USB y ejecuta "
                + "«adb shell dpm remove-active-admin com.blacksky.piano/.BlackSkyDeviceAdminReceiver». "
                + "Último recurso: restablecer de fábrica desde recuperación (borra la tablet). "
                + "BlackSky no bloquea ninguna de las dos vías.", 15, MUTED, false), lp(-1, -2, 0));
        root.addView(tv("BlackSky Piano 0.3.2 Android · Motor modelado + samples .bspiano · MIDI USB por adaptador OTG", 15, MUTED, false), lp(-1, -2, 0));
        scroll.addView(root);
        return scroll;
    }
    void chooseHome() {
        try {
            Intent i = new Intent(Settings.ACTION_HOME_SETTINGS);
            startActivity(i);
        } catch (Exception e) {
            Intent i = new Intent(Intent.ACTION_MAIN);
            i.addCategory(Intent.CATEGORY_HOME);
            startActivity(Intent.createChooser(i, "Elige BlackSky Piano como inicio"));
        }
    }
    boolean inLockTask() {
        try {
            ActivityManager am = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
            return am != null && am.getLockTaskModeState() != ActivityManager.LOCK_TASK_MODE_NONE;
        } catch (Throwable t) { return kioskLocked; }
    }
    /** Como dueño del dispositivo, el kiosco se bloquea solo salvo salida con PIN. */
    void ensureKioskLock() {
        if (!KioskPolicy.isDeviceOwner(this)) { kioskLocked = inLockTask(); return; }
        if (prefs.getBoolean("kioscoPausado", false)) { kioskLocked = inLockTask(); return; }
        KioskPolicy.applyPolicies(this);
        if (!inLockTask()) startLockTask();
        kioskLocked = true;
    }
    void lockKiosk() {
        try {
            prefs.edit().putBoolean("kioscoPausado", false).apply();
            KioskPolicy.applyPolicies(this);
            if (!inLockTask()) startLockTask(); // sin dueño: fijar pantalla, Android pide confirmacion
            kioskLocked = true;
            toast("Kiosco activado. Sal con PIN en Ajustes.");
            if ("Ajustes".equals(mode)) showMode("Ajustes");
        } catch (Exception e) { toast("Android no permitió fijar la pantalla: " + e.getMessage()); }
    }
    /** Salida temporal con PIN: desbloquea y deja Android usable, sin quitar el dueño. */
    void exitKioskTemporarily() {
        try { stopLockTask(); } catch (Exception ignored) {}
        kioskLocked = false;
        prefs.edit().putBoolean("kioscoPausado", true).apply();
        KioskPolicy.relaxForExit(this);
    }
    void askPin(String title, Runnable onOk) {
        EditText input = new EditText(this);
        input.setInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_VARIATION_PASSWORD);
        input.setHint("PIN");
        new AlertDialog.Builder(this).setTitle(title).setView(input)
                .setPositiveButton("Aceptar", (d, w) -> {
                    String pin = prefs.getString("pinSalida", "1234");
                    if (pin.equals(input.getText().toString())) onOk.run();
                    else toast("PIN incorrecto");
                }).setNegativeButton("Cancelar", null).show();
    }
    /** Acciones que salen de BlackSky: con kiosco activo exigen PIN. */
    void guarded(Runnable action) {
        if (kioskLocked || inLockTask() || KioskPolicy.isDeviceOwner(this)) {
            askPin("PIN de salida", () -> { exitKioskTemporarily(); action.run(); });
        } else action.run();
    }
    void askExitKiosk() {
        askPin("Salir del kiosco", () -> {
            exitKioskTemporarily();
            if (KioskPolicy.isDeviceOwner(this)) {
                toast("Saliste temporalmente. BlackSky sigue como inicio y dueño del dispositivo; "
                        + "al reiniciar el kiosco se rearma. Para revertir del todo usa «Quitar dueño» en Ajustes.");
                showMode("Ajustes");
            } else {
                toast("Kiosco desbloqueado. Para volver a Android elige otra pantalla de inicio o pulsa Inicio.");
                chooseHome();
            }
        });
    }
    void askRevertDeviceOwner() {
        new AlertDialog.Builder(this).setTitle("Quitar dueño del dispositivo")
                .setMessage("Se quitan todas las políticas del kiosco fuerte y Android vuelve a la "
                        + "normalidad. Después podrás cambiar la pantalla de inicio y desinstalar BlackSky.")
                .setPositiveButton("Continuar", (d, w) -> askPin("PIN de salida", this::revertDeviceOwner))
                .setNegativeButton("Cancelar", null).show();
    }
    void revertDeviceOwner() {
        try { stopLockTask(); } catch (Exception ignored) {}
        kioskLocked = false;
        prefs.edit().putBoolean("kioscoPausado", true).apply();
        KioskPolicy.clearPolicies(this);
        try {
            DevicePolicyManager dpm = KioskPolicy.dpm(this);
            if (dpm != null && dpm.isDeviceOwnerApp(getPackageName()))
                dpm.clearDeviceOwnerApp(getPackageName());
            toast("Dueño del dispositivo quitado. Android normal: ya puedes cambiar el inicio o desinstalar BlackSky.");
        } catch (Throwable t) {
            logError("revertir", t);
            toast("No se pudo quitar el dueño: " + t.getMessage());
        }
        showMode("Ajustes");
        chooseHome();
    }
    void changePin() {
        EditText input = new EditText(this);
        input.setInputType(InputType.TYPE_CLASS_NUMBER);
        input.setHint("Nuevo PIN (4-8 dígitos)");
        new AlertDialog.Builder(this).setTitle("Cambiar PIN de salida").setView(input)
                .setPositiveButton("Guardar", (d, w) -> {
                    String p = input.getText().toString().trim();
                    if (p.length() >= 4 && p.length() <= 8) {
                        prefs.edit().putString("pinSalida", p).apply(); toast("PIN actualizado");
                    } else toast("PIN de 4 a 8 dígitos");
                }).setNegativeButton("Cancelar", null).show();
    }

    void openDocument(int req, String type) {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE); i.setType(type);
        startActivityForResult(i, req);
    }
    void createDocument(int req, String name, String type) {
        Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE); i.setType(type);
        i.putExtra(Intent.EXTRA_TITLE, name);
        startActivityForResult(i, req);
    }
    @Override protected void onActivityResult(int req, int result, Intent data) {
        super.onActivityResult(req, result, data);
        immersive();
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        try {
            if (req == REQ_BSPIANO) {
                File dir = new File(getFilesDir(), "instruments"); dir.mkdirs();
                String name = "instrumento.bspiano";
                try (android.database.Cursor c = getContentResolver().query(uri, null, null, null, null)) {
                    if (c != null && c.moveToFirst()) {
                        int idx = c.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME);
                        if (idx >= 0) name = c.getString(idx);
                    }
                }
                File dest = new File(dir, name);
                try (InputStream in = getContentResolver().openInputStream(uri);
                     OutputStream out = new FileOutputStream(dest)) {
                    byte[] buf = new byte[65536]; int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                }
                loadSampleFile(dest);
            } else if (req == REQ_SETLIST_IN) {
                String json;
                try (InputStream in = getContentResolver().openInputStream(uri)) {
                    json = new String(readAll(in), StandardCharsets.UTF_8);
                }
                String r = Native.nativeLoadSetlistJson(json);
                toast("OK".equals(r) ? "Setlist cargado" : r);
                saveState(); showMode("Setlist");
            } else if (req == REQ_SETLIST_OUT) {
                try (OutputStream out = getContentResolver().openOutputStream(uri)) {
                    out.write(Native.nativeSetlistJson().getBytes(StandardCharsets.UTF_8));
                }
                toast("Setlist exportado");
            } else if (req == REQ_WAV_OUT) {
                File tmp = new File(getCacheDir(), "grabacion.wav");
                String r = Native.nativeExportWav(tmp.getAbsolutePath());
                if (!"OK".equals(r)) { toast(r); return; }
                try (InputStream in = new java.io.FileInputStream(tmp);
                     OutputStream out = getContentResolver().openOutputStream(uri)) {
                    byte[] buf = new byte[65536]; int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                }
                toast("WAV exportado");
            }
        } catch (Exception e) { toast("Error: " + e.getMessage()); }
    }
    byte[] readAll(InputStream in) throws Exception {
        java.io.ByteArrayOutputStream o = new java.io.ByteArrayOutputStream();
        byte[] buf = new byte[65536]; int n;
        while ((n = in.read(buf)) > 0) o.write(buf, 0, n);
        return o.toByteArray();
    }

    // ---------- MIDI USB ----------
    void startMidi() {
        midiManager = (MidiManager) getSystemService(MIDI_SERVICE);
        if (midiManager == null) { midiStatus = "MIDI: no disponible en esta tablet"; return; }
        midiManager.registerDeviceCallback(new MidiManager.DeviceCallback() {
            @Override public void onDeviceAdded(MidiDeviceInfo info) { openMidiDevice(info); }
            @Override public void onDeviceRemoved(MidiDeviceInfo info) {
                midiStatus = "MIDI: controlador desconectado";
            }
        }, handler);
        for (MidiDeviceInfo info : midiManager.getDevices()) openMidiDevice(info);
    }
    void openMidiDevice(MidiDeviceInfo info) {
        if (info.getOutputPortCount() == 0) return;
        midiManager.openDevice(info, device -> {
            if (device == null) return;
            openMidi.add(device);
            MidiOutputPort port = device.openOutputPort(0);
            if (port == null) return;
            port.connect(new MidiReceiver() {
                int running = 0;
                @Override public void onSend(byte[] msg, int offset, int count, long timestamp) {
                    int i = offset, end = offset + count;
                    while (i < end) {
                        int b = msg[i] & 0xFF;
                        if (b >= 0xF8) { i++; continue; }
                        if (b >= 0x80) { running = b; i++; }
                        if (running == 0) { i++; continue; }
                        int type = running & 0xF0;
                        int need = (type == 0xC0 || type == 0xD0) ? 1 : 2;
                        if (i + need > end) break;
                        int d1 = msg[i] & 0x7F, d2 = need > 1 ? msg[i + 1] & 0x7F : 0;
                        i += need;
                        handleMidi(type, d1, d2);
                    }
                }
            });
            Bundle props = info.getProperties();
            String name = props != null ? props.getString(MidiDeviceInfo.PROPERTY_NAME, "controlador") : "controlador";
            midiStatus = "MIDI: " + name + " conectado";
            runOnUiThread(() -> toast(midiStatus));
        }, handler);
    }
    void handleMidi(int type, int d1, int d2) {
        lastMidiAt = System.currentTimeMillis();
        switch (type) {
            case 0x90:
                if (d2 > 0) Native.nativeNoteOn(d1 + octave * 12, d2 / 127f);
                else Native.nativeNoteOff(d1 + octave * 12);
                break;
            case 0x80: Native.nativeNoteOff(d1 + octave * 12); break;
            case 0xB0:
                if (d1 == 64) Native.nativePedal(d2 >= 64);
                else if (d1 == 1) Native.nativeModWheel(d2 / 127f);
                else if (d1 == 120 || d1 == 123) Native.nativeAllNotesOff();
                break;
            case 0xC0:
                Native.nativeSelectPatch(d1);
                runOnUiThread(this::afterPatchChange);
                break;
            case 0xE0:
                Native.nativePitchBend(((d2 << 7) | d1) / 8192f * 2f - 2f);
                break;
        }
    }

    final Runnable ticker = new Runnable() {
        @Override public void run() {
            java.text.SimpleDateFormat f = new java.text.SimpleDateFormat("HH:mm", Locale.getDefault());
            clockView.setText(f.format(new java.util.Date()));
            boolean midiActive = System.currentTimeMillis() - lastMidiAt < 300;
            statusLine.setText((midiActive ? "● " : "○ ") + midiStatus
                    + (Native.nativePedalState() ? "  ·  Pedal" : "")
                    + "  ·  Voces " + Native.nativeVoices()
                    + String.format(Locale.US, "  ·  %.0f%%", Math.min(100, Native.nativePeak() * 100)));
            View beat = content.findViewWithTag("beatView");
            if (beat instanceof TextView && metroRunning) {
                StringBuilder s = new StringBuilder();
                for (int i = 0; i < beats; i++) s.append(i == Native.nativeBeat() ? "● " : "○ ");
                ((TextView) beat).setText(s.toString().trim());
            }
            View rec = content.findViewWithTag("recInfo");
            if (rec instanceof TextView)
                ((TextView) rec).setText(String.format(Locale.US, "Grabado: %.1f s%s",
                        Native.nativeRecordSeconds(), Native.nativeIsRecording() ? "  ·  ● GRABANDO" : ""));
            handler.postDelayed(this, 250);
        }
    };

    // ---------- Vistas personalizadas ----------
    class KnobView extends View {
        final String label; final int index; float value01 = 0.5f;
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        KnobView(Context c, String label, int index) { super(c); this.label = label; this.index = index; }
        void setFromFx(float fx) {
            switch (index) {
                case 0: value01 = (fx + 24) / 36f; break;
                case 1: value01 = (fx + 1) / 2f; break;
                default: value01 = fx; break;
            }
            value01 = Math.max(0, Math.min(1, value01)); invalidate();
        }
        float fxValue() {
            switch (index) {
                case 0: return value01 * 36 - 24;
                case 1: return value01 * 2 - 1;
                default: return value01;
            }
        }
        @Override protected void onDraw(Canvas canvas) {
            float cx = getWidth() / 2f, cy = getHeight() / 2f - dp(8), r = Math.min(cx, cy) - dp(8);
            paint.setStyle(Paint.Style.STROKE); paint.setStrokeWidth(dp(7)); paint.setStrokeCap(Paint.Cap.ROUND);
            paint.setColor(PANEL2);
            canvas.drawArc(new RectF(cx - r, cy - r, cx + r, cy + r), 135, 270, false, paint);
            paint.setColor(CYAN);
            canvas.drawArc(new RectF(cx - r, cy - r, cx + r, cy + r), 135, 270 * value01, false, paint);
            paint.setStyle(Paint.Style.FILL); paint.setColor(PANEL);
            canvas.drawCircle(cx, cy, r - dp(10), paint);
            double ang = Math.toRadians(135 + 270 * value01);
            paint.setColor(TEXT); paint.setStrokeWidth(dp(4)); paint.setStyle(Paint.Style.STROKE);
            canvas.drawLine(cx, cy, cx + (float) Math.cos(ang) * (r - dp(14)), cy + (float) Math.sin(ang) * (r - dp(14)), paint);
            paint.setStyle(Paint.Style.FILL); paint.setColor(MUTED); paint.setTextSize(dp(15));
            paint.setTextAlign(Paint.Align.CENTER);
            canvas.drawText(label, cx, getHeight() - dp(4), paint);
        }
        float lastY;
        @Override public boolean onTouchEvent(MotionEvent e) {
            if (e.getAction() == MotionEvent.ACTION_DOWN) { lastY = e.getY(); return true; }
            if (e.getAction() == MotionEvent.ACTION_MOVE) {
                value01 = Math.max(0, Math.min(1, value01 + (lastY - e.getY()) / dp(160)));
                lastY = e.getY(); invalidate(); applyKnobs(); return true;
            }
            if (e.getAction() == MotionEvent.ACTION_UP) saveState();
            return true;
        }
    }

    class LayerBarsView extends View {
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        LayerBarsView(Context c) { super(c); setOnClickListener(v -> showMode("Capas")); }
        @Override protected void onDraw(Canvas canvas) {
            JSONArray ls = layers();
            if (ls.length() == 0) return;
            float rowH = getHeight() / (float) ls.length();
            for (int i = 0; i < ls.length(); i++) {
                JSONObject l = ls.optJSONObject(i); if (l == null) continue;
                float x0 = getWidth() * l.optInt("keyLow") / 128f;
                float x1 = getWidth() * (l.optInt("keyHigh") + 1) / 128f;
                float y = i * rowH + dp(3);
                paint.setStyle(Paint.Style.FILL);
                paint.setColor(l.optBoolean("mute") ? Color.rgb(70, 80, 95) : PANEL2);
                canvas.drawRoundRect(new RectF(x0, y, x1, y + rowH - dp(6)), dp(8), dp(8), paint);
                paint.setColor(CYAN);
                canvas.drawRoundRect(new RectF(x0, y, x0 + dp(6), y + rowH - dp(6)), dp(3), dp(3), paint);
                paint.setColor(TEXT); paint.setTextSize(dp(15)); paint.setTextAlign(Paint.Align.LEFT);
                String text = l.optString("name") + "  " + String.format(Locale.US, "%.0f dB", l.optDouble("volumeDb"))
                        + (l.optBoolean("mute") ? "  M" : "") + (l.optBoolean("solo") ? "  S" : "");
                canvas.drawText(text, x0 + dp(14), y + rowH / 2 + dp(5), paint);
            }
            // Do central
            paint.setColor(AMBER);
            float cx = getWidth() * 60 / 128f;
            canvas.drawRect(cx, 0, cx + dp(2), getHeight(), paint);
        }
    }

    class KeyboardView extends View {
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        final Set<Integer> pressed = new HashSet<>();
        final java.util.Map<Integer, Integer> pointerNotes = new java.util.HashMap<>();
        static final int LOW = 36, HIGH = 96; // Do2..Do7, 5 octavas
        KeyboardView(Context c) { super(c); }
        boolean isBlack(int note) { int n = note % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
        int whiteCount() { int c = 0; for (int n = LOW; n <= HIGH; n++) if (!isBlack(n)) c++; return c; }
        @Override protected void onDraw(Canvas canvas) {
            float ww = getWidth() / (float) whiteCount();
            int wi = 0;
            for (int n = LOW; n <= HIGH; n++) {
                if (isBlack(n)) continue;
                paint.setStyle(Paint.Style.FILL);
                paint.setColor(pressed.contains(n) ? CYAN : Color.rgb(240, 244, 248));
                canvas.drawRect(wi * ww + 1, 0, (wi + 1) * ww - 1, getHeight(), paint);
                wi++;
            }
            wi = 0;
            for (int n = LOW; n <= HIGH; n++) {
                if (!isBlack(n)) { wi++; continue; }
                float x = wi * ww - ww * 0.32f;
                paint.setColor(pressed.contains(n) ? CYAN : Color.rgb(12, 16, 24));
                canvas.drawRect(x, 0, x + ww * 0.64f, getHeight() * 0.62f, paint);
            }
        }
        int noteAt(float x, float y) {
            float ww = getWidth() / (float) whiteCount();
            if (y < getHeight() * 0.62f) {
                int wi = 0;
                for (int n = LOW; n <= HIGH; n++) {
                    if (!isBlack(n)) { wi++; continue; }
                    float bx = wi * ww - ww * 0.32f;
                    if (x >= bx && x <= bx + ww * 0.64f) return n;
                }
            }
            int wi = Math.max(0, Math.min(whiteCount() - 1, (int) (x / ww)));
            int c = -1;
            for (int n = LOW; n <= HIGH; n++) if (!isBlack(n) && ++c == wi) return n;
            return 60;
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            int action = e.getActionMasked(), idx = e.getActionIndex(), pid = e.getPointerId(idx);
            switch (action) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_POINTER_DOWN: {
                    int note = noteAt(e.getX(idx), e.getY(idx));
                    pointerNotes.put(pid, note); pressed.add(note);
                    Native.nativeNoteOn(note + octave * 12, 0.85f);
                    invalidate(); return true;
                }
                case MotionEvent.ACTION_MOVE:
                    for (int i = 0; i < e.getPointerCount(); i++) {
                        int id = e.getPointerId(i);
                        int note = noteAt(e.getX(i), e.getY(i));
                        Integer old = pointerNotes.get(id);
                        if (old != null && old != note) {
                            Native.nativeNoteOff(old + octave * 12); pressed.remove(old);
                            pointerNotes.put(id, note); pressed.add(note);
                            Native.nativeNoteOn(note + octave * 12, 0.85f);
                        }
                    }
                    invalidate(); return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_POINTER_UP:
                case MotionEvent.ACTION_CANCEL: {
                    Integer note = pointerNotes.remove(pid);
                    if (note != null) { Native.nativeNoteOff(note + octave * 12); pressed.remove(note); }
                    if (action == MotionEvent.ACTION_CANCEL) {
                        for (int n : pressed) Native.nativeNoteOff(n + octave * 12);
                        pressed.clear(); pointerNotes.clear();
                    }
                    invalidate(); return true;
                }
            }
            return true;
        }
    }
}
