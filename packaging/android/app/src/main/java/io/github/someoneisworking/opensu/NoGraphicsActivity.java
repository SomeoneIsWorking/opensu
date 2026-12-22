package io.github.someoneisworking.opensu;

import android.app.Activity;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Says why openSU cannot draw here; the system's own views, in a process of its own. */
public final class NoGraphicsActivity extends Activity {
    /** What failed, for a GPU that is there and did not start; none when there is no Vulkan. */
    static final String EXTRA_REASON = "reason";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        String name = getString(R.string.app_name);
        String reason = getIntent().getStringExtra(EXTRA_REASON);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER);
        int margin = dp(48);
        page.setPadding(margin, margin, margin, margin);
        if (reason == null) {
            page.addView(words(name + " cannot run on this device", 28));
            page.addView(words(name + " draws with Vulkan, and this device's graphics do not have it. "
                    + "It runs on devices that do.", 18));
        } else {
            page.addView(words(name + " could not start", 28));
            page.addView(words("This device's graphics did not start: " + reason, 18));
        }
        Button close = new Button(this);
        close.setText("Close");
        close.setTextSize(18);
        close.setMinWidth(dp(160));
        close.setOnClickListener(view -> finish());
        page.addView(close, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        setContentView(page);
        close.requestFocus();
    }

    private TextView words(String text, int size) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(size);
        view.setGravity(Gravity.CENTER);
        view.setMaxWidth(dp(640));
        view.setPadding(0, 0, 0, dp(24));
        return view;
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
