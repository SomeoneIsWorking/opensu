package io.github.someoneisworking.opensu;

import android.app.Activity;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.Shader;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.widget.FrameLayout;

import java.util.Collections;

/**
 * What a swipe in from the left edge brings over a Windows game, whose touches the shell never sees:
 * the shell's menu button (`ui/edge_guide_chrome`) and one for the keyboard.
 */
final class EdgeButtons {
    private static final float START_DP = 24;
    private static final float TRAVEL_DP = 40;
    private static final float BUTTON_DP = 52;
    private static final float GAP_DP = 8;
    private static final long SHOWN_MILLIS = 3000;
    // Android honours 200 dp of an edge at most.
    private static final float EXCLUDED_DP = 200;

    private final Activity activity;
    private final float density;
    private final FrameLayout layer;
    private final Runnable hide;
    private boolean swiping;
    private float startX;
    private float startY;

    EdgeButtons(Activity activity, Runnable menu, Runnable keyboard) {
        this.activity = activity;
        density = activity.getResources().getDisplayMetrics().density;
        layer = new FrameLayout(activity);
        layer.setVisibility(View.GONE);
        hide = () -> layer.setVisibility(View.GONE);
        // The menu's is in the edge's middle, as the shell shows it.
        add(new Button(activity, false), "Guide menu", 0, menu);
        add(new Button(activity, true), "Keyboard", BUTTON_DP + GAP_DP, keyboard);
        activity.addContentView(layer, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        View window = activity.getWindow().getDecorView();
        window.addOnLayoutChangeListener((view, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) -> exclude(view));
        exclude(window);
    }

    private void add(Button button, String name, float below, Runnable pressed) {
        button.setContentDescription(name);
        button.setOnClickListener(view -> {
            layer.removeCallbacks(hide);
            hide.run();
            pressed.run();
        });
        FrameLayout.LayoutParams place = new FrameLayout.LayoutParams(pixels(BUTTON_DP), pixels(BUTTON_DP),
                android.view.Gravity.CENTER_VERTICAL | android.view.Gravity.LEFT);
        button.setTranslationY(pixels(below));
        layer.addView(button, place);
    }

    /** Keeps Android's Back gesture off the part of the edge where the swipe starts. */
    private void exclude(View window) {
        int middle = window.getHeight() / 2;
        int reach = pixels(EXCLUDED_DP) / 2;
        window.setSystemGestureExclusionRects(
                Collections.singletonList(new Rect(0, middle - reach, pixels(START_DP), middle + reach)));
    }

    /** Whether the touch is the edge's, and so not the game's. */
    boolean take(MotionEvent event) {
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            startX = event.getX();
            startY = event.getY();
            swiping = layer.getVisibility() != View.VISIBLE
                    && event.isFromSource(InputDevice.SOURCE_TOUCHSCREEN) && startX < START_DP * density;
            return swiping;
        }
        if (!swiping) {
            return false;
        }
        float right = event.getX() - startX;
        if (action == MotionEvent.ACTION_MOVE && right >= TRAVEL_DP * density
                && right > Math.abs(event.getY() - startY)) {
            show();
        }
        return true;
    }

    private void show() {
        WindowInsets insets = activity.getWindow().getDecorView().getRootWindowInsets();
        int safe = insets == null ? 0 : insets.getInsets(WindowInsets.Type.displayCutout()).left;
        layer.setPadding(safe + pixels(GAP_DP), 0, 0, 0);
        layer.bringToFront();
        layer.setVisibility(View.VISIBLE);
        layer.removeCallbacks(hide);
        layer.postDelayed(hide, SHOWN_MILLIS);
    }

    private int pixels(float dp) {
        return Math.round(dp * density);
    }

    /** The shell's round glass button (`ui/touch_button`) in its default theme. */
    private static final class Button extends View {
        private static final float ICON_DP = 24;
        private static final float STROKE_DP = 2;
        private static final int INK = 0xFF1C1C1E;

        private final Paint glass = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final boolean keyboard;
        private final float dp;

        Button(Context context, boolean keyboard) {
            super(context);
            this.keyboard = keyboard;
            dp = getResources().getDisplayMetrics().density;
            ink.setColor(INK);
            ink.setStrokeWidth(STROKE_DP * dp);
            ink.setStrokeCap(Paint.Cap.ROUND);
            ink.setStyle(Paint.Style.STROKE);
        }

        @Override
        protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
            glass.setShader(new LinearGradient(0, 0, width, height, Color.argb(200, 0xF2, 0xF4, 0xF7),
                    Color.argb(217, 0xE6, 0xE9, 0xEE), Shader.TileMode.CLAMP));
        }

        @Override
        protected void onDraw(Canvas canvas) {
            float x = getWidth() * 0.5f;
            float y = getHeight() * 0.5f;
            float half = ICON_DP * dp * 0.5f;
            canvas.drawCircle(x, y, x, glass);
            if (!keyboard) {
                for (int row = -1; row <= 1; row++) {
                    float at = y + row * half * 0.55f;
                    canvas.drawLine(x - half * 0.75f, at, x + half * 0.75f, at, ink);
                }
                return;
            }
            canvas.drawRoundRect(x - half * 0.9f, y - half * 0.62f, x + half * 0.9f, y + half * 0.62f,
                    half * 0.2f, half * 0.2f, ink);
            for (int key = -2; key <= 2; key++) {
                canvas.drawPoint(x + key * half * 0.3f, y - half * 0.22f, ink);
            }
            canvas.drawLine(x - half * 0.35f, y + half * 0.25f, x + half * 0.35f, y + half * 0.25f, ink);
        }
    }
}
