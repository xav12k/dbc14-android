package com.dbc14.volvisionmods;

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.Context;
import android.os.Build;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/** Why the app's processes ended the last times, as Android saw it; with the message of a library that crashed (Android 12+). */
final class LastExits {
    static void append(StringBuilder sb, Context c) {
        if (Build.VERSION.SDK_INT < 30) return;
        try {
            ActivityManager am = (ActivityManager) c.getSystemService(Context.ACTIVITY_SERVICE);
            sb.append("\n=== why it closed the last times ===\n");
            for (ApplicationExitInfo e : am.getHistoricalProcessExitReasons(c.getPackageName(), 0, 5)) {
                sb.append(new SimpleDateFormat("dd.MM. HH:mm:ss", Locale.ROOT).format(new Date(e.getTimestamp()))).append("  ").append(reason(e.getReason()))
                        .append(", status ").append(e.getStatus()).append(", ").append(e.getRss() / 1024).append(" MB, ").append(e.getProcessName());
                if (e.getDescription() != null) sb.append(", ").append(e.getDescription());
                sb.append('\n');
                if (Build.VERSION.SDK_INT >= 31 && e.getReason() == ApplicationExitInfo.REASON_CRASH_NATIVE)
                    try (InputStream in = e.getTraceInputStream()) { if (in != null) message(sb, read(in)); }
            }
        } catch (Exception e) { sb.append("(not known: ").append(e).append(")\n"); }
    }
    /** Did the game (not the launcher) crash in native code since then? */
    static boolean gameCrashedSince(Context c, long t) {
        if (Build.VERSION.SDK_INT < 30) return false;
        try {
            ActivityManager am = (ActivityManager) c.getSystemService(Context.ACTIVITY_SERVICE);
            for (ApplicationExitInfo e : am.getHistoricalProcessExitReasons(c.getPackageName(), 0, 5))
                if (e.getTimestamp() > t && e.getReason() == ApplicationExitInfo.REASON_CRASH_NATIVE && String.valueOf(e.getProcessName()).endsWith(":game")) return true;
        } catch (Exception ignored) { }
        return false;
    }
    private static byte[] read(InputStream in) throws java.io.IOException {
        ByteArrayOutputStream o = new ByteArrayOutputStream();
        byte[] b = new byte[16384];
        for (int n; (n = in.read(b)) > 0 && o.size() < 8 << 20; ) o.write(b, 0, n);
        return o.toByteArray();
    }

    /** Android's report is a protobuf message (tombstone.proto): 14 = the abort message, 15 = a probable cause (1 in it: as text). */
    static void message(StringBuilder sb, byte[] b) {
        int[] at = { 0 };
        while (at[0] < b.length) {
            long tag = number(b, at);
            int field = (int) (tag >>> 3), type = (int) (tag & 7);
            if (type == 0) number(b, at);
            else if (type == 1) at[0] += 8;
            else if (type == 5) at[0] += 4;
            else if (type == 2) {
                long n = number(b, at);
                if (n < 0 || n > b.length - at[0]) return;
                int from = at[0], end = from + (int) n;
                if (field == 14 && n > 0) sb.append("    message: ").append(text(b, from, end)).append('\n');
                if (field == 15) {
                    int[] in = { from };
                    if (number(b, in) == (1 << 3 | 2)) { long m = number(b, in); if (m >= 0 && m <= end - in[0]) sb.append("    cause: ").append(text(b, in[0], in[0] + (int) m)).append('\n'); }
                }
                at[0] = end;
            } else return;
        }
    }
    private static String text(byte[] b, int from, int end) { return new String(b, from, Math.min(end - from, 1500), StandardCharsets.UTF_8).trim(); }
    private static long number(byte[] b, int[] at) {
        long v = 0;
        for (int s = 0; s < 64 && at[0] < b.length; s += 7) { byte x = b[at[0]++]; v |= (long) (x & 0x7F) << s; if (x >= 0) return v; }
        return v;
    }
    private static String reason(int r) {
        switch (r) {
        case ApplicationExitInfo.REASON_CRASH_NATIVE: return "crashed (native)";
        case ApplicationExitInfo.REASON_CRASH: return "crashed (Java)";
        case ApplicationExitInfo.REASON_ANR: return "did not answer";
        case ApplicationExitInfo.REASON_LOW_MEMORY: return "closed: too little memory";
        case ApplicationExitInfo.REASON_EXIT_SELF: return "closed itself";
        case ApplicationExitInfo.REASON_SIGNALED: return "ended by a signal (9: swiped away, or Android needed the memory)";
        case ApplicationExitInfo.REASON_USER_REQUESTED: case ApplicationExitInfo.REASON_USER_STOPPED: return "closed by the user";
        case ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE: return "closed: used too much";
        default: return "ended (" + r + ")";
        }
    }
    private LastExits() { }
}
