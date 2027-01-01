package com.dbc14.volvisionmods;

import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.util.DisplayMetrics;
import android.util.Log;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.util.TypedValue;
import android.view.View;
import android.view.ViewGroup;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.RelativeLayout;
import android.widget.TextView;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;

/**
 * Runs Don Bradman Cricket 14 (PC, 32-bit x86, Direct3D 9) with the FPWW runtime (x86 interpreter + ARM64 translator, DXVK):
 * SDL3 hosts the Vulkan surface, input and audio; libmain.so is the runtime (Windows calls answered in hle_*.c), libdxvk_d3d9.so
 * draws Direct3D 9 on Vulkan, libadrenotools loads the player's GPU driver.
 */
public class WdActivity extends SDLActivity {
    private PadView padView;
    private String touchMode = "auto";
    private TextView fpsView;
    private long fpsLastPresents, fpsLastT, fpsLastMade;
    private final Runnable fpsPoll = new Runnable() {
        @Override public void run() {
            if (fpsView == null) return;
            try {
                long[] st = nativeBootStats();
                long now = android.os.SystemClock.elapsedRealtime();
                if (st != null && st.length >= 3 && st[2] > 0 && fpsLastT > 0 && now > fpsLastT) {
                    long fps = Math.round((st[2] - fpsLastPresents) * 1000.0 / (now - fpsLastT));
                    long made = st.length >= 5 ? Math.round((st[4] - fpsLastMade) * 1000.0 / (now - fpsLastT)) : 0;
                    fpsView.setText(made > 0 ? (fps + made) + " (" + fps + "+" + made + ")" : fps + " FPS");
                }
                if (st != null && st.length >= 5) fpsLastMade = st[4];
                if (st != null && st.length >= 3) fpsLastPresents = st[2];
                fpsLastT = now;
            } catch (Throwable ignored) { }
            bootHandler.postDelayed(this, 500);
        }
    };
    private LinearLayout bootOverlay;
    private TextView bootTitleView, bootSubView;
    private final Handler bootHandler = new Handler(Looper.getMainLooper());
    private final Runnable bootPoll = new Runnable() {
        @Override public void run() {
            if (bootOverlay == null) return;
            long[] st = null;
            try { st = nativeBootStats(); } catch (Throwable ignored) { }
            if (st != null && st.length >= 3) {
                if (st[2] > 0) {
                    bootOverlay.setVisibility(View.GONE);
                    return;
                }
                long comp = st[0], cached = st[1];
                long total = st.length >= 4 ? st[3] : 0;
                long all = st.length >= 7 ? st[5] : 0, ready = st.length >= 7 ? st[6] : 0;
                if (all > 1000 && ready < all) {
                    bootSubView.setText(getString(R.string.boot_ahead, (int) (ready * 100 / all)));
                } else if (total > 0 && comp < total * 98 / 100) {
                    bootSubView.setText(getString(R.string.boot_jit_again, (int) (comp * 100 / total)));
                } else if (comp > 0) {
                    bootSubView.setText(getString(R.string.boot_jit_compiling, comp, cached));
                } else if (cached > 0) {
                    bootSubView.setText(getString(R.string.boot_jit_cached, cached));
                }
            }
            bootHandler.postDelayed(this, 400);
        }
    };

    @Override protected String[] getLibraries() {
        return new String[] { "SDL3", "main" };
    }

    static boolean hasBundledAot(android.content.Context ctx) {
        try {
            String[] list = ctx.getAssets().list("aot");
            if (list != null) {
                for (String f : list) {
                    if (f != null && f.endsWith(".bin")) return true;
                }
            }
        } catch (Throwable ignored) { }
        return false;
    }

    static void seedBundledAotCache(android.content.Context ctx, File cacheDir) {
        if (ctx == null || cacheDir == null) return;
        try {
            String[] list = ctx.getAssets().list("aot");
            if (list == null || list.length == 0) return;
            if (!cacheDir.exists()) cacheDir.mkdirs();
            byte[] buf = new byte[262144];
            for (String name : list) {
                if (name == null || !name.endsWith(".bin")) continue;
                File out = new File(cacheDir, name);
                long assetLen = -1;
                try (android.content.res.AssetFileDescriptor afd = ctx.getAssets().openFd("aot/" + name)) {
                    assetLen = afd.getLength();
                } catch (Throwable ignored) { }
                if (out.exists() && assetLen > 0 && out.length() >= assetLen) continue;
                File tmp = new File(cacheDir, name + ".tmp");
                try (InputStream is = ctx.getAssets().open("aot/" + name);
                     FileOutputStream fos = new FileOutputStream(tmp)) {
                    int n;
                    while ((n = is.read(buf)) > 0) fos.write(buf, 0, n);
                }
                if (out.exists()) out.delete();
                if (tmp.renameTo(out)) {
                    Log.i("WDRecomp", "Seeded bundled ARM64 AOT bundle: " + out.getName() + " (" + (out.length() >> 20) + " MiB)");
                }
            }
        } catch (Throwable t) {
            Log.w("WDRecomp", "seedBundledAotCache failed: " + t);
        }
    }

    @Override protected String[] getArguments() {
        String g = getIntent() != null ? getIntent().getStringExtra("game_dir") : null;
        String u = getIntent() != null ? getIntent().getStringExtra("user_dir") : null;
        String userPath = u != null ? u : Launcher.userDir(this).getAbsolutePath();
        seedBundledAotCache(this, new File(userPath, "jit_cache"));
        return new String[] {
            g != null ? g : Launcher.gameDir(this).getAbsolutePath(),
            userPath
        };
    }

    static native void nativeSetPad(int buttons, int lt, int rt, int lx, int ly, int rx, int ry);
    static native void nativeTap(float x, float y);
    static native void nativeMouse(int what, float x, float y);    // 0 goes there, 1 goes there and presses, 2 goes there and lets go, 3 lets go where it is
    static native void nativeBattery(int tenths);                  // its temperature, tenths of a degree
    private final android.content.BroadcastReceiver battery = new android.content.BroadcastReceiver() {
        @Override public void onReceive(android.content.Context c, android.content.Intent i) {
            int t = i.getIntExtra(android.os.BatteryManager.EXTRA_TEMPERATURE, 0);
            if (t > 0) try { nativeBattery(t); } catch (UnsatisfiedLinkError e) { Log.w("WDRecomp", "battery: " + e); }
        }
    };
    static native boolean nativePointer();                         // the game shows its mouse pointer: a menu
    static native void nativeLook(float dx, float dy);
    static native void nativeKey(int vk, boolean down);
    static native void nativeType(String text);
    static native int[] nativeUnlock(int what);             // what: 0 only tell, 1 unlock, 2 the others too. game_unlock.c: { 0 nothing 1 at work 2 done 3 not in the game yet 4 did not work, unlocked, all }

    /* ---- typing: a bar at the top for the game's own text boxes (its console opens with Z) ---- */
    private LinearLayout typeBar;
    private android.widget.EditText typeText;
    private void press(int vk) {
        nativeKey(vk, true);
        bootHandler.postDelayed(() -> nativeKey(vk, false), 90);
    }
    private TextView typeButton(String label, Runnable does) {
        float d = getResources().getDisplayMetrics().density;
        TextView t = new TextView(this);
        t.setText(label);
        t.setTextColor(Color.WHITE);
        t.setTextSize(13f);
        t.setTypeface(null, android.graphics.Typeface.BOLD);
        t.setGravity(Gravity.CENTER);
        t.setPadding(Math.round(13 * d), 0, Math.round(13 * d), 0);
        GradientDrawable g = new GradientDrawable();
        g.setColor(0xFF1E3A16); g.setCornerRadius(9 * d); g.setStroke(Math.max(1, Math.round(1.4f * d)), 0xFF41C41F);
        t.setBackground(g);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, Math.round(40 * d));
        p.leftMargin = Math.round(6 * d);
        t.setLayoutParams(p);
        t.setOnClickListener(v -> does.run());
        return t;
    }
    private void say(String s) { android.widget.Toast.makeText(this, s, android.widget.Toast.LENGTH_LONG).show(); }
    /** the keyboard button: opens the bar, or closes it */
    void typing() {
        if (mLayout == null) return;
        android.view.inputmethod.InputMethodManager im = (android.view.inputmethod.InputMethodManager) getSystemService(INPUT_METHOD_SERVICE);
        SharedPreferences prefs = getSharedPreferences(Launcher.PREFS, MODE_PRIVATE);
        if (typeBar != null) {
            prefs.edit().putString("typed", typeText.getText().toString()).apply();
            im.hideSoftInputFromWindow(typeText.getWindowToken(), 0);
            mLayout.removeView(typeBar);
            typeBar = null; typeText = null;
            if (mSurface != null) mSurface.requestFocus();
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
            return;
        }
        float d = getResources().getDisplayMetrics().density;
        getWindow().setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);     // the picture keeps its size
        typeBar = new LinearLayout(this);
        typeBar.setGravity(Gravity.CENTER_VERTICAL);
        typeBar.setPadding(Math.round(8 * d), Math.round(6 * d), Math.round(8 * d), Math.round(6 * d));
        typeBar.setBackgroundColor(0xF0101410);
        typeBar.setClickable(true);
        typeText = new android.widget.EditText(this);
        typeText.setSingleLine(true);
        /* no corrections, no capital at the start: a code goes in as it is */
        typeText.setInputType(android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        typeText.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI | android.view.inputmethod.EditorInfo.IME_FLAG_NO_FULLSCREEN | android.view.inputmethod.EditorInfo.IME_ACTION_DONE);
        typeText.setTextColor(Color.WHITE);
        typeText.setHintTextColor(0xFF9AA59A);
        typeText.setTextSize(15f);
        typeText.setHint(R.string.type_hint);
        typeText.setText(prefs.getString("typed", ""));
        typeText.setSelection(typeText.getText().length());
        typeBar.addView(typeButton("Z", () -> press('Z')));
        typeBar.addView(typeText, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        typeBar.addView(typeButton(Words.t("TYPE IT"), () -> nativeType(typeText.getText().toString())));
        typeBar.addView(typeButton(Words.t("ENTER"), () -> press(0x0D)));
        typeBar.addView(typeButton(Words.t("DEL"), () -> press(0x08)));
        typeBar.addView(typeButton("\u2715", this::typing));
        RelativeLayout.LayoutParams p = new RelativeLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        p.addRule(RelativeLayout.ALIGN_PARENT_TOP);
        mLayout.addView(typeBar, p);
    }
    static native long[] nativeBootStats();

    @Override protected void attachBaseContext(android.content.Context c) { super.attachBaseContext(Words.wrap(c)); Words.load(c); }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        registerReceiver(battery, new android.content.IntentFilter(android.content.Intent.ACTION_BATTERY_CHANGED));
        if (mSurface == null) return;
        android.content.Intent in = getIntent();
        SharedPreferences prefs = getSharedPreferences(Launcher.PREFS, MODE_PRIVATE);
        touchMode = (in != null && in.hasExtra("touch_mode")) ? in.getStringExtra("touch_mode") : prefs.getString(Launcher.PREF_TOUCH, "auto");
        if (mLayout != null) {
            padView = new PadView(this, touchMode);
            mLayout.addView(padView,
                    new RelativeLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

            boolean meter = (in != null && in.hasExtra("fps_meter")) ? in.getBooleanExtra("fps_meter", false) : prefs.getBoolean(Launcher.PREF_FPSMETER, false);
            if (meter) {
                fpsView = new TextView(this);
                fpsView.setTextColor(0xFF7DFF3A);
                fpsView.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
                fpsView.setTypeface(android.graphics.Typeface.MONOSPACE, android.graphics.Typeface.BOLD);
                fpsView.setBackgroundColor(0x99000000);
                fpsView.setPadding(18, 6, 18, 6);
                fpsView.setText("-- FPS");
                fpsView.setClickable(false);
                RelativeLayout.LayoutParams flp = new RelativeLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                flp.leftMargin = Math.round(Math.max(getResources().getDisplayMetrics().widthPixels, getResources().getDisplayMetrics().heightPixels) * 0.27f); flp.topMargin = 16;   /* right of the game's mission list */
                mLayout.addView(fpsView, flp);
                bootHandler.postDelayed(fpsPoll, 1000);
            }

            /* Non-blocking first-boot JIT compilation indicator; hides automatically on first Vulkan Present */
            bootOverlay = new LinearLayout(this);
            bootOverlay.setOrientation(LinearLayout.HORIZONTAL);
            bootOverlay.setGravity(Gravity.CENTER_VERTICAL);
            bootOverlay.setClickable(false);
            bootOverlay.setFocusable(false);
            int padH = Math.round(18 * getResources().getDisplayMetrics().density);
            int padV = Math.round(12 * getResources().getDisplayMetrics().density);
            bootOverlay.setPadding(padH, padV, padH, padV);
            GradientDrawable bg = new GradientDrawable();
            bg.setColor(Color.argb(205, 12, 16, 22));
            bg.setCornerRadius(14 * getResources().getDisplayMetrics().density);
            bg.setStroke(2, Color.argb(140, 0, 200, 232));
            bootOverlay.setBackground(bg);

            ProgressBar spinner = new ProgressBar(this);
            int spSize = Math.round(28 * getResources().getDisplayMetrics().density);
            LinearLayout.LayoutParams spLp = new LinearLayout.LayoutParams(spSize, spSize);
            spLp.rightMargin = Math.round(14 * getResources().getDisplayMetrics().density);
            bootOverlay.addView(spinner, spLp);

            LinearLayout col = new LinearLayout(this);
            col.setOrientation(LinearLayout.VERTICAL);
            bootTitleView = new TextView(this);
            bootTitleView.setText(R.string.boot_jit_title);
            bootTitleView.setTextColor(Color.WHITE);
            bootTitleView.setTextSize(14f);
            bootSubView = new TextView(this);
            bootSubView.setText(R.string.boot_jit_init);
            bootSubView.setTextColor(Color.argb(210, 200, 205, 215));
            bootSubView.setTextSize(12f);
            col.addView(bootTitleView);
            col.addView(bootSubView);
            bootOverlay.addView(col);

            RelativeLayout.LayoutParams olp = new RelativeLayout.LayoutParams(
                    ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            olp.addRule(RelativeLayout.CENTER_IN_PARENT);
            mLayout.addView(bootOverlay, olp);
            bootHandler.postDelayed(bootPoll, 500);
        }

        /* The settings, for the runtime (FPWW's: 32-bit x86, Direct3D 9 through DXVK) as environment variables. */
        String exe = in != null ? in.getStringExtra("exe") : null;
        nativeSetenv("USF_EXE", exe != null ? exe : GameImporter.MAIN_EXE);
        String saveDir = (in != null && in.hasExtra("save_dir")) ? in.getStringExtra("save_dir") : Launcher.saveDir(this).getAbsolutePath();
        nativeSetenv("USF_SAVEDIR", saveDir);
        final boolean weak = in != null && in.getBooleanExtra("weak", false);
        String preset = (in != null && in.hasExtra("gfx_preset")) ? in.getStringExtra("gfx_preset") : prefs.getString(Launcher.PREF_PRESET, "balanced");
        int fpsCap = (in != null && in.hasExtra("fps_cap")) ? in.getIntExtra("fps_cap", Launcher.FPS_STEADY) : prefs.getInt(Launcher.PREF_FPS, Launcher.FPS_STEADY);
        boolean steady = fpsCap == Launcher.FPS_STEADY;
        if (steady) fpsCap = 60;
        /* Frame generation: the game at 30, a picture made in between each two (DXVK's, USF_INTERP), shown at 60 */
        boolean fg = in != null && in.getStringExtra("fg_model") != null;
        boolean twice = fg && in.getBooleanExtra("fg_twice", false);
        android.view.WindowManager.LayoutParams lp = getWindow().getAttributes();
        float hz = 60f;
        for (android.view.Display.Mode m : getWindowManager().getDefaultDisplay().getSupportedModes()) hz = Math.max(hz, m.getRefreshRate());
        if (twice && hz < 110f) twice = false;
        if (fg) { nativeSetenv("USF_INTERP", "1"); fpsCap = twice ? 60 : 30; }
        nativeSetenv("USF_FPS", String.valueOf(fpsCap));
        /* the panel's rate: 60 Hz (30 fps: each frame shown for 2 vblanks, with frame generation the second is a made one),
         * 120 Hz for frame generation 60 -> 120 */
        float want = twice ? 120f : 60f;
        nativeSetenv("USF_DISPLAY_HZ", String.valueOf(Math.round(want)));
        lp.preferredRefreshRate = want;
        getWindow().setAttributes(lp);
        nativeSetenv("USF_GFX_PRESET", preset);
        String gpu = Gpu.name(this);
        int mali = Gpu.mali(gpu);
        nativeSetenv("USF_GPU_KIND", (mali == Gpu.NOT_MALI ? "not a Mali" : mali == Gpu.WEAK ? "small Mali" : mali == Gpu.MID ? "middle Mali" : "large Mali") + " (" + gpu + ")");
        nativeSetenv("USF_WEAK", weak ? "1" : "0");
        if ("low".equals(preset) || weak) nativeSetenv("DXVK_LEAN_SAMPLING", "1");
        if (in != null && in.hasExtra("memory") && in.getIntExtra("memory", 3) < 3) nativeSetenv("USF_JIT_HOT", "8");   /* Fast CPU mode: translate sooner */

        /* Vulkan driver (Auto / Turnip in the app / System / a custom .zip): the runtime's gpu_driver.c */
        String vkMode = (in != null && in.hasExtra("vk_driver")) ? in.getStringExtra("vk_driver") : prefs.getString(VulkanDriverManager.PREF_DRIVER_MODE, "auto");
        if ("custom".equals(vkMode) && in != null && in.getStringExtra("vk_dir") != null) {
            nativeSetenv("WD_VK_DRIVER", "custom");
            nativeSetenv("WD_VK_DRIVER_DIR", in.getStringExtra("vk_dir"));
            nativeSetenv("WD_VK_DRIVER_LIB", in.getStringExtra("vk_lib"));
            nativeSetenv("WD_VK_DRIVER_NAME", in.getStringExtra("vk_name"));
        } else {
            nativeSetenv("USF_GPU_DRIVER", "turnip".equals(vkMode) || "bundled".equals(vkMode) ? "turnip" : "system".equals(vkMode) ? "system" : "auto");
        }

        /* Resolution: the game draws at this size (USF_SCREEN), FSR 1 enlarges it to the screen (DXVK_FSR) */
        String resMode = (in != null && in.hasExtra("res_mode")) ? in.getStringExtra("res_mode") : prefs.getString(Launcher.PREF_RES, "720");
        DisplayMetrics dm = new DisplayMetrics();
        getWindowManager().getDefaultDisplay().getRealMetrics(dm);
        int w = Math.max(dm.widthPixels, dm.heightPixels), h = Math.min(dm.widthPixels, dm.heightPixels);
        int maxW = "native".equals(resMode) ? w : "540".equals(resMode) ? 960 : "900".equals(resMode) ? 1600 : "1080".equals(resMode) ? 1920 : 1280;
        if (w > maxW) {
            int sw = maxW, sh = Math.round((float) h * maxW / w / 4f) * 4;
            nativeSetenv("USF_SCREEN", sw + "x" + sh);
            nativeSetenv("DXVK_FSR", "1");
            Log.i("WDRecomp", "game picture " + sw + "x" + sh + " (display " + w + "x" + h + "), FSR 1 to the screen");
        }
    }

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int kc = event.getKeyCode();
        if (kc == KeyEvent.KEYCODE_BACK) {
            if (typeBar != null) { if (event.getAction() == KeyEvent.ACTION_UP) typing(); return true; }
            if (event.getAction() == KeyEvent.ACTION_DOWN) nativeKey(0x1B /* VK_ESCAPE */, true);
            else if (event.getAction() == KeyEvent.ACTION_UP) nativeKey(0x1B /* VK_ESCAPE */, false);
            return true;
        }
        if ("auto".equals(touchMode) && padView != null && event.getDeviceId() > 0
                && kc != KeyEvent.KEYCODE_VOLUME_UP && kc != KeyEvent.KEYCODE_VOLUME_DOWN && kc != KeyEvent.KEYCODE_VOLUME_MUTE) {
            InputDevice d = event.getDevice();
            if (d != null && ((d.getSources() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                    || (d.getSources() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK)) {
                padView.hideForGamepad();
            }
        }
        return super.dispatchKeyEvent(event);
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if ("auto".equals(touchMode) && padView != null && event.getDeviceId() > 0
                && (event.getSource() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK) {
            padView.hideForGamepad();
        }
        return super.dispatchGenericMotionEvent(event);
    }

    @Override protected void onDestroy() {
        bootHandler.removeCallbacks(bootPoll);
        try { unregisterReceiver(battery); } catch (IllegalArgumentException e) { Log.w("WDRecomp", "battery: " + e); }
        super.onDestroy();
        /* Clean native process teardown so relaunch never hits SDL single-window state */
        Process.killProcess(Process.myPid());
    }
}
