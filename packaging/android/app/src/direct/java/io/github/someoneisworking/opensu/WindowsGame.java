package io.github.someoneisworking.opensu;

import android.content.Context;
import android.graphics.Rect;
import android.system.Os;
import android.util.Log;
import android.view.PointerIcon;
import android.view.View;

import org.winehq.wine.WineDesktop;

import java.io.File;
import java.io.FileWriter;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.concurrent.TimeUnit;

/** One Windows game: fumarole starts it on the Wine the launch names, and this process ends with it. */
final class WindowsGame extends WineDesktop {
    /** What shows the game. */
    interface Shell {
        void show(View view);

        /** Whether one of the game's windows shows a picture. */
        void picture(boolean shows);

        void pointer(PointerIcon icon);

        /** The player touched a text field. */
        void textField();
    }

    private static final String WINE = "--wine";
    private static final String OVERRIDES = "WINEDLLOVERRIDES";
    private static final String STEPS = "FUMAROLE_LAUNCH_STEPS";
    private static final int DESKTOP_HEIGHT = 1080;
    // Less than the shell waits for (WindowsHost.END_MILLIS).
    private static final long END_SECONDS = 18;

    private final Shell shell;
    private final String[] command;
    private final String[] environment;
    private final Rect window;
    private Process process;
    private boolean ending;

    WindowsGame(Context context, Shell shell, String[] command, String[] environment, int width, int height) {
        super(context);
        this.shell = shell;
        this.command = command;
        this.environment = environment;
        window = new Rect(0, 0, width, height);
        command_output().delete();
    }

    @Override
    protected void show_view(View view) {
        shell.show(view);
    }

    @Override
    protected Rect window_bounds() {
        return window;
    }

    @Override
    protected void picture_changed(boolean shows) {
        shell.picture(shows);
    }

    @Override
    protected void pointer_changed(PointerIcon icon) {
        shell.pointer(icon);
    }

    @Override
    protected boolean text_field(boolean met) {
        if (met) {
            shell.textField();
        }
        return true;
    }

    /** `<engine>/arm64-v8a/bin/wine` is what the launch names. */
    @Override
    protected File engine_dir() {
        int wine = Arrays.asList(command).indexOf(WINE);
        return new File(command[wine + 1]).getParentFile().getParentFile().getParentFile();
    }

    @Override
    protected File prefix_dir() {
        return new File(Os.getenv("WINEPREFIX"));
    }

    /** 16:9, which every game knows; it is scaled to the window. */
    @Override
    protected String desktop_size(Rect window) {
        int height = Math.min(DESKTOP_HEIGHT, Math.min(window.width(), window.height()));
        return (height * 16 / 9 & ~1) + "x" + (height & ~1);
    }

    /** Games expect 100%: at the screen's own scale they ask for modes larger than the desktop. */
    @Override
    protected int desktop_dpi() {
        return 96;
    }

    /** `fumarole launch …` as openSU gave it, on this desktop. */
    @Override
    protected String[] start_command(String loader, String desktop) {
        joinOverrides();
        tellSetup();
        // Wine puts a taskbar on the desktop it calls "shell".
        desktop = desktop.replaceFirst("^shell,", "openSU,");
        List<String> words = new ArrayList<>(Arrays.asList(command));
        words.addAll(Arrays.asList("--desktop", desktop));
        return words.toArray(new String[0]);
    }

    /** The first game waits for Windows to be set up, which its page says. */
    private void tellSetup() {
        String steps = Os.getenv(STEPS);
        if (steps == null || new File(prefix_dir(), "system.reg").exists()) {
            return;
        }
        try (FileWriter lines = new FileWriter(steps, true)) {
            lines.write("{\"event\":\"windows-setup\"}\n");
        } catch (IOException unwritten) {
            Log.w("openSU", "the launch's steps cannot be written", unwritten);
        }
    }

    /** Wine has set its own over the launch's. */
    private void joinOverrides() {
        String own = Os.getenv(OVERRIDES);
        for (String entry : environment) {
            if (own != null && entry.startsWith(OVERRIDES + "=")) {
                RunnerEnvironment.apply(new String[] {entry + ";" + own});
            }
        }
    }

    @Override
    protected File command_output() {
        return new File(getCacheDir(), "windows-game.log");
    }

    @Override
    protected void command_started(Process started) {
        synchronized (this) {
            process = started;
            if (!ending) {
                return;
            }
        }
        started.destroy();
    }

    // The process is the game's: it ends with it, so the next launch starts clean.
    @Override
    protected void command_ended(int status) {
        Log.i("openSU", "the Windows game's launch ended with " + status);
        System.exit(status);
    }

    /** fumarole ends the game and its Wine, then sees to the saves. */
    void end() {
        Process running;
        synchronized (this) {
            if (ending) {
                return;
            }
            ending = true;
            running = process;
        }
        close();
        if (running != null) {
            running.destroy();
            new Thread(() -> endAnyway(running)).start();
        }
    }

    private static void endAnyway(Process running) {
        try {
            if (!running.waitFor(END_SECONDS, TimeUnit.SECONDS)) {
                Log.w("openSU", "the Windows game did not end when asked");
                running.destroyForcibly();
            }
        } catch (InterruptedException interrupted) {
            Thread.currentThread().interrupt();
        }
    }
}
