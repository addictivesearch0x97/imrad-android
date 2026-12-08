package com.example.imrad;

import android.app.NativeActivity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputConnectionWrapper;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.Toast;
import android.window.OnBackInvokedCallback;
import android.window.OnBackInvokedDispatcher;

/**
 * Hosts the native ImRAD editor.
 *
 * Responsibilities:
 *  - load libimrad.so and let NativeActivity create the surface;
 *  - provide a hidden EditText for the soft keyboard and forward typed
 *    characters to the editor (ImGui needs the text, not key codes);
 *  - report display insets (status bar / nav bar / keyboard) and rotation;
 *  - forward the back gesture to the native side.
 *
 * The layout is edge-to-edge on every supported version (Android 12..16). The
 * editor handles the insets itself through ImRad::GetUserData(), so the native
 * surface stays full screen and no inset padding is applied here.
 */
public class MainActivity extends NativeActivity
        implements TextWatcher, android.widget.TextView.OnEditorActionListener {

    private static final String SENTINEL = " ";
    private EditText mEditText;
    private View mView;
    private boolean mSelfChange = false;
    private OnBackInvokedCallback mBackCallback;

    // Native hooks (implemented in src/app/main_android.cpp)
    private native void OnGlobalLayout(int statusBarHeight, int navBarHeight, int kbdHeight);
    private native void OnScreenRotation(int deg);
    private native void OnInputCharacter(int ch);
    private native void OnSpecialKey(int code);
    private native void OnBackPressed();

    private void resetSentinelBuffer() {
        mSelfChange = true;
        mEditText.setText(SENTINEL);
        mEditText.setSelection(SENTINEL.length());
        mSelfChange = false;
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        // Load the native library named in the manifest meta-data.
        try {
            ActivityInfo ai = getPackageManager().getActivityInfo(
                    getIntent().getComponent(), PackageManager.GET_META_DATA);
            if (ai.metaData != null) {
                String ln = ai.metaData.getString("android.app.lib_name");
                if (ln != null)
                    System.loadLibrary(ln);
            }
        } catch (PackageManager.NameNotFoundException e) {
            // NativeActivity loads the library itself; nothing to do.
        }

        // Full screen without the system bars stealing space from the surface.
        applyEdgeToEdge();

        // A 1x1 hidden EditText receives the soft keyboard input.
        FrameLayout layout = new FrameLayout(this);
        setContentView(layout, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        mEditText = new EditText(this) {
            @Override
            public InputConnection onCreateInputConnection(EditorInfo outAttrs) {
                InputConnection base = super.onCreateInputConnection(outAttrs);
                if (base == null)
                    return null;
                return new InputConnectionWrapper(base, true) {
                    @Override
                    public boolean deleteSurroundingText(int beforeLength, int afterLength) {
                        if (beforeLength > 0 && afterLength == 0) {
                            for (int i = 0; i < beforeLength; i++)
                                OnSpecialKey(KeyEvent.KEYCODE_DEL);
                            resetSentinelBuffer();
                            return true;
                        }
                        return super.deleteSurroundingText(beforeLength, afterLength);
                    }

                    @Override
                    public boolean sendKeyEvent(KeyEvent event) {
                        if (event.getAction() == KeyEvent.ACTION_DOWN) {
                            int kc = event.getKeyCode();
                            if (kc == KeyEvent.KEYCODE_DEL || kc == KeyEvent.KEYCODE_ENTER
                                    || kc == KeyEvent.KEYCODE_NUMPAD_ENTER || kc == KeyEvent.KEYCODE_TAB) {
                                OnSpecialKey(kc);
                                resetSentinelBuffer();
                                return true;
                            }
                        }
                        return super.sendKeyEvent(event);
                    }
                };
            }
        };
        mEditText.setOnEditorActionListener(this);
        mEditText.addTextChangedListener(this);
        mEditText.setLayoutParams(new FrameLayout.LayoutParams(1, 1));
        resetSentinelBuffer();
        layout.addView(mEditText);

        // The real surface is created by NativeActivity below this view.
        mView = new View(this);
        mView.setLayoutParams(new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        layout.addView(mView);

        // Register Android 13+ predictive back callback (enableOnBackInvokedCallback="true").
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            mBackCallback = this::OnBackPressed;
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                    OnBackInvokedDispatcher.PRIORITY_DEFAULT, mBackCallback);
        }

        // Watch layout changes to compute the soft keyboard height.
        View root = getWindow().getDecorView().findViewById(android.R.id.content);
        root.getViewTreeObserver().addOnGlobalLayoutListener(this::reportInsets);
    }

    private void applyEdgeToEdge() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            getWindow().setDecorFitsSystemWindows(false);
        } else {
            // Android 11 and older (minSdk 26 keeps this reachable)
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            getWindow().getAttributes().layoutInDisplayCutoutMode =
                    android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        }
    }

    private void reportInsets() {
        View decor = getWindow().getDecorView();
        int screenHeight = decor.getRootView().getHeight();

        int statusBar = 0;
        int navBar = 0;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowInsets wi = decor.getRootWindowInsets();
            if (wi != null) {
                Insets bars = wi.getInsets(WindowInsets.Type.systemBars());
                statusBar = bars.top;
                navBar = bars.bottom;
                if (getResources().getConfiguration().orientation == Configuration.ORIENTATION_LANDSCAPE) {
                    navBar = Math.max(bars.bottom, bars.left + bars.right);
                }
            }
        } else {
            int dpi = getResources().getConfiguration().densityDpi;
            statusBar = 24 * dpi / 160;
            navBar = 48 * dpi / 160;
        }

        int visibleBottom = 0;
        android.graphics.Rect r = new android.graphics.Rect();
        decor.getWindowVisibleDisplayFrame(r);
        visibleBottom = Math.max(0, screenHeight - r.bottom);
        int kbdHeight = Math.max(0, visibleBottom - navBar);

        OnGlobalLayout(statusBar, navBar, kbdHeight);
        OnScreenRotation(getRotation());
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        OnScreenRotation(getRotation());
        reportInsets();
    }

    /** 0, 90, 180 or 270 degrees, matching ImRad's screen-space handling. */
    public int getRotation() {
        switch (getWindowManager().getDefaultDisplay().getRotation()) {
            case android.view.Surface.ROTATION_90: return 90;
            case android.view.Surface.ROTATION_180: return 180;
            case android.view.Surface.ROTATION_270: return 270;
            default: return 0;
        }
    }

    /** Logical density in dpi, used for ImRad's device independent pixels. */
    public int getDpi() {
        return getResources().getConfiguration().densityDpi;
    }

    // --- Soft keyboard -------------------------------------------------------

    /** @param type see ImRad::IMEType; high byte is the IME action. */
    public void showSoftInput(final int type) {
        final int[] actionMap = {
                EditorInfo.IME_ACTION_NONE,
                EditorInfo.IME_ACTION_DONE, EditorInfo.IME_ACTION_GO,
                EditorInfo.IME_ACTION_NEXT, EditorInfo.IME_ACTION_PREVIOUS,
                EditorInfo.IME_ACTION_SEARCH, EditorInfo.IME_ACTION_SEND
        };
        runOnUiThread(() -> {
            InputMethodManager mgr =
                    (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
            if (mgr == null)
                return;
            resetSentinelBuffer();
            int action = actionMap[Math.min(actionMap.length - 1, (type >> 8) & 0xff)];
            if (action == EditorInfo.IME_ACTION_NONE && (type & 0xff) != 0)
                action = EditorInfo.IME_ACTION_DONE;
            mEditText.setImeOptions(action | EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
            mEditText.requestFocus();
            switch (type & 0xff) {
                case 0:
                    mgr.hideSoftInputFromWindow(mEditText.getWindowToken(), 0);
                    break;
                case 2: // number
                    mEditText.setInputType(InputType.TYPE_CLASS_NUMBER
                            | InputType.TYPE_NUMBER_FLAG_SIGNED);
                    mgr.showSoftInput(mEditText, InputMethodManager.SHOW_IMPLICIT);
                    break;
                case 3: // decimal
                    mEditText.setInputType(InputType.TYPE_CLASS_NUMBER
                            | InputType.TYPE_NUMBER_FLAG_DECIMAL
                            | InputType.TYPE_NUMBER_FLAG_SIGNED);
                    mgr.showSoftInput(mEditText, InputMethodManager.SHOW_IMPLICIT);
                    break;
                default:
                    mEditText.setInputType(InputType.TYPE_CLASS_TEXT
                            | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
                            | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD);
                    mgr.showSoftInput(mEditText, InputMethodManager.SHOW_IMPLICIT);
                    break;
            }
            resetSentinelBuffer();
        });
    }

    // TextWatcher: forward every typed character (and sentinel deletion as Backspace) to ImGui.
    @Override
    public void afterTextChanged(Editable s) {
        if (mSelfChange)
            return;
        String text = s.toString();
        if (text.isEmpty()) {
            // User deleted the sentinel space -> Backspace
            OnSpecialKey(KeyEvent.KEYCODE_DEL);
            resetSentinelBuffer();
            return;
        }
        int startIdx = text.startsWith(SENTINEL) ? SENTINEL.length() : 0;
        if (!text.startsWith(SENTINEL)) {
            OnSpecialKey(KeyEvent.KEYCODE_DEL);
        }
        for (int i = startIdx; i < text.length(); ) {
            int cp = text.codePointAt(i);
            if (cp == '\n')
                OnSpecialKey(KeyEvent.KEYCODE_ENTER);
            else
                OnInputCharacter(cp);
            i += Character.charCount(cp);
        }
        resetSentinelBuffer();
    }

    @Override public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
    @Override public void onTextChanged(CharSequence s, int start, int before, int count) {}

    @Override
    public boolean onEditorAction(android.widget.TextView v, int actionId, KeyEvent event) {
        if (actionId == EditorInfo.IME_ACTION_DONE
                || actionId == EditorInfo.IME_ACTION_GO
                || actionId == EditorInfo.IME_ACTION_SEND
                || actionId == EditorInfo.IME_ACTION_SEARCH
                || actionId == EditorInfo.IME_ACTION_NEXT
                || (event != null && event.getAction() == KeyEvent.ACTION_DOWN
                    && event.getKeyCode() == KeyEvent.KEYCODE_ENTER)) {
            OnSpecialKey(KeyEvent.KEYCODE_ENTER);
            InputMethodManager mgr =
                    (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
            if (mgr != null && actionId == EditorInfo.IME_ACTION_DONE)
                mgr.hideSoftInputFromWindow(mEditText.getWindowToken(), 0);
            return true;
        }
        return false;
    }

    @Override
    protected void onDestroy() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU && mBackCallback != null) {
            getOnBackInvokedDispatcher().unregisterOnBackInvokedCallback(mBackCallback);
            mBackCallback = null;
        }
        super.onDestroy();
    }

    // --- Back gesture --------------------------------------------------------

    @Override
    public void onBackPressed() {
        // Kept for Android < 13 and for apps that opted out of predictive back.
        OnBackPressed();
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event) {
        if (keyCode == KeyEvent.KEYCODE_BACK) {
            OnBackPressed();
            return true;
        }
        return super.onKeyDown(keyCode, event);
    }

    // --- Utilities exposed to the native side --------------------------------

    /** Opens a URL or file with the system handler (used by "check for update"). */
    public void openInShell(String target) {
        runOnUiThread(() -> {
            try {
                Intent intent = new Intent(Intent.ACTION_VIEW, Uri.parse(target));
                startActivity(intent);
            } catch (ActivityNotFoundException e) {
                Toast.makeText(this, "No app to open " + target, Toast.LENGTH_SHORT).show();
            }
        });
    }

    public void performHapticFeedback(int kind) {
        mView.performHapticFeedback(android.view.HapticFeedbackConstants.LONG_PRESS);
    }

    public String getClipboardText() {
        try {
            ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            if (cm != null && cm.hasPrimaryClip()) {
                ClipData clip = cm.getPrimaryClip();
                if (clip != null && clip.getItemCount() > 0) {
                    CharSequence text = clip.getItemAt(0).coerceToText(this);
                    if (text != null)
                        return text.toString();
                }
            }
        } catch (Exception ignored) {
        }
        return "";
    }

    public void setClipboardText(final String text) {
        final String safeText = text != null ? text : "";
        runOnUiThread(() -> {
            try {
                ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                if (cm != null) {
                    cm.setPrimaryClip(ClipData.newPlainText("ImRAD", safeText));
                }
            } catch (Exception ignored) {
            }
        });
    }

    /** Returns /storage/emulated/0/Android/data/<pkg>/files (always writable without permission). */
    public String getAppExternalFilesPath() {
        java.io.File dir = getExternalFilesDir(null);
        if (dir != null) {
            if (!dir.exists())
                dir.mkdirs();
            return dir.getAbsolutePath();
        }
        java.io.File fallback = getFilesDir();
        return fallback != null ? fallback.getAbsolutePath() : "";
    }

    /** Returns /storage/emulated/0/ImRAD path. */
    public String getPublicImRadPath() {
        java.io.File ext = Environment.getExternalStorageDirectory();
        if (ext != null)
            return new java.io.File(ext, "ImRAD").getAbsolutePath();
        return "/storage/emulated/0/ImRAD";
    }

    /** Returns true if full shared storage (/storage/emulated/0/ImRAD) is writable. */
    public boolean hasAllFilesAccess() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            return Environment.isExternalStorageManager();
        }
        return checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE)
                == PackageManager.PERMISSION_GRANTED;
    }

    /** Opens Android Settings screen to grant All Files Access (for /storage/emulated/0/ImRAD). */
    public void requestAllFilesAccess() {
        runOnUiThread(() -> {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                try {
                    Intent intent = new Intent(
                            Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                            Uri.parse("package:" + getPackageName()));
                    startActivity(intent);
                } catch (Exception e) {
                    try {
                        Intent intent = new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION);
                        startActivity(intent);
                    } catch (Exception e2) {
                        Toast.makeText(this, "Cannot open storage permission settings", Toast.LENGTH_SHORT).show();
                    }
                }
            } else {
                requestPermissions(new String[]{
                        android.Manifest.permission.READ_EXTERNAL_STORAGE,
                        android.Manifest.permission.WRITE_EXTERNAL_STORAGE
                }, 1001);
            }
        });
    }
}
