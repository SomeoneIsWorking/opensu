package io.github.someoneisworking.opensu;

import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.util.Log;
import android.view.InputEvent;
import android.view.PointerIcon;
import android.view.SurfaceControlViewHost;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.ViewGroup;

/**
 * A Windows game in the `:windows` process (WindowsGameService), whose windows show in a SurfaceView
 * under the shell's own. The shell hears the player and passes on what is the game's. Every
 * message to it is oneway, so a hung game cannot stall the shell.
 */
final class WindowsHost implements RunnerHost, ServiceConnection, SurfaceHolder.Callback {
    static final String PROCESS_SUFFIX = ":windows";
    /** By its name, as Google Play's build has none. */
    private static final String SERVICE = "io.github.someoneisworking.opensu.WindowsGameService";
    /** fumarole puts the saves in Steam's cloud before it ends. */
    private static final long END_MILLIS = 20_000;

    /** To the game: arg1 and arg2 the view's size, TOKEN and DISPLAY where it is. */
    static final int START = 1;
    static final int SIZE = 2;
    static final int INPUT = 3;
    /** The shell has the input: nothing stays held in the game. */
    static final int RELEASE = 4;
    static final int STOP = 5;
    /** To the shell: SURFACE is what the game's windows show on. */
    static final int VIEW = 6;
    /** arg1 1 while one of the game's windows shows a picture. */
    static final int PICTURE = 7;
    /** obj the pointer's icon. */
    static final int POINTER = 8;
    /** A touch met a text field. */
    static final int TEXT = 9;
    static final String TOKEN = "token";
    static final String DISPLAY = "display";
    static final String SURFACE = "surface";

    private final ShellActivity shell;
    private final Messenger inbox = new Messenger(new Handler(Looper.getMainLooper(), this::hear));
    private volatile boolean bound;
    private volatile String[] arguments;
    private volatile String[] environment;
    private volatile Messenger game;
    private volatile boolean shows;
    // These belong to the UI thread.
    private SurfaceView view;
    private boolean started;

    WindowsHost(ShellActivity shell) {
        this.shell = shell;
    }

    @Override
    public String processSuffix() {
        return PROCESS_SUFFIX;
    }

    @Override
    public String start(String[] arguments, String[] environment) {
        this.arguments = arguments;
        this.environment = environment;
        shows = false;
        Intent service = new Intent().setClassName(shell, SERVICE);
        try {
            if (!shell.bindService(service, this, Context.BIND_AUTO_CREATE | Context.BIND_IMPORTANT)) {
                shell.unbindService(this);
                return "the game's service cannot be bound";
            }
        } catch (SecurityException refused) {
            return refused.getMessage();
        }
        bound = true;
        shell.runOnUiThread(this::showView);
        return null;
    }

    @Override
    public boolean standing() {
        return bound;
    }

    @Override
    public boolean inWindow() {
        return true;
    }

    @Override
    public boolean shows() {
        return shows;
    }

    @Override
    public boolean resume() {
        return bound;
    }

    @Override
    public void comeOver() {
    }

    @Override
    public void showShell() {
    }

    @Override
    public boolean takesInput() {
        return true;
    }

    @Override
    public void input(InputEvent event) {
        send(Message.obtain(null, INPUT, event));
    }

    @Override
    public void releaseInput() {
        send(Message.obtain(null, RELEASE));
    }

    @Override
    public long stop() {
        send(Message.obtain(null, STOP));
        return END_MILLIS;
    }

    @Override
    public void ended() {
        shell.runOnUiThread(this::close);
        shell.endTurn();
    }

    private void showView() {
        if (!bound || view != null) {
            return;
        }
        started = false;
        view = new SurfaceView(shell);
        view.getHolder().addCallback(this);
        view.setKeepScreenOn(true);
        shell.contentLayout().addView(view, 0, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
    }

    private void close() {
        shows = false;
        game = null;
        if (view != null) {
            view.getHolder().removeCallback(this);
            shell.contentLayout().removeView(view);
            view = null;
        }
        shell.gameLeft();
        if (bound) {
            bound = false;
            shell.unbindService(this);
        }
    }

    @Override
    public void onServiceConnected(ComponentName name, IBinder service) {
        game = new Messenger(service);
        place();
    }

    // Its process died; unbinding keeps Android from starting the service again for this binding.
    @Override
    public void onServiceDisconnected(ComponentName name) {
        close();
    }

    /** Starts the game once both its service and its view are there, and tells it a new size. */
    private void place() {
        if (game == null || view == null || view.getWidth() == 0 || view.getHostToken() == null) {
            return;
        }
        Message message = Message.obtain(null, started ? SIZE : START, view.getWidth(), view.getHeight());
        if (!started) {
            started = true;
            Bundle launch = new Bundle();
            launch.putStringArray(RetroActivity.EXTRA_ARGUMENTS, arguments);
            launch.putStringArray(RetroActivity.EXTRA_ENVIRONMENT, environment);
            launch.putBinder(TOKEN, view.getHostToken());
            launch.putInt(DISPLAY, view.getDisplay().getDisplayId());
            message.setData(launch);
            message.replyTo = inbox;
        }
        send(message);
    }

    private boolean hear(Message message) {
        if (view == null) {
            return true;
        }
        switch (message.what) {
            case VIEW:
                Bundle shown = message.getData();
                shown.setClassLoader(SurfaceControlViewHost.SurfacePackage.class.getClassLoader());
                view.setChildSurfacePackage(shown.getParcelable(SURFACE));
                break;
            case PICTURE:
                shows = message.arg1 != 0;
                break;
            case POINTER:
                shell.gamePointer((PointerIcon) message.obj);
                break;
            case TEXT:
                shell.requestKeyboard();
                break;
            default:
                break;
        }
        return true;
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        place();
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
    }

    private void send(Message message) {
        Messenger to = game;
        if (to == null) {
            return;
        }
        try {
            to.send(message);
        } catch (RemoteException gone) {
            Log.w("openSU", "the game did not take a message: " + gone.getMessage());
        }
    }
}
