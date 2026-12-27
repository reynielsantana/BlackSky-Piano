package com.blacksky.piano;

import android.app.admin.DeviceAdminReceiver;
import android.content.Context;
import android.content.Intent;

/**
 * Receptor de administrador del dispositivo. Es el componente que se
 * declara como dueno del dispositivo (Device Owner) por ADB o por QR de
 * aprovisionamiento:
 *   adb shell dpm set-device-owner com.blacksky.piano/.BlackSkyDeviceAdminReceiver
 */
public class BlackSkyDeviceAdminReceiver extends DeviceAdminReceiver {

    @Override public void onEnabled(Context context, Intent intent) {
        KioskPolicy.applyPolicies(context);
    }

    @Override public void onProfileProvisioningComplete(Context context, Intent intent) {
        KioskPolicy.applyPolicies(context);
        launch(context);
    }

    @Override public void onReceive(Context context, Intent intent) {
        super.onReceive(context, intent);
        String action = intent != null ? intent.getAction() : null;
        if ("android.app.action.DEVICE_OWNER_CHANGED".equals(action)
                || "android.app.action.PROFILE_PROVISIONING_COMPLETE".equals(action)) {
            KioskPolicy.applyPolicies(context);
            launch(context);
        }
    }

    @Override public CharSequence onDisableRequested(Context context, Intent intent) {
        return "BlackSky Piano dejara de ser dueno del dispositivo y la tablet "
                + "volvera a Android normal. Podras desinstalar la app.";
    }

    private void launch(Context context) {
        try {
            Intent i = new Intent(context, MainActivity.class);
            i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP);
            context.startActivity(i);
        } catch (Throwable ignored) {}
    }
}
