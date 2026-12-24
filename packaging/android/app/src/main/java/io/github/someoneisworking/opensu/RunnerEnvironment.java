package io.github.someoneisworking.opensu;

import android.content.Context;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.List;

/** The process's environment, set before native config reads it. */
final class RunnerEnvironment {
    private RunnerEnvironment() {
    }

    /** A launch's `NAME=value` entries. */
    static void apply(String[] environment) {
        if (environment == null) {
            return;
        }
        for (String entry : environment) {
            set(entry);
        }
    }

    /**
     * The shell's own `NAME=value` lines from `file` in its private files, which only openSU or,
     * on a debuggable build, `run-as` writes: how a test run points openSU at stand-ins.
     */
    static void applyFile(File file) {
        if (!file.isFile()) {
            return;
        }
        List<String> lines;
        try {
            lines = Files.readAllLines(file.toPath(), StandardCharsets.UTF_8);
        } catch (IOException error) {
            Log.e("openSU", "cannot read " + file + ": " + error.getMessage());
            return;
        }
        for (String line : lines) {
            if (!line.isBlank() && !line.startsWith("#")) {
                set(line.strip());
            }
        }
    }

    /** fumarole's folders, which a desktop's environment would tell it. */
    static void applyFumarole(Context context) {
        File files = context.getFilesDir();
        File home = new File(files, "fumarole");
        apply(new String[] {
            "FUMAROLE_CONFIG_DIR=" + new File(home, "config"),
            "FUMAROLE_DATA_DIR=" + home,
            "FUMAROLE_WINDOWS_DIR=" + new File(files, "share/opensu/fumarole/windows"),
        });
    }

    /** OPENSU_TELEVISION, as native config reads it: this screen is taken for a television's. */
    static boolean television() {
        return "1".equals(Os.getenv("OPENSU_TELEVISION"));
    }

    /** OPENSU_NO_VULKAN: a test run on a device that has it stands for one that has not. */
    static boolean withoutVulkan() {
        return "1".equals(Os.getenv("OPENSU_NO_VULKAN"));
    }

    private static void set(String entry) {
        int equals = entry.indexOf('=');
        if (equals <= 0) {
            return;
        }
        try {
            Os.setenv(entry.substring(0, equals), entry.substring(equals + 1), true);
            Log.i("openSU", "environment " + entry.substring(0, equals) + " set");
        } catch (ErrnoException error) {
            Log.e("openSU", "cannot set " + entry.substring(0, equals) + ": " + error.getMessage());
        }
    }
}
