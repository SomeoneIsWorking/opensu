package io.github.someoneisworking.opensu;

import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Messenger;
import android.provider.Settings;
import android.util.Log;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.PointerIcon;
import android.view.SurfaceControl;
import android.view.SurfaceHolder;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Toast;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

import java.io.File;
import java.io.IOException;
import java.util.Collections;

/** The shell: libmain.so on SDL, with the launches native code asks for. */
public final class ShellActivity extends LandscapeActivity {
    private Launches launches;
    private MusicVolume volume;
    private DocumentTree documents;
    /** The LAN announcement and browsing while LAN is on, else null. */
    private LanDiscovery lan;
    private WifiHold wifiHold;
    private DownloadHold downloadHold;
    /** The manifest's android.hardware.vulkan.version. */
    private static final int VULKAN_VERSION = 0x400003;
    private static final int PICK_FOLDER = 0x5af;
    /** Past what a game gets to put its saves away (Launches.WINDOWS_END_MILLIS). */
    private static final long END_MILLIS = 25_000;
    /** The folder picker's answer until native code takes it: a tree URI, "" when cancelled. */
    private String pickedFolder;
    /** The shell came to the front over a running game, so its Guide menu opens; taken once. */
    private boolean menuRequested;
    /** The game opened the shell and nothing has come between them since. */
    private volatile boolean overGame;
    /** The shell shows something over the game that the game waits for, such as a file it asked for. */
    private volatile boolean heldOver;
    /** The game went to the front only so that it is what shows behind the shell. */
    private boolean gameGoesFirst;
    private volatile boolean inFront;
    /** The shell comes over the game by itself, with something to show other than the Guide menu. */
    private volatile boolean comesItself;
    private volatile String endReason;
    /** The game in this window asked for the keyboard; taken once. */
    private boolean keyboardRequested;
    /** Where that text field is: 1 in the window's lower half, -1 in the upper, 0 for none. */
    private int textHalf;
    private final GameInput gameInput = new GameInput(this::requestMenu);
    private PointerIcon gamePointer;
    /** Whether the shell has something to show over the game in its window. */
    private boolean layerShown = true;
    /** Pixels from the left edge whose touches are the shell's rather than the Back gesture's. */
    private int edgeTouch;
    private final Messenger runnerInbox = new Messenger(new Handler(Looper.getMainLooper(), message -> {
        if (message.what == RetroService.MENU) {
            requestMenu();
        } else if (message.what == RetroService.TURN) {
            turnScreen(message.arg1 != 0);
        }
        return true;
    }));

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        RunnerEnvironment.applyFumarole(this);
        RunnerEnvironment.applyFile(new File(getFilesDir(), "environment"));
        try {
            AssetInstall.ensure(this);
        } catch (IOException error) {
            // The shell reports the missing typeface itself; this says why it is missing.
            Log.e("openSU", "the shipped assets could not be installed: " + error.getMessage());
        }
        launches = new Launches(this);
        volume = new MusicVolume(this);
        documents = new DocumentTree(this);
        downloadHold = new DownloadHold(this);
        super.onCreate(savedInstanceState);
        if (!drawsHere()) {
            // Before onResume, so SDL has not started native main.
            cannotDraw(null);
            finish();
            return;
        }
        seeThrough(false);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            getContentView().addOnLayoutChangeListener((view, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) -> excludeEdge(view));
        }
    }

    /** The manifest's Vulkan is declared, or found: some boxes have it and do not declare it. */
    private boolean drawsHere() {
        if (RunnerEnvironment.withoutVulkan()) {
            return false;
        }
        return getPackageManager().hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_VERSION, VULKAN_VERSION)
                || SDLActivity.mBrokenLibraries || findsVulkanDevice();
    }

    /** libmain's: whether the Vulkan loader lists a device. */
    private static native boolean findsVulkanDevice();

    /** Says that openSU cannot draw here, and `reason` when a GPU failed to start. Any thread. */
    public void cannotDraw(String reason) {
        startActivity(new Intent(this, NoGraphicsActivity.class).putExtra(NoGraphicsActivity.EXTRA_REASON, reason));
    }

    @Override
    protected void onDestroy() {
        endReason = isChangingConfigurations()
                ? "Android makes its screen anew for a change of " + Integer.toHexString(getChangingConfigurations())
                : isFinishing() ? "its screen was closed" : "Android took its screen";
        awaitShell();
        super.onDestroy();
        // SDL ends a second start in this process without a word.
        System.exit(0);
    }

    /** SDL waits a second and then frees what its thread still uses; closing a game takes longer. */
    private static void awaitShell() {
        Thread shell = mSDLThread;
        if (shell == null) {
            return;
        }
        nativeSendQuit();
        try {
            shell.join(END_MILLIS);
        } catch (InterruptedException interrupted) {
            Thread.currentThread().interrupt();
        }
    }

    /** Called from the shell's session as it ends: why Android ended it, or null. */
    public String endReason() {
        return endReason;
    }

    /** Back that no view took is the shell's as well; SDL would close the screen. */
    @Override
    public void onBackPressed() {
        onNativeKeyDown(KeyEvent.KEYCODE_BACK);
        onNativeKeyUp(KeyEvent.KEYCODE_BACK);
    }
    /**
     * Called from the Android game overlay: touches over the game that start within `edge` pixels
     * of the left edge, or on the shell's keyboard, are the shell's.
     */
    public void shellTouches(int edge, int left, int top, int right, int bottom) {
        runOnUiThread(() -> {
            gameInput.shellTouches(edge, new Rect(left, top, right, bottom));
            edgeTouch = edge;
            excludeEdge(getContentView());
        });
    }

    // Android honours 200 dp of each edge at most, so the middle, where the shell's button shows.
    private void excludeEdge(View content) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
            return;
        }
        int reach = Math.round(200 * getResources().getDisplayMetrics().density);
        int middle = content.getHeight() / 2;
        content.setSystemGestureExclusionRects(Collections.singletonList(new Rect(0, middle - (reach / 2), edgeTouch, middle + (reach / 2))));
    }

    // Its alpha reaches the compositor, so what it leaves clear shows the game behind it.
    @Override
    protected SDLSurface createSDLSurface(Context context) {
        SDLSurface surface = super.createSDLSurface(context);
        surface.getHolder().setFormat(PixelFormat.TRANSLUCENT);
        // Above the SurfaceView a game in this window draws on.
        surface.setZOrderMediaOverlay(true);
        surface.getHolder().addCallback(new SurfaceHolder.Callback() {
            @Override
            public void surfaceCreated(SurfaceHolder holder) {
            }

            // A new surface comes shown.
            @Override
            public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                if (!layerShown) {
                    showLayer();
                }
            }

            @Override
            public void surfaceDestroyed(SurfaceHolder holder) {
            }
        });
        return surface;
    }

    /**
     * Called from the Android game overlay: `mode` (`display::OverlayMode`) is over the running
     * game; false when the game has a screen of its own.
     */
    public boolean showOverGame(int mode) {
        RunnerHost game = launches.inWindow();
        if (game == null) {
            return false;
        }
        runOnUiThread(() -> {
            gameInput.follow(game.takesInput() ? game : null, mode);
            layerShown = mode != GameInput.HIDDEN;
            showLayer();
            showPointer();
        });
        return true;
    }

    /** Called from the Android game overlay: whether the Windows game here shows a picture. */
    public boolean gameShows() {
        RunnerHost game = launches.inWindow();
        return game != null && game.shows();
    }

    /** Called from the game typing: whether the game here takes what is typed. */
    public boolean typesIntoGame() {
        RunnerHost game = launches.inWindow();
        return game != null && game.takesInput();
    }

    /** Called from the game typing. */
    public void typeIntoGame(String text) {
        runOnUiThread(() -> gameInput.type(text));
    }

    /** Called from the game typing: `key` is one of KeyEvent's codes. */
    public void pressInGame(int key) {
        runOnUiThread(() -> gameInput.press(key));
    }

    /** The compositor leaves a layer that shows nothing out, and the game may go straight to the screen. */
    private void showLayer() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q || !mSurface.getHolder().getSurface().isValid()) {
            return;
        }
        try (SurfaceControl.Transaction change = new SurfaceControl.Transaction()) {
            change.setVisibility(mSurface.getSurfaceControl(), layerShown).apply();
        }
    }

    /** The game in this window has ended. */
    void gameLeft() {
        gameInput.follow(null, GameInput.INTERACTIVE);
        layerShown = true;
        showLayer();
        gamePointer(null);
    }

    /** The pointer the game in this window shows; null for the shell's own. */
    void gamePointer(PointerIcon icon) {
        gamePointer = icon;
        showPointer();
    }

    private void showPointer() {
        mSurface.setPointerIcon(gameInput.games() ? gamePointer : null);
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        return gameInput.touch(event) || super.dispatchTouchEvent(event);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        return gameInput.motion(event) || super.dispatchGenericMotionEvent(event);
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        return gameInput.key(event) || super.dispatchKeyEvent(event);
    }

    /** Where the runner's process tells the shell what it cannot hear; every message is oneway. */
    Messenger runnerInbox() {
        return runnerInbox;
    }

    /** What SDL's surface sits in. */
    ViewGroup contentLayout() {
        return (ViewGroup) getContentView();
    }

    /** Whether Android keeps what is behind the shell on screen; below API 30 it always does. */
    void seeThrough(boolean through) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            runOnUiThread(() -> setTranslucent(through));
        }
    }

    @Override
    protected void onPause() {
        inFront = false;
        launches.shellPaused();
        super.onPause();
        if (gameGoesFirst) {
            gameGoesFirst = false;
            comeOverGame();
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        launches.shellResumed();
        inFront = true;
        if (comesItself) {
            comesItself = false;
            return;
        }
        // Back from the launcher the game goes first, or the home screen would show behind the menu.
        if (launches.running() && (overGame || !launches.resume())) {
            synchronized (this) {
                menuRequested = true;
            }
        } else {
            gameGoesFirst = heldOver && launches.running();
        }
    }

    @Override
    protected void onUserLeaveHint() {
        super.onUserLeaveHint();
        overGame = false;
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        overGame = intent.getBooleanExtra(RetroActivity.EXTRA_FROM_GAME, false);
    }

    /** Called from the intent ProcessLauncher backend: null once started, else why not. */
    public String launch(String program, String[] args, String[] environment) {
        synchronized (this) {
            menuRequested = false;
        }
        heldOver = false;
        return launches.start(program, args, environment);
    }

    /** The game in this window asked for the Guide menu. */
    void requestMenu() {
        synchronized (this) {
            menuRequested = true;
        }
        askShell();
    }

    /** libmain's: has the shell's loop ask for what was requested here. */
    private static native void askShell();

    /** The game in this window has a text field the player touched. */
    void requestKeyboard() {
        synchronized (this) {
            keyboardRequested = true;
            textHalf = 2 * gameInput.lastTouch() > getWindow().getDecorView().getHeight() ? 1 : -1;
        }
        askShell();
    }

    /** Called from the Android game overlay: whether the keyboard was asked for since last time. */
    public synchronized boolean takeKeyboardRequest() {
        boolean requested = keyboardRequested;
        keyboardRequested = false;
        return requested;
    }

    /** Called from the Android game overlay: {@link #textHalf}, once. */
    public synchronized int textHalf() {
        int half = textHalf;
        textHalf = 0;
        return half;
    }

    /** Called from the Android game overlay: whether the Guide menu was asked for since last time. */
    public synchronized boolean takeMenuRequest() {
        boolean requested = menuRequested;
        menuRequested = false;
        return requested;
    }

    /** Called from the Android game overlay: the shell comes to the front, the game over. */
    public void showShell() {
        launches.showShell();
    }

    /** Called from the Android game overlay: the shell shows something over the running game. */
    public void comeOverGame() {
        if (inFront) {
            return;
        }
        comesItself = true;
        heldOver = launches.comeOver();
        if (!heldOver) {
            comesItself = false;
        }
    }

    /** Called from the Android game overlay: the running game comes back to the front. */
    public boolean resumeGame() {
        overGame = false;
        heldOver = false;
        return launches.resume();
    }

    /** Whether the last launch is still running. */
    public boolean launchRunning() {
        return launches.running();
    }

    /** How the last launch ended: 128 plus the signal, or 0 for a plain end. */
    public int launchExitStatus() {
        return launches.exitStatus();
    }

    /** Ends the last launch where it is ours to end (the runner), and returns once it is gone. */
    public void stopLaunch() {
        launches.stop();
    }

    /** Called from the AudioManager volume backend: {percent, muted ? 1 : 0}. */
    public int[] musicVolume() {
        return volume.read();
    }

    public boolean setMusicVolume(int percent) {
        return volume.setPercent(percent);
    }

    public boolean setMusicMuted(boolean muted) {
        return volume.setMuted(muted);
    }

    /** Called from the folder picker backend: opens the system's folder picker. */
    public void pickFolder() {
        runOnUiThread(() -> {
            Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            pick.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                    | Intent.FLAG_GRANT_WRITE_URI_PERMISSION
                    | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
            try {
                startActivityForResult(pick, PICK_FOLDER);
            } catch (ActivityNotFoundException error) {
                // Some TVs ship without Android's Files app.
                Log.e("openSU", "this system has no folder picker: " + error.getMessage());
                Toast.makeText(this, "This device has no folder picker", Toast.LENGTH_LONG).show();
                synchronized (this) {
                    pickedFolder = "";
                }
            }
        });
    }

    /** The picked folder once the picker closed ("" when cancelled), else null; taken once. */
    public synchronized String takePickedFolder() {
        String answer = pickedFolder;
        pickedFolder = null;
        return answer;
    }

    /** Called from the emulator search: packages with a launcher activity. */
    public String[] installedApps() {
        Intent launchers = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER);
        java.util.Set<String> packages = new java.util.TreeSet<>();
        for (android.content.pm.ResolveInfo info
                : getPackageManager().queryIntentActivities(launchers, 0)) {
            packages.add(info.activityInfo.packageName);
        }
        return packages.toArray(new String[0]);
    }

    /** Called from the document RomTree: a picked folder's name. */
    public String documentLabel(String location) {
        return documents.label(location);
    }

    /** Called from the document RomTree: the children of a picked folder or a folder in it. */
    public String[] listDocuments(String location) {
        return documents.children(location);
    }

    /** Called from the document RomTree: a document open for reading, its descriptor the caller's. */
    public int openDocument(String location) {
        return documents.open(location);
    }

    /** Called from the document RomTree: whether openSU may write in a picked folder. */
    public boolean documentWritable(String location) {
        return documents.writable(location);
    }

    /** Called from the document RomTree: gives back the grant on a folder no longer used. */
    public void releaseDocument(String location) {
        documents.release(location);
    }

    /** Called from the document RomTree: puts a staged file in a picked folder; null, else why not. */
    public String placeDocument(String location, String relative, String file) {
        return documents.place(location, relative, file);
    }

    /** Called from the Android DNS-SD backend: announces and browses; null, else why it cannot. */
    public synchronized String lanStart(String id, String name, int port) {
        if (lan != null) {
            lan.stop();
        }
        lan = new LanDiscovery(this, id, name, port);
        String refusal = lan.start();
        if (refusal != null) {
            lan = null;
        }
        return refusal;
    }

    /** Called from native code while a remote game streams here. */
    public synchronized void holdWifi(boolean held) {
        if (wifiHold == null) {
            wifiHold = new WifiHold(this);
        }
        wifiHold.set(held);
    }

    /** Called from native code: the downloads under way, null once none is, `permille` -1 while unknown. */
    public void holdDownloads(String text, int permille) {
        runOnUiThread(() -> downloadHold.show(text, permille));
    }

    public synchronized void lanStop() {
        if (lan != null) {
            lan.stop();
            lan = null;
        }
    }

    /** The other openSUs found: "id TAB name TAB address TAB port" each. */
    public synchronized String[] lanSightings() {
        return lan != null ? lan.sightings() : new String[0];
    }

    public synchronized String lanAnnouncedName() {
        return lan != null ? lan.announcedName() : "";
    }

    /** The name the player gave this device, else its model. */
    public String lanMachineName() {
        String named = Settings.Global.getString(getContentResolver(), Settings.Global.DEVICE_NAME);
        return named != null && !named.isEmpty() ? named : Build.MODEL;
    }

    /** Called from native code: whether this build replaces itself, or a store does. */
    public boolean updatesItself() {
        return SelfUpdate.offered();
    }

    /** Called from native code: whether the store this build is for allows adult-only games in it. */
    public boolean showsAdultGames() {
        return getResources().getBoolean(R.bool.shows_adult_games);
    }

    /** Called from native code: replaces openSU with the APK at `path`; "" when the system took it. */
    public String installUpdate(String path) {
        return SelfUpdate.install(this, path);
    }

    /** Called from native code: why the update the system took did not install, once, else null. */
    public String takeUpdateFailure() {
        return SelfUpdate.takeFailure();
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != PICK_FOLDER) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        Uri tree = resultCode == RESULT_OK && data != null ? data.getData() : null;
        if (tree != null) {
            // Kept across restarts, so the library reads the folder at every start and ROMs
            // imported over the LAN can be written into it.
            getContentResolver().takePersistableUriPermission(tree,
                    Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
        }
        synchronized (this) {
            pickedFolder = tree != null ? tree.toString() : "";
        }
    }
}
