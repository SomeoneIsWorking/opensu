package io.github.someoneisworking.opensu;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.content.pm.SigningInfo;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.HashSet;
import java.util.Set;

/** openSU replacing itself with a newer APK through a PackageInstaller session the player confirms. */
final class SelfUpdate {
    private static final int BUFFER = 1 << 16;
    /** Why the last committed session did not install, until native code takes it. */
    private static String failure;

    private SelfUpdate() {
    }

    static boolean offered() {
        return true;
    }

    /** Hands `path` to the system's installer; "" when it took it, else why not. */
    static String install(Activity activity, String path) {
        PackageManager packages = activity.getPackageManager();
        String name = activity.getPackageName();
        PackageInfo archive = packages.getPackageArchiveInfo(path, PackageManager.GET_SIGNING_CERTIFICATES);
        if (archive == null) {
            return "the download is not an Android package";
        }
        if (!name.equals(archive.packageName)) {
            return "the download is another app, " + archive.packageName;
        }
        PackageInfo installed;
        try {
            installed = packages.getPackageInfo(name, PackageManager.GET_SIGNING_CERTIFICATES);
        } catch (PackageManager.NameNotFoundException error) {
            return "this app is not installed as " + name;
        }
        if (archive.getLongVersionCode() <= installed.getLongVersionCode()) {
            return "the download is version " + archive.versionName + ", not newer than " + installed.versionName;
        }
        Set<String> mine = signers(installed.signingInfo);
        // A rotated key carries the keys before it in its history.
        if (mine.isEmpty() || !signers(archive.signingInfo).containsAll(mine)) {
            return "the download is not signed by the key this openSU is";
        }
        if (!packages.canRequestPackageInstalls()) {
            activity.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + name)));
            return "Allow openSU to install apps, then press Update again";
        }
        PackageInstaller installer = packages.getPackageInstaller();
        PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(name);
        File file = new File(path);
        int id;
        try {
            id = installer.createSession(params);
            try (PackageInstaller.Session session = installer.openSession(id)) {
                try (InputStream in = new FileInputStream(file);
                     OutputStream out = session.openWrite("opensu.apk", 0, file.length())) {
                    byte[] buffer = new byte[BUFFER];
                    for (int read = in.read(buffer); read >= 0; read = in.read(buffer)) {
                        out.write(buffer, 0, read);
                    }
                    session.fsync(out);
                }
                Intent result = new Intent(activity, SelfUpdateResult.class);
                // The installer adds its status to the intent, so it must stay mutable.
                PendingIntent pending = PendingIntent.getBroadcast(activity, id, result,
                        PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
                synchronized (SelfUpdate.class) {
                    failure = null;
                }
                session.commit(pending.getIntentSender());
            }
        } catch (IOException | SecurityException error) {
            return "the installer refused it: " + error.getMessage();
        }
        return "";
    }

    /** The session's answer: the system's confirmation started, or why it did not install. */
    static void answered(Context context, Intent intent) {
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent confirm = confirmation(intent);
            if (confirm != null) {
                confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                context.startActivity(confirm);
                return;
            }
        }
        if (status == PackageInstaller.STATUS_SUCCESS) {
            return;
        }
        String message = status == PackageInstaller.STATUS_FAILURE_ABORTED
                ? "the update was cancelled"
                : "the install failed: " + intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE);
        synchronized (SelfUpdate.class) {
            failure = message;
        }
    }

    /** Why the last session did not install, once; null until the system says. */
    static synchronized String takeFailure() {
        String taken = failure;
        failure = null;
        return taken;
    }

    @SuppressWarnings("deprecation")
    private static Intent confirmation(Intent intent) {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
                ? intent.getParcelableExtra(Intent.EXTRA_INTENT, Intent.class)
                : intent.getParcelableExtra(Intent.EXTRA_INTENT);
    }

    private static Set<String> signers(SigningInfo info) {
        Set<String> found = new HashSet<>();
        if (info == null) {
            return found;
        }
        Signature[] all = info.hasMultipleSigners() ? info.getApkContentsSigners() : info.getSigningCertificateHistory();
        if (all == null) {
            return found;
        }
        for (Signature signature : all) {
            found.add(signature.toCharsString());
        }
        return found;
    }
}
