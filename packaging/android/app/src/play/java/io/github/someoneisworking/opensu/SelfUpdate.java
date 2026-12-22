package io.github.someoneisworking.opensu;

import android.app.Activity;

/** Google Play updates the app it installed, so this build has no installer of its own. */
final class SelfUpdate {
    private SelfUpdate() {
    }

    static boolean offered() {
        return false;
    }

    static String install(Activity activity, String path) {
        return "Google Play updates this openSU";
    }

    static String takeFailure() {
        return null;
    }
}
