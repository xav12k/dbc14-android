package com.dbc14.volvisionmods;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.SharedPreferences;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;

/**
 * Frame generation: the game runs at an even 30 (or 60) and one made picture goes between each two (DXVK_INTERP,
 * gfx/patches/14_interp.patch). The MAKO-FG download below is GALVAN's and is not used here.
 * What makes the pictures is not in this app: the MAKO-FG model by Eugenio Segala (CC BY-NC 4.0, non-commercial use only) is
 * fetched from its author's page when the player turns this on; with a Lossless.dll of the player's own copy of Lossless
 * Scaling in Android/media/[app]/ that one is used instead.
 */
final class FrameGen {
    static final String PREF = "frame_gen";
    private static final String PREF_120 = "frame_gen_120";
    private static final String FROM = "https://huggingface.co/eugeniosegala/MAKO-FG/resolve/18d7d690515a658c993f84029b245cb710cb83f2/";
    private static final String[][] FILES = {
        { "LICENSE", "e990112837dcd5af880065d292f22f394f87c69912f957eabc54dc0285c6a7fc" },
        { "model/mixture.spv", "f5395a370e03783273c68295c1b11215e8c0c7c978e07299b68d7e843d6c0e8e" },
        { "model/ops.spv", "431ec6d0224111435a62e9e1235d844cc9180083e9e5c79461b47d46a2b950ea" },
        { "model/transport.spv", "d2285a08b046fcb40ef63254589df3e1defa43e11e8f1026dd9a10c922db992d" },
        { "model/weights.bin", "08ed3acfefa71a6d29a208e9a64c73d6593bfc2e83eb0230fe4f8d62ff7ea781" },
    };

    private FrameGen() { }

    static File dir(Activity a) { return new File(Launcher.userDir(a), "mako-fg"); }
    static File model(Activity a) { return new File(dir(a), "model"); }
    static File dll(Activity a) { return new File(Launcher.saveDir(a).getParentFile(), "Lossless.dll"); }
    /** (Don Bradman Cricket 14: the pictures in between are made by the runtime's DXVK itself, block motion: nothing to fetch.) */
    static boolean ready(Activity a) { return true; }
    static boolean on(Activity a) {
        return a.getSharedPreferences(Launcher.PREFS, Activity.MODE_PRIVATE).getBoolean(PREF, false) && ready(a);
    }

    interface Told { void say(String text, boolean over); }

    private static boolean screen120(Activity a) {
        for (android.view.Display.Mode m : a.getWindowManager().getDefaultDisplay().getSupportedModes()) if (Math.round(m.getRefreshRate()) % 120 == 0) return true;
        return false;
    }
    /** 60 shown at 120, for strong phones with a 120 Hz screen; otherwise 30 shown at 60. */
    static boolean twice(Activity a) {
        return on(a) && a.getSharedPreferences(Launcher.PREFS, Activity.MODE_PRIVATE).getBoolean(PREF_120, false) && screen120(a);
    }
    static String label(Activity a) { return !on(a) ? "off" : twice(a) ? "60 → 120" : "30 → 60"; }

    /** Off, 30 to 60, 60 to 120 (on a 120 Hz screen), off; the first time it asks before it fetches the model. */
    static void toggle(Activity a, Told t) {
        SharedPreferences p = a.getSharedPreferences(Launcher.PREFS, Activity.MODE_PRIVATE);
        if (on(a)) {
            boolean up = !twice(a) && screen120(a);
            p.edit().putBoolean(PREF, up).putBoolean(PREF_120, up).apply();
            t.say(up ? a.getString(R.string.fg_120) : "", true);
            return;
        }
        p.edit().putBoolean(PREF_120, false).apply();
        if (ready(a)) { p.edit().putBoolean(PREF, true).apply(); t.say("", true); return; }
        new AlertDialog.Builder(a)
            .setTitle(R.string.fg_title).setMessage(R.string.fg_ask)
            .setPositiveButton(R.string.fg_get, (d, w) -> new Thread(() -> {
                String wrong = null;
                try { fetch(a, t); } catch (Exception e) { wrong = e.getMessage() != null ? e.getMessage() : e.toString(); }
                final String why = wrong;
                a.runOnUiThread(() -> {
                    if (why == null) p.edit().putBoolean(PREF, true).apply();
                    t.say(why == null ? a.getString(R.string.fg_on) : a.getString(R.string.fg_failed, why), true);
                });
            }, "fg-model").start())
            .setNegativeButton(android.R.string.cancel, null).show();
    }

    private static void fetch(Activity a, Told t) throws Exception {
        for (int i = 0; i < FILES.length; i++) {
            final int n = i + 1;
            a.runOnUiThread(() -> t.say(a.getString(R.string.fg_getting, n, FILES.length), false));
            File to = new File(dir(a), FILES[i][0]);
            if (to.isFile()) continue;
            to.getParentFile().mkdirs();
            File part = new File(to.getPath() + ".part");
            MessageDigest sha = MessageDigest.getInstance("SHA-256");
            HttpURLConnection c = (HttpURLConnection) new URL(FROM + FILES[i][0]).openConnection();
            c.setConnectTimeout(15000);
            c.setReadTimeout(30000);
            try {
                if (c.getResponseCode() != 200) throw new IOException("huggingface.co answered " + c.getResponseCode());
                try (InputStream in = c.getInputStream(); OutputStream o = new FileOutputStream(part)) {
                    byte[] b = new byte[1 << 15];
                    int all = 0;
                    for (int k; (k = in.read(b)) > 0 && all < 8 << 20; all += k) { o.write(b, 0, k); sha.update(b, 0, k); }
                }
            } finally { c.disconnect(); }
            StringBuilder h = new StringBuilder();
            for (byte x : sha.digest()) h.append(String.format("%02x", x));
            if (!h.toString().equals(FILES[i][1])) { part.delete(); throw new IOException("a file is not the one expected"); }
            if (!part.renameTo(to)) throw new IOException("no room to write");
        }
    }
}
