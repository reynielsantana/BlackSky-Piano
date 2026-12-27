package com.blacksky.piano;

import android.app.admin.DevicePolicyManager;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.Build;
import android.os.UserManager;
import android.provider.Settings;
import android.util.Log;

/**
 * Politicas del kiosco fuerte cuando BlackSky es dueno del dispositivo
 * (Device Owner). Sin Device Owner no hace nada: la app funciona como
 * launcher + fijar pantalla, igual que en la 0.3.1.
 *
 * Nunca se bloquea el restablecimiento de fabrica, el modo seguro ni la
 * depuracion USB: son las vias de recuperacion si se olvida el PIN.
 */
final class KioskPolicy {
    private KioskPolicy() {}

    // Paquetes permitidos dentro del lock task: BlackSky y el selector de
    // archivos del sistema (importar .bspiano/setlist, exportar WAV/JSON).
    static final String[] LOCK_TASK_PACKAGES = {
            "com.blacksky.piano",
            "com.android.documentsui",
            "com.google.android.documentsui",
            "com.android.externalstorage",
            "com.sec.android.app.myfiles"
    };

    private static final String[] RESTRICTIONS = {
            UserManager.DISALLOW_APPS_CONTROL,        // no forzar detencion/borrar datos desde Ajustes
            UserManager.DISALLOW_CONFIG_DEFAULT_APPS, // no cambiar la app de inicio
            UserManager.DISALLOW_ADD_USER,
            UserManager.DISALLOW_USER_SWITCH
    };

    static ComponentName admin(Context ctx) {
        return new ComponentName(ctx, BlackSkyDeviceAdminReceiver.class);
    }

    static DevicePolicyManager dpm(Context ctx) {
        return (DevicePolicyManager) ctx.getSystemService(Context.DEVICE_POLICY_SERVICE);
    }

    static boolean isDeviceOwner(Context ctx) {
        try {
            DevicePolicyManager dpm = dpm(ctx);
            return dpm != null && dpm.isDeviceOwnerApp(ctx.getPackageName());
        } catch (Throwable t) {
            return false;
        }
    }

    /** Aplica el kiosco fuerte. Solo actua si somos Device Owner. */
    static void applyPolicies(Context ctx) {
        if (!isDeviceOwner(ctx)) return;
        DevicePolicyManager dpm = dpm(ctx);
        ComponentName admin = admin(ctx);
        try { dpm.setLockTaskPackages(admin, LOCK_TASK_PACKAGES); } catch (Throwable t) { log("lockTaskPackages", t); }
        if (Build.VERSION.SDK_INT >= 28) {
            try {
                // Solo se deja el menu de encendido; sin Inicio, recientes,
                // notificaciones ni pantalla de bloqueo dentro del kiosco.
                dpm.setLockTaskFeatures(admin, DevicePolicyManager.LOCK_TASK_FEATURE_GLOBAL_ACTIONS);
            } catch (Throwable t) { log("lockTaskFeatures", t); }
        }
        try { dpm.setStatusBarDisabled(admin, true); } catch (Throwable t) { log("statusBar", t); }
        try { dpm.setKeyguardDisabled(admin, true); } catch (Throwable t) { log("keyguard", t); }
        try { dpm.setUninstallBlocked(admin, ctx.getPackageName(), true); } catch (Throwable t) { log("uninstallBlocked", t); }
        for (String r : RESTRICTIONS) {
            try { dpm.addUserRestriction(admin, r); } catch (Throwable t) { log("restriction " + r, t); }
        }
        try {
            IntentFilter home = new IntentFilter(Intent.ACTION_MAIN);
            home.addCategory(Intent.CATEGORY_HOME);
            home.addCategory(Intent.CATEGORY_DEFAULT);
            dpm.addPersistentPreferredActivity(admin, home,
                    new ComponentName(ctx, MainActivity.class));
        } catch (Throwable t) { log("home", t); }
        try {
            // Pantalla encendida mientras este cargando (AC/USB/inalambrico).
            dpm.setGlobalSetting(admin, Settings.Global.STAY_ON_WHILE_PLUGGED_IN, "7");
        } catch (Throwable t) { log("stayOn", t); }
    }

    /** Al salir con PIN: Android usable (barra y bloqueo vuelven) sin quitar el dueno. */
    static void relaxForExit(Context ctx) {
        if (!isDeviceOwner(ctx)) return;
        DevicePolicyManager dpm = dpm(ctx);
        ComponentName admin = admin(ctx);
        try { dpm.setStatusBarDisabled(admin, false); } catch (Throwable t) { log("statusBarOff", t); }
        try { dpm.setKeyguardDisabled(admin, false); } catch (Throwable t) { log("keyguardOff", t); }
    }

    /** Quita todas las politicas. Llamar antes de clearDeviceOwnerApp. */
    static void clearPolicies(Context ctx) {
        DevicePolicyManager dpm = dpm(ctx);
        if (dpm == null) return;
        ComponentName admin = admin(ctx);
        try { dpm.setLockTaskPackages(admin, new String[0]); } catch (Throwable t) { log("clearLockTask", t); }
        try { dpm.setStatusBarDisabled(admin, false); } catch (Throwable t) { log("clearStatusBar", t); }
        try { dpm.setKeyguardDisabled(admin, false); } catch (Throwable t) { log("clearKeyguard", t); }
        try { dpm.setUninstallBlocked(admin, ctx.getPackageName(), false); } catch (Throwable t) { log("clearUninstall", t); }
        for (String r : RESTRICTIONS) {
            try { dpm.clearUserRestriction(admin, r); } catch (Throwable t) { log("clearRestriction " + r, t); }
        }
        try { dpm.clearPackagePersistentPreferredActivities(admin, ctx.getPackageName()); }
        catch (Throwable t) { log("clearHome", t); }
        try { dpm.setGlobalSetting(admin, Settings.Global.STAY_ON_WHILE_PLUGGED_IN, "0"); }
        catch (Throwable t) { log("clearStayOn", t); }
    }

    private static void log(String where, Throwable t) {
        Log.e("BlackSky", "kiosco " + where, t);
    }
}
