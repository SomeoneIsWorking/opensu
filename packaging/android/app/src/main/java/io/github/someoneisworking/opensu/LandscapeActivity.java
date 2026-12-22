package io.github.someoneisworking.opensu;

import android.content.pm.ActivityInfo;
import android.view.InputDevice;
import android.view.KeyEvent;

import org.libsdl.app.SDLControllerManager;

import io.github.someoneisworking.android.AndroidActivity;

/**
 * openSU stands where the player chose, landscape as iiSU does unless they chose portrait, and a
 * game's Rotate screen turns it from there; SDL would otherwise pick an orientation from the
 * window size.
 */
public abstract class LandscapeActivity extends AndroidActivity {
    private int rest = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE;
    private int orientation = rest;

    @Override
    public void setOrientationBis(int width, int height, boolean resizable, String hint) {
        setRequestedOrientation(orientation);
    }

    /** A TV remote's Back is the system's Back; SDL would make Escape of it, a key games take. */
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode() != KeyEvent.KEYCODE_BACK || !(isAndroidTV() || RunnerEnvironment.television()) || !isRemote(event.getDevice())) {
            return super.dispatchKeyEvent(event);
        }
        if (event.getAction() == KeyEvent.ACTION_DOWN) {
            onNativeKeyDown(KeyEvent.KEYCODE_BACK);
        } else if (event.getAction() == KeyEvent.ACTION_UP) {
            onNativeKeyUp(KeyEvent.KEYCODE_BACK);
        }
        return true;
    }

    /** A device with a D-pad and no stick or hat, which SDL_TV_REMOTE_AS_JOYSTICK=0 makes keys. */
    private static boolean isRemote(InputDevice device) {
        if (device == null || !SDLControllerManager.isDeviceSDLJoystick(device.getId())) {
            return false;
        }
        long axes = device.getMotionRanges().stream()
                .filter(range -> (range.getSource() & InputDevice.SOURCE_CLASS_JOYSTICK) != 0)
                .count();
        return axes < 2;
    }

    /** Where the shell rests; a turned game keeps its own until it ends. Any thread. */
    public void standShell(boolean portrait) {
        runOnUiThread(() -> {
            boolean resting = orientation == rest;
            rest = portrait
                    ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT
                    : ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE;
            if (resting) {
                orientation = rest;
                setRequestedOrientation(rest);
            }
        });
    }

    /** Rotate screen; fixed, so the sensor does not take it back. Any thread. */
    public void turnScreen(boolean portrait) {
        stand(portrait
                ? ActivityInfo.SCREEN_ORIENTATION_PORTRAIT
                : ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE);
    }

    /** The game that chose an orientation is over. Any thread. */
    void endTurn() {
        runOnUiThread(() -> stand(rest));
    }

    private void stand(int wanted) {
        runOnUiThread(() -> {
            orientation = wanted;
            setRequestedOrientation(wanted);
        });
    }
}
