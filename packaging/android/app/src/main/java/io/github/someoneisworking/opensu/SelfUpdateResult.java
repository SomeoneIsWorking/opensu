package io.github.someoneisworking.opensu;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** The PackageInstaller session's status for openSU's own update. */
public final class SelfUpdateResult extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        SelfUpdate.answered(context, intent);
    }
}
