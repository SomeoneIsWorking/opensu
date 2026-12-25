package io.github.someoneisworking.opensu;

import android.app.Service;
import android.content.Intent;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.Parcelable;
import android.os.RemoteException;
import android.util.Log;
import android.view.Display;
import android.view.InputEvent;
import android.view.PointerIcon;
import android.view.SurfaceControlViewHost;
import android.view.View;

/**
 * A Windows game with no window of its own, one per `:windows` process: its windows show in the
 * shell's ({@link WindowsHost}), which passes the player's input on.
 */
public final class WindowsGameService extends Service implements WindowsGame.Shell {
    private final Messenger inbox = new Messenger(new Handler(Looper.getMainLooper(), this::hear));
    private Messenger shell;
    private SurfaceControlViewHost host;
    private WindowsGame game;
    private int width;
    private int height;

    @Override
    public IBinder onBind(Intent intent) {
        return inbox.getBinder();
    }

    // The shell is gone or done with the game, and the process is the game's.
    @Override
    public boolean onUnbind(Intent intent) {
        if (game == null) {
            System.exit(0);
        }
        game.end();
        return false;
    }

    private boolean hear(Message message) {
        if (message.what == WindowsHost.START) {
            shell = message.replyTo;
            width = message.arg1;
            height = message.arg2;
            start(message.getData());
            return true;
        }
        if (game == null) {
            return true;
        }
        switch (message.what) {
            case WindowsHost.SIZE:
                width = message.arg1;
                height = message.arg2;
                host.relayout(width, height);
                break;
            case WindowsHost.INPUT:
                game.send_input((InputEvent) message.obj);
                break;
            case WindowsHost.RELEASE:
                game.release_input();
                break;
            case WindowsHost.STOP:
                game.end();
                break;
            default:
                break;
        }
        return true;
    }

    private void start(Bundle launch) {
        String[] environment = launch.getStringArray(RetroActivity.EXTRA_ENVIRONMENT);
        RunnerEnvironment.applyFumarole(this);
        RunnerEnvironment.apply(environment);
        Display display = getSystemService(DisplayManager.class).getDisplay(launch.getInt(WindowsHost.DISPLAY));
        host = new SurfaceControlViewHost(createDisplayContext(display), display, launch.getBinder(WindowsHost.TOKEN));
        game = new WindowsGame(createDisplayContext(display), this,
                launch.getStringArray(RetroActivity.EXTRA_ARGUMENTS), environment, width, height);
        game.start();
    }

    @Override
    public void show(View view) {
        host.setView(view, width, height);
        Message shown = Message.obtain(null, WindowsHost.VIEW);
        Bundle data = new Bundle();
        data.putParcelable(WindowsHost.SURFACE, host.getSurfacePackage());
        shown.setData(data);
        tell(shown);
    }

    @Override
    public void picture(boolean shows) {
        tell(Message.obtain(null, WindowsHost.PICTURE, shows ? 1 : 0, 0));
    }

    @Override
    public void pointer(PointerIcon icon) {
        tell(Message.obtain(null, WindowsHost.POINTER, (Parcelable) icon));
    }

    @Override
    public void textField() {
        tell(Message.obtain(null, WindowsHost.TEXT));
    }

    private void tell(Message message) {
        try {
            shell.send(message);
        } catch (RemoteException gone) {
            Log.w("openSU", "the shell did not take a message: " + gone.getMessage());
        }
    }
}
