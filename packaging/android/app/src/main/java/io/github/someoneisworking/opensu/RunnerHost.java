package io.github.someoneisworking.opensu;

import android.view.InputEvent;

/** Where a game's process shows it: a task of its own, or the shell's window. */
interface RunnerHost {
    /** What the game's process is called after the package's name. */
    String processSuffix();

    /** Starts the game; null once started, else why not. */
    String start(String[] arguments, String[] environment);

    /** Whether the host stands while the process forks; it goes when the process dies. */
    boolean standing();

    /** Whether the game shows in the shell's window. */
    boolean inWindow();

    /** Whether a Windows game in the shell's window shows a picture of its own now. */
    default boolean shows() {
        return false;
    }

    /** Whether the shell passes the player's input on as it comes. */
    default boolean takesInput() {
        return false;
    }

    default void input(InputEvent event) {
    }

    /** The shell has the input now. */
    default void releaseInput() {
    }

    /** Brings the game back in front of the shell; false when there is none to bring. */
    boolean resume();

    /** Brings the shell in front of the game, which goes on showing through it. */
    void comeOver();

    /** Brings the shell back as the game ends behind it or in front. */
    void showShell();

    /** Takes down what the host shows; how long the process then gets to end itself, in ms. */
    long stop();

    /** The process is gone. */
    void ended();
}
