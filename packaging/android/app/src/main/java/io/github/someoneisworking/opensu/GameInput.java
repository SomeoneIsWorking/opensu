package io.github.someoneisworking.opensu;

import android.graphics.Rect;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.KeyCharacterMap;
import android.view.KeyEvent;
import android.view.MotionEvent;

import java.util.HashMap;
import java.util.Map;

/**
 * Whose the player's input is while a game in the shell's window takes it: what
 * `display::OverlayMode` says is over the game. A touch is one's from the first finger down to the
 * last one up. UI thread only.
 */
final class GameInput {
    /** `display::OverlayMode`'s values. */
    static final int HIDDEN = 0;
    static final int PASSIVE = 1;
    static final int INTERACTIVE = 2;
    static final int TYPING = 3;

    private final Runnable menu;
    private Rect keyboard = new Rect();
    private final Map<Integer, KeyEvent> held = new HashMap<>();
    private RunnerHost game;
    private int mode = INTERACTIVE;
    private int edge;
    /** The Back or Guide key that went down over the game. */
    private int menuKey;
    /** How far down the game was last touched, in pixels. */
    private float lastTouch;
    private boolean touching;
    private boolean cancelled;

    /** `menu` opens the Guide menu. */
    GameInput(Runnable menu) {
        this.menu = menu;
    }

    /** `game` gets what is its own in `mode`; null for none. */
    void follow(RunnerHost game, int mode) {
        if (this.game != null && this.mode != INTERACTIVE && (game != this.game || mode == INTERACTIVE)) {
            letGo();
        }
        this.game = game;
        this.mode = mode;
    }

    boolean games() {
        return game != null && mode != INTERACTIVE;
    }

    private void letGo() {
        for (KeyEvent down : held.values()) {
            game.input(KeyEvent.changeAction(down, KeyEvent.ACTION_UP));
        }
        held.clear();
        if (touching && !cancelled) {
            long now = SystemClock.uptimeMillis();
            MotionEvent cancel = MotionEvent.obtain(now, now, MotionEvent.ACTION_CANCEL, 0, 0, 0);
            cancel.setSource(InputDevice.SOURCE_TOUCHSCREEN);
            game.input(cancel);
            cancelled = true;
        }
        game.releaseInput();
    }

    /** Touches that start within `edge` pixels of the left edge, or on `keyboard`, are the shell's. */
    void shellTouches(int edge, Rect keyboard) {
        this.edge = edge;
        this.keyboard = keyboard;
    }

    private boolean onShell(MotionEvent event) {
        return event.getX() < edge
                || keyboard.contains((int) event.getX(), (int) event.getY());
    }

    float lastTouch() {
        return lastTouch;
    }

    /** Whether the event was the game's. */
    boolean touch(MotionEvent event) {
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            touching = games() && !onShell(event);
            cancelled = false;
            lastTouch = touching ? event.getY() : lastTouch;
        }
        if (!touching) {
            return false;
        }
        if (!cancelled) {
            game.input(MotionEvent.obtain(event));
        }
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            touching = false;
        }
        return true;
    }

    boolean motion(MotionEvent event) {
        boolean pointer = event.isFromSource(InputDevice.SOURCE_CLASS_POINTER);
        if (!games() || (mode == TYPING && (!pointer || onShell(event)))) {
            return false;
        }
        game.input(MotionEvent.obtain(event));
        return true;
    }

    boolean key(KeyEvent event) {
        int key = event.getKeyCode();
        if (key == menuKey && event.getAction() == KeyEvent.ACTION_UP) {
            menuKey = 0;
            menu.run();
            return true;
        }
        if (!games()) {
            return false;
        }
        if (key == KeyEvent.KEYCODE_BACK || key == KeyEvent.KEYCODE_BUTTON_MODE) {
            // One that closed the menu lifts over the game and is no new press.
            if (event.getAction() == KeyEvent.ACTION_DOWN) {
                menuKey = key;
            }
            return true;
        }
        boolean pad = KeyEvent.isGamepadButton(key) || event.isFromSource(InputDevice.SOURCE_GAMEPAD);
        if (event.isSystem() || (mode == TYPING && pad)) {
            return false;
        }
        if (event.getAction() == KeyEvent.ACTION_DOWN && !pad) {
            held.put(key, new KeyEvent(event));
        } else if (event.getAction() == KeyEvent.ACTION_UP) {
            held.remove(key);
        }
        game.input(new KeyEvent(event));
        return true;
    }

    /** Types `text` into the game: the keys that make each letter, or the letter where none does. */
    void type(String text) {
        if (game == null) {
            return;
        }
        KeyCharacterMap keys = KeyCharacterMap.load(KeyCharacterMap.VIRTUAL_KEYBOARD);
        text.codePoints().forEach(point -> {
            String letter = new String(Character.toChars(point));
            KeyEvent[] presses = keys.getEvents(letter.toCharArray());
            if (presses == null) {
                game.input(new KeyEvent(SystemClock.uptimeMillis(), letter,
                        KeyCharacterMap.VIRTUAL_KEYBOARD, 0));
                return;
            }
            for (KeyEvent press : presses) {
                game.input(press);
            }
        });
    }

    /** Presses and lets go of `key`, one of KeyEvent's codes. */
    void press(int key) {
        if (game != null) {
            game.input(new KeyEvent(KeyEvent.ACTION_DOWN, key));
            game.input(new KeyEvent(KeyEvent.ACTION_UP, key));
        }
    }
}
