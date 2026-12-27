package com.blacksky.piano;

public final class Native {
    public static final String loadError;
    static {
        String err = null;
        try { System.loadLibrary("blacksky"); }
        catch (Throwable t) { err = t.toString(); android.util.Log.e("BlackSky", "No cargo libblacksky", t); }
        loadError = err;
    }
    public static boolean loaded() { return loadError == null; }
    private Native() {}
    public static native void nativeInit();
    public static native boolean nativeStartAudio();
    public static native void nativeStopAudio();
    public static native int nativeSampleRate();
    public static native int nativeBufferFrames();
    public static native void nativeNoteOn(int note, float velocity);
    public static native void nativeNoteOff(int note);
    public static native void nativePedal(boolean down);
    public static native void nativePitchBend(float semis);
    public static native void nativeModWheel(float v);
    public static native void nativeAllNotesOff();
    public static native int nativePatchCount();
    public static native int nativeCurrentPatch();
    public static native String nativePatchName(int i);
    public static native void nativeSelectPatch(int i);
    public static native int nativeBankCount();
    public static native String nativeBankName(int i);
    public static native String nativeBankCategory(int i);
    public static native void nativeLoadBank(int i);
    public static native String nativeLayersJson();
    public static native void nativeSetLayer(int i, float volDb, boolean mute, boolean solo);
    public static native void nativeAddLayer(int instrument);
    public static native void nativeRemoveLayer(int i);
    public static native void nativeSplitAt(int note);
    public static native void nativeSetFx(float master, float bright, float rev, float cho, float del);
    public static native float[] nativeFxValues();
    public static native void nativeSetTranspose(int semis);
    public static native int nativeTranspose();
    public static native float nativePeak();
    public static native int nativeVoices();
    public static native boolean nativePedalState();
    public static native String nativeSampleStatus();
    public static native String nativeLoadBspiano(String path);
    public static native String nativeSetlistJson();
    public static native String nativeLoadSetlistJson(String json);
    public static native void nativeDuplicatePatch();
    public static native void nativeDeletePatch();
    public static native void nativeMovePatch(int dir);
    public static native void nativeRenamePatch(String name);
    public static native void nativeMetronome(boolean on, double bpm, int beats);
    public static native int nativeBeat();
    public static native void nativeRecord(boolean on);
    public static native boolean nativeIsRecording();
    public static native double nativeRecordSeconds();
    public static native void nativePlayRecording();
    public static native String nativeExportWav(String path);
}
