package io.github.someoneisworking.opensu;

import android.app.Service;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.os.Binder;
import android.os.IBinder;

/**
 * Keeps the shell's process while a game plays in another one: bound by the game in front it counts
 * as in use, so Android does not end it when memory runs low.
 */
public final class ShellHold extends Service {
    /** Holds the shell until the calling game's process ends. */
    static void from(Context game) {
        game.getApplicationContext().bindService(new Intent(game, ShellHold.class),
                new Connection(), Context.BIND_AUTO_CREATE | Context.BIND_IMPORTANT);
    }

    @Override
    public IBinder onBind(Intent intent) {
        return new Binder();
    }

    private static final class Connection implements ServiceConnection {
        @Override
        public void onServiceConnected(ComponentName name, IBinder service) {
        }

        @Override
        public void onServiceDisconnected(ComponentName name) {
        }
    }
}
