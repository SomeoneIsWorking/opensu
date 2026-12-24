package io.github.someoneisworking.opensu;

import android.Manifest;
import android.app.Activity;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.PowerManager;
import android.util.Log;

import io.github.someoneisworking.android.AndroidImportProgress;

/** Downloads that go on with the screen off or another app in front, under a notification with their progress. */
final class DownloadHold {
    private static final int NOTIFICATION = 0x535;
    private static final int ASK_NOTIFICATIONS = 0x535;
    private static final int WHOLE = 1000;

    private final Activity shell;
    private final PowerManager.WakeLock awake;
    private AndroidImportProgress shown;
    private boolean asked;

    DownloadHold(Activity shell) {
        this.shell = shell;
        awake = shell.getSystemService(PowerManager.class)
                .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "opensu:downloads");
        awake.setReferenceCounted(false);
    }

    /** Shows `text` with `permille` done (-1 while unknown), or ends the hold when it is null. Main thread. */
    void show(String text, int permille) {
        if (text == null) {
            if (shown != null) {
                shown.stop();
                shown = null;
            }
            awake.release();
            return;
        }
        int total = permille >= 0 ? WHOLE : 0;
        if (shown != null) {
            shown.update(text, permille, total);
            return;
        }
        askToNotify();
        AndroidImportProgress progress = new AndroidImportProgress(shell, NOTIFICATION, "downloads", "Downloads",
                "Downloading", ShellActivity.class);
        try {
            progress.start(text, permille, total);
        } catch (IllegalStateException refused) {
            // Android takes a new one only while the app is on screen; the next step asks again.
            Log.w("openSU", "downloads stop in the background: " + refused.getMessage());
            return;
        }
        shown = progress;
        awake.acquire();
    }

    // Refused, the downloads go on all the same and only the notification stays away.
    private void askToNotify() {
        if (asked || Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU
                || shell.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED) {
            return;
        }
        asked = true;
        shell.requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, ASK_NOTIFICATIONS);
    }
}
