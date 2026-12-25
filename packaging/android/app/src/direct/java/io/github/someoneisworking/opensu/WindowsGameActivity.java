package io.github.someoneisworking.opensu;

import android.content.Intent;
import android.graphics.Color;
import android.graphics.Rect;
import android.os.Bundle;
import android.system.Os;
import android.util.Log;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import org.winehq.wine.WineActivity;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.concurrent.TimeUnit;

/**
 * A Windows game in the `:windows` process: Wine's own activity shows it, on the Wine the launch
 * names, and fumarole starts it. One game per process, as {@link RetroActivity} has.
 */
public final class WindowsGameActivity extends WineActivity {
    private static final String WINE = "--wine";
    private static final String OVERRIDES = "WINEDLLOVERRIDES";
    // As library/fumarole_installs.cpp names it.
    private static final String STEPS = "FUMAROLE_LAUNCH_STEPS";
    private static final long STEP_MILLIS = 1000;
    private static final int DESKTOP_HEIGHT = 1080;
    private static final int WS_VISIBLE = 0x10000000;
    private static final int WS_CHILD = 0x40000000;
    // Smaller ones are helpers that games keep off the screen.
    private static final int WINDOW_SIDE = 64;
    // Less than the shell waits for (Launches.WINDOWS_END_MILLIS).
    private static final long END_SECONDS = 18;

    private String[] command;
    private String[] environment;
    private Process process;
    private boolean ending;
    // Over Wine's bare desktop until the game has a window.
    private View loading;
    private int desktopWindow;
    private EdgeButtons edge;

    @Override
    public void onCreate(Bundle savedInstanceState) {
        Intent launch = getIntent();
        command = launch.getStringArrayExtra(RetroActivity.EXTRA_ARGUMENTS);
        environment = launch.getStringArrayExtra(RetroActivity.EXTRA_ENVIRONMENT);
        RunnerEnvironment.applyFumarole(this);
        RunnerEnvironment.apply(environment);
        super.onCreate(savedInstanceState);
        ShellHold.from(this);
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

    /** 16:9, which every game knows; the activity scales it to the window. */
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

    /** `fumarole launch …` as openSU gave it, on this activity's desktop. */
    @Override
    protected String[] start_command(String loader, String desktop) {
        joinOverrides();
        // Wine puts a taskbar on the desktop it calls "shell".
        desktop = desktop.replaceFirst("^shell,", "openSU,");
        List<String> words = new ArrayList<>(Arrays.asList(command));
        words.addAll(Arrays.asList("--desktop", desktop));
        return words.toArray(new String[0]);
    }

    /** Wine's activity has set its own over the launch's. */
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
        finishAndRemoveTask();
        System.exit(status);
    }

    /** The shell closes the game: fumarole ends it and its Wine, then sees to the saves. */
    @Override
    protected void onDestroy() {
        super.onDestroy();
        Process running;
        synchronized (this) {
            ending = true;
            running = process;
        }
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

    /** Back and the pad's Guide button open the shell's Guide menu over the game. */
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        int key = event.getKeyCode();
        if (key != KeyEvent.KEYCODE_BACK && key != KeyEvent.KEYCODE_BUTTON_MODE) {
            return super.dispatchKeyEvent(event);
        }
        if (event.getAction() == KeyEvent.ACTION_UP) {
            openShellMenu();
        }
        return true;
    }

    private void openShellMenu() {
        startActivity(new Intent(this, ShellActivity.class)
                .putExtra(RetroActivity.EXTRA_FROM_GAME, true)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_REORDER_TO_FRONT
                        | Intent.FLAG_ACTIVITY_NO_ANIMATION));
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        return (edge != null && edge.take(event)) || super.dispatchTouchEvent(event);
    }

    @Override
    public void create_desktop_view() {
        super.create_desktop_view();
        if (loading != null) {
            addContentView(loading, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
        }
        edge = new EdgeButtons(this, this::openShellMenu, this::show_screen_keyboard);
    }

    @Override
    public void create_window(int hwnd, boolean desktop, int parent) {
        if (desktop) {
            desktopWindow = hwnd;
        }
        super.create_window(hwnd, desktop, parent);
    }

    @Override
    public void window_pos_changed(int hwnd, int flags, int insertAfter, int owner, int style,
            Rect window, Rect client, Rect visible) {
        super.window_pos_changed(hwnd, flags, insertAfter, owner, style, window, client, visible);
        if (loading != null && hwnd != desktopWindow
                && (style & (WS_VISIBLE | WS_CHILD)) == WS_VISIBLE
                && Math.min(visible.width(), visible.height()) >= WINDOW_SIDE) {
            ((ViewGroup) loading.getParent()).removeView(loading);
            loading = null;
        }
    }

    /** Stays until the game's first window: see {@link #create_desktop_view}. */
    @Override
    protected void show_progress(int max, String message) {
        boolean first = !new File(prefix_dir(), "system.reg").exists();
        runOnUiThread(() -> {
            LinearLayout content = new LinearLayout(this);
            content.setOrientation(LinearLayout.VERTICAL);
            content.setGravity(Gravity.CENTER);
            content.setBackgroundColor(Color.BLACK);
            int side = Math.round(48 * getResources().getDisplayMetrics().density);
            content.addView(new ProgressBar(this), new LinearLayout.LayoutParams(side, side));
            TextView text = new TextView(this);
            text.setText(first ? "Setting up Windows for its first game" : "Starting the game");
            text.setTextColor(Color.WHITE);
            text.setTextSize(18);
            text.setPadding(0, side / 2, 0, 0);
            content.addView(text, new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));
            setContentView(content);
            loading = content;
            tellSteps(text, text.getText());
        });
    }

    /** What fumarole works at before the game, while its file says so; `started` otherwise. */
    private void tellSteps(TextView text, CharSequence started) {
        String steps = Os.getenv(STEPS);
        if (steps == null || loading == null) {
            return;
        }
        text.setText(makingProgram(new File(steps)) ? "Steam is making this game's program" : started);
        text.postDelayed(() -> tellSteps(text, started), STEP_MILLIS);
    }

    private static boolean makingProgram(File steps) {
        boolean making = false;
        try {
            for (String line : Files.readAllLines(steps.toPath())) {
                making = line.contains("\"making-program\"") && !line.contains("\"made\"");
            }
        } catch (IOException unread) {
            return false;
        }
        return making;
    }

    @Override
    protected void hide_progress() {
    }
}
