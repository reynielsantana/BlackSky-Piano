package com.blacksky.piano;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;

public class BootReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context context, Intent intent) {
        SharedPreferences prefs = context.getSharedPreferences("blacksky", Context.MODE_PRIVATE);
        if (!prefs.getBoolean("arranqueAutomatico", true)) return;
        // Al encender (o tras actualizar la app) el kiosco se rearma: si se
        // habia salido con PIN, vuelve a bloquearse al subir.
        prefs.edit().putBoolean("kioscoPausado", false).apply();
        KioskPolicy.applyPolicies(context);
        Intent i = new Intent(context, MainActivity.class);
        i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        context.startActivity(i);
    }
}
