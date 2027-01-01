package com.dbc14.volvisionmods;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.res.Configuration;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Iterator;
import java.util.Locale;

/**
 * The app's language: that of the phone or the one chosen in the launcher. Android's own texts (strings.xml) follow the context that
 * {@link #wrap} makes; the words of the launcher page and on the buttons are looked up by their English text in assets/lang.
 */
final class Words {
    static final String PREF = "lang";
    static final String[] ALL = { "auto", "en", "hi", "es", "ar", "fa", "id", "fil", "pt", "es-419", "tr", "ru", "ta", "pa" };
    private static String have = "";
    private static HashMap<String, String> map = new HashMap<>();
    private Words() { }

    static String chosen(Context c) {
        SharedPreferences p = c.getSharedPreferences(Launcher.PREFS, Context.MODE_PRIVATE);
        return p.getString(PREF, "auto");
    }
    static void choose(Context c, String l) {
        for (String a : ALL) if (a.equals(l)) c.getSharedPreferences(Launcher.PREFS, Context.MODE_PRIVATE).edit().putString(PREF, l).commit();
    }
    /** one of ALL, never "auto". "es" is the Spanish of Spain, "es-419" that of Latin America, "pt" the Portuguese of Brazil. */
    static String language(Context c) {
        String l = chosen(c);
        if ("auto".equals(l)) {
            Locale phone = android.content.res.Resources.getSystem().getConfiguration().getLocales().get(0);
            l = phone.getLanguage();
            if ("es".equals(l) && !phone.getCountry().isEmpty() && !"ES".equals(phone.getCountry())) l = "es-419";
        }
        if ("in".equals(l)) l = "id";         // (Java's old name of Indonesian)
        if ("tl".equals(l)) l = "fil";
        for (int i = 1; i < ALL.length; i++) if (ALL[i].equals(l)) return l;
        return "en";
    }
    /** For attachBaseContext. (Arabic and Persian with the digits 0 to 9: they stand between names like 720p and Adreno 725.) */
    static Context wrap(Context c) {
        String l = language(c);
        Configuration k = new Configuration();
        k.setLocale(Locale.forLanguageTag("ar".equals(l) || "fa".equals(l) || "hi".equals(l) ? l + "-u-nu-latn" : l));
        return c.createConfigurationContext(k);
    }
    /** All words of the language, for the launcher page. */
    static String json(Context c) {
        String l = language(c);
        if ("en".equals(l)) return "{}";
        try (InputStream in = c.getAssets().open("lang/" + l + ".json")) {
            ByteArrayOutputStream o = new ByteArrayOutputStream();
            byte[] b = new byte[8192];
            for (int n; (n = in.read(b)) > 0; ) o.write(b, 0, n);
            return new String(o.toByteArray(), StandardCharsets.UTF_8);
        } catch (java.io.IOException e) { return "{}"; }
    }
    static synchronized void load(Context c) {
        String l = language(c);
        if (l.equals(have)) return;
        HashMap<String, String> m = new HashMap<>();
        try {
            JSONObject o = new JSONObject(json(c));
            for (Iterator<String> i = o.keys(); i.hasNext(); ) { String k = i.next(); m.put(k, o.getString(k)); }
        } catch (org.json.JSONException ignored) { }
        map = m; have = l;
    }
    /** The word in the language loaded last, or the English one. */
    static String t(String s) { String r = map.get(s); return r != null ? r : s; }
    static String t(String s, Object... a) { return String.format(Locale.ROOT, t(s), a); }
}
